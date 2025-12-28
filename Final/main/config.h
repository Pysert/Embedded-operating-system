#ifndef CONFIG_H
#define CONFIG_H

#include "sdkconfig.h"

// Default configuration values if not defined in sdkconfig.h
#ifndef CONFIG_WIFI_SSID
#define CONFIG_WIFI_SSID "at"
#endif

#ifndef CONFIG_WIFI_PASSWORD
#define CONFIG_WIFI_PASSWORD "06181218"
#endif

#ifndef CONFIG_NTP_SERVER
#define CONFIG_NTP_SERVER "pool.ntp.org"
#endif

#ifndef CONFIG_I2C_FREQ_HZ
#define CONFIG_I2C_FREQ_HZ 100000
#endif

#ifndef CONFIG_I2C_SDA_PIN
#define CONFIG_I2C_SDA_PIN 21
#endif

#ifndef CONFIG_I2C_SCL_PIN
#define CONFIG_I2C_SCL_PIN 22
#endif

#ifndef CONFIG_PAGE_COUNT
#define CONFIG_PAGE_COUNT 4
#endif

#ifndef CONFIG_PAGE_SWITCH_INTERVAL
#define CONFIG_PAGE_SWITCH_INTERVAL 5000
#endif

#ifndef CONFIG_DISPLAY_UPDATE_INTERVAL
#define CONFIG_DISPLAY_UPDATE_INTERVAL 100
#endif

#ifndef CONFIG_NTP_SYNC_INTERVAL
#define CONFIG_NTP_SYNC_INTERVAL 1
#endif

#ifndef CONFIG_WEATHER_UPDATE_INTERVAL
#define CONFIG_WEATHER_UPDATE_INTERVAL 10
#endif

#endif // CONFIG_H

