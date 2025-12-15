#ifndef __DISPLAY_H__
#define __DISPLAY_H__

#include "bsp_lcd.h"
#include "common_debug.h"
#include "font_emoji.h"
#include "font_puhui.h"
#include "esp_heap_caps.h"
#include "lvgl.h"
#include "lv_examples.h"

typedef struct{
    char * emoji;
    char * desc;
}emotion_t;

void display_init(void);
void display_set_text(char * txt);
void display_set_emoji(char *emoji, char * emotion);
void lv_set_qrcode(char * qrcode);

#endif /* __DISPLAY_H__ */