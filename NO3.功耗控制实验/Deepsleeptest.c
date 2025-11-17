#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_sleep.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "driver/rtc_io.h"
#include "soc/rtc_cntl_reg.h"

#define LED_GPIO 2
#define BUTTON_GPIO 0
#define STATUS_GPIO 4

static const char *TAG = "SleepModeTest";

// RTC内存变量（深睡眠保持）
RTC_DATA_ATTR static int boot_count = 0;
RTC_DATA_ATTR static int test_cycle = 0;
RTC_DATA_ATTR static bool is_deep_sleep = false;
RTC_DATA_ATTR static int light_sleep_counter = 0;
RTC_DATA_ATTR static uint32_t total_deep_sleep_time = 0;

// 普通变量（深睡眠丢失）
static int normal_boot_count = 0;
static int session_counter = 0;
static uint32_t program_start_time = 0;

// 函数声明
void blink_led_pattern(int pattern);
void print_sleep_info(void);
void test_deep_sleep(void);
void test_light_sleep(void);
void demonstrate_sleep_persistence(void);
void setup_gpio(void);
int select_test_mode(void);
void perform_sleep_test(void);
void continue_test_task(void *pvParameters);
void print_memory_comparison(void);
void print_wakeup_analysis(void);

void blink_led_pattern(int pattern) {
    switch(pattern) {
        case 1: // 快速闪烁：深睡眠模式
            for(int i = 0; i < 6; i++) {
                gpio_set_level(LED_GPIO, 1);
                vTaskDelay(pdMS_TO_TICKS(80));
                gpio_set_level(LED_GPIO, 0);
                vTaskDelay(pdMS_TO_TICKS(80));
            }
            break;
        case 2: // 慢速闪烁：浅睡眠模式
            for(int i = 0; i < 4; i++) {
                gpio_set_level(LED_GPIO, 1);
                vTaskDelay(pdMS_TO_TICKS(200));
                gpio_set_level(LED_GPIO, 0);
                vTaskDelay(pdMS_TO_TICKS(200));
            }
            break;
        default: // 启动指示
            for(int i = 0; i < 3; i++) {
                gpio_set_level(LED_GPIO, 1);
                vTaskDelay(pdMS_TO_TICKS(150));
                gpio_set_level(LED_GPIO, 0);
                vTaskDelay(pdMS_TO_TICKS(150));
            }
    }
}

void print_wakeup_analysis(void) {
    esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    
    ESP_LOGI(TAG, "🔍 唤醒深度分析:");
    ESP_LOGI(TAG, "   唤醒原因代码: 0x%x", cause);
    
    // 读取RTC寄存器获取更详细的唤醒信息
    uint32_t wakeup_status = REG_GET_FIELD(RTC_CNTL_WAKEUP_STATE_REG, RTC_CNTL_WAKEUP_CAUSE);
    ESP_LOGI(TAG, "   唤醒状态寄存器: 0x%08x", wakeup_status);
    
    switch(cause) {
        case ESP_SLEEP_WAKEUP_EXT0:
            ESP_LOGI(TAG, "   🎯 唤醒来源: 外部引脚(EXT0) - GPIO0按钮");
            break;
        case ESP_SLEEP_WAKEUP_TIMER:
            ESP_LOGI(TAG, "   ⏰ 唤醒来源: 定时器唤醒");
            break;
        case ESP_SLEEP_WAKEUP_UNDEFINED:
            ESP_LOGI(TAG, "   🔌 唤醒来源: 上电复位或首次启动");
            break;
        case ESP_SLEEP_WAKEUP_EXT1:
            ESP_LOGI(TAG, "   📍 唤醒来源: 外部引脚(EXT1)");
            break;
        case ESP_SLEEP_WAKEUP_TOUCHPAD:
            ESP_LOGI(TAG, "   👆 唤醒来源: 触摸传感器");
            break;
        default:
            ESP_LOGI(TAG, "   ❓ 唤醒来源: 其他原因 (0x%x)", cause);
            break;
    }
}

