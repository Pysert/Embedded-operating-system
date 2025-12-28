/*
 * ESP32-WROOM-32 MMU/MPU 多任务运行环境实验
 * 功能：实现多任务创建、调度、通信和内存管理
 * 作者：2354284 胡永杰
 */

#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/timers.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "sdkconfig.h"

static const char *TAG = "MultiTask_Experiment";

// 从menuconfig读取配置参数
#define TASK_COUNT            CONFIG_TASK_COUNT
#define TASK_STACK_SIZE       CONFIG_TASK_STACK_SIZE
#define TASK_PRIORITY_BASE    CONFIG_TASK_PRIORITY_BASE
#define QUEUE_SIZE            CONFIG_QUEUE_SIZE
#define MONITOR_INTERVAL      CONFIG_MONITOR_INTERVAL

// 固定配置
#define LED_PIN               GPIO_NUM_2
#define MAX_TASKS             5

// 任务句柄数组
static TaskHandle_t task_handles[MAX_TASKS] = {NULL};

// 任务间通信
static QueueHandle_t message_queue = NULL;
static SemaphoreHandle_t mutex = NULL;
static SemaphoreHandle_t binary_sem = NULL;

// 任务统计信息
typedef struct {
    char task_name[16];
    uint32_t run_count;
    uint32_t cpu_time;
    uint32_t stack_high_water;
    TaskStatus_t status;
} task_stat_t;

static task_stat_t task_stats[MAX_TASKS];
static int task_stat_count = 0;

// 共享资源（用于演示互斥锁）
static int shared_counter = 0;
static const char *shared_buffer = "Shared Resource";

/**
 * @brief 打印系统信息
 */
static void print_system_info(void)
{
    printf("\n");
    printf("═══════════════════════════════════════════════════\n");
    printf("    ESP32-WROOM-32 多任务运行环境实验\n");
    printf("═══════════════════════════════════════════════════\n");
    printf("当前配置参数（可通过menuconfig修改）：\n");
    printf("  • 任务数量: %d\n", TASK_COUNT);
    printf("  • 任务栈大小: %d 字节\n", TASK_STACK_SIZE);
    printf("  • 基础优先级: %d\n", TASK_PRIORITY_BASE);
    printf("  • 队列大小: %d\n", QUEUE_SIZE);
    printf("  • 监控间隔: %d 毫秒\n", MONITOR_INTERVAL);
    printf("\n系统信息：\n");
    printf("  • 空闲堆内存: %" PRIu32 " 字节\n", esp_get_free_heap_size());
    printf("  • 最小空闲堆: %" PRIu32 " 字节\n", esp_get_minimum_free_heap_size());
    printf("  • CPU核心数: 2\n");
    printf("═══════════════════════════════════════════════════\n");
    printf("\n");
}

/**
 * @brief 任务1：LED闪烁任务
 */
