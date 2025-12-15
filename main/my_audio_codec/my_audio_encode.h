#ifndef __MY_AUDIO_ENCODE_H__
#define __MY_AUDIO_ENCODE_H__

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/ringbuf.h"

#include "esp_audio_enc_default.h"
#include "esp_audio_enc_reg.h"
#include "esp_audio_enc.h"

#include "esp_core_dump.h"
#include "bsp_sr.h"
#include "common_config.h"

void my_sudio_encode_start(void);

void my_sudio_encode_init(void);

#endif /* __MY_AUDIO_ENCODE_H__ */