#include <stdio.h>
#include "bsp_sound.h"
#include "bsp_wifi.h"
#include "ota.h"
#include "bsp_sr.h"
#include "my_audio_encode.h"
#include "my_audio_decode.h"
#include "network_ws.h"
#include "bsp_lcd.h"
#include "display.h"
#include "bsp_ws2812.h"

uint8_t black[3] = {0, 0, 0};
uint8_t white[3] = {255, 255, 255};
uint8_t red[3] = {0, 255, 0};
uint8_t green[3] = {255, 0, 0};
uint8_t blue[3] = {0, 0, 255};
uint8_t cyan[3] = {255, 0, 255};   /* 青色 */
uint8_t purple[3] = {0, 255, 255}; /* 紫色 */

char last_color[10] = "white";

typedef enum
{
    APP_STATE_IDLE = 0,
    APP_STATE_CONNECTING,
    APP_STATE_CONNECTED,
    APP_STATE_LISTENING,
    APP_STATE_SPEAKING,
} app_ws_status;

typedef struct
{
    app_ws_status ws_status;
} app_ws_t;

app_ws_t app_ws = {.ws_status = APP_STATE_IDLE};

const char *wkup_word = "用\"你好,小智\"唤醒我";

/*******************************回调实现********************************/
void network_recv_hello_cb(void)
{
    xEventGroupSetBits(event_wait_hello, WS_WATI_HELLO_BIT);
}

void network_play_xiaozhi_cb(char *data, int size)
{
    xRingbufferSend(my_decode.in_buffer, data, size, portMAX_DELAY);
}

void network_recv_tts_cb(char *state, char *txt)
{
    MY_LOGE("text: %s", txt);
    if (!strcmp(state, "sentence_start"))
    {
        display_set_text(txt);
        printf("state = %s\r\n", state);
        app_ws.ws_status = APP_STATE_SPEAKING;
    }
    else if (!strcmp(state, "sentence_end"))
    {
        printf("state = %s\r\n", state);
        app_ws.ws_status = APP_STATE_IDLE;
    }
}

void network_recv_llm_cb(char *txt, char *emotion)
{
    display_set_emoji(txt, emotion);
    MY_LOGE("llm: txt:%s, emotion:%s", txt, emotion);
}

void network_recv_stt_cb(char *txt)
{
    MY_LOGE("stt: txt:%s", txt);
}

void network_close_wkup_cb(void)
{
    my_sr.is_wakenup = false;
}

void network_set_mute(bool is_mute)
{
    bsp_es8311_set_mute(is_mute);
}

void network_set_volume(int volume)
{
    bsp_es8311_set_volume(volume);
}

void network_set_bright(int bright)
{
    bsp_lcd_set_bright(bright);
}

void network_open_led(bool is_open)
{
    if (is_open)
    {
        bsp_ws2812_on(white);
    }
    else
    {
        bsp_ws2812_off();
    }

    strcpy(last_color, "white");
}

void network_set_led_color(char *color)
{
    if (!strcmp(color, "red"))
    {
        bsp_ws2812_on(red);
    }else if(!strcmp(color, "green")){
        bsp_ws2812_on(green);
    }else if(!strcmp(color, "purple")){
        bsp_ws2812_on(purple);
    }else if(!strcmp(color, "cyan")){
        bsp_ws2812_on(cyan);
    }else if(!strcmp(color, "blue")){
        bsp_ws2812_on(blue);
    }else if(!strcmp(color, "white")){
        bsp_ws2812_on(white);
    }

    // memset(last_color, 0, strlen(last_color));
    strcpy(last_color, color);
}

void network_set_led_bright(int bright){
    MY_LOGE("last led: %s", last_color);
    if (!strcmp(last_color, "red"))
    {
        MY_LOGE("red led birhgt: %d", bright);
        bsp_ws2812_set_bright(red,bright);
    }else if(!strcmp(last_color, "green")){
        bsp_ws2812_set_bright(green,bright);
    }else if(!strcmp(last_color, "purple")){
        bsp_ws2812_set_bright(purple,bright);
    }else if(!strcmp(last_color, "cyan")){
        bsp_ws2812_set_bright(cyan,bright);
    }else if(!strcmp(last_color, "blue")){
        bsp_ws2812_set_bright(blue,bright);
    }else if(!strcmp(last_color, "white")){
        bsp_ws2812_set_bright(white,bright);
    }
}

/******************************************************************************* */
void app_send_bin_func(void)
{
    while (1)
    {
        size_t bin_size = 0;
        void *bin = xRingbufferReceive(my_encode.out_buffer, &bin_size, portMAX_DELAY);
        if (app_ws.ws_status == APP_STATE_LISTENING)
        {
            // MY_LOGE("app status listening???");
            network_ws_send_binary(bin, bin_size);
        }
        vRingbufferReturnItem(my_encode.out_buffer, bin);
    }
}

