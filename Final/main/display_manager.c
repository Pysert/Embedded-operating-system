/**
 * @file display_manager.c
 * @brief 显示管理模块实现
 */

#include <stdio.h>
#include <string.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "sdkconfig.h"
#include "config.h"
#include "oled_driver.h"
#include "ntp_sync.h"
#include "log_manager.h"
#include "display_manager.h"

static const char *TAG = "DISPLAY_MANAGER";

static page_type_t current_page = PAGE_SYSTEM_INFO;
static SemaphoreHandle_t page_mutex = NULL;

esp_err_t display_manager_init(void)
{
    ESP_LOGI(TAG, "初始化显示管理模块...");
    
    page_mutex = xSemaphoreCreateMutex();
    if (page_mutex == NULL) {
        ESP_LOGE(TAG, "创建互斥锁失败");
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "显示管理模块初始化完成");
    return ESP_OK;
}

void display_system_page(system_info_t *info, bool clear_screen)
{
    char buffer[64];
    char time_str[32];
    
    // 获取当前时间
    ntp_get_time_string(time_str, sizeof(time_str));
    
    // 只在页面切换或首次显示时清屏
    if (clear_screen) {
        oled_clear();
    }
    
    // 标题栏
    snprintf(buffer, sizeof(buffer), "System Info [1/%d]", CONFIG_PAGE_COUNT);
    oled_draw_string(0, 0, buffer);
    
    // 完整日期时间
    oled_draw_string(1, 0, time_str);
    
    // 运行时间
    uint32_t hours = info->uptime_seconds / 3600;
    uint32_t minutes = (info->uptime_seconds % 3600) / 60;
    uint32_t seconds = info->uptime_seconds % 60;
    snprintf(buffer, sizeof(buffer), "Uptime: %02lu:%02lu:%02lu", hours, minutes, seconds);
    oled_draw_string(3, 0, buffer);
    
    // 内存信息
    snprintf(buffer, sizeof(buffer), "Free Heap: %luKB", info->free_heap / 1024);
    oled_draw_string(4, 0, buffer);
    
    // WiFi状态
    if (info->wifi_connected) {
        snprintf(buffer, sizeof(buffer), "WiFi: Connected");
    } else {
        snprintf(buffer, sizeof(buffer), "WiFi: Disconnected");
    }
    oled_draw_string(5, 0, buffer);
    
    // 底部提示
    oled_draw_string(7, 0, "Press Boot key");
}

