/**
 * @file log_manager.h
 * @brief 系统日志管理模块头文件
 * @details 提供动态日志收集、存储和查询功能
 */

#ifndef LOG_MANAGER_H
#define LOG_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include <time.h>
#include "esp_err.h"

// 日志级别
typedef enum {
    LOG_LEVEL_INFO = 0,
    LOG_LEVEL_WARN,
    LOG_LEVEL_ERROR,
    LOG_LEVEL_COUNT
} log_level_t;

// 日志条目结构
typedef struct {
    time_t timestamp;      // 时间戳
    log_level_t level;      // 日志级别
    char message[32];       // 日志消息（最多31字符+'\0'）
} log_entry_t;

// 日志缓冲区大小
#define LOG_BUFFER_SIZE 20

/**
 * @brief 初始化日志管理模块
 * @return ESP_OK 成功, 其他值表示失败
 */
esp_err_t log_manager_init(void);

/**
 * @brief 添加日志条目
 * @param level 日志级别
 * @param format 格式化字符串（类似printf）
 * @param ... 可变参数
 * @return ESP_OK 成功, 其他值表示失败
 */
esp_err_t log_add(log_level_t level, const char *format, ...);

/**
 * @brief 添加INFO级别日志
 * @param format 格式化字符串
 * @param ... 可变参数
 */
#define log_info(format, ...) log_add(LOG_LEVEL_INFO, format, ##__VA_ARGS__)

/**
 * @brief 添加WARN级别日志
 * @param format 格式化字符串
 * @param ... 可变参数
 */
#define log_warn(format, ...) log_add(LOG_LEVEL_WARN, format, ##__VA_ARGS__)

/**
 * @brief 添加ERROR级别日志
 * @param format 格式化字符串
 * @param ... 可变参数
 */
#define log_error(format, ...) log_add(LOG_LEVEL_ERROR, format, ##__VA_ARGS__)

/**
 * @brief 获取日志条目数量
 * @return 日志条目数量
 */
uint32_t log_get_count(void);

/**
 * @brief 获取指定索引的日志条目
 * @param index 索引（0表示最新，1表示次新，以此类推）
 * @param entry 输出参数，日志条目
 * @return ESP_OK 成功, ESP_ERR_INVALID_ARG 索引无效
 */
esp_err_t log_get_entry(uint32_t index, log_entry_t *entry);

/**
 * @brief 获取最新的N条日志
 * @param count 要获取的日志数量
 * @param entries 输出缓冲区
 * @param max_entries 缓冲区最大容量
 * @return 实际获取的日志数量
 */
uint32_t log_get_recent(uint32_t count, log_entry_t *entries, uint32_t max_entries);

/**
 * @brief 清空所有日志
 */
void log_clear(void);

#endif // LOG_MANAGER_H

