/**
 * Boiler Display v2 — JC4827W543C
 * Tabs: Main | Boiler | Fuel | Timings | Manual | Errors
 */
#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include "touch.h"
#include "config.h"
#include "state.h"
#include "sd_mgr.h"
#include "uart_mgr.h"
#include "wifi_setup.h"
#include "fonts.h"
#include "net_server.h"
#include <lvgl.h>

// ── Globals ───────────────────────────────────────────────────
int32_t g_dmp_current=0, g_dmp_open=4096, g_dmp_closed=0, g_dmp_work=2048;

BoilerStatus   g_status;
BoilerSettings g_settings;
BoilerTimings  g_timings;
bool g_sd_ok=false,g_wifi_ok=false,g_mqtt_ok=false,g_ntp_ok=false;
int  g_last_alarm=0;

// ── Display ───────────────────────────────────────────────────
Arduino_DataBus *bus   = new Arduino_ESP32QSPI(45,47,21,48,40,39);
Arduino_NV3041A *panel = new Arduino_NV3041A(bus,GFX_NOT_DEFINED,0,true);
Arduino_GFX     *gfx   = new Arduino_Canvas(SCREEN_W,SCREEN_H,panel);

#define BUF_LINES 32
static lv_disp_draw_buf_t draw_buf;
// Буферы в PSRAM (ESP32-S3 имеет 8MB PSRAM)
static lv_color_t *buf1 = nullptr;
static lv_color_t *buf2 = nullptr;

void IRAM_ATTR lv_flush_cb(lv_disp_drv_t *drv,const lv_area_t *a,lv_color_t *px){
    uint32_t w=a->x2-a->x1+1,h=a->y2-a->y1+1;
    panel->startWrite();panel->setAddrWindow(a->x1,a->y1,w,h);
    panel->writePixels((uint16_t*)&px->full,w*h);
    panel->endWrite();lv_disp_flush_ready(drv);
}
void lv_touch_cb(lv_indev_drv_t *drv,lv_indev_data_t *data){
    if(touch_has_signal()&&touch_touched()){
        data->point.x=touch_last_x;data->point.y=touch_last_y;
        data->state=LV_INDEV_STATE_PRESSED;
    }else data->state=LV_INDEV_STATE_RELEASED;
}

// ═════════════════════════════════════════════════════════════
// UI helpers
// ═════════════════════════════════════════════════════════════
static lv_obj_t *tabview;
static lv_style_t st_norm,st_act;

static void styles_init(){
    lv_style_init(&st_norm);
    lv_style_set_bg_color(&st_norm,lv_color_hex(C_SURFACE));
    lv_style_set_text_color(&st_norm,lv_color_hex(C_TEXT));
    lv_style_set_border_width(&st_norm,0);lv_style_set_radius(&st_norm,8);
    lv_style_init(&st_act);
    lv_style_set_bg_color(&st_act,lv_color_hex(C_BLUE));
    lv_style_set_text_color(&st_act,lv_color_hex(C_BG));
    lv_style_set_border_width(&st_act,0);lv_style_set_radius(&st_act,8);
}

static lv_obj_t* mk_label(lv_obj_t *p,const char *txt,uint32_t col,
    const lv_font_t *fnt,lv_align_t al,int x,int y){
    lv_obj_t *l=lv_label_create(p);
    lv_label_set_text(l,txt);
    lv_obj_set_style_text_color(l,lv_color_hex(col),0);
    lv_obj_set_style_text_font(l,fnt,0);
    lv_obj_align(l,al,x,y);
    return l;
}

static lv_obj_t* mk_btn(lv_obj_t *p,const char *txt,lv_event_cb_t cb,
    void *ud,int x,int y,int w,int h,uint32_t col){
    lv_obj_t *btn=lv_btn_create(p);
    lv_obj_set_pos(btn,x,y);lv_obj_set_size(btn,w,h);
    lv_obj_set_style_bg_color(btn,lv_color_hex(col),0);
    lv_obj_set_style_radius(btn,8,0);
    if(cb) lv_obj_add_event_cb(btn,cb,LV_EVENT_CLICKED,ud);
    lv_obj_t *l=lv_label_create(btn);
    lv_label_set_text(l,txt);
    lv_obj_set_style_text_font(l,FONT14,0);
    lv_obj_center(l);
    return btn;
}

