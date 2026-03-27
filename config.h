#pragma once

// Display
#define SCREEN_W        480
#define SCREEN_H        272
#define LCD_BL          1
#define LEDC_CH         0
#define LEDC_BITS       12
#define LEDC_FREQ       5000

// UART to boiler controller
#define BOILER_UART     Serial1
#define BOILER_BAUD     9600
#define BOILER_TX       17
#define BOILER_RX       18
#define BOILER_POLL_MS  500
#define BOILER_TIMEOUT  10  // пропущенных ответов до warning (5 секунд)

// SD card — правильные пины для JC4827W543
#define SD_CS           10
#define SD_SCK          12
#define SD_MOSI         11
#define SD_MISO         13
#define SD_FILE_SETTINGS  "/settings.txt"
#define SD_FILE_ALARMS    "/alarms.csv"
#define SD_MAX_ALARMS     20

// WiFi
#define WIFI_AP_SSID    "BoilerDisplay"
#define WIFI_AP_PASS    "12345678"
#define WIFI_TIMEOUT_MS 12000

// NTP
#define NTP_SERVER      "pool.ntp.org"
#define NTP_TZ          "MSK-3"

// MQTT
#define MQTT_BROKER     "192.168.1.100"
#define MQTT_PORT       1883
#define MQTT_CLIENT_ID  "boiler-display"
#define MQTT_TOPIC_ST   "boiler/status"
#define MQTT_TOPIC_CMD  "boiler/control"
#define MQTT_PUB_MS     500

// Defaults
#define DEF_TEMP_SET    70.0f
#define DEF_HYST        5.0f
#define DEF_ALARM_T     95.0f
#define DEF_FUEL_SET    70.0f
#define DEF_FUEL_HYST   3.0f
#define DEF_MAX_ATT     3

// Colors (Catppuccin Mocha)
#define C_BG        0x1E1E2E
#define C_SURFACE   0x313244
#define C_TEXT      0xCDD6F4
#define C_SUBTEXT   0x6C7086
#define C_GREEN     0xA6E3A1
#define C_RED       0xF38BA8
#define C_YELLOW    0xF9E2AF
#define C_BLUE      0x89B4FA
#define C_ORANGE    0xFAB387
