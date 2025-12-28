#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "sdkconfig.h"

static const char *TAG = "UART_Experiment";

// 从menuconfig读取配置参数
#define UART_BAUD_RATE       CONFIG_UART_BAUD_RATE
#define UART_SEND_INTERVAL   CONFIG_UART_SEND_INTERVAL

// 固定配置（简化实验）
#define UART_PORT_NUM        UART_NUM_1
#define UART_TX_PIN          GPIO_NUM_17
#define UART_RX_PIN          GPIO_NUM_16
#define UART_RX_BUF_SIZE     1024
#define UART_TX_BUF_SIZE     1024

/**
 * @brief 初始化UART配置
 */
static void uart_init(void)
{
    // 配置UART参数
    uart_config_t uart_config = {
        .baud_rate = UART_BAUD_RATE,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };

    // 安装UART驱动
    ESP_ERROR_CHECK(uart_driver_install(UART_PORT_NUM, 
                                        UART_RX_BUF_SIZE, 
                                        UART_TX_BUF_SIZE, 
                                        0,              // 不使用事件队列
                                        NULL,           // 无事件队列
                                        0));            // 分配标志

    // 配置UART参数
    ESP_ERROR_CHECK(uart_param_config(UART_PORT_NUM, &uart_config));

    // 设置UART引脚
    ESP_ERROR_CHECK(uart_set_pin(UART_PORT_NUM, 
                                  UART_TX_PIN, 
                                  UART_RX_PIN, 
                                  UART_PIN_NO_CHANGE,
                                  UART_PIN_NO_CHANGE));

    ESP_LOGI(TAG, "UART初始化完成");
    ESP_LOGI(TAG, "  端口: UART1");
    ESP_LOGI(TAG, "  TX引脚: GPIO17");
    ESP_LOGI(TAG, "  RX引脚: GPIO16");
    ESP_LOGI(TAG, "  波特率: %d (可通过menuconfig修改)", UART_BAUD_RATE);
}

/**
 * @brief 打印配置信息
 */
static void print_config_info(void)
{
    printf("\n");
    printf("═══════════════════════════════════════════════════\n");
    printf("          ESP32-WROOM-32 UART实验（简化版）\n");
    printf("═══════════════════════════════════════════════════\n");
    printf("当前配置参数（可通过menuconfig修改）：\n");
    printf("  • 波特率: %d bps\n", UART_BAUD_RATE);
    printf("  • 发送间隔: %d 毫秒\n", UART_SEND_INTERVAL);
    printf("\n固定配置：\n");
    printf("  • UART端口: UART1\n");
    printf("  • TX引脚: GPIO17\n");
    printf("  • RX引脚: GPIO16\n");
    printf("═══════════════════════════════════════════════════\n");
    printf("\n");
}

/**
 * @brief UART发送任务（定时发送数据）
 */
static void uart_send_task(void *pvParameters)
{
    int counter = 0;
    char send_buffer[128];

    ESP_LOGI(TAG, "UART发送任务启动");

    while (1) {
        // 格式化发送数据，包含当前波特率信息
        snprintf(send_buffer, sizeof(send_buffer), 
                "[%d] ESP32 UART Test - Baud Rate: %d bps\n", 
                counter++, UART_BAUD_RATE);

        // 发送数据
        int len = uart_write_bytes(UART_PORT_NUM, send_buffer, strlen(send_buffer));
        ESP_LOGI(TAG, "发送 %d 字节: %s", len, send_buffer);

        vTaskDelay(pdMS_TO_TICKS(UART_SEND_INTERVAL));
    }

    vTaskDelete(NULL);
}

/**
 * @brief 主函数
 */
void app_main(void)
{
    // 打印配置信息
    print_config_info();

    // 初始化UART
    uart_init();

    // 创建UART发送任务
    xTaskCreate(uart_send_task, "uart_send", 4096, NULL, 5, NULL);

    ESP_LOGI(TAG, "UART实验已启动，系统运行中...");
    ESP_LOGI(TAG, "提示：可通过menuconfig修改波特率和发送间隔");
}