// 开始说话：监听
void sr_detect(vad_state_t status)
{
    MY_LOGI("%s", status == VAD_SPEECH ? "speak" : "silence");
    printf("app ws status: %d\r\n", app_ws.ws_status);
    if (app_ws.ws_status != APP_STATE_SPEAKING && status == VAD_SPEECH)
    {
        MY_LOGE("listening START");
        // 发送开始监听
        network_ws_start_listen();
        app_ws.ws_status = APP_STATE_LISTENING;
    }
    else if (app_ws.ws_status == APP_STATE_LISTENING && status == VAD_SILENCE)
    {
        MY_LOGE("listening STOP");
        // 发送结束监听
        network_ws_stop_listen();
        app_ws.ws_status = APP_STATE_IDLE;
    }
}

// 本地唤醒之后，再连接ws服务器
void sr_wkup(void)
{
    MY_LOGI("wake up");

    while (app_ws.ws_status != APP_STATE_LISTENING)
    {
        switch (app_ws.ws_status)
        {
        case APP_STATE_IDLE:
            printf("start network\r\n");
            if (!my_ws.is_ws_connected)
            {
                network_ws_start();
                app_ws.ws_status = APP_STATE_CONNECTING;
            }
            else
            {
                app_ws.ws_status = APP_STATE_LISTENING;
            }
            break;
        case APP_STATE_CONNECTING:
            printf("network connecting...\r\n");
            xEventGroupWaitBits(connected_event, WS_CONNECTED_BIT, pdTRUE, pdTRUE, portMAX_DELAY);
            app_ws.ws_status = APP_STATE_CONNECTED;
            break;
        case APP_STATE_CONNECTED:
            printf("network connected...\r\n");
            netwrok_ws_send_hello();
            xEventGroupWaitBits(event_wait_hello, WS_WATI_HELLO_BIT, pdTRUE, pdTRUE, portMAX_DELAY);
            app_ws.ws_status = APP_STATE_LISTENING;
            break;
        case APP_STATE_SPEAKING:
            MY_LOGE("abort speaking");
            network_ws_abort_speaking();
            app_ws.ws_status = APP_STATE_IDLE;
            break;
        default:
            break;
        }
    }

    // 发送唤醒词
    network_ws_send_wkupword();
    MY_LOGE("waking up!!!");
    app_ws.ws_status = APP_STATE_IDLE;
}

void wifi_succ(void)
{
    ota_check();
    bsp_sr_init();
    my_sudio_encode_init();
    bsp_sr_start(sr_detect, sr_wkup);
    my_sudio_encode_start();

    my_audio_decode_init();
    my_audio_decode_start();

    // 开启发送音频数据任务
    xTaskCreate(app_send_bin_func, "bin", 4 * 1024, NULL, 5, NULL);

    // 初始化完成，提示唤醒词唤醒
    display_set_text(wkup_word);
}

void app_main(void)
{
    bsp_sound_init();
    display_init();
    bsp_ws2812_init();
    // bsp_ws2812_pwm_init();
    bsp_ws2812_off();
    bsp_wifi_init(wifi_succ);
    bsp_wifi_start();

    network_ws_init();
    netwrok_ws_register_hello(network_recv_hello_cb);
    netwrok_ws_register_play(network_play_xiaozhi_cb);
    netwrok_ws_register_tts(network_recv_tts_cb);
    netwrok_ws_register_llm(network_recv_llm_cb);
    netwrok_ws_register_stt(network_recv_stt_cb);
    netwrok_ws_register_close_wkup(network_close_wkup_cb);
    netwrok_ws_register_set_mute(network_set_mute);
    netwrok_ws_register_set_volume(network_set_volume);
    netwrok_ws_register_set_bright(network_set_bright);
    netwrok_ws_register_open_led(network_open_led);
    netwrok_ws_register_set_led_color(network_set_led_color);
    netwrok_ws_register_set_led_bright(network_set_led_bright);
}

/*
void codec_test_task(void *args);
void codec_test_task(void *args){
    MY_LOGE("test task.........");

    size_t recv_size = 0;
    while (1)
    {
        //接收解码后的数据
        void * recv = xRingbufferReceive(my_encode.out_buffer, &recv_size, portMAX_DELAY);
        if(recv && recv_size > 0){
            xRingbufferSend(my_decode.in_buffer, recv, recv_size, portMAX_DELAY);
            vRingbufferReturnItem(my_encode.out_buffer, recv);
        }
    }

}
*/

/**
 * this place is for first commit example
 * this place is the second change
 * this place is for github sss
 * one more try
 * this is the new branch feat-Rising
 * this is newb test
 */