void print_memory_comparison(void) {
    ESP_LOGI(TAG, "💾 内存状态对比分析:");
    ESP_LOGI(TAG, "   RTC内存变量 - boot_count: %d", boot_count);
    ESP_LOGI(TAG, "   普通内存变量 - normal_boot_count: %d", normal_boot_count);
    ESP_LOGI(TAG, "   会话计数器 - session_counter: %d", session_counter);
    ESP_LOGI(TAG, "   浅睡眠计数器 - light_sleep_counter: %d", light_sleep_counter);
    
    // 分析内存状态
    if (normal_boot_count == 1 && boot_count > 1) {
        ESP_LOGI(TAG, "   ✅ 深睡眠证据: 普通变量重置，RTC变量保持");
    } else if (normal_boot_count > 1 && boot_count > 1) {
        ESP_LOGI(TAG, "   ✅ 浅睡眠证据: 所有变量都保持");
    } else if (normal_boot_count == 1 && boot_count == 1) {
        ESP_LOGI(TAG, "   🔌 系统状态: 首次启动或完全复位");
    }
}

void print_sleep_info(void) {
    ESP_LOGI(TAG, "════════════════════════════════════════");
    ESP_LOGI(TAG, "          睡眠模式对比测试 %d", test_cycle + 1);
    ESP_LOGI(TAG, "════════════════════════════════════════");
    
    ESP_LOGI(TAG, "📊 系统统计信息:");
    ESP_LOGI(TAG, "   总启动次数: %d", boot_count);
    ESP_LOGI(TAG, "   测试周期: %d", test_cycle);
    ESP_LOGI(TAG, "   上次睡眠模式: %s", is_deep_sleep ? "深睡眠" : "浅睡眠");
    ESP_LOGI(TAG, "   总深睡眠时间: %d 秒", total_deep_sleep_time);
    
    // 唤醒分析
    print_wakeup_analysis();
    
    // 内存状态对比
    print_memory_comparison();
}

void test_deep_sleep(void) {
    ESP_LOGI(TAG, "💤 测试模式: 深睡眠 (Deep Sleep)");
    ESP_LOGI(TAG, "📊 预期功耗: ~10μA");
    ESP_LOGI(TAG, "🔌 预期现象: 串口将完全断开");
    ESP_LOGI(TAG, "⏰ 唤醒时间: ~200ms");
    ESP_LOGI(TAG, "💡 变量状态: 普通变量重置，RTC变量保持");
    ESP_LOGI(TAG, "🎯 验证方法: 观察normal_boot_count是否重置为1");
    
    blink_led_pattern(1);
    
    // 配置5秒定时器唤醒
    const int sleep_time = 5;
    esp_sleep_enable_timer_wakeup(sleep_time * 1000000);
    is_deep_sleep = true;
    total_deep_sleep_time += sleep_time;
    
    ESP_LOGI(TAG, "⏰ %d秒后自动唤醒...", sleep_time);
}

void test_light_sleep(void) {
    ESP_LOGI(TAG, "😴 测试模式: 浅睡眠 (Light Sleep)");
    ESP_LOGI(TAG, "📊 预期功耗: ~0.8mA"); 
    ESP_LOGI(TAG, "🔌 预期现象: 串口保持连接");
    ESP_LOGI(TAG, "⏰ 唤醒时间: ~10ms");
    ESP_LOGI(TAG, "💡 变量状态: 所有变量保持");
    ESP_LOGI(TAG, "🎯 验证方法: 观察所有计数器都递增");
    
    blink_led_pattern(2);
    
    // 配置5秒定时器唤醒
    const int sleep_time = 5;
    esp_sleep_enable_timer_wakeup(sleep_time * 1000000);
    is_deep_sleep = false;
    
    ESP_LOGI(TAG, "⏰ %d秒后自动唤醒...", sleep_time);
}

