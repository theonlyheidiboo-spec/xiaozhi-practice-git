#ifndef __BSP_WS2812_H__
#define __BSP_WS2812_H__

#include "led_strip.h"
#include "esp_log.h"
#include "led_strip_interface.h"

#define LED_STRIP_GPIO_PIN 46
#define LED_STRIP_LED_COUNT 2
#define LED_STRIP_RMT_RES_HZ  (10 * 1000 * 1000)
#define LED_STRIP_MEMORY_BLOCK_WORDS 0

void bsp_ws2812_init(void);

void bsp_ws2812_on(uint8_t color[]);

void bsp_ws2812_off(void);

void bsp_ws2812_set_bright(uint8_t color[], int bright);

// void bsp_ws2812_pwm_init(void);

// void bsp_ws2812_set_bright(int bright);

#endif /* __BSP_WS2812_H__ */

