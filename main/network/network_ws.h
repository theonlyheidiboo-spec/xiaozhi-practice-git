#ifndef __NETWORK_WS_H__
#define __NETWORK_WS_H__

#include "esp_crt_bundle.h"
#include "esp_websocket_client.h"
#include <cJSON.h>
#include "ota.h"
#include "common_config.h"
#include "iot.h"
#include "bsp_lcd.h"

#define WS_CONNECTED_BIT  (1 << 0)
#define WS_WATI_HELLO_BIT  (1 << 0)

typedef struct {
    bool is_ws_connected;
    void (* hello_cb)(void);
    void (* tts_cb)(char *, char *);
    void (* stt_cb)(char *);
    void (* play_cb)(char *, int );
    void (* llm_cb)(char *, char *);
    void (* close_wkup_cb)(void);
    void (* set_mute_cb)(bool);
    void (* set_volume_cb)(int);
    void (* set_bright_cb)(int);
    void (* open_led_cb)(bool);
    void (* set_led_color)(char *);
    void (* set_led_bright)(int);
}my_ws_t;

void network_ws_init(void);
void network_ws_start(void);
void netwrok_ws_send_hello(void);

void netwrok_ws_register_hello(void (*cb)(void));
void netwrok_ws_register_play(void (*cb)(char * , int ));
void netwrok_ws_register_tts(void (*cb)(char *, char *));
void netwrok_ws_register_stt(void (*cb)(char *));
void netwrok_ws_register_llm(void (*cb)(char *, char *));
void netwrok_ws_register_close_wkup(void (*cb)(char *));
void netwrok_ws_register_set_mute(void (*cb)(bool));
void netwrok_ws_register_set_volume(void (*cb)(int));
void netwrok_ws_register_set_bright(void (*cb)(int));
void netwrok_ws_register_open_led(void (*cb)(bool));
void netwrok_ws_register_set_led_color(void (*cb)(char *));
void netwrok_ws_register_set_led_bright(void (*cb)(int));

void network_ws_start_listen(void);
void network_ws_stop_listen(void);
void network_ws_abort_speaking(void);
void network_ws_send_wkupword(void);
void network_ws_send_binary(char * data ,size_t len);

extern EventGroupHandle_t connected_event;
extern EventGroupHandle_t event_wait_hello;
extern my_ws_t my_ws;

#endif /* __NETWORK_WS_H__ */