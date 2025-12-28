/**
 * @file weather.h
 * @brief 天气信息模块头文件
 */

#ifndef WEATHER_H
#define WEATHER_H

#include <time.h>
#include "esp_err.h"

// 天气信息结构
typedef struct {
    char city[32];
    float temperature;
    float humidity;
    char condition[32];
    time_t update_time;
} weather_data_t;

/**
 * @brief 初始化天气模块
 * @return ESP_OK 成功
 */
esp_err_t weather_init(void);

/**
 * @brief 获取天气信息
 * @param weather 天气信息结构指针
 * @return ESP_OK 成功
 */
esp_err_t weather_get_data(weather_data_t *weather);

#endif // WEATHER_H