void display_network_page(network_info_t *info, bool clear_screen)
{
    char buffer[64];
    struct tm timeinfo;
    
    // 只在页面切换或首次显示时清屏
    if (clear_screen) {
        oled_clear();
    }
    
    // 标题栏
    snprintf(buffer, sizeof(buffer), "Network Status [2/%d]", CONFIG_PAGE_COUNT);
    oled_draw_string(0, 0, buffer);
    
    // IP地址
    snprintf(buffer, sizeof(buffer), "IP: %s", info->ip);
    oled_draw_string(1, 0, buffer);
    
    // 网关
    snprintf(buffer, sizeof(buffer), "Gateway: %s", info->gateway);
    oled_draw_string(2, 0, buffer);
    
    // 信号强度
    snprintf(buffer, sizeof(buffer), "Signal: %d dBm", info->rssi);
    oled_draw_string(3, 0, buffer);
    
    // 连接时间
    uint32_t hours = info->connect_time / 3600;
    uint32_t minutes = (info->connect_time % 3600) / 60;
    snprintf(buffer, sizeof(buffer), "Connected: %02lu:%02lu", hours, minutes);
    oled_draw_string(4, 0, buffer);
    
    // 最后同步时间
    if (info->last_sync_time > 0) {
        localtime_r(&info->last_sync_time, &timeinfo);
        snprintf(buffer, sizeof(buffer), "Last Sync: %02d:%02d:%02d", 
                 timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
        oled_draw_string(5, 0, buffer);
    }
    
    // 底部提示
    oled_draw_string(7, 0, "Press Boot key");
}

void display_weather_page(weather_data_t *weather, bool clear_screen)
{
    char buffer[64];
    time_t now = time(NULL);
    int minutes_ago = (int)((now - weather->update_time) / 60);
    
    // 只在页面切换或首次显示时清屏
    if (clear_screen) {
        oled_clear();
    }
    
    // 标题栏
    snprintf(buffer, sizeof(buffer), "Weather Info [3/%d]", CONFIG_PAGE_COUNT);
    oled_draw_string(0, 0, buffer);
    
    // 城市
    snprintf(buffer, sizeof(buffer), "City: %s", weather->city);
    oled_draw_string(1, 0, buffer);
    
    // 温度
    snprintf(buffer, sizeof(buffer), "Temp: %.0f C", weather->temperature);
    oled_draw_string(3, 0, buffer);
    
    // 湿度
    snprintf(buffer, sizeof(buffer), "Humid: %.0f%%", weather->humidity);
    oled_draw_string(4, 0, buffer);
    
    // 天气状况
    snprintf(buffer, sizeof(buffer), "Condition: %s", weather->condition);
    oled_draw_string(5, 0, buffer);
    
    // 更新时间
    snprintf(buffer, sizeof(buffer), "Update: %d min ago", minutes_ago);
    oled_draw_string(6, 0, buffer);
    
    // 底部提示
    oled_draw_string(7, 0, "Press Boot key");
}

void display_log_page(bool clear_screen)
{
    char buffer[64];
    log_entry_t entries[4];
    struct tm timeinfo;
    
    // 只在页面切换或首次显示时清屏
    if (clear_screen) {
        oled_clear();
    }
    
    // 标题栏
    snprintf(buffer, sizeof(buffer), "System Log [4/%d]", CONFIG_PAGE_COUNT);
    oled_draw_string(0, 0, buffer);
    
    // 获取最新的4条日志
    uint32_t count = log_get_recent(4, entries, 4);
    
    // 显示日志（最多4条）
    for (uint32_t i = 0; i < count && i < 4; i++) {
        // 格式化时间戳为 HH:MM:SS
        localtime_r(&entries[i].timestamp, &timeinfo);
        snprintf(buffer, sizeof(buffer), "[%02d:%02d:%02d] %s",
                 timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec,
                 entries[i].message);
        
        // 截断到合适长度（考虑6x8字体，每行约21个字符）
        if (strlen(buffer) > 21) {
            buffer[21] = '\0';
        }
        
        oled_draw_string(1 + i, 0, buffer);
    }
    
    // 任务和内存统计
    UBaseType_t task_count = uxTaskGetNumberOfTasks();
    uint32_t free_heap = esp_get_free_heap_size();
    uint32_t total_heap = esp_get_free_heap_size() + (heap_caps_get_total_size(MALLOC_CAP_DEFAULT) - heap_caps_get_free_size(MALLOC_CAP_DEFAULT));
    uint32_t mem_percent = total_heap > 0 ? ((total_heap - free_heap) * 100 / total_heap) : 0;
    snprintf(buffer, sizeof(buffer), "Tasks: %d  Mem: %lu%%", task_count, mem_percent);
    oled_draw_string(6, 0, buffer);
    
    // 底部提示
    oled_draw_string(7, 0, "Press Boot key");
}

page_type_t display_get_current_page(void)
{
    page_type_t page;
    if (page_mutex != NULL) {
        xSemaphoreTake(page_mutex, portMAX_DELAY);
        page = current_page;
        xSemaphoreGive(page_mutex);
    } else {
        page = current_page;
    }
    return page;
}

void display_switch_to_next_page(void)
{
    if (page_mutex != NULL) {
        xSemaphoreTake(page_mutex, portMAX_DELAY);
        current_page = (current_page + 1) % CONFIG_PAGE_COUNT;
        xSemaphoreGive(page_mutex);
        ESP_LOGI(TAG, "切换到页面: %d", current_page);
    }
}

