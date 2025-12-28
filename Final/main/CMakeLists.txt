# main目录的CMakeLists.txt
# 这个文件告诉构建系统main目录下有哪些源文件需要编译

idf_component_register(
    SRCS 
        "main.c"
        "oled_driver.c"
        "wifi_manager.c"
        "ntp_sync.c"
        "weather.c"
        "display_manager.c"
        "log_manager.c"
        "tasks/task_wifi.c"
        "tasks/task_ntp.c"
        "tasks/task_weather.c"
        "tasks/task_display.c"
        "tasks/task_page_switch.c"
        "tasks/task_system_mon.c"
    INCLUDE_DIRS 
        "."
        "tasks"
    PRIV_REQUIRES 
        driver
        esp_wifi
        esp_netif
        esp_event
        nvs_flash
        esp_http_client
        json
        esp_timer
        freertos
)

