#ifndef __BSP_SOUND_H__
#define __BSP_SOUND_H__

#include "driver/i2s_std.h"
#include "driver/i2s_tdm.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "driver/i2c_master.h"
#include "driver/gpio.h"
#include "common_debug.h"

#define I2C_SDA_PIN     GPIO_NUM_0
#define I2C_SCL_PIN     GPIO_NUM_1
#define I2S_BCK_PIN     GPIO_NUM_2
#define I2S_MCK_PIN     GPIO_NUM_3
#define I2S_WS_PIN      GPIO_NUM_5
#define I2S_DIN_PIN     GPIO_NUM_4
#define I2S_DOUT_PIN    GPIO_NUM_6
#define ES8311_PA_PIN   GPIO_NUM_7

typedef enum{
    DOORBELL2MASTER,
    MASTER2DOORBELL,
}AUDIO_DRI;

void bsp_sound_init(void);
esp_err_t bsp_es8311_play(uint8_t data[], int size);
esp_err_t bsp_es88311_record(uint8_t data[], int size);
void bsp_es8311_set_mute(bool is_mute);
void bsp_es8311_set_volume(int volume);

#endif /* __BSP_SOUND_H__ */