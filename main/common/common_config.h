#ifndef __COMMON_CONFIG_H__
#define __COMMON_CONFIG_H__

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/ringbuf.h"
#include "esp_afe_config.h"
#include "freertos/event_groups.h"
#include "esp_event.h"

typedef struct
{
    RingbufHandle_t sr_ring_buff;
    vad_state_t speak_status;
    bool is_wakenup;
    bool is_running;

    void (*detect)(vad_state_t);
    void (*wkup)(void);
} sr_t;

typedef struct
{
    // RingbufHandle_t in_buffer;
    RingbufHandle_t out_buffer;
}encode_t;

typedef struct
{
    RingbufHandle_t in_buffer;
    // RingbufHandle_t out_buffer;
}decode_t;

extern sr_t my_sr;
extern encode_t my_encode;
extern decode_t my_decode;

#endif /* __COMMON_CONFIG_H__ */