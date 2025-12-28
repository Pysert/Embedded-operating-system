/**
 * @file display_manager.h
 * @brief 显示管理模块头文件
 */

#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include "esp_err.h"
#include "wifi_manager.h"
#include "ntp_sync.h"
#include "weather.h"

// 页面类型枚举
typedef enum {
    PAGE_SYSTEM_INFO = 0,
    PAGE_NETWORK_INFO,
    PAGE_WEATHER_INFO,
    PAGE_SYSTEM_LOG,
    PAGE_COUNT
} page_type_t;

// 系统信息结构
typedef struct {
    uint32_t uptime_seconds;
    uint32_t free_heap;
    bool wifi_connected;
} system_info_t;

// 网络信息结构
typedef struct {
    char ip[16];
    char gateway[16];
    int8_t rssi;
    uint32_t connect_time;
    time_t last_sync_time;
} network_info_t;

/**
 * @brief 初始化显示管理模块
 * @return ESP_OK 成功
 */
esp_err_t display_manager_init(void);

/**
 * @brief 显示系统信息页面
 * @param info 系统信息
 * @param clear_screen 是否清屏（true=清屏，false=不清屏）
 */
void display_system_page(system_info_t *info, bool clear_screen);

/**
 * @brief 显示网络信息页面
 * @param info 网络信息
 * @param clear_screen 是否清屏（true=清屏，false=不清屏）
 */
void display_network_page(network_info_t *info, bool clear_screen);

/**
 * @brief 显示天气信息页面
 * @param weather 天气信息
 * @param clear_screen 是否清屏（true=清屏，false=不清屏）
 */
void display_weather_page(weather_data_t *weather, bool clear_screen);

/**
 * @brief 显示系统日志页面
 * @param clear_screen 是否清屏（true=清屏，false=不清屏）
 */
void display_log_page(bool clear_screen);

/**
 * @brief 获取当前页面
 * @return 当前页面类型
 */
page_type_t display_get_current_page(void);

/**
 * @brief 切换到下一页
 */
void display_switch_to_next_page(void);

#endif // DISPLAY_MANAGER_H

