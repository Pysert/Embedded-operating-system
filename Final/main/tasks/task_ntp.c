/**
 * @file task_ntp.c
 * @brief NTP时间同步任务
 */

#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "esp_sntp.h"
#include "sdkconfig.h"
#include "config.h"
#include "ntp_sync.h"
#include "wifi_manager.h"

static const char *TAG = "TASK_NTP";

void task_ntp_sync(void *pvParameters)
{
    ESP_LOGI(TAG, "NTP时间同步任务启动");
    
    EventGroupHandle_t wifi_event_group = wifi_get_event_group();
    EventGroupHandle_t time_event_group = ntp_get_event_group();
    
    while (1) {
        // 等待WiFi连接
        xEventGroupWaitBits(wifi_event_group, WIFI_CONNECTED_BIT,
                           false, true, portMAX_DELAY);
        
        ESP_LOGI(TAG, "WiFi已连接，开始时间同步...");
        
        // 等待SNTP同步（最多等待30秒）
        time_t now = 0;
        struct tm timeinfo = { 0 };
        int retry = 0;
        const int max_retries = 15; // 15次 * 2秒 = 30秒
        
        while (retry < max_retries) {
            vTaskDelay(pdMS_TO_TICKS(2000));
            time(&now);
            localtime_r(&now, &timeinfo);
            
            // 检查时间是否有效（年份 >= 2024）
            if (timeinfo.tm_year >= (2024 - 1900)) {
                char time_str[32];
                ntp_get_time_string(time_str, sizeof(time_str));
                ESP_LOGI(TAG, "时间同步成功: %s", time_str);
                xEventGroupSetBits(time_event_group, TIME_SYNCED_BIT);
                break;
            }
            
            retry++;
            if (retry % 5 == 0) {
                ESP_LOGI(TAG, "等待时间同步... (%d/%d)", retry, max_retries);
            }
        }
        
        if (timeinfo.tm_year < (2024 - 1900)) {
            ESP_LOGW(TAG, "时间同步超时，当前时间可能不准确");
            // 即使同步失败，也设置事件位，让系统继续运行
            xEventGroupSetBits(time_event_group, TIME_SYNCED_BIT);
        }
        
        // 按配置的间隔同步一次（默认1小时）
        ESP_LOGI(TAG, "下次同步将在 %d 小时后进行", CONFIG_NTP_SYNC_INTERVAL);
        vTaskDelay(pdMS_TO_TICKS(CONFIG_NTP_SYNC_INTERVAL * 3600000));
    }
}

