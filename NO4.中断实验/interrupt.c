#include <stdio.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"

// 引脚定义
#define LED_PIN         GPIO_NUM_2
#define BUTTON_PIN      GPIO_NUM_0   // Boot键

// 全局变量
static QueueHandle_t interrupt_queue = NULL;
static const char *TAG = "Interrupt_Lab";
static uint32_t interrupt_count = 0;
static bool led_state = false;

// 中断事件类型
typedef enum {
    SHORT_PRESS = 0,
    LONG_PRESS,
    DOUBLE_PRESS
} button_event_t;

// 中断事件结构
typedef struct {
    button_event_t event_type;
    uint64_t timestamp;
    uint32_t press_duration; // 按键持续时间(ms)
} button_event_data_t;

// GPIO初始化
static void gpio_init(void)
{
    // 配置LED引脚为输出
    gpio_config_t led_config = {
        .pin_bit_mask = (1ULL << LED_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&led_config);

    // 配置Boot键引脚为输入，启用内部上拉
    gpio_config_t button_config = {
        .pin_bit_mask = (1ULL << BUTTON_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,  // 重要：Boot键需要上拉
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE    // 同时捕获按下与释放
    };
    gpio_config(&button_config);

    ESP_LOGI(TAG, "GPIO初始化完成 - LED: GPIO%d, 按键: GPIO%d", LED_PIN, BUTTON_PIN);
}

// 按键状态机
typedef struct {
    uint64_t fall_time;      // 下降沿时间
    uint64_t rise_time;      // 上升沿时间  
    uint32_t press_count;    // 连续按下计数
    bool waiting_for_second_press; // 等待第二次按键
    button_event_data_t pending_event; // 待确认的单击事件
    bool pending_event_valid;
} button_state_t;

static button_state_t btn_state = {0};

// GPIO中断服务程序
static void IRAM_ATTR gpio_isr_handler(void* arg)
{
    uint32_t gpio_num = (uint32_t) arg;
    uint64_t current_time = esp_timer_get_time(); // 微秒时间戳
    int button_level = gpio_get_level(gpio_num);
    
    if (button_level == 0) { // 下降沿 - 按键按下
        btn_state.fall_time = current_time;
        
        // 如果是第二次按键的下降沿
        if (btn_state.waiting_for_second_press) {
            btn_state.press_count = 2;
            btn_state.waiting_for_second_press = false;
        }
    } 
    else { // 上升沿 - 按键释放
        btn_state.rise_time = current_time;
        uint32_t press_duration = (btn_state.rise_time - btn_state.fall_time) / 1000; // 转为毫秒
        
        button_event_data_t event;
        event.timestamp = current_time;
        event.press_duration = press_duration;
        
        // 判断按键类型
        if (press_duration > 1000) { // 长按：超过1秒
            event.event_type = LONG_PRESS;
            btn_state.pending_event_valid = false;
        } 
        else if (btn_state.press_count == 2) { // 双击
            event.event_type = DOUBLE_PRESS;
            btn_state.press_count = 0;
            btn_state.pending_event_valid = false;
        }
        else { // 短按（可能是双击的第一次）
            event.event_type = SHORT_PRESS;
            btn_state.press_count = 1;
            btn_state.waiting_for_second_press = true;
            btn_state.pending_event = event;
            btn_state.pending_event_valid = true;
            return; // 暂不发送，等待确认是否为双击
        }
        
        // 发送事件到队列
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;
        xQueueSendFromISR(interrupt_queue, &event, &xHigherPriorityTaskWoken);
        
        if (xHigherPriorityTaskWoken) {
            portYIELD_FROM_ISR();
        }
    }
}

// 双击检测超时任务
static void double_press_timeout_task(void *arg)
{
    while (1) {
        vTaskDelay(300 / portTICK_PERIOD_MS); // 检查间隔300ms
        
        if (btn_state.waiting_for_second_press) {
            uint64_t current_time = esp_timer_get_time();
            uint64_t time_since_first_press = (current_time - btn_state.rise_time) / 1000;
            
            if (time_since_first_press > 500) { // 500ms内没有第二次按键
                if (btn_state.press_count == 1) {
                    // 确认是单次短按，发送缓存事件
                    if (btn_state.pending_event_valid) {
                        xQueueSend(interrupt_queue, &btn_state.pending_event, 0);
                        btn_state.pending_event_valid = false;
                    }
                }
                btn_state.waiting_for_second_press = false;
                btn_state.press_count = 0;
            }
        }
    }
}

// LED控制函数
static void led_control(button_event_t event_type)
{
    switch (event_type) {
        case SHORT_PRESS:
            // 短按：切换LED状态
            led_state = !led_state;
            gpio_set_level(LED_PIN, led_state);
            ESP_LOGI(TAG, "LED %s", led_state ? "点亮" : "熄灭");
            break;
            
        case LONG_PRESS:
            // 长按：LED闪烁3次
            for (int i = 0; i < 3; i++) {
                gpio_set_level(LED_PIN, 1);
                vTaskDelay(200 / portTICK_PERIOD_MS);
                gpio_set_level(LED_PIN, 0);
                vTaskDelay(200 / portTICK_PERIOD_MS);
            }
            gpio_set_level(LED_PIN, led_state); // 恢复之前状态
            ESP_LOGI(TAG, "LED闪烁3次");
            break;
            
        case DOUBLE_PRESS:
            // 双击：快速闪烁
            for (int i = 0; i < 6; i++) {
                gpio_set_level(LED_PIN, i % 2);
                vTaskDelay(100 / portTICK_PERIOD_MS);
            }
            gpio_set_level(LED_PIN, led_state); // 恢复之前状态
            ESP_LOGI(TAG, "LED快速闪烁");
            break;
    }
}

// 中断事件处理任务
static void interrupt_handler_task(void *arg)
{
    button_event_data_t event;
    
    ESP_LOGI(TAG, "中断处理任务已启动");
    
    while (1) {
        if (xQueueReceive(interrupt_queue, &event, portMAX_DELAY)) {
            interrupt_count++;
            
            // 打印中断信息
            char *event_name;
            switch (event.event_type) {
                case SHORT_PRESS: event_name = "短按"; break;
                case LONG_PRESS: event_name = "长按"; break;
                case DOUBLE_PRESS: event_name = "双击"; break;
                default: event_name = "未知"; break;
            }
            
            printf("┌─────────────────────────────────┐\n");
            printf("│       中断事件 #%-8" PRIu32 "        │\n", interrupt_count);
            printf("├─────────────────────────────────┤\n");
            printf("│ 事件类型: %-10s          │\n", event_name);
            printf("│ 持续时间: %-4" PRIu32 " ms            │\n", event.press_duration);
            printf("│ 时间戳: %-12llu     │\n", event.timestamp);
            printf("│ LED状态: %-10s          │\n", led_state ? "点亮" : "熄灭");
            printf("└─────────────────────────────────┘\n\n");
            
            // 控制LED
            led_control(event.event_type);
            
            // 每5次中断显示统计信息
            if (interrupt_count % 5 == 0) {
                printf("📊 中断统计: 总共 %" PRIu32 " 次中断事件\n\n", interrupt_count);
            }
        }
    }
}

// 系统信息显示任务
static void system_info_task(void *arg)
{
    while (1) {
        printf("🔧 系统状态: 内存=%" PRIu32 "B | 队列空间=%u | 运行时间=%lu s\n",
               esp_get_free_heap_size(),
               uxQueueSpacesAvailable(interrupt_queue),
               (unsigned long)(xTaskGetTickCount() * portTICK_PERIOD_MS / 1000));
        
        vTaskDelay(5000 / portTICK_PERIOD_MS); // 5秒更新一次
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "=== ESP32 Boot键中断实验启动 ===");
    printf("\n");
    printf("✨ 实验说明 ✨\n");
    printf("使用Boot键(GPIO0)测试中断功能，控制GPIO2的LED\n");
    printf("📝 操作指南:\n");
    printf("  • 短按Boot键 - 切换LED开关状态\n");
    printf("  • 长按1秒以上 - LED闪烁3次\n");  
    printf("  • 快速双击 - LED快速闪烁\n");
    printf("  • 监控串口输出查看中断详情\n");
    printf("\n");
    
    // 创建中断队列
    interrupt_queue = xQueueCreate(10, sizeof(button_event_data_t));
    if (interrupt_queue == NULL) {
        ESP_LOGE(TAG, "创建中断队列失败");
        return;
    }
    
    // 初始化GPIO
    gpio_init();
    
    // 安装GPIO ISR服务
    gpio_install_isr_service(ESP_INTR_FLAG_LEVEL1);
    
    // 挂钩中断处理程序
    gpio_isr_handler_add(BUTTON_PIN, gpio_isr_handler, (void*)BUTTON_PIN);
    
    // 创建任务
    xTaskCreate(interrupt_handler_task, "Interrupt_Handler", 4096, NULL, 5, NULL);
    xTaskCreate(double_press_timeout_task, "DoublePress_Timeout", 2048, NULL, 3, NULL);
    xTaskCreate(system_info_task, "System_Info", 2048, NULL, 1, NULL);
    
    // 初始LED状态
    gpio_set_level(LED_PIN, 0);
    ESP_LOGI(TAG, "系统初始化完成，等待按键中断...");
    
    // 主循环保持运行
    while (1) {
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
}