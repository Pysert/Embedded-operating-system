/**
 * @file ntp_sync.c
 * @brief NTP时间同步模块实现
 */

#include <string.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "esp_sntp.h"
#include "sdkconfig.h"
#include "config.h"
#include "ntp_sync.h"
#include "log_manager.h"

static const char *TAG = "NTP_SYNC";

static EventGroupHandle_t time_event_group = NULL;

// SNTP时间同步回调
static void time_sync_notification_cb(struct timeval *tv)
{
    ESP_LOGI(TAG, "时间已同步");
    log_info("Time synced");
    if (time_event_group != NULL) {
        xEventGroupSetBits(time_event_group, TIME_SYNCED_BIT);
    }
}

esp_err_t ntp_init(void)
{
    ESP_LOGI(TAG, "初始化NTP时间同步...");
    
    // 创建事件组
    time_event_group = xEventGroupCreate();
    if (time_event_group == NULL) {
        ESP_LOGE(TAG, "创建事件组失败");
        return ESP_FAIL;
    }
    
    // 设置时区（中国标准时间 UTC+8）
    // 使用标准时区格式：CST-8 或 Asia/Shanghai
    setenv("TZ", "CST-8", 1);
    tzset();
    
    // 配置SNTP
    esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, CONFIG_NTP_SERVER);
    sntp_set_time_sync_notification_cb(time_sync_notification_cb);
    
    // 初始化SNTP（会在WiFi连接后自动开始同步）
    esp_sntp_init();
    
    ESP_LOGI(TAG, "NTP初始化完成，服务器: %s", CONFIG_NTP_SERVER);
    return ESP_OK;
}

EventGroupHandle_t ntp_get_event_group(void)
{
    return time_event_group;
}

esp_err_t ntp_get_time_string(char *buffer, size_t size)
{
    if (buffer == NULL || size == 0) {
        return ESP_ERR_INVALID_ARG;
    }
    
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);
    
    snprintf(buffer, size, "%04d-%02d-%02d %02d:%02d:%02d",
            timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
            timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
    
    return ESP_OK;
}

