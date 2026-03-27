#pragma once
#include <Arduino.h>

enum BoilerMode  { MODE_STANDBY=0, MODE_AUTO=1, MODE_OFF=2 };
enum BoilerState {
    ST_STOP=0, ST_PURGE=1, ST_PUMP_START=2, ST_SPARK=3,
    ST_IGNITION=4, ST_RUN=5, ST_SHUTDOWN_FUEL=6,
    ST_SHUTDOWN_PUMP=7, ST_STANDBY=8, ST_ALARM=9
};
enum FuelType { FUEL_OIL=0, FUEL_DIESEL=1 };

static const char* MODE_NAMES[]  = {"STANDBY","AUTO","OFF"};
static const char* STATE_NAMES[] = {
    "STOP","PURGE","PUMP START","SPARK","IGNITION",
    "RUN","SHTDN FUEL","SHTDN PUMP","STANDBY","ALARM"
};
static const char* ALARM_NAMES[] = {
    "","OVERHEAT","NO FLAME","IGN FAIL","SENSOR FAULT"
};
static const char* FUEL_NAMES[] = {"OIL","DIESEL"};

struct BoilerStatus {
    BoilerMode  mode      = MODE_STANDBY;
    BoilerState state     = ST_STOP;
    int         alarm     = 0;
    float       temp[3]   = {0,0,0};
    bool        relays[5] = {};
    bool        flame     = false;
    int         flame_raw  = 0;
    int         flame_thr  = 500;
    bool        uart_ok   = false;
    int         fail_cnt  = 0;
    FuelType    fuel_type = FUEL_OIL;
};

struct BoilerSettings {
    float temp_set   = 70.0f;
    float hyst       = 5.0f;
    float alarm_t    = 95.0f;
    float fuel_set   = 60.0f;
    float fuel_hyst  = 5.0f;
    int   max_att    = 3;
    FuelType fuel_type = FUEL_OIL;
};

struct BoilerTimings {
    uint32_t purge_s       = 60;
    uint32_t pump_before_s = 15;
    uint32_t spark_s       = 3;
    uint32_t ign_timeout_s = 15;
    uint32_t cool_s        = 300;
    uint32_t fan_s         = 300;
    uint32_t pump_off_s    = 300;
    uint32_t alarm_pump_s  = 300;
};

// Damper positions (received from controller)
extern int32_t g_dmp_current, g_dmp_open, g_dmp_closed, g_dmp_work;

extern BoilerStatus   g_status;
extern BoilerSettings g_settings;
extern BoilerTimings  g_timings;
extern bool g_sd_ok, g_wifi_ok, g_mqtt_ok, g_ntp_ok;
extern int  g_last_alarm;