static void task_led_blink(void *pvParameters)
{
    int blink_count = 0;
    char task_name[16];
    strncpy(task_name, pcTaskGetName(NULL), sizeof(task_name) - 1);
    
    ESP_LOGI(TAG, "任务 [%s] 启动", task_name);
    
    // 配置LED引脚
    gpio_reset_pin(LED_PIN);
    gpio_set_direction(LED_PIN, GPIO_MODE_OUTPUT);
    
    while (1) {
        gpio_set_level(LED_PIN, blink_count % 2);
        blink_count++;
        
        // 更新统计信息
        for (int i = 0; i < task_stat_count; i++) {
            if (strcmp(task_stats[i].task_name, task_name) == 0) {
                task_stats[i].run_count++;
                break;
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

/**
 * @brief 任务2：消息发送任务
 */
static void task_message_sender(void *pvParameters)
{
    int msg_count = 0;
    char task_name[16];
    strncpy(task_name, pcTaskGetName(NULL), sizeof(task_name) - 1);
    
    ESP_LOGI(TAG, "任务 [%s] 启动", task_name);
    
    while (1) {
        char message[64];
        snprintf(message, sizeof(message), "Message #%d from %s", msg_count++, task_name);
        
        if (xQueueSend(message_queue, message, pdMS_TO_TICKS(100)) == pdTRUE) {
            ESP_LOGI(TAG, "[%s] 发送消息: %s", task_name, message);
        } else {
            ESP_LOGW(TAG, "[%s] 队列已满，消息发送失败", task_name);
        }
        
        // 更新统计信息
        for (int i = 0; i < task_stat_count; i++) {
            if (strcmp(task_stats[i].task_name, task_name) == 0) {
                task_stats[i].run_count++;
                break;
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

/**
 * @brief 任务3：消息接收任务
 */
static void task_message_receiver(void *pvParameters)
{
    char task_name[16];
    char message[64];
    strncpy(task_name, pcTaskGetName(NULL), sizeof(task_name) - 1);
    
    ESP_LOGI(TAG, "任务 [%s] 启动", task_name);
    
    while (1) {
        if (xQueueReceive(message_queue, message, pdMS_TO_TICKS(2000)) == pdTRUE) {
            ESP_LOGI(TAG, "[%s] 接收消息: %s", task_name, message);
        }
        
        // 更新统计信息
        for (int i = 0; i < task_stat_count; i++) {
            if (strcmp(task_stats[i].task_name, task_name) == 0) {
                task_stats[i].run_count++;
                break;
            }
        }
    }
}

/**
 * @brief 任务4：互斥锁演示任务
 */
static void task_mutex_demo(void *pvParameters)
{
    int access_count = 0;
    char task_name[16];
    strncpy(task_name, pcTaskGetName(NULL), sizeof(task_name) - 1);
    
    ESP_LOGI(TAG, "任务 [%s] 启动", task_name);
    
    while (1) {
        // 获取互斥锁
        if (xSemaphoreTake(mutex, portMAX_DELAY) == pdTRUE) {
            // 临界区：访问共享资源
            shared_counter++;
            int current_value = shared_counter;
            
            ESP_LOGI(TAG, "[%s] 访问共享资源: counter=%d, buffer=%s", 
                    task_name, current_value, shared_buffer);
            
            // 模拟处理时间
            vTaskDelay(pdMS_TO_TICKS(100));
            
            // 释放互斥锁
            xSemaphoreGive(mutex);
            access_count++;
        }
        
        // 更新统计信息
        for (int i = 0; i < task_stat_count; i++) {
            if (strcmp(task_stats[i].task_name, task_name) == 0) {
                task_stats[i].run_count++;
                break;
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(1500));
    }
}

/**
 * @brief 任务5：信号量演示任务
 */
static void task_semaphore_demo(void *pvParameters)
{
    int signal_count = 0;
    char task_name[16];
    strncpy(task_name, pcTaskGetName(NULL), sizeof(task_name) - 1);
    
    ESP_LOGI(TAG, "任务 [%s] 启动", task_name);
    
    while (1) {
        // 等待信号量
        if (xSemaphoreTake(binary_sem, pdMS_TO_TICKS(3000)) == pdTRUE) {
            ESP_LOGI(TAG, "[%s] 收到信号量，执行操作 #%d", task_name, signal_count++);
            
            // 模拟处理
            vTaskDelay(pdMS_TO_TICKS(200));
        } else {
            ESP_LOGW(TAG, "[%s] 等待信号量超时", task_name);
        }
        
        // 更新统计信息
        for (int i = 0; i < task_stat_count; i++) {
            if (strcmp(task_stats[i].task_name, task_name) == 0) {
                task_stats[i].run_count++;
                break;
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

/**
 * @brief 信号量触发任务（定时发送信号量）
 */
static void task_semaphore_trigger(void *pvParameters)
{
    ESP_LOGI(TAG, "任务 [Semaphore_Trigger] 启动");
    
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(2000));
        
        // 发送信号量
        if (xSemaphoreGive(binary_sem) == pdTRUE) {
            ESP_LOGI(TAG, "[Semaphore_Trigger] 发送信号量");
        }
    }
}

/**
 * @brief 系统监控任务
 */
static void task_system_monitor(void *pvParameters)
{
    ESP_LOGI(TAG, "任务 [System_Monitor] 启动");
    
    while (1) {
        printf("\n");
        printf("═══════════════════════════════════════════════════\n");
        printf("           系统监控信息\n");
        printf("═══════════════════════════════════════════════════\n");
        
        // 内存信息
        printf("内存状态：\n");
        printf("  • 空闲堆内存: %" PRIu32 " 字节\n", esp_get_free_heap_size());
        printf("  • 最小空闲堆: %" PRIu32 " 字节\n", esp_get_minimum_free_heap_size());
        printf("  • 最大分配块: %zu 字节\n", heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT));
        
        // 任务信息
        printf("\n任务状态：\n");
        UBaseType_t num_tasks = uxTaskGetNumberOfTasks();
        printf("  • 总任务数: %u\n", num_tasks);
        
        // 获取任务状态信息
        UBaseType_t num_running_tasks = uxTaskGetNumberOfTasks();
        TaskStatus_t *task_status_array = pvPortMalloc(num_running_tasks * sizeof(TaskStatus_t));
        
        if (task_status_array != NULL) {
            num_running_tasks = uxTaskGetSystemState(task_status_array, num_running_tasks, NULL);
            
            printf("\n任务详情：\n");
            printf("  任务名          | 状态    | 优先级 | 栈剩余 | 运行次数\n");
            printf("  ----------------|---------|--------|--------|----------\n");
            
            for (UBaseType_t i = 0; i < num_running_tasks; i++) {
                // 查找对应的统计信息
                uint32_t run_count = 0;
                for (int j = 0; j < task_stat_count; j++) {
                    if (strcmp(task_stats[j].task_name, task_status_array[i].pcTaskName) == 0) {
                        run_count = task_stats[j].run_count;
                        break;
                    }
                }
                
                const char *state_str;
                switch (task_status_array[i].eCurrentState) {
                    case eRunning: state_str = "运行"; break;
                    case eReady: state_str = "就绪"; break;
                    case eBlocked: state_str = "阻塞"; break;
                    case eSuspended: state_str = "挂起"; break;
                    case eDeleted: state_str = "删除"; break;
                    default: state_str = "未知"; break;
                }
                
                printf("  %-15s | %-7s | %-6u | %-6u | %-8" PRIu32 "\n",
                       task_status_array[i].pcTaskName,
                       state_str,
                       task_status_array[i].uxCurrentPriority,
                       task_status_array[i].usStackHighWaterMark,
                       run_count);
            }
            
            vPortFree(task_status_array);
        }
        
        // 队列信息
        printf("\n通信状态：\n");
        if (message_queue != NULL) {
            printf("  • 消息队列剩余空间: %u\n", uxQueueSpacesAvailable(message_queue));
            printf("  • 消息队列消息数: %u\n", uxQueueMessagesWaiting(message_queue));
        }
        
        // 互斥锁信息
        if (mutex != NULL) {
            printf("  • 互斥锁状态: %s\n", 
                   xSemaphoreGetMutexHolder(mutex) == NULL ? "可用" : "被占用");
        }
        
        // 信号量信息
        if (binary_sem != NULL) {
            printf("  • 信号量状态: %s\n",
                   uxSemaphoreGetCount(binary_sem) > 0 ? "可用" : "不可用");
        }
        
        printf("═══════════════════════════════════════════════════\n");
        
        vTaskDelay(pdMS_TO_TICKS(MONITOR_INTERVAL));
    }
}

/**
 * @brief 初始化任务统计
 */
static void init_task_stats(const char *task_name)
{
    if (task_stat_count < MAX_TASKS) {
        strncpy(task_stats[task_stat_count].task_name, task_name, 
                sizeof(task_stats[task_stat_count].task_name) - 1);
        task_stats[task_stat_count].run_count = 0;
        task_stats[task_stat_count].cpu_time = 0;
        task_stat_count++;
    }
}

/**
 * @brief 主函数
 */
void app_main(void)
{
    // 打印系统信息
    print_system_info();
    
    ESP_LOGI(TAG, "初始化多任务运行环境...");
    
    // 创建消息队列
    message_queue = xQueueCreate(QUEUE_SIZE, 64);
    if (message_queue == NULL) {
        ESP_LOGE(TAG, "创建消息队列失败");
        return;
    }
    ESP_LOGI(TAG, "消息队列创建成功，大小: %d", QUEUE_SIZE);
    
    // 创建互斥锁
    mutex = xSemaphoreCreateMutex();
    if (mutex == NULL) {
        ESP_LOGE(TAG, "创建互斥锁失败");
        return;
    }
    ESP_LOGI(TAG, "互斥锁创建成功");
    
    // 创建二进制信号量
    binary_sem = xSemaphoreCreateBinary();
    if (binary_sem == NULL) {
        ESP_LOGE(TAG, "创建信号量失败");
        return;
    }
    ESP_LOGI(TAG, "二进制信号量创建成功");
    
    // 初始化任务统计
    init_task_stats("LED_Blink");
    init_task_stats("Msg_Sender");
    init_task_stats("Msg_Receiver");
    init_task_stats("Mutex_Demo");
    init_task_stats("Sem_Demo");
    init_task_stats("System_Monitor");
    
    // 创建任务
    ESP_LOGI(TAG, "创建任务（共%d个）...", TASK_COUNT);
    
    int created_tasks = 0;
    
    // 任务1：LED闪烁（优先级最高）
    if (created_tasks < TASK_COUNT) {
        xTaskCreate(task_led_blink, "LED_Blink", TASK_STACK_SIZE, NULL, 
                    TASK_PRIORITY_BASE + 1, &task_handles[created_tasks]);
        created_tasks++;
    }
    
    // 任务2：消息发送
    if (created_tasks < TASK_COUNT) {
        xTaskCreate(task_message_sender, "Msg_Sender", TASK_STACK_SIZE, NULL, 
                    TASK_PRIORITY_BASE, &task_handles[created_tasks]);
        created_tasks++;
    }
    
    // 任务3：消息接收
    if (created_tasks < TASK_COUNT) {
        xTaskCreate(task_message_receiver, "Msg_Receiver", TASK_STACK_SIZE, NULL, 
                    TASK_PRIORITY_BASE, &task_handles[created_tasks]);
        created_tasks++;
    }
    
    // 任务4：互斥锁演示
    if (created_tasks < TASK_COUNT) {
        xTaskCreate(task_mutex_demo, "Mutex_Demo", TASK_STACK_SIZE, NULL, 
                    TASK_PRIORITY_BASE - 1, &task_handles[created_tasks]);
        created_tasks++;
    }
    
    // 任务5：信号量演示
    if (created_tasks < TASK_COUNT) {
        xTaskCreate(task_semaphore_demo, "Sem_Demo", TASK_STACK_SIZE, NULL, 
                    TASK_PRIORITY_BASE - 1, &task_handles[created_tasks]);
        created_tasks++;
    }
    
    // 信号量触发任务（辅助任务，不计入TASK_COUNT）
    xTaskCreate(task_semaphore_trigger, "Sem_Trigger", 2048, NULL, 
                TASK_PRIORITY_BASE - 2, NULL);
    
    // 系统监控任务（辅助任务，不计入TASK_COUNT）
    xTaskCreate(task_system_monitor, "System_Monitor", 4096, NULL, 
                TASK_PRIORITY_BASE - 3, NULL);
    
    ESP_LOGI(TAG, "所有任务创建完成（用户任务: %d个，系统任务: 2个）", created_tasks);
    ESP_LOGI(TAG, "系统运行中，监控任务将定期输出系统状态...");
    ESP_LOGI(TAG, "提示：可通过menuconfig修改任务参数");
    
    // 主任务保持运行
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10000));
        ESP_LOGI(TAG, "主任务运行中... 空闲堆内存: %" PRIu32 " 字节", 
                esp_get_free_heap_size());
    }
}

