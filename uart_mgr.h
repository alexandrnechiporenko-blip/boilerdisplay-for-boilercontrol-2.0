#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "config.h"
#include "state.h"
#include "sd_mgr.h"

static String   _uart_rx = "";
static uint32_t _uart_poll_t = 0;

// Пароль веб-интерфейса — определён в net_server.h
// Обновляется через UART команду WEBPASS:
static char _uart_admin_pass_buf[32] = "1234";

void uart_begin() {
    BOILER_UART.begin(BOILER_BAUD, SERIAL_8N1, BOILER_RX, BOILER_TX);
    Serial.printf("[UART] TX=%d RX=%d %d baud\n", BOILER_TX, BOILER_RX, BOILER_BAUD);
}
void uart_send(const char *cmd) {
    BOILER_UART.println(cmd);
    Serial.printf("[UART>>] %s\n", cmd);
}

static void _parse_status(const String &json) {
    StaticJsonDocument<512> doc;
    DeserializationError err = deserializeJson(doc, json);
    if (err != DeserializationError::Ok) {
        Serial.printf("[UART] JSON err: %s\n", err.c_str());
        return;
    }
    g_status.mode      = (BoilerMode)(int)doc["mode"];
    g_status.state     = (BoilerState)(int)doc["state"];
    g_status.flame     = doc["flame"];
    g_status.flame_raw = doc["flame_raw"] | 0;
    g_status.flame_thr = doc["flame_thr"] | 500;
    g_status.fuel_type = (FuelType)(int)doc["fuel_type"];
    int new_alarm      = doc["alarm"];
    for (int i=0;i<3;i++) g_status.temp[i]  = doc["temps"][i].as<float>();
    for (int i=0;i<5;i++) g_status.relays[i] = doc["relays"][i] | 0;
    Serial.printf("[UART] T=%.1f/%.1f/%.1f st=%d al=%d\n",
        g_status.temp[0], g_status.temp[1], g_status.temp[2],
        g_status.state, new_alarm);
    if (new_alarm>0 && new_alarm!=g_last_alarm) {
        sd_log_alarm(new_alarm, g_status.temp[0]);
        g_last_alarm = new_alarm;
    }
    if (new_alarm==0) g_last_alarm=0;
    g_status.alarm    = new_alarm;
    g_status.fail_cnt = 0;
    g_status.uart_ok  = true;
}

static void _parse_settings(const String &line) {
    float v[5]={0}; int iv=3, ft=0;
    sscanf(line.c_str()+9,"%f,%f,%f,%f,%f,%d,%d",
        &v[0],&v[1],&v[2],&v[3],&v[4],&iv,&ft);
    g_settings.temp_set  = v[0];
    g_settings.hyst      = v[1];
    g_settings.alarm_t   = v[2];
    g_settings.fuel_set  = v[3];
    g_settings.fuel_hyst = v[4];
    g_settings.max_att   = iv;
    g_settings.fuel_type = (FuelType)ft;
}

static void _parse_timings(const String &line) {
    // TIMINGS:purge,pump_before,spark,ign_timeout,cool,fan,pump_off,alarm_pump
    sscanf(line.c_str()+8, "%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu",
        &g_timings.purge_s, &g_timings.pump_before_s,
        &g_timings.spark_s, &g_timings.ign_timeout_s,
        &g_timings.cool_s,  &g_timings.fan_s,
        &g_timings.pump_off_s, &g_timings.alarm_pump_s);
    Serial.println("[UART] Timings received");
}

static void _parse_damper(const String &line) {
    // DAMPER:current,open,closed,work
    extern int32_t g_dmp_current, g_dmp_open, g_dmp_closed, g_dmp_work;
    sscanf(line.c_str()+7, "%d,%d,%d,%d",
        &g_dmp_current, &g_dmp_open, &g_dmp_closed, &g_dmp_work);
    Serial.printf("[UART] Damper cur=%d open=%d closed=%d work=%d\n",
        g_dmp_current, g_dmp_open, g_dmp_closed, g_dmp_work);
}

void uart_loop() {
    while (BOILER_UART.available()) {
        char c = BOILER_UART.read();
        if (c == '\n') {
            _uart_rx.trim();
            Serial.printf("[UART<<] %s\n", _uart_rx.c_str());
            if (_uart_rx.startsWith("{"))         _parse_status(_uart_rx);
            else if (_uart_rx.startsWith("WEBPASS:"))  {
                String wp = _uart_rx.substring(8); wp.trim();
                if (wp.length()>=4 && wp.length()<=31) {
                    extern char _admin_pass[32];
                    wp.toCharArray(_admin_pass, 32);
                }
                Serial.printf("[UART] webpass received\n");
                g_status.fail_cnt=0; g_status.uart_ok=true;
            }
            else if (_uart_rx.startsWith("SETTINGS:")) { _parse_settings(_uart_rx); g_status.fail_cnt=0; g_status.uart_ok=true; }
            else if (_uart_rx.startsWith("TIMINGS:"))  { _parse_timings(_uart_rx);  g_status.fail_cnt=0; g_status.uart_ok=true; }
            else if (_uart_rx.startsWith("DAMPER:"))   { _parse_damper(_uart_rx);   g_status.fail_cnt=0; g_status.uart_ok=true; }
            else if (_uart_rx.length()>0)              { g_status.fail_cnt=0; g_status.uart_ok=true; }
            _uart_rx = "";
        } else {
            if (_uart_rx.length() < 512) _uart_rx += c;
        }
    }
    if (millis()-_uart_poll_t >= BOILER_POLL_MS) {
        _uart_poll_t = millis();
        uart_send("STATUS");
        if (++g_status.fail_cnt >= BOILER_TIMEOUT) g_status.uart_ok = false;
    }
}
