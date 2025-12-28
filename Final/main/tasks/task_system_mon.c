/**
 * @file task_system_mon.c
 * @brief 系统监控任务
 */

#include <string.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "display_manager.h"
#include "wifi_manager.h"

static const char *TAG = "TASK_SYSTEM_MON";

// 外部队列声明
extern QueueHandle_t system_info_queue;
extern QueueHandle_t network_info_queue;

void task_system_monitor(void *pvParameters)
{
    ESP_LOGI(TAG, "系统监控任务启动");
    
    system_info_t sys_info = {0};
    network_info_t net_info = {0};
    uint32_t start_time = esp_timer_get_time() / 1000000; // 启动时间（秒）
    
    while (1) {
        // 采集系统信息
        sys_info.uptime_seconds = (esp_timer_get_time() / 1000000) - start_time;
        sys_info.free_heap = esp_get_free_heap_size();
        
        wifi_info_t wifi_info;
        if (wifi_get_info(&wifi_info) == ESP_OK) {
            sys_info.wifi_connected = wifi_info.connected;
        }
        
        // 发送到队列
        if (system_info_queue != NULL) {
            xQueueOverwrite(system_info_queue, &sys_info);
        }
        
        // 采集网络信息
        if (wifi_get_info(&wifi_info) == ESP_OK) {
            strcpy(net_info.ip, wifi_info.ip);
            strcpy(net_info.gateway, wifi_info.gateway);
            net_info.rssi = wifi_info.rssi;
            net_info.connect_time = wifi_info.connect_time;
            
            time_t now = time(NULL);
            net_info.last_sync_time = now;
        }
        
        // 发送到队列
        if (network_info_queue != NULL) {
            xQueueOverwrite(network_info_queue, &net_info);
        }
        
        // 每秒采集一次
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

