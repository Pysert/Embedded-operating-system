/**
 * @file task_wifi.c
 * @brief WiFi管理任务
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "wifi_manager.h"

static const char *TAG = "TASK_WIFI";

void task_wifi_manager(void *pvParameters)
{
    ESP_LOGI(TAG, "WiFi管理任务启动");
    
    EventGroupHandle_t wifi_event_group = wifi_get_event_group();
    
    while (1) {
        // 等待WiFi连接
        EventBits_t bits = xEventGroupWaitBits(wifi_event_group,
                                               WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                               pdFALSE,
                                               pdFALSE,
                                               portMAX_DELAY);
        
        if (bits & WIFI_CONNECTED_BIT) {
            ESP_LOGI(TAG, "WiFi已连接");
        } else if (bits & WIFI_FAIL_BIT) {
            ESP_LOGW(TAG, "WiFi连接失败");
        }
        
        // 每10秒检查一次WiFi状态
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}

