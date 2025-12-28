/**
 * @file task_weather.c
 * @brief 天气信息获取任务
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "config.h"
#include "weather.h"
#include "wifi_manager.h"

static const char *TAG = "TASK_WEATHER";

// 天气队列（外部声明）
extern QueueHandle_t weather_queue;

void task_weather_fetch(void *pvParameters)
{
    ESP_LOGI(TAG, "天气获取任务启动");
    
    EventGroupHandle_t wifi_event_group = wifi_get_event_group();
    weather_data_t weather;
    
    // 初始化天气模块
    weather_init();
    
    while (1) {
        // 等待WiFi连接
        xEventGroupWaitBits(wifi_event_group, WIFI_CONNECTED_BIT,
                           false, true, portMAX_DELAY);
        
        // 获取天气数据
        if (weather_get_data(&weather) == ESP_OK) {
            ESP_LOGI(TAG, "天气更新: %s, %.1f°C, %.0f%%, %s",
                    weather.city, weather.temperature, 
                    weather.humidity, weather.condition);
            
            // 发送到队列
            if (weather_queue != NULL) {
                xQueueSend(weather_queue, &weather, 0);
            }
        }
        
        // 每10分钟更新一次
        vTaskDelay(pdMS_TO_TICKS(CONFIG_WEATHER_UPDATE_INTERVAL * 60000));
    }
}

