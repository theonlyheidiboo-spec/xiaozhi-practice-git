#ifndef __MY_AUDIO_DECODE_H__
#define __MY_AUDIO_DECODE_H__

#include "esp_audio_dec_default.h"
#include "esp_audio_dec.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/ringbuf.h"
#include "common_config.h"
#include "bsp_sound.h"

void my_audio_decode_init(void);
void my_audio_decode_start(void);

#endif /* __MY_AUDIO_DECODE_H__ */