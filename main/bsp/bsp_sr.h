#ifndef __BSP_SR_H__
#define __BSP_SR_H__

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/ringbuf.h"

#include "esp_afe_config.h"
#include "esp_afe_sr_iface.h"
#include "esp_afe_aec.h"
#include "esp_afe_sr_models.h"
#include "esp_heap_caps.h"

#include "model_path.h"
#include "common_config.h"
#include "bsp_sound.h"

void bsp_sr_init(void);

void bsp_sr_start(void (*detectcb)(void), void (*wkupcb)(void));

#endif /* __BSP_SR_H__ */