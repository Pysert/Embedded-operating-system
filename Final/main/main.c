/**
 * @file main.c
 * @brief 智能信息展示系统主程序
 * @details ESP32-WROOM-32 + OLED显示屏的智能信息展示系统
 * @author 2354284 胡永杰
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_timer.h"
#include "sdkconfig.h"
#include "config.h"

// 模块头文件
#include "oled_driver.h"
#include "wifi_manager.h"
#include "ntp_sync.h"
#include "weather.h"
#include "display_manager.h"
#include "log_manager.h"

// 任务函数声明
extern void task_wifi_manager(void *pvParameters);
extern void task_ntp_sync(void *pvParameters);
extern void task_weather_fetch(void *pvParameters);
extern void task_display_manager(void *pvParameters);
extern void task_page_switcher(void *pvParameters);
extern void task_system_monitor(void *pvParameters);

static const char *TAG = "SMART_DISPLAY";

// 全局队列
QueueHandle_t system_info_queue = NULL;
QueueHandle_t network_info_queue = NULL;
QueueHandle_t weather_queue = NULL;

/**
 * @brief 打印系统启动信息
 */
static void print_startup_info(void)
{
    printf("\n");
    printf("═══════════════════════════════════════════════════\n");
    printf("      ESP32 智能信息展示系统\n");
    printf("═══════════════════════════════════════════════════\n");
    printf("项目配置：\n");
    printf("  • WiFi SSID: %s\n", CONFIG_WIFI_SSID);
    printf("  • NTP服务器: %s\n", CONFIG_NTP_SERVER);
    printf("  • 页面数量: %d\n", CONFIG_PAGE_COUNT);
    printf("  • 页面切换: Boot键(GPIO0)单击切换\n");
    printf("  • 显示更新间隔: %d 毫秒\n", CONFIG_DISPLAY_UPDATE_INTERVAL);
    printf("  • I2C频率: %d Hz\n", CONFIG_I2C_FREQ_HZ);
    printf("  • I2C引脚: SDA=GPIO%d, SCL=GPIO%d\n", 
           CONFIG_I2C_SDA_PIN, CONFIG_I2C_SCL_PIN);
    printf("═══════════════════════════════════════════════════\n");
    printf("\n");
}

/**
 * @brief 主函数
 */
void app_main(void)
{
    ESP_LOGI(TAG, "智能信息展示系统启动");
    
    // 打印启动信息
    print_startup_info();
    
    // 初始化NVS（用于WiFi配置存储）
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    ESP_LOGI(TAG, "NVS初始化完成");
    
    // 初始化OLED显示屏
    ESP_LOGI(TAG, "初始化OLED显示屏...");
    ESP_ERROR_CHECK(oled_init());
    oled_clear();
    vTaskDelay(pdMS_TO_TICKS(100));
    
    // 显示启动画面
    oled_draw_string(2, 20, "ESP32");
    oled_draw_string(4, 15, "Smart Display");
    vTaskDelay(pdMS_TO_TICKS(2000));
    oled_clear();
    
    // 初始化日志管理模块
    ESP_LOGI(TAG, "初始化日志管理模块...");
    ESP_ERROR_CHECK(log_manager_init());
    log_info("System started");
    
    // 初始化显示管理模块
    ESP_LOGI(TAG, "初始化显示管理模块...");
    ESP_ERROR_CHECK(display_manager_init());
    
    // 创建队列
    ESP_LOGI(TAG, "创建任务间通信队列...");
    system_info_queue = xQueueCreate(1, sizeof(system_info_t));
    network_info_queue = xQueueCreate(1, sizeof(network_info_t));
    weather_queue = xQueueCreate(1, sizeof(weather_data_t));
    
    if (system_info_queue == NULL || network_info_queue == NULL || weather_queue == NULL) {
        ESP_LOGE(TAG, "创建队列失败");
        return;
    }
    ESP_LOGI(TAG, "队列创建成功");
    
    // 初始化WiFi
    ESP_LOGI(TAG, "初始化WiFi...");
    ESP_ERROR_CHECK(wifi_init());
    
    // 初始化NTP
    ESP_LOGI(TAG, "初始化NTP...");
    ESP_ERROR_CHECK(ntp_init());
    
    // 初始化天气模块
    ESP_LOGI(TAG, "初始化天气模块...");
    ESP_ERROR_CHECK(weather_init());
    
    // 创建任务
    ESP_LOGI(TAG, "创建FreeRTOS任务...");
    
    // WiFi管理任务（优先级最高）
    xTaskCreate(task_wifi_manager, "wifi_mgr", 4096, NULL, 8, NULL);
    ESP_LOGI(TAG, "  ✓ WiFi管理任务已创建");
    
    // NTP时间同步任务
    xTaskCreate(task_ntp_sync, "ntp_sync", 4096, NULL, 6, NULL);
    ESP_LOGI(TAG, "  ✓ NTP同步任务已创建");
    
    // 天气获取任务
    xTaskCreate(task_weather_fetch, "weather", 4096, NULL, 6, NULL);
    ESP_LOGI(TAG, "  ✓ 天气获取任务已创建");
    
    // 系统监控任务
    xTaskCreate(task_system_monitor, "sys_mon", 4096, NULL, 3, NULL);
    ESP_LOGI(TAG, "  ✓ 系统监控任务已创建");
    
    // 显示管理任务
    xTaskCreate(task_display_manager, "display", 4096, NULL, 5, NULL);
    ESP_LOGI(TAG, "  ✓ 显示管理任务已创建");
    
    // 页面切换任务
    xTaskCreate(task_page_switcher, "page_sw", 2048, NULL, 4, NULL);
    ESP_LOGI(TAG, "  ✓ 页面切换任务已创建");
    
    ESP_LOGI(TAG, "═══════════════════════════════════════════════════");
    ESP_LOGI(TAG, "所有任务已创建，系统运行中...");
    ESP_LOGI(TAG, "提示：可通过menuconfig修改配置参数");
    ESP_LOGI(TAG, "═══════════════════════════════════════════════════");
}