void demonstrate_sleep_persistence(void) {
    // 更新计数器
    session_counter++;
    if (!is_deep_sleep) {
        light_sleep_counter++;
    } else {
        light_sleep_counter = 1;  // 深睡眠后重置
    }
    
    ESP_LOGI(TAG, "📈 计数器更新:");
    ESP_LOGI(TAG, "   会话计数器: %d → %d", session_counter - 1, session_counter);
    ESP_LOGI(TAG, "   浅睡眠计数器: %d", light_sleep_counter);
    
    if (is_deep_sleep) {
        ESP_LOGI(TAG, "   💡 模式特征: 深睡眠 - 普通变量重置");
    } else {
        ESP_LOGI(TAG, "   💡 模式特征: 浅睡眠 - 所有变量保持");
    }
}

void setup_gpio(void) {
    gpio_reset_pin(LED_GPIO);
    gpio_set_direction(LED_GPIO, GPIO_MODE_OUTPUT);
    
    gpio_reset_pin(STATUS_GPIO);
    gpio_set_direction(STATUS_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(STATUS_GPIO, 1);
    
    gpio_reset_pin(BUTTON_GPIO);
    gpio_set_direction(BUTTON_GPIO, GPIO_MODE_INPUT);
    gpio_pullup_en(BUTTON_GPIO);
}

int select_test_mode(void) {
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "🎮 请选择测试模式 (5秒内选择):");
    ESP_LOGI(TAG, "   🔘 按下BOOT按钮: 深睡眠测试");
    ESP_LOGI(TAG, "   🔘 不按按钮: 浅睡眠测试");
    ESP_LOGI(TAG, "");
    
    int mode = 2; // 默认浅睡眠
    bool button_pressed = false;
    
    for(int i = 5; i > 0; i--) {
        ESP_LOGI(TAG, "⏳ 倒计时: %d 秒", i);
        
        if(gpio_get_level(BUTTON_GPIO) == 0) {
            button_pressed = true;
            ESP_LOGI(TAG, "✅ 选择: 深睡眠测试");
            mode = 1;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    
    if(!button_pressed) {
        ESP_LOGI(TAG, "✅ 选择: 浅睡眠测试");
    }
    
    return mode;
}

void continue_test_task(void *pvParameters) {
    ESP_LOGI(TAG, "--------------------------------------------------");
    ESP_LOGI(TAG, "🔄 开始下一次测试...");
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    // 继续下一次测试
    perform_sleep_test();
    
    vTaskDelete(NULL); // 删除当前任务
}

void perform_sleep_test(void) {
    // 显示唤醒信息
    print_sleep_info();
    
    // 演示睡眠持久性
    demonstrate_sleep_persistence();
    
    // 选择测试模式
    int test_mode = select_test_mode();
    
    // 执行测试
    if(test_mode == 1) {
        test_deep_sleep();
    } else {
        test_light_sleep();
    }
    
    test_cycle++;
    
    // 准备进入睡眠
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "🎯 准备进入睡眠...");
    ESP_LOGI(TAG, "════════════════════════════════════════");
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    // 进入选择的睡眠模式
    if(test_mode == 1) {
        ESP_LOGI(TAG, "💤 进入深睡眠模式...");
        vTaskDelay(pdMS_TO_TICKS(500));
        esp_deep_sleep_start();
        // 深睡眠不会返回，系统会重启
    } else {
        ESP_LOGI(TAG, "😴 进入浅睡眠模式...");
        vTaskDelay(pdMS_TO_TICKS(500));
        esp_light_sleep_start();
        // 浅睡眠会返回到这里继续执行
        
        ESP_LOGI(TAG, "🔔 从浅睡眠唤醒，继续执行...");
        vTaskDelay(pdMS_TO_TICKS(2000));
        
        // 创建任务来继续测试，避免递归
        xTaskCreate(continue_test_task, "continue_test", 4096, NULL, 5, NULL);
    }
}

void app_main(void) {
    // 初始化GPIO
    setup_gpio();
    
    // 更新计数器
    boot_count++;
    normal_boot_count++;
    program_start_time = xTaskGetTickCount();
    
    ESP_LOGI(TAG, "🚀 ESP32 睡眠模式对比测试启动");
    ESP_LOGI(TAG, "================================================");
    
    // 开始测试
    perform_sleep_test();
    
    // app_main 不应该递归调用自己
    // 程序会通过深睡眠重启或任务继续来循环测试
}