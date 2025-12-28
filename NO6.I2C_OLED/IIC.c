/*
 * ESP32-WROOM-32 I2C OLED实验
 * 功能：可配置的I2C通信和OLED显示实验
 * 修复说明：修复了OLED显示函数，添加了完整字体库，优化了内存管理
 * 作者：2354284 胡永杰
 * 版本：2.0（修复版）
 */

 #include <stdio.h>
 #include <string.h>
 #include <stdlib.h>
 #include "freertos/FreeRTOS.h"
 #include "freertos/task.h"
 #include "driver/i2c_master.h"
 #include "driver/gpio.h"
 #include "esp_log.h"
 #include "sdkconfig.h"
 
 static const char *TAG = "I2C_OLED_Experiment";
 
 // 从menuconfig读取配置参数
 #define I2C_FREQ_HZ          CONFIG_I2C_FREQ_HZ
 #define I2C_SDA_PIN          CONFIG_I2C_SDA_PIN
 #define I2C_SCL_PIN          CONFIG_I2C_SCL_PIN
 #define OLED_UPDATE_INTERVAL CONFIG_OLED_UPDATE_INTERVAL
 
 // 固定配置
 #define SSD1306_ADDR         0x3C  // SSD1306 I2C地址（通常为0x3C或0x3D）
 #define I2C_PORT_NUM         0     // I2C端口号
 #define OLED_WIDTH           128
 #define OLED_HEIGHT          64
 #define CHAR_WIDTH           8     // 字符宽度（像素）
 #define CHAR_HEIGHT          8     // 字符高度（像素）
 
 // I2C和OLED句柄
 static i2c_master_bus_handle_t i2c_bus_handle = NULL;
 static i2c_master_dev_handle_t oled_handle = NULL;
 
 // SSD1306命令定义
 #define SSD1306_CMD_MODE     0x00
 #define SSD1306_DATA_MODE    0x40
 #define SSD1306_SET_CONTRAST 0x81
 #define SSD1306_DISPLAY_ON   0xAF
 #define SSD1306_DISPLAY_OFF  0xAE
 
 // ==================== 8x8 ASCII字体库 ====================
 // 包含基本ASCII字符（32-126），每个字符8字节
 static const uint8_t font_8x8[95][8] = {
     // 空格 (32)
     {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
     // ! (33)
     {0x18, 0x18, 0x18, 0x18, 0x00, 0x00, 0x18, 0x00},
     // " (34)
     {0x36, 0x36, 0x36, 0x00, 0x00, 0x00, 0x00, 0x00},
     // # (35)
     {0x36, 0x36, 0x7F, 0x36, 0x7F, 0x36, 0x36, 0x00},
     // $ (36)
     {0x0C, 0x3E, 0x03, 0x1E, 0x30, 0x1F, 0x0C, 0x00},
     // % (37)
     {0x63, 0x33, 0x18, 0x0C, 0x06, 0x33, 0x31, 0x00},
     // & (38)
     {0x1C, 0x36, 0x1C, 0x3B, 0x6E, 0x66, 0x3B, 0x00},
     // ' (39)
     {0x18, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00},
     // ( (40)
     {0x30, 0x18, 0x0C, 0x0C, 0x0C, 0x18, 0x30, 0x00},
     // ) (41)
     {0x0C, 0x18, 0x30, 0x30, 0x30, 0x18, 0x0C, 0x00},
     // * (42)
     {0x00, 0x66, 0x3C, 0xFF, 0x3C, 0x66, 0x00, 0x00},
     // + (43)
     {0x00, 0x18, 0x18, 0x7E, 0x18, 0x18, 0x00, 0x00},
     // , (44)
     {0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x0C},
     // - (45)
     {0x00, 0x00, 0x00, 0x7E, 0x00, 0x00, 0x00, 0x00},
     // . (46)
     {0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00},
     // / (47)
     {0x60, 0x30, 0x18, 0x0C, 0x06, 0x03, 0x01, 0x00},
     // 0 (48)
     {0x3E, 0x63, 0x73, 0x7B, 0x6F, 0x67, 0x3E, 0x00},
     // 1 (49)
     {0x0C, 0x0E, 0x0C, 0x0C, 0x0C, 0x0C, 0x3F, 0x00},
     // 2 (50)
     {0x1E, 0x33, 0x30, 0x1C, 0x06, 0x33, 0x3F, 0x00},
     // 3 (51)
     {0x1E, 0x33, 0x30, 0x1C, 0x30, 0x33, 0x1E, 0x00},
     // 4 (52)
     {0x38, 0x3C, 0x36, 0x33, 0x7F, 0x30, 0x78, 0x00},
     // 5 (53)
     {0x3F, 0x03, 0x1F, 0x30, 0x30, 0x33, 0x1E, 0x00},
     // 6 (54)
     {0x1C, 0x06, 0x03, 0x1F, 0x33, 0x33, 0x1E, 0x00},
     // 7 (55)
     {0x3F, 0x33, 0x30, 0x18, 0x0C, 0x0C, 0x0C, 0x00},
     // 8 (56)
     {0x1E, 0x33, 0x33, 0x1E, 0x33, 0x33, 0x1E, 0x00},
     // 9 (57)
     {0x1E, 0x33, 0x33, 0x3E, 0x30, 0x18, 0x0E, 0x00},
     // : (58)
     {0x00, 0x18, 0x18, 0x00, 0x00, 0x18, 0x18, 0x00},
     // ; (59)
     {0x00, 0x18, 0x18, 0x00, 0x00, 0x18, 0x18, 0x0C},
     // < (60)
     {0x30, 0x18, 0x0C, 0x06, 0x0C, 0x18, 0x30, 0x00},
     // = (61)
     {0x00, 0x00, 0x7E, 0x00, 0x00, 0x7E, 0x00, 0x00},
     // > (62)
     {0x06, 0x0C, 0x18, 0x30, 0x18, 0x0C, 0x06, 0x00},
     // ? (63)
     {0x1E, 0x33, 0x30, 0x18, 0x0C, 0x00, 0x0C, 0x00},
     // @ (64)
     {0x3E, 0x63, 0x7B, 0x7B, 0x7B, 0x03, 0x1E, 0x00},
     // A (65)
     {0x0C, 0x1E, 0x33, 0x33, 0x3F, 0x33, 0x33, 0x00},
     // B (66)
     {0x3F, 0x66, 0x66, 0x3E, 0x66, 0x66, 0x3F, 0x00},
     // C (67)
     {0x3C, 0x66, 0x03, 0x03, 0x03, 0x66, 0x3C, 0x00},
     // D (68)
     {0x1F, 0x36, 0x66, 0x66, 0x66, 0x36, 0x1F, 0x00},
     // E (69)
     {0x7F, 0x46, 0x16, 0x1E, 0x16, 0x46, 0x7F, 0x00},
     // F (70)
     {0x7F, 0x46, 0x16, 0x1E, 0x16, 0x06, 0x0F, 0x00},
     // G (71)
     {0x3C, 0x66, 0x03, 0x03, 0x73, 0x66, 0x7C, 0x00},
     // H (72)
     {0x33, 0x33, 0x33, 0x3F, 0x33, 0x33, 0x33, 0x00},
     // I (73)
     {0x1E, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x1E, 0x00},
     // J (74)
     {0x78, 0x30, 0x30, 0x30, 0x33, 0x33, 0x1E, 0x00},
     // K (75)
     {0x67, 0x66, 0x36, 0x1E, 0x36, 0x66, 0x67, 0x00},
     // L (76)
     {0x0F, 0x06, 0x06, 0x06, 0x46, 0x66, 0x7F, 0x00},
     // M (77)
     {0x63, 0x77, 0x7F, 0x7F, 0x6B, 0x63, 0x63, 0x00},
     // N (78)
     {0x63, 0x67, 0x6F, 0x7B, 0x73, 0x63, 0x63, 0x00},
     // O (79)
     {0x1C, 0x36, 0x63, 0x63, 0x63, 0x36, 0x1C, 0x00},
     // P (80)
     {0x3F, 0x66, 0x66, 0x3E, 0x06, 0x06, 0x0F, 0x00},
     // Q (81)
     {0x1E, 0x33, 0x33, 0x33, 0x3B, 0x1E, 0x38, 0x00},
     // R (82)
     {0x3F, 0x66, 0x66, 0x3E, 0x36, 0x66, 0x67, 0x00},
     // S (83)
     {0x1E, 0x33, 0x07, 0x0E, 0x38, 0x33, 0x1E, 0x00},
     // T (84)
     {0x3F, 0x2D, 0x0C, 0x0C, 0x0C, 0x0C, 0x1E, 0x00},
     // U (85)
     {0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x3F, 0x00},
     // V (86)
     {0x33, 0x33, 0x33, 0x33, 0x33, 0x1E, 0x0C, 0x00},
     // W (87)
     {0x63, 0x63, 0x63, 0x6B, 0x7F, 0x77, 0x63, 0x00},
     // X (88)
     {0x63, 0x63, 0x36, 0x1C, 0x1C, 0x36, 0x63, 0x00},
     // Y (89)
     {0x33, 0x33, 0x33, 0x1E, 0x0C, 0x0C, 0x1E, 0x00},
     // Z (90)
     {0x7F, 0x63, 0x31, 0x18, 0x4C, 0x66, 0x7F, 0x00},
     // [ (91)
     {0x1E, 0x06, 0x06, 0x06, 0x06, 0x06, 0x1E, 0x00},
     // \ (92)
     {0x03, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x40, 0x00},
     // ] (93)
     {0x1E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x1E, 0x00},
     // ^ (94)
     {0x08, 0x1C, 0x36, 0x63, 0x00, 0x00, 0x00, 0x00},
     // _ (95)
     {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF},
     // ` (96)
     {0x0C, 0x0C, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00},
     // a (97)
     {0x00, 0x00, 0x1E, 0x30, 0x3E, 0x33, 0x6E, 0x00},
     // b (98)
     {0x07, 0x06, 0x06, 0x3E, 0x66, 0x66, 0x3B, 0x00},
     // c (99)
     {0x00, 0x00, 0x1E, 0x33, 0x03, 0x33, 0x1E, 0x00},
     // d (100)
     {0x38, 0x30, 0x30, 0x3E, 0x33, 0x33, 0x6E, 0x00},
     // e (101)
     {0x00, 0x00, 0x1E, 0x33, 0x3F, 0x03, 0x1E, 0x00},
     // f (102)
     {0x1C, 0x36, 0x06, 0x0F, 0x06, 0x06, 0x0F, 0x00},
     // g (103)
     {0x00, 0x00, 0x6E, 0x33, 0x33, 0x3E, 0x30, 0x1F},
     // h (104)
     {0x07, 0x06, 0x36, 0x6E, 0x66, 0x66, 0x67, 0x00},
     // i (105)
     {0x0C, 0x00, 0x0E, 0x0C, 0x0C, 0x0C, 0x1E, 0x00},
     // j (106)
     {0x30, 0x00, 0x30, 0x30, 0x30, 0x33, 0x33, 0x1E},
     // k (107)
     {0x07, 0x06, 0x66, 0x36, 0x1E, 0x36, 0x67, 0x00},
     // l (108)
     {0x0E, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x1E, 0x00},
     // m (109)
     {0x00, 0x00, 0x33, 0x7F, 0x7F, 0x6B, 0x63, 0x00},
     // n (110)
     {0x00, 0x00, 0x1F, 0x33, 0x33, 0x33, 0x33, 0x00},
     // o (111)
     {0x00, 0x00, 0x1E, 0x33, 0x33, 0x33, 0x1E, 0x00},
     // p (112)
     {0x00, 0x00, 0x3B, 0x66, 0x66, 0x3E, 0x06, 0x0F},
     // q (113)
     {0x00, 0x00, 0x6E, 0x33, 0x33, 0x3E, 0x30, 0x78},
     // r (114)
     {0x00, 0x00, 0x3B, 0x6E, 0x66, 0x06, 0x0F, 0x00},
     // s (115)
     {0x00, 0x00, 0x3E, 0x03, 0x1E, 0x30, 0x1F, 0x00},
     // t (116)
     {0x08, 0x0C, 0x3E, 0x0C, 0x0C, 0x2C, 0x18, 0x00},
     // u (117)
     {0x00, 0x00, 0x33, 0x33, 0x33, 0x33, 0x6E, 0x00},
     // v (118)
     {0x00, 0x00, 0x33, 0x33, 0x33, 0x1E, 0x0C, 0x00},
     // w (119)
     {0x00, 0x00, 0x63, 0x6B, 0x7F, 0x7F, 0x36, 0x00},
     // x (120)
     {0x00, 0x00, 0x63, 0x36, 0x1C, 0x36, 0x63, 0x00},
     // y (121)
     {0x00, 0x00, 0x33, 0x33, 0x33, 0x3E, 0x30, 0x1F},
     // z (122)
     {0x00, 0x00, 0x3F, 0x19, 0x0C, 0x26, 0x3F, 0x00},
     // { (123)
     {0x38, 0x0C, 0x0C, 0x07, 0x0C, 0x0C, 0x38, 0x00},
     // | (124)
     {0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00},
     // } (125)
     {0x07, 0x0C, 0x0C, 0x38, 0x0C, 0x0C, 0x07, 0x00},
     // ~ (126)
     {0x6E, 0x3B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
 };
 
 /**
  * @brief 向OLED发送命令（优化版）
  */
 static esp_err_t oled_write_cmd(uint8_t cmd)
 {
     uint8_t data[2] = {SSD1306_CMD_MODE, cmd};
     return i2c_master_transmit(oled_handle, data, 2, -1);
 }
 
 /**
  * @brief 向OLED发送数据（优化版，使用栈缓冲区）
  */
static esp_err_t oled_write_data(const uint8_t *data, size_t len)
{
    if (len == 0) return ESP_OK;
    
    // 添加最大长度检查，防止栈溢出
    if (len > OLED_WIDTH) {
        ESP_LOGE(TAG, "数据长度超出限制: %zu", len);
        return ESP_ERR_INVALID_SIZE;
    }
    
    // 使用栈缓冲区（避免频繁malloc/free）
    uint8_t buffer[len + 1];
     buffer[0] = SSD1306_DATA_MODE;
     memcpy(buffer + 1, data, len);
     
     return i2c_master_transmit(oled_handle, buffer, len + 1, -1);
 }
 
 /**
  * @brief 初始化SSD1306 OLED
  */
 static esp_err_t oled_init(void)
 {
     ESP_LOGI(TAG, "初始化SSD1306 OLED...");
     
     // SSD1306初始化序列
     ESP_ERROR_CHECK(oled_write_cmd(0xAE)); // 关闭显示
     vTaskDelay(pdMS_TO_TICKS(10));
     
     ESP_ERROR_CHECK(oled_write_cmd(0xD5)); // 设置时钟分频
     ESP_ERROR_CHECK(oled_write_cmd(0x80)); // 建议值
     
     ESP_ERROR_CHECK(oled_write_cmd(0xA8)); // 设置多路复用
     ESP_ERROR_CHECK(oled_write_cmd(0x3F)); // 64行
     
     ESP_ERROR_CHECK(oled_write_cmd(0xD3)); // 设置显示偏移
     ESP_ERROR_CHECK(oled_write_cmd(0x00)); // 无偏移
     
     ESP_ERROR_CHECK(oled_write_cmd(0x40)); // 设置起始行
     
     ESP_ERROR_CHECK(oled_write_cmd(0x8D)); // 电荷泵设置
     ESP_ERROR_CHECK(oled_write_cmd(0x14)); // 启用电荷泵
     
     ESP_ERROR_CHECK(oled_write_cmd(0x20)); // 内存地址模式
     ESP_ERROR_CHECK(oled_write_cmd(0x00)); // 水平地址模式
     
     ESP_ERROR_CHECK(oled_write_cmd(0xA1)); // 段重映射（列127映射到SEG0）
     ESP_ERROR_CHECK(oled_write_cmd(0xC8)); // COM扫描方向（从COM63到COM0）
     
     ESP_ERROR_CHECK(oled_write_cmd(0xDA)); // COM引脚配置
     ESP_ERROR_CHECK(oled_write_cmd(0x12)); // 替代COM引脚配置
     
     ESP_ERROR_CHECK(oled_write_cmd(0x81)); // 对比度设置
     ESP_ERROR_CHECK(oled_write_cmd(0xCF)); // 对比度值
     
     ESP_ERROR_CHECK(oled_write_cmd(0xD9)); // 预充电周期
     ESP_ERROR_CHECK(oled_write_cmd(0xF1)); // 建议值
     
     ESP_ERROR_CHECK(oled_write_cmd(0xDB)); // VCOMH设置
     ESP_ERROR_CHECK(oled_write_cmd(0x40)); // 建议值
     
     ESP_ERROR_CHECK(oled_write_cmd(0xA4)); // 正常显示
     ESP_ERROR_CHECK(oled_write_cmd(0xA6)); // 非反色显示
     
     ESP_ERROR_CHECK(oled_write_cmd(0x2E)); // 停止滚动
     ESP_ERROR_CHECK(oled_write_cmd(0xAF)); // 打开显示
     
     vTaskDelay(pdMS_TO_TICKS(100));
     
     ESP_LOGI(TAG, "SSD1306 OLED初始化完成");
     return ESP_OK;
 }
 
 /**
  * @brief 清空OLED屏幕
  */
 static esp_err_t oled_clear(void)
 {
     uint8_t zeros[128] = {0};
     
     for (int page = 0; page < 8; page++) {
         ESP_ERROR_CHECK(oled_write_cmd(0xB0 + page)); // 设置页地址
         ESP_ERROR_CHECK(oled_write_cmd(0x00)); // 列地址低4位
         ESP_ERROR_CHECK(oled_write_cmd(0x10)); // 列地址高4位
         
         ESP_ERROR_CHECK(oled_write_data(zeros, 128));
     }
     
     return ESP_OK;
 }
 
 /**
  * @brief 设置OLED显示位置
  */
 static esp_err_t oled_set_pos(uint8_t page, uint8_t col)
 {
     ESP_ERROR_CHECK(oled_write_cmd(0xB0 + page));
     ESP_ERROR_CHECK(oled_write_cmd(col & 0x0F));
     ESP_ERROR_CHECK(oled_write_cmd(0x10 | ((col >> 4) & 0x0F)));
     return ESP_OK;
 }
 
 /**
  * @brief 在OLED上显示单个字符（使用字体库）
  */
 static esp_err_t oled_draw_char(uint8_t page, uint8_t col, char ch)
 {
     if (ch < 32 || ch > 126) ch = ' '; // 非打印字符显示为空格
     
     // 设置显示位置
     oled_set_pos(page, col);
     
     // 获取字体数据并显示
     const uint8_t *char_data = font_8x8[ch - 32];
     return oled_write_data(char_data, CHAR_WIDTH);
 }
 
 /**
  * @brief 在OLED上显示字符串（使用字体库）
  */
 static esp_err_t oled_draw_string(uint8_t page, uint8_t col, const char *str)
 {
     esp_err_t ret = ESP_OK;
     uint8_t current_col = col;
     
     for (int i = 0; str[i] != '\0' && current_col < OLED_WIDTH; i++) {
         ret = oled_draw_char(page, current_col, str[i]);
         if (ret != ESP_OK) break;
         current_col += CHAR_WIDTH;
         
         // 如果超出屏幕宽度，换到下一行
         if (current_col + CHAR_WIDTH > OLED_WIDTH && page < 7) {
             page++;
             current_col = 0;
             if (str[i+1] != '\0') {
                 oled_set_pos(page, current_col);
             }
         }
     }
     
     return ret;
 }
 
 /**
  * @brief 显示水平分隔线
  */
static esp_err_t oled_draw_hline(uint8_t page, uint8_t col, uint8_t length)
{
    // 检查长度，防止栈溢出
    if (length > OLED_WIDTH || col + length > OLED_WIDTH) {
        ESP_LOGE(TAG, "水平线长度超出限制: %d", length);
        return ESP_ERR_INVALID_SIZE;
    }
    
    oled_set_pos(page, col);
    
    uint8_t line_data[length];
     memset(line_data, 0xFF, length); // 全亮
     
     return oled_write_data(line_data, length);
 }
 
 /**
  * @brief 初始化I2C总线
  */
 static esp_err_t i2c_init(void)
 {
     ESP_LOGI(TAG, "初始化I2C总线...");
     
     i2c_master_bus_config_t i2c_bus_config = {
         .i2c_port = I2C_PORT_NUM,
         .sda_io_num = I2C_SDA_PIN,
         .scl_io_num = I2C_SCL_PIN,
         .clk_source = I2C_CLK_SRC_DEFAULT,
         .glitch_ignore_cnt = 7,
         .flags = {
             .enable_internal_pullup = true,
         },
     };
     
     ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_bus_config, &i2c_bus_handle));
     
     i2c_device_config_t oled_config = {
         .dev_addr_length = I2C_ADDR_BIT_LEN_7,
         .device_address = SSD1306_ADDR,
         .scl_speed_hz = I2C_FREQ_HZ,
     };
     
     ESP_ERROR_CHECK(i2c_master_bus_add_device(i2c_bus_handle, &oled_config, &oled_handle));
     
     ESP_LOGI(TAG, "I2C总线初始化完成");
     ESP_LOGI(TAG, "  SDA引脚: GPIO%d", I2C_SDA_PIN);
     ESP_LOGI(TAG, "  SCL引脚: GPIO%d", I2C_SCL_PIN);
     ESP_LOGI(TAG, "  I2C频率: %d Hz", I2C_FREQ_HZ);
     ESP_LOGI(TAG, "  设备地址: 0x%02X", SSD1306_ADDR);
     
     return ESP_OK;
 }
 
 /**
  * @brief 打印配置信息
  */
 static void print_config_info(void)
 {
     printf("\n");
     printf("═══════════════════════════════════════════════════\n");
     printf("       ESP32-WROOM-32 I2C OLED实验（修复版）\n");
     printf("═══════════════════════════════════════════════════\n");
     printf("当前配置参数（可通过menuconfig修改）：\n");
     printf("  • I2C频率: %d Hz\n", I2C_FREQ_HZ);
     printf("  • SDA引脚: GPIO%d\n", I2C_SDA_PIN);
     printf("  • SCL引脚: GPIO%d\n", I2C_SCL_PIN);
     printf("  • 更新间隔: %d 毫秒\n", OLED_UPDATE_INTERVAL);
     printf("\n固定配置：\n");
     printf("  • I2C端口: I2C%d\n", I2C_PORT_NUM);
     printf("  • OLED地址: 0x%02X\n", SSD1306_ADDR);
     printf("  • 屏幕尺寸: %dx%d 像素\n", OLED_WIDTH, OLED_HEIGHT);
     printf("═══════════════════════════════════════════════════\n");
     printf("\n");
 }
 
 /**
  * @brief 显示系统信息到OLED
  */
 static void display_system_info(int counter)
 {
     char buffer[32];
     
     // 清屏
     oled_clear();
     
     // 第0行：标题
     oled_draw_string(0, 0, "I2C OLED Test");
     
     // 第1行：分隔线
     oled_draw_hline(1, 0, OLED_WIDTH);
     
     // 第2行：计数器
     snprintf(buffer, sizeof(buffer), "Count: %06d", counter);
     oled_draw_string(2, 0, buffer);
     
     // 第3行：I2C频率
     snprintf(buffer, sizeof(buffer), "Freq: %dHz", I2C_FREQ_HZ);
     oled_draw_string(3, 0, buffer);
     
     // 第4行：引脚配置
     snprintf(buffer, sizeof(buffer), "SDA:%-2d SCL:%-2d", I2C_SDA_PIN, I2C_SCL_PIN);
     oled_draw_string(4, 0, buffer);
     
     // 第5行：IP地址（如果有网络）
     // oled_draw_string(5, 0, "IP:192.168.1.100");
     
     // 第6行：分隔线
     oled_draw_hline(6, 0, OLED_WIDTH);
     
     // 第7行：状态信息
     oled_draw_string(7, 0, "Running...");
 }
 
 /**
  * @brief OLED显示任务
  */
 static void oled_display_task(void *pvParameters)
 {
     int counter = 0;
     
     ESP_LOGI(TAG, "OLED显示任务启动");
     
     // 初始显示
     display_system_info(counter);
     
     while (1) {
         counter++;
         
         // 更新显示
         display_system_info(counter);
         
         // 每10次更新输出一次日志
         if (counter % 10 == 0) {
             ESP_LOGI(TAG, "显示更新 - 计数器: %d, 频率: %dHz", 
                     counter, I2C_FREQ_HZ);
         }
         
         vTaskDelay(pdMS_TO_TICKS(OLED_UPDATE_INTERVAL));
     }
     
     vTaskDelete(NULL);
 }
 
 /**
  * @brief 资源清理函数（可选）
  */
 static void cleanup_resources(void)
 {
     if (oled_handle) {
         i2c_master_bus_rm_device(oled_handle);
         oled_handle = NULL;
     }
     
     if (i2c_bus_handle) {
         i2c_del_master_bus(i2c_bus_handle);
         i2c_bus_handle = NULL;
     }
     
     ESP_LOGI(TAG, "I2C资源已释放");
 }
 
 /**
  * @brief 主函数
  */
 void app_main(void)
 {
     // 打印配置信息
     print_config_info();
     
     // 初始化I2C
     i2c_init();
     
     // 等待硬件稳定
     vTaskDelay(pdMS_TO_TICKS(200));
     
     // 初始化OLED
     ESP_LOGI(TAG, "正在初始化OLED...");
     oled_init();
     
     // 清空屏幕
     oled_clear();
     vTaskDelay(pdMS_TO_TICKS(100));
     
     // 显示启动画面
     oled_draw_string(2, 20, "ESP32");
     oled_draw_string(4, 15, "I2C OLED");
     vTaskDelay(pdMS_TO_TICKS(1000));
     oled_clear();
     
     // 创建OLED显示任务
     xTaskCreate(oled_display_task, "oled_display", 4096, NULL, 5, NULL);
     
     ESP_LOGI(TAG, "I2C OLED实验已启动，系统运行中...");
     ESP_LOGI(TAG, "提示：可通过menuconfig修改I2C频率和引脚配置");
 }