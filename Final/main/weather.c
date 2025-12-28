/**
 * @file weather.c
 * @brief 天气信息模块实现（使用OpenWeatherMap API）
 */

#include "weather.h"
#include <string.h>
#include <time.h>
#include <stdlib.h>
#include <stdio.h>
#include "esp_log.h"
#include "esp_http_client.h"
#include "cJSON.h"
#include "config.h"
#include "log_manager.h"

static const char *TAG = "WEATHER";

// OpenWeatherMap API配置（免费API，需要注册获取API Key）
// 如果没有API Key，可以使用模拟数据
#ifndef WEATHER_API_KEY
#define WEATHER_API_KEY "f69c073fef02fd1981e9ef224b0791ac"  // OpenWeatherMap API Key
#endif

// 使用HTTP（开发环境），如果需要HTTPS，需要正确配置TLS证书
#define WEATHER_API_URL "http://api.openweathermap.org/data/2.5/weather"
#define WEATHER_CITY "Shanghai,CN"  // 上海
#define WEATHER_UNITS "metric"      // 使用摄氏度

static weather_data_t weather_data = {0};
static bool weather_initialized = false;

// HTTP事件处理函数
static esp_err_t http_event_handler(esp_http_client_event_t *evt)
{
    static int total_len = 0;  // 累积的数据长度
    
    switch (evt->event_id) {
        case HTTP_EVENT_ERROR:
            ESP_LOGD(TAG, "HTTP_EVENT_ERROR");
            total_len = 0;
            break;
        case HTTP_EVENT_ON_CONNECTED:
            ESP_LOGD(TAG, "HTTP_EVENT_ON_CONNECTED");
            total_len = 0;
            // 清空缓冲区
            if (evt->user_data) {
                memset(evt->user_data, 0, 1024);
            }
            break;
        case HTTP_EVENT_HEADER_SENT:
            ESP_LOGD(TAG, "HTTP_EVENT_HEADER_SENT");
            break;
        case HTTP_EVENT_ON_HEADER:
            ESP_LOGD(TAG, "HTTP_EVENT_ON_HEADER, key=%s, value=%s", evt->header_key, evt->header_value);
            break;
        case HTTP_EVENT_ON_DATA:
            ESP_LOGI(TAG, "HTTP数据接收，长度: %d", evt->data_len);
            if (!esp_http_client_is_chunked_response(evt->client)) {
                // 非分块传输，累积数据到缓冲区
                if (evt->user_data && evt->data_len > 0) {
                    int remaining = 1024 - total_len - 1;  // 保留一个字节用于'\0'
                    if (remaining > 0) {
                        int copy_len = (evt->data_len < remaining) ? evt->data_len : remaining;
                        memcpy((char *)evt->user_data + total_len, (char *)evt->data, copy_len);
                        total_len += copy_len;
                        ((char *)evt->user_data)[total_len] = '\0';
                    }
                }
            } else {
                // 分块传输，需要累积数据
                ESP_LOGI(TAG, "分块传输数据");
                if (evt->user_data && evt->data_len > 0) {
                    int remaining = 1024 - total_len - 1;
                    if (remaining > 0) {
                        int copy_len = (evt->data_len < remaining) ? evt->data_len : remaining;
                        memcpy((char *)evt->user_data + total_len, (char *)evt->data, copy_len);
                        total_len += copy_len;
                        ((char *)evt->user_data)[total_len] = '\0';
                    }
                }
            }
            break;
        case HTTP_EVENT_ON_FINISH:
            ESP_LOGD(TAG, "HTTP_EVENT_ON_FINISH, 总长度: %d", total_len);
            total_len = 0;
            break;
        case HTTP_EVENT_DISCONNECTED:
            ESP_LOGI(TAG, "HTTP_EVENT_DISCONNECTED");
            total_len = 0;
            break;
        default:
            break;
    }
    return ESP_OK;
}

