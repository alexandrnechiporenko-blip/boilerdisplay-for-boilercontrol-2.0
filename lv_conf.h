#if 1
#ifndef LV_CONF_H
#define LV_CONF_H
#include <stdint.h>

/*====================
   Цвет
 ====================*/
#define LV_COLOR_DEPTH          16
#define LV_COLOR_16_SWAP        0

/*====================
   Память — используем PSRAM для LVGL
 ====================*/
#define LV_MEM_CUSTOM           1
#define LV_MEM_CUSTOM_INCLUDE   "esp32-hal-psram.h"
#define LV_MEM_CUSTOM_ALLOC     ps_malloc
#define LV_MEM_CUSTOM_FREE      free
#define LV_MEM_CUSTOM_REALLOC   ps_realloc
#define LV_MEM_ADR              0

/*====================
   HAL
 ====================*/
#define LV_TICK_CUSTOM          1
#define LV_TICK_CUSTOM_INCLUDE  "Arduino.h"
#define LV_TICK_CUSTOM_SYS_TIME_EXPR (millis())
#define LV_DPI_DEF              130
#define LV_DISP_DEF_REFR_PERIOD 16
#define LV_INDEV_DEF_READ_PERIOD 30

/*====================
   Встроенные шрифты — минимум для работы
 ====================*/
#define LV_FONT_MONTSERRAT_14   1
#define LV_FONT_UNSCII_8        1

/* Шрифт по умолчанию — montserrat (наш шрифт устанавливается явно в коде) */
#define LV_FONT_DEFAULT         (&lv_font_montserrat_14)

/*====================
   Текст — ОБЯЗАТЕЛЬНО UTF-8 для кириллицы
 ====================*/
#define LV_TXT_ENC              LV_TXT_ENC_UTF8
#define LV_TXT_COLOR_CMD        "#"

/*====================
   Виджеты
 ====================*/
#define LV_USE_LABEL    1
#define LV_USE_BTN      1
#define LV_USE_IMG      1
#define LV_USE_LINE     1
#define LV_USE_ARC      1
#define LV_USE_DROPDOWN 1
#define LV_USE_ROLLER   1
#define LV_USE_SLIDER   1
#define LV_USE_SWITCH   1
#define LV_USE_TEXTAREA 1
#define LV_USE_TABLE    1
#define LV_USE_CHECKBOX 1
#define LV_USE_KEYBOARD 1
#define LV_USE_LIST     1
#define LV_USE_TABVIEW  1
#define LV_USE_WIN      0
#define LV_USE_SPAN     0
#define LV_USE_MSGBOX   0
#define LV_USE_SPINNER  1
#define LV_USE_BAR      1

/*====================
   Темы
 ====================*/
#define LV_USE_THEME_DEFAULT    1
#define LV_THEME_DEFAULT_DARK   1
#define LV_USE_THEME_BASIC      1

/*====================
   Шрифт — формат
 ====================*/
#define LV_FONT_FMT_TXT_LARGE   0
#define LV_USE_FONT_SUBPX       0
#define LV_USE_FONT_COMPRESS    0

/*====================
   Логирование
 ====================*/
#define LV_USE_LOG      0

/*====================
   Отладка
 ====================*/
#define LV_USE_ASSERT_NULL          0
#define LV_USE_ASSERT_MALLOC        0
#define LV_USE_ASSERT_STYLE         0
#define LV_USE_ASSERT_MEM_INTEGRITY 0
#define LV_USE_ASSERT_OBJ           0

#define LV_USE_PERF_MONITOR         0
#define LV_USE_MEM_MONITOR          0

/*====================
   GPU
 ====================*/
#define LV_USE_GPU_ESP32_S3 0

/*====================
   Рисование
 ====================*/
#define LV_SHADOW_CACHE_SIZE    0
#define LV_CIRCLE_CACHE_SIZE    4
#define LV_LAYER_SIMPLE_BUF_SIZE (24 * 1024)

#endif /* LV_CONF_H */
#endif /* End of "Content enable" */
