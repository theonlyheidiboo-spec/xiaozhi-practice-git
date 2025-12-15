#include "bsp_ws2812.h"

static const char *TAG = "ws2812";
led_strip_handle_t led_strip;

led_strip_handle_t configure_led(void)
{
    // LED strip general initialization, according to your led board design
    led_strip_config_t strip_config = {
        .strip_gpio_num = LED_STRIP_GPIO_PIN,                        // The GPIO that connected to the LED strip's data line
        .max_leds = LED_STRIP_LED_COUNT,                             // The number of LEDs in the strip,
        .led_model = LED_MODEL_WS2812,                               // LED strip model
        .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_RGB, // The color order of the strip: GRB
        .flags = {
            .invert_out = false, // don't invert the output signal
        }};

    // LED strip backend configuration: RMT
    led_strip_rmt_config_t rmt_config = {
        .clk_src = RMT_CLK_SRC_DEFAULT,                    // different clock source can lead to different power consumption
        .resolution_hz = LED_STRIP_RMT_RES_HZ,             // RMT counter clock frequency
        .mem_block_symbols = LED_STRIP_MEMORY_BLOCK_WORDS, // the memory block size used by the RMT channel
        .flags = {
            .with_dma = 0, // Using DMA can improve performance when driving more LEDs
        }};

    // LED Strip object handle
    led_strip_handle_t led_strip;
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &led_strip));
    ESP_LOGI(TAG, "Created LED strip object with RMT backend");
    return led_strip;
}

// void bsp_ws2812_pwm_init(void)
// {
//     ledc_timer_config_t ledc_timer = {
//         .speed_mode = LEDC_LOW_SPEED_MODE,
//         .duty_resolution = LEDC_TIMER_13_BIT,
//         .timer_num = LEDC_TIMER_1,
//         .freq_hz = 4000, // Set output frequency at 4 kHz
//         .clk_cfg = LEDC_AUTO_CLK};
//     ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));

//     // Prepare and then apply the LEDC PWM channel configuration
//     ledc_channel_config_t ledc_channel = {
//         .speed_mode = LEDC_LOW_SPEED_MODE,
//         .channel = LEDC_CHANNEL_1,
//         .timer_sel = LEDC_TIMER_1,
//         .intr_type = LEDC_INTR_DISABLE,
//         .gpio_num = LED_STRIP_GPIO_PIN,
//         .duty = 0, // Set duty to 0%
//         .hpoint = 0};

//     ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel));

//     ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, (uint32_t)(0.5 * (8192)));
//     ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1);
// }

void bsp_ws2812_init(void)
{
    led_strip = configure_led();
}

void bsp_ws2812_on(uint8_t color[])
{
    for (int i = 0; i < LED_STRIP_LED_COUNT; i++)
    {
        ESP_ERROR_CHECK(led_strip_set_pixel(led_strip, i, color[0], color[1], color[2]));
    }

    ESP_ERROR_CHECK(led_strip_refresh(led_strip));
}

void bsp_ws2812_set_bright(uint8_t color[], int bright)
{
    for (int i = 0; i < LED_STRIP_LED_COUNT; i++)
    {
        ESP_ERROR_CHECK(led_strip_set_pixel(led_strip, i, (uint8_t)(bright * 0.01 * color[0]), (uint8_t)(bright * 0.01 * color[1]), (uint8_t)(bright * 0.01 * color[2])));
    }

    ESP_ERROR_CHECK(led_strip_refresh(led_strip));
}

void bsp_ws2812_off(void)
{
    ESP_ERROR_CHECK(led_strip_clear(led_strip));
}
