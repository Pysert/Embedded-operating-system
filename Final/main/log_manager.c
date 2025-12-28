/**
 * @file log_manager.c
 * @brief 系统日志管理模块实现
 */

#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "log_manager.h"

static const char *TAG = "LOG_MANAGER";

// 日志缓冲区（循环缓冲区）
static log_entry_t log_buffer[LOG_BUFFER_SIZE];
static uint32_t log_write_index = 0;  // 写入位置
static uint32_t log_count = 0;         // 当前日志数量
static SemaphoreHandle_t log_mutex = NULL;

// 日志级别字符串
static const char *level_strings[] = {
    "INFO",
    "WARN",
    "ERROR"
};

esp_err_t log_manager_init(void)
{
    ESP_LOGI(TAG, "初始化日志管理模块...");
    
    // 创建互斥锁
    log_mutex = xSemaphoreCreateMutex();
    if (log_mutex == NULL) {
        ESP_LOGE(TAG, "创建互斥锁失败");
        return ESP_FAIL;
    }
    
    // 初始化缓冲区
    memset(log_buffer, 0, sizeof(log_buffer));
    log_write_index = 0;
    log_count = 0;
    
    ESP_LOGI(TAG, "日志管理模块初始化完成，缓冲区大小: %d", LOG_BUFFER_SIZE);
    return ESP_OK;
}

esp_err_t log_add(log_level_t level, const char *format, ...)
{
    if (format == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    if (log_mutex == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    
    // 获取互斥锁
    if (xSemaphoreTake(log_mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        ESP_LOGW(TAG, "获取日志互斥锁超时");
        return ESP_ERR_TIMEOUT;
    }
    
    // 获取当前时间
    time_t now = time(NULL);
    
    // 格式化消息
    char message[32];
    va_list args;
    va_start(args, format);
    int len = vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    
    // 确保字符串以'\0'结尾
    if (len >= (int)sizeof(message)) {
        message[sizeof(message) - 1] = '\0';
    }
    
    // 写入日志条目
    log_entry_t *entry = &log_buffer[log_write_index];
    entry->timestamp = now;
    entry->level = level;
    strncpy(entry->message, message, sizeof(entry->message) - 1);
    entry->message[sizeof(entry->message) - 1] = '\0';
    
    // 更新索引和计数
    log_write_index = (log_write_index + 1) % LOG_BUFFER_SIZE;
    if (log_count < LOG_BUFFER_SIZE) {
        log_count++;
    }
    
    // 释放互斥锁
    xSemaphoreGive(log_mutex);
    
    // 同时输出到ESP_LOG（用于调试）
    const char *level_str = (level < LOG_LEVEL_COUNT) ? level_strings[level] : "UNKN";
    ESP_LOG_LEVEL(ESP_LOG_INFO, TAG, "[%s] %s", level_str, message);
    
    return ESP_OK;
}

uint32_t log_get_count(void)
{
    if (log_mutex == NULL) {
        return 0;
    }
    
    uint32_t count;
    if (xSemaphoreTake(log_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        count = log_count;
        xSemaphoreGive(log_mutex);
    } else {
        count = 0;
    }
    
    return count;
}

esp_err_t log_get_entry(uint32_t index, log_entry_t *entry)
{
    if (entry == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    if (log_mutex == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    
    if (xSemaphoreTake(log_mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    esp_err_t ret = ESP_ERR_INVALID_ARG;
    
    if (index < log_count) {
        // 计算实际索引（从最新到最旧）
        // 最新日志在 log_write_index - 1（如果缓冲区已满）或 log_count - 1（如果未满）
        uint32_t actual_index;
        if (log_count == LOG_BUFFER_SIZE) {
            // 缓冲区已满，最新日志在 write_index - 1
            actual_index = (log_write_index - 1 - index + LOG_BUFFER_SIZE) % LOG_BUFFER_SIZE;
        } else {
            // 缓冲区未满，最新日志在 log_count - 1
            actual_index = log_count - 1 - index;
        }
        
        *entry = log_buffer[actual_index];
        ret = ESP_OK;
    }
    
    xSemaphoreGive(log_mutex);
    return ret;
}

uint32_t log_get_recent(uint32_t count, log_entry_t *entries, uint32_t max_entries)
{
    if (entries == NULL || max_entries == 0) {
        return 0;
    }
    
    uint32_t actual_count = (count < max_entries) ? count : max_entries;
    uint32_t log_cnt = log_get_count();
    if (actual_count > log_cnt) {
        actual_count = log_cnt;
    }
    
    uint32_t retrieved = 0;
    for (uint32_t i = 0; i < actual_count; i++) {
        if (log_get_entry(i, &entries[i]) == ESP_OK) {
            retrieved++;
        } else {
            break;
        }
    }
    
    return retrieved;
}

void log_clear(void)
{
    if (log_mutex == NULL) {
        return;
    }
    
    if (xSemaphoreTake(log_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        memset(log_buffer, 0, sizeof(log_buffer));
        log_write_index = 0;
        log_count = 0;
        xSemaphoreGive(log_mutex);
        ESP_LOGI(TAG, "日志已清空");
    }
}

