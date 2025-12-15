#include "my_audio_decode.h"

esp_audio_dec_handle_t     audio_decoder;

void my_audio_decode_init(void){
    //1. 注册组件
    esp_opus_dec_register();

    //2. opus配置
    esp_opus_dec_cfg_t opus_cfg = {
        .sample_rate = 16000,
        .channel = 1,
        .frame_duration = ESP_OPUS_DEC_FRAME_DURATION_60_MS,
    };
    esp_audio_dec_cfg_t dec_cfg = {
        .type = ESP_AUDIO_TYPE_OPUS,
        .cfg = &opus_cfg,
        .cfg_sz = sizeof(opus_cfg),
    };

    //3. open decoder
    esp_audio_dec_open(&dec_cfg, &audio_decoder);
}

void my_audio_decode_func(void*);
void my_audio_decode_start(void){
    //创建decode的inbuffer
    my_decode.in_buffer = xRingbufferCreateWithCaps(16 * 1024, RINGBUF_TYPE_NOSPLIT, MALLOC_CAP_SPIRAM);
    //创建解码任务
    xTaskCreatePinnedToCoreWithCaps(my_audio_decode_func, "decode", 32 * 1024, NULL, 5, NULL, 0, MALLOC_CAP_SPIRAM);
}

void my_audio_decode_func(void*){
    MY_LOGE("decoder task...........");
    //data: 解码后的数据--PCM格式
    esp_audio_dec_out_frame_t out_frame = {
        .buffer = (uint8_t *)heap_caps_malloc(32 * 1024, MALLOC_CAP_SPIRAM),
        .len = 32 * 1024,
    };

    //待解码的数据，接收外部传来的数据，如测试时，是麦克风编码后的数据
    esp_audio_dec_in_raw_t raw = {
    };

    while (1)
    {
        raw.buffer = xRingbufferReceive(my_decode.in_buffer, &raw.len, portMAX_DELAY);
        //更新raw_buff_tmp
        uint8_t *  raw_buff_tmp = raw.buffer;
        while (raw.len > 0)
        {
            esp_audio_dec_process(audio_decoder, &raw, &out_frame);
            raw.len -= raw.consumed;
            raw.buffer += raw.consumed;
            bsp_es8311_play(out_frame.buffer, out_frame.decoded_size);
        }
        vRingbufferReturnItem(my_decode.in_buffer, raw_buff_tmp);
    }
    free(out_frame.buffer);
    vTaskDelete(NULL);
}