// +/- control: title + [−] [value] [+]
static lv_obj_t* mk_plusminus(lv_obj_t *p,const char *title,
    float *val,float step,float vmin,float vmax,
    lv_obj_t **out_lbl,int y,const char *unit="C")
{
    lv_obj_t *cap=lv_label_create(p);
    lv_label_set_text(cap,title);
    lv_obj_set_style_text_color(cap,lv_color_hex(C_SUBTEXT),0);
    lv_obj_set_style_text_font(cap,FONT14,0);
    lv_obj_align(cap,LV_ALIGN_TOP_LEFT,10,y);

    struct PM{float*v;float step,vmin,vmax;lv_obj_t*lbl;char unit[8];};
    PM *pm=(PM*)lv_mem_alloc(sizeof(PM));
    pm->v=val;pm->step=step;pm->vmin=vmin;pm->vmax=vmax;
    strncpy(pm->unit,unit,7);

    auto upd=[](PM*d){
        char b[20];
        if(strcmp(d->unit,"s")==0) snprintf(b,sizeof(b),"%lu s",(uint32_t)*d->v);
        else snprintf(b,sizeof(b),"%.1f %s",*d->v,d->unit);
        lv_label_set_text(d->lbl,b);
    };

    lv_obj_t *bm=lv_btn_create(p);
    lv_obj_set_size(bm,52,42);lv_obj_align(bm,LV_ALIGN_TOP_LEFT,10,y+20);
    lv_obj_set_style_bg_color(bm,lv_color_hex(C_SURFACE),0);
    lv_obj_set_style_radius(bm,8,0);
    lv_obj_t*lm=lv_label_create(bm);lv_label_set_text(lm,"-");
    lv_obj_set_style_text_font(lm,FONT20,0);lv_obj_center(lm);

    lv_obj_t *box=lv_obj_create(p);
    lv_obj_set_size(box,120,42);lv_obj_align(box,LV_ALIGN_TOP_LEFT,68,y+20);
    lv_obj_set_style_bg_color(box,lv_color_hex(C_SURFACE),0);
    lv_obj_set_style_border_width(box,0,0);lv_obj_set_style_radius(box,8,0);
    lv_obj_clear_flag(box,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *lbl=lv_label_create(box);
    char buf[20];
    if(strcmp(unit,"s")==0) snprintf(buf,sizeof(buf),"%lu s",(uint32_t)*val);
    else snprintf(buf,sizeof(buf),"%.1f %s",*val,unit);
    lv_label_set_text(lbl,buf);
    lv_obj_set_style_text_font(lbl,FONT16,0);
    lv_obj_set_style_text_color(lbl,lv_color_hex(C_BLUE),0);
    lv_obj_center(lbl);
    pm->lbl=lbl;*out_lbl=lbl;

    lv_obj_t *bp=lv_btn_create(p);
    lv_obj_set_size(bp,52,42);lv_obj_align(bp,LV_ALIGN_TOP_LEFT,194,y+20);
    lv_obj_set_style_bg_color(bp,lv_color_hex(C_SURFACE),0);
    lv_obj_set_style_radius(bp,8,0);
    lv_obj_t*lp=lv_label_create(bp);lv_label_set_text(lp,"+");
    lv_obj_set_style_text_font(lp,FONT20,0);lv_obj_center(lp);

    lv_obj_add_event_cb(bm,[](lv_event_t*e){
        if(lv_event_get_code(e)!=LV_EVENT_CLICKED)return;
        PM*d=(PM*)lv_event_get_user_data(e);
        *d->v=max(d->vmin,*d->v-d->step);
        char b[20];
        if(strcmp(d->unit,"s")==0)snprintf(b,sizeof(b),"%lu s",(uint32_t)*d->v);
        else snprintf(b,sizeof(b),"%.1f %s",*d->v,d->unit);
        lv_label_set_text(d->lbl,b);
    },LV_EVENT_CLICKED,pm);

    lv_obj_add_event_cb(bp,[](lv_event_t*e){
        if(lv_event_get_code(e)!=LV_EVENT_CLICKED)return;
        PM*d=(PM*)lv_event_get_user_data(e);
        *d->v=min(d->vmax,*d->v+d->step);
        char b[20];
        if(strcmp(d->unit,"s")==0)snprintf(b,sizeof(b),"%lu s",(uint32_t)*d->v);
        else snprintf(b,sizeof(b),"%.1f %s",*d->v,d->unit);
        lv_label_set_text(d->lbl,b);
    },LV_EVENT_CLICKED,pm);

    return lbl;
}

// ═════════════════════════════════════════════════════════════
// Tab 1 — Main
// ═════════════════════════════════════════════════════════════
static lv_obj_t *btn_mode[3],*lbl_state,*lbl_alarm_txt;
static lv_obj_t *btn_alarm_rst,*lbl_temp[3],*lbl_flame,*lbl_uart_warn;
static lv_obj_t *lbl_fuel_type;

static void cb_mode(lv_event_t*e){
    if(lv_event_get_code(e)!=LV_EVENT_CLICKED)return;
    int i=(int)(intptr_t)lv_event_get_user_data(e);
    const char*cmds[]={"MODE:STANDBY","MODE:AUTO","MODE:OFF"};
    uart_send(cmds[i]);
}
static void cb_alarm_rst(lv_event_t*e){
    if(lv_event_get_code(e)==LV_EVENT_CLICKED)uart_send("ALARM_RESET");
}

static void build_tab_main(lv_obj_t*tab){
    lv_obj_set_style_bg_color(tab,lv_color_hex(C_BG),0);
    lv_obj_clear_flag(tab,LV_OBJ_FLAG_SCROLLABLE);
    const char*mn[]={"Ожидание","Авто","Откл"};
    uint32_t mc[]={C_SURFACE,0x1E3A2F,0x3A1E1E};
    for(int i=0;i<3;i++){
        btn_mode[i]=mk_btn(tab,mn[i],cb_mode,(void*)(intptr_t)i,8+i*130,8,120,44,mc[i]);
    }
    lbl_state=mk_label(tab,"СТОП",C_YELLOW,FONT16,LV_ALIGN_TOP_RIGHT,-8,16);

    // Тип топлива
    lbl_fuel_type=mk_label(tab,"МАСЛО",C_ORANGE,FONT14,LV_ALIGN_TOP_RIGHT,-8,40);

    lbl_alarm_txt=lv_label_create(tab);
    lv_label_set_text(lbl_alarm_txt,"");
    lv_obj_set_style_text_color(lbl_alarm_txt,lv_color_hex(C_RED),0);
    lv_obj_set_style_text_font(lbl_alarm_txt,FONT16,0);
    lv_obj_align(lbl_alarm_txt,LV_ALIGN_TOP_MID,0,58);
    lv_obj_add_flag(lbl_alarm_txt,LV_OBJ_FLAG_HIDDEN);

    // Кнопка сброса аварии — скрыта пока нет аварии
    btn_alarm_rst=mk_btn(tab,"СБРОС АВАРИИ",cb_alarm_rst,nullptr,
        SCREEN_W/2-80, 80, 160, 44, C_RED);
    lv_obj_set_style_text_color(
        lv_obj_get_child(btn_alarm_rst,0),lv_color_hex(0xFFFFFF),0);
    lv_obj_add_flag(btn_alarm_rst,LV_OBJ_FLAG_HIDDEN);

    // Маленькая постоянная кнопка сброса в углу (для ручного сброса)
    lv_obj_t *btn_rst_small = mk_btn(tab,"СБР",cb_alarm_rst,nullptr,
        SCREEN_W-60, 56, 52, 30, 0x3A1E1E);
    lv_obj_set_style_text_color(
        lv_obj_get_child(btn_rst_small,0),lv_color_hex(C_RED),0);

    const char*tcap[]={"Подача","Аккумул.","Топливо"};
    uint32_t tcol[]={C_ORANGE,C_BLUE,C_GREEN};
    for(int i=0;i<3;i++){
        // Подписи
        lv_obj_t *cap=lv_label_create(tab);
        lv_label_set_text(cap,tcap[i]);
        lv_obj_set_style_text_color(cap,lv_color_hex(C_SUBTEXT),0);
        lv_obj_set_style_text_font(cap,FONT14,0);
        lv_obj_set_pos(cap,8+i*155,118);
        // Значения температур
        lbl_temp[i]=lv_label_create(tab);
        lv_label_set_text(lbl_temp[i],"--.-C");
        lv_obj_set_style_text_color(lbl_temp[i],lv_color_hex(tcol[i]),0);
        lv_obj_set_style_text_font(lbl_temp[i],FONT20,0);
        lv_obj_set_pos(lbl_temp[i],8+i*155,136);
    }
    lbl_flame=mk_label(tab,"[o] НЕТ ПЛАМЕНИ",C_SUBTEXT,FONT16,LV_ALIGN_BOTTOM_LEFT,8,-8);
    lbl_uart_warn=mk_label(tab,"[!] НЕТ СВЯЗИ",C_RED,FONT14,LV_ALIGN_BOTTOM_RIGHT,-8,-8);
    lv_obj_add_flag(lbl_uart_warn,LV_OBJ_FLAG_HIDDEN);
}

// ═════════════════════════════════════════════════════════════
// Tab 2 — Boiler settings
// ═════════════════════════════════════════════════════════════
static lv_obj_t *lbl_tset_val,*lbl_hyst_val,*lbl_alarm_val;
static float val_tset,val_hyst,val_alarm;

static void cb_save_boiler(lv_event_t*e){
    if(lv_event_get_code(e)!=LV_EVENT_CLICKED)return;
    g_settings.temp_set=val_tset; g_settings.hyst=val_hyst; g_settings.alarm_t=val_alarm;
    char cmd[64];
    snprintf(cmd,sizeof(cmd),"SET_BOILER:%.1f,%.1f,%.1f",val_tset,val_hyst,val_alarm);
    uart_send(cmd); sd_save_settings();
}
static void build_tab_boiler(lv_obj_t*tab){
    lv_obj_set_style_bg_color(tab,lv_color_hex(C_BG),0);
    lv_obj_clear_flag(tab,LV_OBJ_FLAG_SCROLLABLE);
    val_tset=g_settings.temp_set; val_hyst=g_settings.hyst; val_alarm=g_settings.alarm_t;
    mk_plusminus(tab,"Уставка теплоносит.",&val_tset, 0.5f,30.0f, 80.0f,&lbl_tset_val,  4);
    mk_plusminus(tab,"Гистерезис",         &val_hyst, 0.5f, 1.0f, 20.0f,&lbl_hyst_val, 74);
    mk_plusminus(tab,"Аварийная темп.",         &val_alarm,0.5f,70.0f,120.0f,&lbl_alarm_val,144);
    lv_obj_t*btn=mk_btn(tab,"Сохранить",cb_save_boiler,nullptr,160,210,160,38,C_GREEN);
    lv_obj_set_style_text_color(lv_obj_get_child(btn,0),lv_color_hex(C_BG),0);
}

// ═════════════════════════════════════════════════════════════
// Tab 3 — Fuel settings + type
// ═════════════════════════════════════════════════════════════
static lv_obj_t *lbl_fset_val,*lbl_fhyst_val;
static lv_obj_t *btn_oil,*btn_diesel;
static float val_fset,val_fhyst;

static void cb_fuel_type(lv_event_t*e){
    if(lv_event_get_code(e)!=LV_EVENT_CLICKED)return;
    int ft=(int)(intptr_t)lv_event_get_user_data(e);
    uart_send(ft==0?"FUEL:OIL":"FUEL:DIESEL");
}
static void cb_save_fuel(lv_event_t*e){
    if(lv_event_get_code(e)!=LV_EVENT_CLICKED)return;
    g_settings.fuel_set=val_fset; g_settings.fuel_hyst=val_fhyst;
    char cmd[48];
    snprintf(cmd,sizeof(cmd),"SET_FUEL:%.1f,%.1f",val_fset,val_fhyst);
    uart_send(cmd); sd_save_settings();
}
static void build_tab_fuel(lv_obj_t*tab){
    lv_obj_set_style_bg_color(tab,lv_color_hex(C_BG),0);
    lv_obj_clear_flag(tab,LV_OBJ_FLAG_SCROLLABLE);

    // Выбор типа топлива
    mk_label(tab,"Тип топлива:",C_SUBTEXT,FONT14,LV_ALIGN_TOP_LEFT,10,8);
    btn_oil   =mk_btn(tab,"МАСЛО",   cb_fuel_type,(void*)0,130,4,100,34,C_SURFACE);
    btn_diesel=mk_btn(tab,"ДИЗЕЛЬ",cb_fuel_type,(void*)1,240,4,100,34,C_SURFACE);

    mk_label(tab,"МАСЛО: подогрев включён",C_SUBTEXT,FONT14,LV_ALIGN_TOP_LEFT,10,46);
    mk_label(tab,"ДИЗЕЛЬ: подогрев выкл",C_SUBTEXT,FONT14,LV_ALIGN_TOP_LEFT,10,62);

    val_fset=g_settings.fuel_set; val_fhyst=g_settings.fuel_hyst;
    mk_plusminus(tab,"Уставка топлива",&val_fset,  0.5f,30.0f,90.0f,&lbl_fset_val,  84);
    mk_plusminus(tab,"Гистерезис",      &val_fhyst, 0.5f, 1.0f,20.0f,&lbl_fhyst_val,154);
    lv_obj_t*btn=mk_btn(tab,"Сохранить",cb_save_fuel,nullptr,160,210,160,38,C_GREEN);
    lv_obj_set_style_text_color(lv_obj_get_child(btn,0),lv_color_hex(C_BG),0);
}

// ═════════════════════════════════════════════════════════════
// Tab 4 — Timings
// ═════════════════════════════════════════════════════════════
static lv_obj_t *lbl_t[8];
static float val_t[8];

static void cb_save_timings(lv_event_t*e){
    if(lv_event_get_code(e)!=LV_EVENT_CLICKED)return;
    g_timings.purge_s       =(uint32_t)val_t[0];
    g_timings.pump_before_s =(uint32_t)val_t[1];
    g_timings.spark_s       =(uint32_t)val_t[2];
    g_timings.ign_timeout_s =(uint32_t)val_t[3];
    g_timings.cool_s        =(uint32_t)val_t[4];
    g_timings.fan_s         =(uint32_t)val_t[5];
    g_timings.pump_off_s    =(uint32_t)val_t[6];
    g_timings.alarm_pump_s  =(uint32_t)val_t[7];
    char cmd[100];
    snprintf(cmd,sizeof(cmd),"SET_TIMINGS:%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu",
        g_timings.purge_s, g_timings.pump_before_s,
        g_timings.spark_s, g_timings.ign_timeout_s,
        g_timings.cool_s,  g_timings.fan_s,
        g_timings.pump_off_s, g_timings.alarm_pump_s);
    uart_send(cmd);
    sd_save_settings();
}

static void build_tab_timings(lv_obj_t*tab){
    lv_obj_set_style_bg_color(tab,lv_color_hex(C_BG),0);
    lv_obj_set_style_pad_all(tab,6,0);

    val_t[0]=(float)g_timings.purge_s;
    val_t[1]=(float)g_timings.pump_before_s;
    val_t[2]=(float)g_timings.spark_s;
    val_t[3]=(float)g_timings.ign_timeout_s;
    val_t[4]=(float)g_timings.cool_s;
    val_t[5]=(float)g_timings.fan_s;
    val_t[6]=(float)g_timings.pump_off_s;
    val_t[7]=(float)g_timings.alarm_pump_s;

    const char *tn[]={"Продувка вент. (с)","Fan->Pump->Spark delay (s)",
        "Искра до топлива (с)","Таймаут розжига (с)",
        "Охлаждение вент. (с)","Выкл вентилятор (с)",
        "Выкл насос (с)","Насос авария (с)"};
    float tmn[]={10,5,1,5, 60, 60, 60, 60};
    float tmx[]={300,60,10,60,600,600,600,600};

    for(int i=0;i<8;i++)
        mk_plusminus(tab,tn[i],&val_t[i],1.0f,tmn[i],tmx[i],&lbl_t[i],i*70,"s");

    lv_obj_t*btn=mk_btn(tab,"Сохранить таймингид",cb_save_timings,nullptr,140,570,200,38,C_GREEN);
    lv_obj_set_style_text_color(lv_obj_get_child(btn,0),lv_color_hex(C_BG),0);
}

// ═════════════════════════════════════════════════════════════
// Tab 5 — Manual
// ═════════════════════════════════════════════════════════════
static lv_obj_t *btn_relay[5];
static const char *RN[]={"Вентилятор","Насос","Искра","Топливо","Подогрев"};
static const char *RC[]={"FAN","PUMP","SPARK","FUEL","HEATER"};

static void cb_relay(lv_event_t*e){
    if(lv_event_get_code(e)!=LV_EVENT_CLICKED)return;
    int i=(int)(intptr_t)lv_event_get_user_data(e);
    char cmd[24];snprintf(cmd,sizeof(cmd),"RELAY:%s",RC[i]);uart_send(cmd);
}
static void cb_alloff(lv_event_t*e){
    if(lv_event_get_code(e)!=LV_EVENT_CLICKED)return;
    uart_send("RELAY:ALLOFF");
    for(int i=0;i<5;i++)lv_obj_clear_state(btn_relay[i],LV_STATE_CHECKED);
}
static void build_tab_manual(lv_obj_t*tab){
    lv_obj_set_style_bg_color(tab,lv_color_hex(C_BG),0);
    lv_obj_clear_flag(tab,LV_OBJ_FLAG_SCROLLABLE);
    for(int i=0;i<5;i++){
        btn_relay[i]=lv_btn_create(tab);
        lv_obj_set_size(btn_relay[i],132,54);
        lv_obj_set_pos(btn_relay[i],8+(i%3)*148,8+(i/3)*66);
        lv_obj_add_style(btn_relay[i],&st_norm,0);
        lv_obj_add_style(btn_relay[i],&st_act,LV_STATE_CHECKED);
        lv_obj_add_flag(btn_relay[i],LV_OBJ_FLAG_CHECKABLE);
        lv_obj_add_event_cb(btn_relay[i],cb_relay,LV_EVENT_CLICKED,(void*)(intptr_t)i);
        lv_obj_t*l=lv_label_create(btn_relay[i]);
        lv_label_set_text(l,RN[i]);
        lv_obj_set_style_text_font(l,FONT14,0);lv_obj_center(l);
    }
    lv_obj_t*btnAll=mk_btn(tab,"ВСЁ ВЫКЛ",cb_alloff,nullptr,310,80,140,54,C_RED);
    lv_obj_set_style_text_color(lv_obj_get_child(btnAll,0),lv_color_hex(C_TEXT),0);
}

// ═════════════════════════════════════════════════════════════
// Tab 6 — Errors
// ═════════════════════════════════════════════════════════════
static lv_obj_t *lbl_sd_st,*lbl_alarms_list;

static void cb_clear(lv_event_t*e){
    if(lv_event_get_code(e)!=LV_EVENT_CLICKED)return;
    sd_clear_alarms();lv_label_set_text(lbl_alarms_list,"(пусто)");
}
static void cb_tab_changed(lv_event_t*e){
    if(lv_event_get_code(e)!=LV_EVENT_VALUE_CHANGED)return;
    if(lv_tabview_get_tab_act(tabview)==5){
        String a=sd_read_alarms();
        lv_label_set_text(lbl_alarms_list,a.length()>0?a.c_str():"(пусто)");
    }
    // При входе на вкладку таймингов — запросить актуальные
    if(lv_tabview_get_tab_act(tabview)==3) uart_send("GET_TIMINGS");
}
static void build_tab_errors(lv_obj_t*tab){
    lv_obj_set_style_bg_color(tab,lv_color_hex(C_BG),0);
    lbl_sd_st=mk_label(tab,"SD: проверка...",C_SUBTEXT,FONT14,LV_ALIGN_TOP_LEFT,8,6);
    mk_btn(tab,"Очистить",cb_clear,nullptr,330,2,120,32,C_RED);
    lbl_alarms_list=mk_label(tab,"(нет данных)",C_TEXT,FONT14,LV_ALIGN_TOP_LEFT,8,42);
    lv_label_set_long_mode(lbl_alarms_list,LV_LABEL_LONG_WRAP);
    lv_obj_set_width(lbl_alarms_list,460);
}

// ═════════════════════════════════════════════════════════════
// Build UI
// ═════════════════════════════════════════════════════════════
void build_ui(){
    styles_init();
    lv_obj_t*scr=lv_scr_act();
    lv_obj_set_style_bg_color(scr,lv_color_hex(C_BG),0);
    // Устанавливаем наш шрифт глобально для всего экрана
    lv_obj_set_style_text_font(scr, FONT14, 0);
    tabview=lv_tabview_create(scr,LV_DIR_TOP,36);
    lv_obj_set_size(tabview,SCREEN_W,SCREEN_H);
    lv_obj_set_style_bg_color(tabview,lv_color_hex(C_BG),0);
    lv_obj_t*tb=lv_tabview_get_tab_btns(tabview);
    lv_obj_set_style_bg_color(tb,lv_color_hex(C_SURFACE),0);
    lv_obj_set_style_text_color(tb,lv_color_hex(C_TEXT),0);
    lv_obj_set_style_text_color(tb,lv_color_hex(C_BLUE),LV_PART_ITEMS|LV_STATE_CHECKED);
    lv_obj_set_style_text_font(tb,FONT14,0);

    build_tab_main    (lv_tabview_add_tab(tabview,"Главная"));
    build_tab_boiler  (lv_tabview_add_tab(tabview,"Котёл"));
    build_tab_fuel    (lv_tabview_add_tab(tabview,"Топливо"));
    build_tab_timings (lv_tabview_add_tab(tabview,"Тайминги"));
    build_tab_manual  (lv_tabview_add_tab(tabview,"Ручной"));
    build_tab_errors  (lv_tabview_add_tab(tabview,"Журнал"));

    lv_obj_add_event_cb(tabview,cb_tab_changed,LV_EVENT_VALUE_CHANGED,nullptr);
}

// ═════════════════════════════════════════════════════════════
// Update UI from g_status
// ═════════════════════════════════════════════════════════════
void update_ui(){
    // Mode buttons
    uint32_t mc_act[]={C_SURFACE,0x1E3A2F,0x3A1E1E};
    for(int i=0;i<3;i++){
        bool active=(i==(int)g_status.mode);
        lv_obj_set_style_bg_color(btn_mode[i],
            lv_color_hex(active?C_BLUE:mc_act[i]),0);
        lv_obj_invalidate(btn_mode[i]);
    }
    // State
    lv_label_set_text(lbl_state,
        (g_status.state<10)?STATE_NAMES[g_status.state]:"?");
    // Fuel type
    lv_label_set_text(lbl_fuel_type,
        g_status.fuel_type==FUEL_OIL?"МАСЛО":"ДИЗЕЛЬ");
    // Fuel type buttons
    lv_obj_set_style_bg_color(btn_oil,
        lv_color_hex(g_status.fuel_type==FUEL_OIL?C_BLUE:C_SURFACE),0);
    lv_obj_set_style_bg_color(btn_diesel,
        lv_color_hex(g_status.fuel_type==FUEL_DIESEL?C_BLUE:C_SURFACE),0);
    // Alarm
    if(g_status.alarm>0){
        const char*an=(g_status.alarm<=4)?ALARM_NAMES[g_status.alarm]:"АВАРИЯ";
        char buf[48];snprintf(buf,sizeof(buf),"[!] %s",an);
        lv_label_set_text(lbl_alarm_txt,buf);
        lv_obj_clear_flag(lbl_alarm_txt,LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(btn_alarm_rst,LV_OBJ_FLAG_HIDDEN);
    }else{
        lv_obj_add_flag(lbl_alarm_txt,LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(btn_alarm_rst,LV_OBJ_FLAG_HIDDEN);
    }
    // Temps
    for(int i=0;i<3;i++){
        char tbuf[12];
        snprintf(tbuf, sizeof(tbuf), "%d.%d C",
            (int)g_status.temp[i],
            abs((int)(g_status.temp[i]*10) % 10));
        lv_label_set_text(lbl_temp[i], tbuf);
    }
    // Flame
    if(g_status.flame){
        lv_label_set_text(lbl_flame,"[~] ПЛАМЯ");
        lv_obj_set_style_text_color(lbl_flame,lv_color_hex(C_ORANGE),0);
    }else{
        lv_label_set_text(lbl_flame,"[o] НЕТ ПЛАМЕНИ");
        lv_obj_set_style_text_color(lbl_flame,lv_color_hex(C_SUBTEXT),0);
    }
    // UART warn
    if(!g_status.uart_ok)lv_obj_clear_flag(lbl_uart_warn,LV_OBJ_FLAG_HIDDEN);
    else                  lv_obj_add_flag(lbl_uart_warn,LV_OBJ_FLAG_HIDDEN);
    // Relays (manual tab)
    for(int i=0;i<5;i++){
        if(g_status.relays[i])lv_obj_add_state(btn_relay[i],LV_STATE_CHECKED);
        else                   lv_obj_clear_state(btn_relay[i],LV_STATE_CHECKED);
    }
    // SD
    if(g_sd_ok){
        lv_label_set_text(lbl_sd_st,"SD: OK");
        lv_obj_set_style_text_color(lbl_sd_st,lv_color_hex(C_GREEN),0);
    }else{
        lv_label_set_text(lbl_sd_st,"SD: НЕ НАЙДЕНА");
        lv_obj_set_style_text_color(lbl_sd_st,lv_color_hex(C_RED),0);
    }
}

// ═════════════════════════════════════════════════════════════
// Setup & Loop
// ═════════════════════════════════════════════════════════════
void setup(){
    Serial.begin(115200);
    Serial.println("[BOOT] Boiler Display v2");
    ledcSetup(LEDC_CH,LEDC_FREQ,LEDC_BITS);
    ledcAttachPin(LCD_BL,LEDC_CH);
    ledcWrite(LEDC_CH,(1<<LEDC_BITS)-1);
    gfx->begin();gfx->fillScreen(BLACK);
    touch_init(SCREEN_W,SCREEN_H,0);
    lv_init();
    // Выделяем буферы в PSRAM
    buf1 = (lv_color_t*)ps_malloc(SCREEN_W * BUF_LINES * sizeof(lv_color_t));
    buf2 = (lv_color_t*)ps_malloc(SCREEN_W * BUF_LINES * sizeof(lv_color_t));
    if (!buf1 || !buf2) {
        Serial.println("[ERROR] PSRAM alloc failed! Using DRAM fallback");
        static lv_color_t fb1[SCREEN_W * 8];
        static lv_color_t fb2[SCREEN_W * 8];
        buf1 = fb1; buf2 = fb2;
        lv_disp_draw_buf_init(&draw_buf, buf1, buf2, SCREEN_W * 8);
    } else {
        lv_disp_draw_buf_init(&draw_buf, buf1, buf2, SCREEN_W * BUF_LINES);
    }
    static lv_disp_drv_t dd;lv_disp_drv_init(&dd);
    dd.hor_res=SCREEN_W;dd.ver_res=SCREEN_H;
    dd.flush_cb=lv_flush_cb;dd.draw_buf=&draw_buf;
    lv_disp_drv_register(&dd);
    static lv_indev_drv_t id;lv_indev_drv_init(&id);
    id.type=LV_INDEV_TYPE_POINTER;id.read_cb=lv_touch_cb;
    lv_indev_drv_register(&id);
    sd_begin();sd_load_settings();
    uart_begin();
    build_ui();update_ui();

    if(wifi_needs_setup()){
        wifi_start_ap();
        while(true){wifi_loop();lv_timer_handler();delay(5);}
    }
    if(!wifi_connect_saved()){
        wifi_start_ap();
        while(true){wifi_loop();lv_timer_handler();delay(5);}
    }
    wifi_after_connect();
    api_begin();mqtt_begin();
    // Запросить таймингидисплея с котла
    uart_send("GET_TIMINGS");
    uart_send("GET_WEBPASS");
    uart_send("GET_DAMPER");
    Serial.println("[OK] Boot complete");
}

static uint32_t ui_t=0;
void loop(){
    uart_loop();wifi_loop();api_loop();
    lv_timer_handler();
    if(millis()-ui_t>=500){ui_t=millis();update_ui();}
    delay(5);
}
