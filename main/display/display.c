#include "display.h"

lv_obj_t *scr = NULL;
lv_obj_t *txt_label = NULL;
lv_obj_t *emoji_label = NULL;

LV_FONT_DECLARE(font_puhui_14_1);

void display_default_show(void);

// char *buf = heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
emotion_t emotions[21] = {
    {"😶", "neutral"},
    {"🙂", "happy"},
    {"😆", "laughing"},
    {"😂", "funny"},
    {"😔", "sad"},
    {"😠", "angry"},
    {"😭", "crying"},
    {"😍", "loving"},
    {"😳", "embarrassed"},
    {"😯", "surprised"},
    {"😱", "shocked"},
    {"🤔", "thinking"},
    {"😉", "winking"},
    {"😎", "cool"},
    {"😌", "relaxed"},
    {"🤤", "delicious"},
    {"😘", "kissy"},
    {"😏", "confident"},
    {"😴", "sleepy"},
    {"😜", "silly"},
    {"🙄", "confused"},
};

void display_init(void)
{
    bsp_lcd_init();
    bsp_lcd_pwm_init();
    display_default_show();
}

void display_default_show(void)
{
    scr = lv_scr_act();
    lvgl_port_lock(0);

    /* Label */
    txt_label = lv_label_create(scr);
    lv_obj_set_width(txt_label, LCD_H_RES);
    lv_obj_set_style_text_align(txt_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(txt_label, "hello xiaozhi");
    lv_obj_align(txt_label, LV_ALIGN_CENTER, 0, 20);
    lv_obj_set_style_text_font(txt_label, &font_puhui_14_1, 0);

    emoji_label = lv_label_create(scr);
    lv_obj_set_width(emoji_label, LCD_H_RES);
    lv_obj_set_style_text_align(emoji_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(emoji_label, "😍");
    lv_obj_align(emoji_label, LV_ALIGN_CENTER, 0, -40);
    lv_obj_set_style_text_font(emoji_label, font_emoji_64_init(), 0);

    /* Task unlock */
    lvgl_port_unlock();
}

void display_set_text(char *txt)
{
    lvgl_port_lock(0);
    lv_label_set_text(txt_label, txt);
    lvgl_port_unlock();
}

void display_set_emoji(char *emoji, char * emotion)
{
    lvgl_port_lock(0);
    for (int i = 0; i < 21; i++)
    {
        if(!strcmp(emotions[i].desc,emotion)){
            MY_LOGE("set emoji");
            lv_label_set_text(emoji_label, emotions[i].emoji);
        }
    }
    lvgl_port_unlock();
}

#if LV_USE_QRCODE && LV_BUILD_EXAMPLES
void lv_set_qrcode(char * qrcode)
{
    lv_color_t bg_color = lv_color_white();
    lv_color_t fg_color = lv_color_black();

    lv_obj_t * qr = lv_qrcode_create(lv_screen_active());
    lv_qrcode_set_size(qr, 200);
    lv_qrcode_set_dark_color(qr, fg_color);
    lv_qrcode_set_light_color(qr, bg_color);

    /*Set data*/
    lv_qrcode_update(qr, qrcode, strlen(qrcode));
    lv_obj_center(qr);

    /*Add a border with bg_color*/
    lv_obj_set_style_border_color(qr, bg_color, 0);
    lv_obj_set_style_border_width(qr, 2, 0);
}

#endif
