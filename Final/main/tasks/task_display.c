/**
 * @file task_display.c
 * @brief 显示管理任务
 */

#include <string.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "sdkconfig.h"
#include "config.h"
#include "display_manager.h"
#include "wifi_manager.h"
#include "weather.h"

static const char *TAG = "TASK_DISPLAY";

// 外部队列声明
extern QueueHandle_t system_info_queue;
extern QueueHandle_t network_info_queue;
extern QueueHandle_t weather_queue;

void task_display_manager(void *pvParameters)
{
    ESP_LOGI(TAG, "显示管理任务启动");
    
    system_info_t sys_info = {0};
    network_info_t net_info = {0};
    weather_data_t weather = {0};
    uint32_t start_time = esp_timer_get_time() / 1000000; // 启动时间（秒）
    page_type_t last_page = PAGE_COUNT; // 初始化为无效值，确保第一次会清屏
    
    while (1) {
        // 获取当前页面
        page_type_t page = display_get_current_page();
        
        // 如果页面切换了，需要清屏
        bool page_changed = (page != last_page);
        last_page = page;
        
        // 根据页面类型显示不同内容
        switch (page) {
            case PAGE_SYSTEM_INFO:
                // 更新系统信息
                sys_info.uptime_seconds = (esp_timer_get_time() / 1000000) - start_time;
                sys_info.free_heap = esp_get_free_heap_size();
                wifi_info_t wifi_info;
                if (wifi_get_info(&wifi_info) == ESP_OK) {
                    sys_info.wifi_connected = wifi_info.connected;
                }
                
                // 从队列获取最新数据（非阻塞）
                if (system_info_queue != NULL) {
                    xQueueReceive(system_info_queue, &sys_info, 0);
                }
                
                display_system_page(&sys_info, page_changed);
                break;
                
            case PAGE_NETWORK_INFO:
                // 从队列获取网络信息（非阻塞）
                if (network_info_queue != NULL) {
                    if (xQueueReceive(network_info_queue, &net_info, 0) != pdTRUE) {
                        // 如果队列为空，直接获取WiFi信息
                        wifi_info_t wifi_info;
                        if (wifi_get_info(&wifi_info) == ESP_OK) {
                            strcpy(net_info.ip, wifi_info.ip);
                            strcpy(net_info.gateway, wifi_info.gateway);
                            net_info.rssi = wifi_info.rssi;
                            net_info.connect_time = wifi_info.connect_time;
                        }
                    }
                } else {
                    // 直接获取WiFi信息
                    wifi_info_t wifi_info;
                    if (wifi_get_info(&wifi_info) == ESP_OK) {
                        strcpy(net_info.ip, wifi_info.ip);
                        strcpy(net_info.gateway, wifi_info.gateway);
                        net_info.rssi = wifi_info.rssi;
                        net_info.connect_time = wifi_info.connect_time;
                    }
                }
                
                display_network_page(&net_info, page_changed);
                break;
                
            case PAGE_WEATHER_INFO:
                // 从队列获取天气信息（非阻塞）
                if (weather_queue != NULL) {
                    if (xQueueReceive(weather_queue, &weather, 0) != pdTRUE) {
                        // 如果队列为空，直接获取天气数据
                        weather_get_data(&weather);
                    }
                } else {
                    // 直接获取天气数据
                    weather_get_data(&weather);
                }
                
                display_weather_page(&weather, page_changed);
                break;
                
            case PAGE_SYSTEM_LOG:
                display_log_page(page_changed);
                break;
                
            default:
                break;
        }
        
        // 快速刷新以减少闪烁（30ms更新一次，约33fps）
        vTaskDelay(pdMS_TO_TICKS(30));
    }
}

