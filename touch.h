#pragma once
#define TOUCH_MODULES_GT911
#define TOUCH_MODULE_ADDR GT911_SLAVE_ADDRESS1
#define TOUCH_SCL 4
#define TOUCH_SDA 8
#define TOUCH_RES 38
#define TOUCH_INT 3
#include <TouchLib.h>
#include <Wire.h>

TouchLib touch(Wire, TOUCH_SDA, TOUCH_SCL, TOUCH_MODULE_ADDR, TOUCH_RES);
static int16_t touch_last_x = 0, touch_last_y = 0;

void touch_init(int w, int h, int rotation) {
    Wire.begin(TOUCH_SDA, TOUCH_SCL);
    pinMode(TOUCH_RES, OUTPUT);
    pinMode(TOUCH_INT, INPUT);
    digitalWrite(TOUCH_RES, LOW); delay(10);
    digitalWrite(TOUCH_RES, HIGH); delay(50);
    touch.init();
}
bool touch_has_signal() { return touch.read(); }
bool touch_touched() {
    if (touch.getPointNum() > 0) {
        TP_Point p = touch.getPoint(0);
        touch_last_x = p.x; touch_last_y = p.y;
        return true;
    }
    return false;
}
