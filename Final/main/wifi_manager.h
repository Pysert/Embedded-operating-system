/**
 * @file wifi_manager.h
 * @brief WiFi管理模块头文件
 */

#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include "esp_err.h"
#include "freertos/event_groups.h"

// WiFi事件位定义
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

// WiFi信息结构
typedef struct {
    char ip[16];
    char gateway[16];
    int8_t rssi;
    bool connected;
    uint32_t connect_time;
} wifi_info_t;

/**
 * @brief 初始化WiFi
 * @return ESP_OK 成功
 */
esp_err_t wifi_init(void);

/**
 * @brief 获取WiFi事件组句柄
 * @return 事件组句柄
 */
EventGroupHandle_t wifi_get_event_group(void);

/**
 * @brief 获取WiFi信息
 * @param info WiFi信息结构指针
 * @return ESP_OK 成功
 */
esp_err_t wifi_get_info(wifi_info_t *info);

#endif // WIFI_MANAGER_H

