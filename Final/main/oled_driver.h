/**
 * @file oled_driver.h
 * @brief OLED驱动头文件
 * @details 提供SSD1315/SSD1306 OLED显示屏的基础驱动函数（I2C接口）
 * @note SSD1315和SSD1306使用相同的命令集，代码兼容两种芯片
 */

#ifndef OLED_DRIVER_H
#define OLED_DRIVER_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

// OLED屏幕尺寸
#define OLED_WIDTH   128
#define OLED_HEIGHT  64
#define CHAR_WIDTH   6  // 6像素宽（紧凑6x8字体）
#define CHAR_HEIGHT  8  // 8像素高

/**
 * @brief 初始化OLED显示屏
 * @return ESP_OK 成功, 其他值表示失败
 */
esp_err_t oled_init(void);

/**
 * @brief 清空OLED屏幕
 * @return ESP_OK 成功, 其他值表示失败
 */
esp_err_t oled_clear(void);

/**
 * @brief 在OLED上显示字符串
 * @param page 页号 (0-7, 每页8像素高)
 * @param col 列位置 (0-127)
 * @param str 要显示的字符串
 * @return ESP_OK 成功, 其他值表示失败
 */
esp_err_t oled_draw_string(uint8_t page, uint8_t col, const char *str);

/**
 * @brief 绘制水平线
 * @param page 页号
 * @param col 起始列位置
 * @param length 线长度
 * @return ESP_OK 成功, 其他值表示失败
 */
esp_err_t oled_draw_hline(uint8_t page, uint8_t col, uint8_t length);

/**
 * @brief 绘制垂直线
 * @param page 起始页号
 * @param col 列位置
 * @param height 线高度（页数）
 * @return ESP_OK 成功, 其他值表示失败
 */
esp_err_t oled_draw_vline(uint8_t page, uint8_t col, uint8_t height);

/**
 * @brief 绘制矩形边框
 * @param page 起始页号
 * @param col 起始列位置
 * @param width 宽度（像素）
 * @param height 高度（页数）
 * @return ESP_OK 成功, 其他值表示失败
 */
esp_err_t oled_draw_rect(uint8_t page, uint8_t col, uint8_t width, uint8_t height);

/**
 * @brief 填充矩形区域
 * @param page 起始页号
 * @param col 起始列位置
 * @param width 宽度（像素）
 * @param height 高度（页数）
 * @param fill 是否填充（true=填充，false=清空）
 * @return ESP_OK 成功, 其他值表示失败
 */
esp_err_t oled_fill_rect(uint8_t page, uint8_t col, uint8_t width, uint8_t height, bool fill);

#endif // OLED_DRIVER_H

