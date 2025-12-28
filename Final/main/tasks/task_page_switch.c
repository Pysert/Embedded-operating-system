/**
 * @file task_page_switch.c
 * @brief 页面切换任务（通过Boot键切换）
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "config.h"
#include "display_manager.h"

static const char *TAG = "TASK_PAGE_SWITCH";

// Boot键引脚定义（GPIO0）
#define BOOT_BUTTON_PIN    GPIO_NUM_0

// 按键事件队列
static QueueHandle_t button_queue = NULL;

// GPIO中断服务程序（在IRAM中执行）
static void IRAM_ATTR gpio_isr_handler(void* arg)
{
    uint32_t gpio_num = (uint32_t) arg;
    // 发送GPIO编号到队列
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xQueueSendFromISR(button_queue, &gpio_num, &xHigherPriorityTaskWoken);
    if (xHigherPriorityTaskWoken) {
        portYIELD_FROM_ISR();
    }
}

// 初始化Boot键GPIO
static void boot_button_init(void)
{
    // 配置Boot键引脚为输入，启用内部上拉
    gpio_config_t button_config = {
        .pin_bit_mask = (1ULL << BOOT_BUTTON_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,   // Boot键需要上拉
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE     // 下降沿触发（按键按下）
    };
    gpio_config(&button_config);
    
    // 安装GPIO ISR服务
    gpio_install_isr_service(0);
    
    // 挂钩中断处理程序
    gpio_isr_handler_add(BOOT_BUTTON_PIN, gpio_isr_handler, (void*)BOOT_BUTTON_PIN);
    
    ESP_LOGI(TAG, "Boot键初始化完成 (GPIO%d)", BOOT_BUTTON_PIN);
}

// 按键处理任务
void task_page_switcher(void *pvParameters)
{
    ESP_LOGI(TAG, "页面切换任务启动（Boot键控制）");
    
    // 创建按键事件队列
    button_queue = xQueueCreate(10, sizeof(uint32_t));
    if (button_queue == NULL) {
        ESP_LOGE(TAG, "创建按键队列失败");
        vTaskDelete(NULL);
        return;
    }
    
    // 初始化Boot键
    boot_button_init();
    
    uint32_t gpio_num;
    TickType_t last_press_time = 0;
    const TickType_t debounce_delay = pdMS_TO_TICKS(50);  // 50ms防抖
    
    while (1) {
        // 等待按键事件
        if (xQueueReceive(button_queue, &gpio_num, portMAX_DELAY)) {
            TickType_t current_time = xTaskGetTickCount();
            
            // 防抖处理：如果距离上次按键时间太短，忽略
            if (current_time - last_press_time < debounce_delay) {
                ESP_LOGD(TAG, "按键防抖：忽略重复触发");
                continue;
            }
            
            last_press_time = current_time;
            
            // 等待按键稳定（再等待一小段时间确保按键已按下）
            vTaskDelay(pdMS_TO_TICKS(10));
            
            // 检查按键是否真的按下（低电平）
            if (gpio_get_level(BOOT_BUTTON_PIN) == 0) {
                ESP_LOGI(TAG, "Boot键按下，切换到下一页");
                display_switch_to_next_page();
            }
        }
    }
}

