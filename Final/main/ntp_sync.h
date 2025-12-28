/**
 * @file ntp_sync.h
 * @brief NTP时间同步模块头文件
 */

#ifndef NTP_SYNC_H
#define NTP_SYNC_H

#include "esp_err.h"
#include "freertos/event_groups.h"

// 时间同步事件位
#define TIME_SYNCED_BIT BIT0

/**
 * @brief 初始化NTP
 * @return ESP_OK 成功
 */
esp_err_t ntp_init(void);

/**
 * @brief 获取时间事件组句柄
 * @return 事件组句柄
 */
EventGroupHandle_t ntp_get_event_group(void);

/**
 * @brief 获取当前时间字符串
 * @param buffer 缓冲区
 * @param size 缓冲区大小
 * @return ESP_OK 成功
 */
esp_err_t ntp_get_time_string(char *buffer, size_t size);

#endif // NTP_SYNC_H