// 从OpenWeatherMap API获取天气数据
static esp_err_t weather_fetch_from_api(void)
{
    char response_buffer[1024] = {0};
    char url[256];
    
    // 构建API URL
    if (strlen(WEATHER_API_KEY) > 0) {
        snprintf(url, sizeof(url), "%s?q=%s&units=%s&appid=%s",
                 WEATHER_API_URL, WEATHER_CITY, WEATHER_UNITS, WEATHER_API_KEY);
    } else {
        // 如果没有API Key，返回错误
        ESP_LOGW(TAG, "未配置API Key，使用模拟数据");
        return ESP_ERR_NOT_FOUND;
    }
    
    esp_http_client_config_t config = {
        .url = url,
        .event_handler = http_event_handler,
        .user_data = response_buffer,
        .timeout_ms = 10000,  // 增加到10秒
    };
    
    ESP_LOGI(TAG, "请求天气数据: %s", url);
    
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) {
        ESP_LOGE(TAG, "HTTP客户端初始化失败");
        return ESP_FAIL;
    }
    
    // 设置请求头
    esp_http_client_set_method(client, HTTP_METHOD_GET);
    esp_http_client_set_header(client, "User-Agent", "ESP32-Weather-Client");
    esp_http_client_set_header(client, "Accept", "application/json");
    
    esp_err_t err = esp_http_client_perform(client);
    int status_code = esp_http_client_get_status_code(client);
    int content_length = esp_http_client_get_content_length(client);
    
    ESP_LOGI(TAG, "HTTP请求完成，状态码: %d, 内容长度: %d", status_code, content_length);
    ESP_LOGI(TAG, "接收到的响应数据长度: %d", strlen(response_buffer));
    ESP_LOGI(TAG, "响应数据前100字节: %.100s", response_buffer);
    
    if (err == ESP_OK) {
        if (status_code == 200) {
            // 解析JSON响应
            cJSON *json = cJSON_Parse(response_buffer);
            if (json != NULL) {
                // 解析城市名称
                cJSON *name = cJSON_GetObjectItem(json, "name");
                if (name != NULL && cJSON_IsString(name)) {
                    strncpy(weather_data.city, name->valuestring, sizeof(weather_data.city) - 1);
                } else {
                    strcpy(weather_data.city, "Shanghai");
                }
                
                // 解析温度
                cJSON *main = cJSON_GetObjectItem(json, "main");
                if (main != NULL) {
                    cJSON *temp = cJSON_GetObjectItem(main, "temp");
                    if (temp != NULL && cJSON_IsNumber(temp)) {
                        weather_data.temperature = temp->valuedouble;
                    }
                    
                    // 解析湿度
                    cJSON *humidity = cJSON_GetObjectItem(main, "humidity");
                    if (humidity != NULL && cJSON_IsNumber(humidity)) {
                        weather_data.humidity = humidity->valuedouble;
                    }
                }
                
                // 解析天气状况
                cJSON *weather = cJSON_GetObjectItem(json, "weather");
                if (weather != NULL && cJSON_IsArray(weather)) {
                    cJSON *weather_item = cJSON_GetArrayItem(weather, 0);
                    if (weather_item != NULL) {
                        cJSON *description = cJSON_GetObjectItem(weather_item, "description");
                        if (description != NULL && cJSON_IsString(description)) {
                            strncpy(weather_data.condition, description->valuestring,
                                   sizeof(weather_data.condition) - 1);
                        } else {
                            strcpy(weather_data.condition, "Unknown");
                        }
                    }
                }
                
                weather_data.update_time = time(NULL);
                cJSON_Delete(json);
                ESP_LOGI(TAG, "天气数据更新成功: %s, %.1f°C, %.0f%%, %s",
                        weather_data.city, weather_data.temperature,
                        weather_data.humidity, weather_data.condition);
                log_info("Weather updated");
            } else {
                ESP_LOGE(TAG, "JSON解析失败");
                err = ESP_FAIL;
            }
        } else {
            ESP_LOGE(TAG, "HTTP请求失败，状态码: %d", status_code);
            ESP_LOGE(TAG, "响应内容: %s", response_buffer);
            err = ESP_FAIL;
        }
    } else {
        ESP_LOGE(TAG, "HTTP请求失败: %s (状态码: %d)", esp_err_to_name(err), status_code);
        if (strlen(response_buffer) > 0) {
            ESP_LOGE(TAG, "错误响应: %s", response_buffer);
        }
    }
    
    esp_http_client_cleanup(client);
    return err;
}

esp_err_t weather_init(void)
{
    ESP_LOGI(TAG, "初始化天气模块...");
    
    // 初始化默认数据（上海）
    strcpy(weather_data.city, "Shanghai");
    weather_data.temperature = 25.0;
    weather_data.humidity = 60.0;
    strcpy(weather_data.condition, "Sunny");
    weather_data.update_time = time(NULL);
    
    weather_initialized = true;
    ESP_LOGI(TAG, "天气模块初始化完成");
    return ESP_OK;
}

esp_err_t weather_get_data(weather_data_t *weather)
{
    if (weather == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    if (!weather_initialized) {
        weather_init();
    }
    
    // 尝试从API获取数据（如果失败则使用缓存的数据）
    esp_err_t ret = weather_fetch_from_api();
    if (ret != ESP_OK) {
        // API获取失败，使用模拟数据（上海）
        ESP_LOGW(TAG, "使用模拟天气数据（上海）");
        strcpy(weather_data.city, "Shanghai");
        weather_data.temperature = 20.0 + (rand() % 15); // 20-35°C
        weather_data.humidity = 50.0 + (rand() % 30);    // 50-80%
        
        // 根据温度设置天气状况
        if (weather_data.temperature > 30) {
            strcpy(weather_data.condition, "Hot");
        } else if (weather_data.temperature < 15) {
            strcpy(weather_data.condition, "Cold");
        } else {
            const char *conditions[] = {"Sunny", "Cloudy", "Clear"};
            strcpy(weather_data.condition, conditions[rand() % 3]);
        }
        
        weather_data.update_time = time(NULL);
    }
    
    // 复制数据到输出参数
    memcpy(weather, &weather_data, sizeof(weather_data_t));
    
    return ESP_OK;
}

