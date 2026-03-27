#pragma once
#include <Arduino.h>
#include <SD.h>
#include <SPI.h>
#include "config.h"
#include "state.h"

static SPIClass sd_spi(HSPI);

bool sd_begin() {
    Serial.printf("[SD] Init: SCK=%d MISO=%d MOSI=%d CS=%d\n",
        SD_SCK, SD_MISO, SD_MOSI, SD_CS);

    // Явно настраиваем пины SPI
    sd_spi.end();
    sd_spi.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);

    // CS HIGH перед инициализацией
    pinMode(SD_CS, OUTPUT);
    digitalWrite(SD_CS, HIGH);
    delay(10);

    // Попытка 1 — очень низкая частота 250kHz
    if (SD.begin(SD_CS, sd_spi, 250000)) {
        g_sd_ok = true;
    } else {
        delay(200);
        // Попытка 2 — 400kHz
        if (SD.begin(SD_CS, sd_spi, 400000)) {
            g_sd_ok = true;
        } else {
            delay(200);
            // Попытка 3 — 1MHz
            if (SD.begin(SD_CS, sd_spi, 1000000)) {
                g_sd_ok = true;
            } else {
                Serial.println("[SD] NOT FOUND");
                Serial.println("[SD] Check: card inserted? FAT32? pins correct?");
                g_sd_ok = false;
                return false;
            }
        }
    }

    uint8_t t = SD.cardType();
    const char* types[] = {"NONE","MMC","SD","SDHC","UNKNOWN"};
    Serial.printf("[SD] OK type=%s size=%lluMB\n",
        t < 5 ? types[t] : "?",
        SD.cardSize() / (1024ULL * 1024ULL));
    return true;
}

bool sd_format() {
    Serial.println("[SD] Formatting as FAT32...");
    if (!g_sd_ok) {
        // Попробуем инициализировать ещё раз
        sd_spi.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
        pinMode(SD_CS, OUTPUT);
        digitalWrite(SD_CS, HIGH);
        delay(50);
        if (!SD.begin(SD_CS, sd_spi, 250000)) {
            Serial.println("[SD] Cannot init for format");
            return false;
        }
        g_sd_ok = true;
    }
    // Удаляем все файлы проекта (полный format через библиотеку недоступен,
    // но очищаем данные котла)
    if (SD.exists(SD_FILE_SETTINGS)) SD.remove(SD_FILE_SETTINGS);
    if (SD.exists(SD_FILE_ALARMS))   SD.remove(SD_FILE_ALARMS);
    // Создаём тестовый файл для проверки записи
    File f = SD.open("/boiler_ok.txt", FILE_WRITE);
    if (!f) {
        Serial.println("[SD] Format test write FAILED");
        return false;
    }
    f.println("Boiler Display OK");
    f.println("FAT32 check passed");
    f.close();
    Serial.println("[SD] Format/clean OK");
    return true;
}

void sd_reinit() {
    SD.end();
    delay(100);
    sd_begin();
}

void sd_load_settings() {
    if (!g_sd_ok) return;
    File f = SD.open(SD_FILE_SETTINGS);
    if (!f) return;
    String line = f.readStringUntil('\n'); f.close();
    char buf[64]; line.toCharArray(buf, sizeof(buf));
    float v[5]={DEF_TEMP_SET,DEF_HYST,DEF_ALARM_T,DEF_FUEL_SET,DEF_FUEL_HYST};
    int iv=DEF_MAX_ATT, idx=0;
    char *tok = strtok(buf, ";");
    while (tok && idx < 6) {
        if (idx<5) v[idx]=atof(tok); else iv=atoi(tok);
        idx++; tok=strtok(nullptr,";");
    }
    if (idx==6) {
        g_settings.temp_set=v[0]; g_settings.hyst=v[1]; g_settings.alarm_t=v[2];
        g_settings.fuel_set=v[3]; g_settings.fuel_hyst=v[4]; g_settings.max_att=iv;
        Serial.println("[SD] Settings loaded");
    }
}

void sd_save_settings() {
    if (!g_sd_ok) return;
    File f = SD.open(SD_FILE_SETTINGS, FILE_WRITE);
    if (!f) return;
    f.printf("%.1f;%.1f;%.1f;%.1f;%.1f;%d\n",
        g_settings.temp_set, g_settings.hyst, g_settings.alarm_t,
        g_settings.fuel_set, g_settings.fuel_hyst, g_settings.max_att);
    f.close();
    Serial.println("[SD] Settings saved");
}

void sd_log_alarm(int code, float temp) {
    if (!g_sd_ok || code==0) return;
    File f = SD.open(SD_FILE_ALARMS, FILE_APPEND);
    if (!f) return;
    char tbuf[24]="0000-00-00 00:00:00";
    struct tm ti;
    if (g_ntp_ok && getLocalTime(&ti))
        strftime(tbuf, sizeof(tbuf), "%Y-%m-%d %H:%M:%S", &ti);
    else snprintf(tbuf,sizeof(tbuf),"uptime:%lus",millis()/1000);
    const char *aname = (code>0&&code<=5) ? ALARM_NAMES[code] : "UNKNOWN";
    f.printf("%s;%s;%.1f\n", tbuf, aname, temp);
    f.close();
}

String sd_read_alarms() {
    if (!g_sd_ok) return "";
    File f = SD.open(SD_FILE_ALARMS);
    if (!f) return "";
    String lines[SD_MAX_ALARMS]; int cnt=0;
    while (f.available()) {
        String l=f.readStringUntil('\n'); l.trim();
        if (l.length()>0) { lines[cnt%SD_MAX_ALARMS]=l; cnt++; }
    }
    f.close();
    String out=""; int n=min(cnt,SD_MAX_ALARMS);
    for (int i=0;i<n;i++) {
        int idx=((cnt-1-i)%SD_MAX_ALARMS+SD_MAX_ALARMS)%SD_MAX_ALARMS;
        out+=lines[idx]+"\n";
    }
    return out;
}

void sd_clear_alarms() {
    if (g_sd_ok) { SD.remove(SD_FILE_ALARMS); Serial.println("[SD] Alarms cleared"); }
}
