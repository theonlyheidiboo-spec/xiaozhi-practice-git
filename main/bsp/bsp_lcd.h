#ifndef __BSP_LCD_H__
#define __BSP_LCD_H__

#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/ledc.h"
#include "esp_lvgl_port.h"
#include "esp_lvgl_port.h"

#define PIN_NUM_BK_LIGHT    40
#define PIN_NUM_SCLK        47
#define PIN_NUM_MOSI        48
#define PIN_NUM_MISO        18
#define LCD_H_RES           240
#define LCD_V_RES           320
#define LCD_DRAW_BUFF_HEIGHT (10)
#define PIN_NUM_LCD_DC      45
#define PIN_NUM_LCD_CS      21

#define LCD_PIXEL_CLOCK_HZ     (40 * 1000 * 1000)
#define LCD_CMD_BITS           8
#define LCD_PARAM_BITS         8
#define PIN_NUM_LCD_RST        16

#define LCD_BK_LIGHT_ON_LEVEL  1
#define LCD_BK_LIGHT_OFF_LEVEL !LCD_BK_LIGHT_ON_LEVEL

#define LEDC_MODE               LEDC_LOW_SPEED_MODE
#define LEDC_CHANNEL            LEDC_CHANNEL_0
#define LEDC_TIMER              LEDC_TIMER_0
#define LEDC_OUTPUT_IO          PIN_NUM_BK_LIGHT // Define the output GPIO
#define LEDC_DUTY               (8192) // Set duty to 50%. (2 ** 13) * 50% = 4096
#define LEDC_FREQUENCY          (4000) // Frequency in Hertz. Set frequency at 4 kHz
#define LEDC_DUTY_RES           LEDC_TIMER_13_BIT
#define BSP_DISPLAY_ST7789_SPI_PORT (1)

#define LCD_DRAW_BUFF_DOUBLE    (1)

void bsp_lcd_init(void);
void bsp_lcd_pwm_init(void);
void bsp_lcd_set_bright(int bright);

#endif /* __BSP_LCD_H__ */