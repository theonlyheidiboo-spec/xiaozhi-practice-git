#include "bsp_sound.h"

i2c_master_bus_handle_t i2c_bus_handle;
i2s_chan_handle_t i2s_rx_handle;
i2s_chan_handle_t i2s_tx_handle;
audio_codec_i2s_cfg_t i2s_cfg;
audio_codec_i2c_cfg_t i2c_cfg;
es8311_codec_cfg_t es8311_cfg;
audio_codec_ctrl_if_t *out_ctrl_if;
audio_codec_data_if_t *data_if;
audio_codec_gpio_if_t *gpio_if;
audio_codec_if_t *out_codec_if;
esp_codec_dev_cfg_t dev_cfg;
esp_codec_dev_handle_t codec_dev;
static int default_volume = 60;

static void bsp_i2c_init(void)
{
    i2c_master_bus_config_t i2c_bus_config = {0};
    i2c_bus_config.clk_source = I2C_CLK_SRC_DEFAULT;
    i2c_bus_config.i2c_port = I2C_NUM_0;
    i2c_bus_config.scl_io_num = I2C_SCL_PIN;
    i2c_bus_config.sda_io_num = I2C_SDA_PIN;
    i2c_bus_config.glitch_ignore_cnt = 7;               // 滤波
    i2c_bus_config.flags.enable_internal_pullup = true; // 内部上拉
    i2c_new_master_bus(&i2c_bus_config, &i2c_bus_handle);
}

static void bsp_i2s_init(void)
{
    // 通道设置
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan_cfg.auto_clear = true;
    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(16000),                            // I2S 外设硬件采样率
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(16, I2S_SLOT_MODE_MONO), // 单通道
        .gpio_cfg = {
            .mclk = I2S_MCK_PIN,
            .bclk = I2S_BCK_PIN,
            .ws = I2S_WS_PIN,
            .dout = I2S_DOUT_PIN,
            .din = I2S_DIN_PIN,
        },
    };
    std_cfg.clk_cfg.clk_src = I2S_CLK_SRC_DEFAULT;

    // 创建通道
    int ret = i2s_new_channel(&chan_cfg,
                              &i2s_tx_handle,
                              &i2s_rx_handle);

    // 初始化标准模式: 发送通道和接收通道
    i2s_channel_init_std_mode(i2s_tx_handle, &std_cfg);
    i2s_channel_init_std_mode(i2s_rx_handle, &std_cfg);

    // 通道使能
    i2s_channel_enable(i2s_tx_handle);
    i2s_channel_enable(i2s_rx_handle);
}

// 为编码器设备实现  控制接口,数据接口,GPIO接口
static void bsp_i2s_if(void)
{
    // 告诉 audio codec 使用哪个 I2S 通道来收/发音频数据
    i2s_cfg.rx_handle = i2s_rx_handle;
    i2s_cfg.tx_handle = i2s_tx_handle;

    // 负责音频数据传输的接口，创建“数据接口”（data_if）对象
    data_if = audio_codec_new_i2s_data(&i2s_cfg);

    // ES8311的默认设备地址
    i2c_cfg.addr = ES8311_CODEC_DEFAULT_ADDR;
    i2c_cfg.bus_handle = i2c_bus_handle;
    i2c_cfg.port = I2C_NUM_0;

    // 负责i2c控制寄存器，ES8311 的音量、增益、ADC/DAC 启停等 全部靠 I2C 寄存器配置
    out_ctrl_if = audio_codec_new_i2c_ctrl(&i2c_cfg);

    // 创建可选 GPIO 控制接口（用于复位脚、PA使能脚）
    gpio_if = audio_codec_new_gpio();
}

// 基于上一步的控制接口配置音频模组es8311
static void bsp_es8311_init(void)
{
    // 编码与解码的模式： 同时ADC 和 DAC
    es8311_cfg.codec_mode = ESP_CODEC_DEV_WORK_MODE_BOTH;
    es8311_cfg.ctrl_if = out_ctrl_if;
    es8311_cfg.gpio_if = gpio_if;
    es8311_cfg.pa_pin = ES8311_PA_PIN;
    // 开启es8311的主时钟
    es8311_cfg.use_mclk = true;

    // 创建新的编码解码接口
    out_codec_if = es8311_codec_new(&es8311_cfg);

    // es8311_codec_new 获取到的接口实现
    dev_cfg.codec_if = out_codec_if;
    // audio_codec_new_i2s_data 获取到的数据接口实现
    dev_cfg.data_if = data_if;
    // 设备同时支持录制和播放
    dev_cfg.dev_type = ESP_CODEC_DEV_TYPE_IN_OUT;

    codec_dev = esp_codec_dev_new(&dev_cfg);

    // 启动设备
    esp_codec_dev_sample_info_t fs = {
        .sample_rate = 16000, // 设置 音频数据格式 和 Codec 工作采样率
        .channel = 1,         // 1：单通道，2：立体声
        .bits_per_sample = 16,
    };
    esp_codec_dev_open(codec_dev, &fs);

    // 设置播放音量
    esp_codec_dev_set_out_vol(codec_dev, default_volume);
    // 设置增益
    esp_codec_dev_set_in_gain(codec_dev, 10.0);
}

// 播放操作
esp_err_t bsp_es8311_play(uint8_t data[], int size)
{
    esp_err_t ret = 0;
    if (codec_dev && data && size > 0)
    {
        ret = esp_codec_dev_write(codec_dev, data, size);
        if (ret != ESP_CODEC_DEV_INVALID_ARG && ret != ESP_CODEC_DEV_WRONG_STATE && ret != ESP_CODEC_DEV_NOT_SUPPORT)
        {
            return ESP_OK;
        }
        else
        {
            return ESP_FAIL;
        }
    }
    else
    {
        return ESP_FAIL;
    }
}

// 录制操作
esp_err_t bsp_es88311_record(uint8_t data[], int size)
{
    esp_err_t ret = 0;
    if (codec_dev && data && size > 0)
    {
        // 接收音频数据
        ret = esp_codec_dev_read(codec_dev, data, size);

        if (ret != ESP_CODEC_DEV_INVALID_ARG && ret != ESP_CODEC_DEV_WRONG_STATE && ret != ESP_CODEC_DEV_NOT_SUPPORT)
        {
            return ESP_OK;
        }
        else
        {
            return ESP_FAIL;
        }
    }
    else
    {    
        return ESP_FAIL;
    }
}

void bsp_es8311_set_mute(bool is_mute){
    if (is_mute)
    {
        esp_codec_dev_set_out_vol(codec_dev, 0);
    }else
    {
        esp_codec_dev_set_out_vol(codec_dev, default_volume);
    }

}

void bsp_es8311_set_volume(int volume){
    esp_codec_dev_set_out_vol(codec_dev, volume);
}

void bsp_sound_init(void)
{
    // i2c初始化：用于控制音频模块
    bsp_i2c_init();
    // i2s初始化：用于传递音频数据
    bsp_i2s_init();
    // 配置接口
    bsp_i2s_if();
    // es8311模块初始化
    bsp_es8311_init();
}
