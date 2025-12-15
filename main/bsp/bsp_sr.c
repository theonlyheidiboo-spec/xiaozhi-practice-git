#include "bsp_sr.h"

esp_afe_sr_iface_t *afe_handle;
esp_afe_sr_data_t *afe_data;
afe_config_t *afe_config;

void sr_feed(void *args);
void sr_fetch(void *args);

void bsp_sr_init(void)
{
    srmodel_list_t *models = esp_srmodel_init("model");
    afe_config = afe_config_init("M", models, AFE_TYPE_SR, AFE_MODE_LOW_COST);
    my_sr.is_running = false;

    /***********************其他配置************************/
    // 1. 回声消除AEC(Acoustic Echo Cancellation)
    afe_config->aec_init = false;
    // 2. 语音增强，
    afe_config->se_init = false;
    // 3. 噪声处理
    afe_config->ns_init = false;
    // 4. VAD(Voice Activity Detection)
    afe_config->vad_init = true;
    afe_config->vad_mode = VAD_MODE_1;
    // 5. 唤醒相关
    afe_config->wakenet_init = true;
    afe_config->wakenet_mode = DET_MODE_95;

    // 获取句柄
    afe_handle = esp_afe_handle_from_config(afe_config);
    // 创建实例
    afe_data = afe_handle->create_from_config(afe_config);
}

/**
 * 1. 创建音频数据输入任务：feed
 * 2. 创建从sr获取处理后的数据进行下一步操作的任务：fetch
 */
void bsp_sr_start(void (*detectcb)(void), void (*wkupcb)(void))
{
    my_sr.detect = detectcb;
    my_sr.wkup = wkupcb;
    my_sr.speak_status = VAD_SILENCE;
    my_sr.is_wakenup = false;
    //这里的ringbuff必须是BYTE BUF
    my_sr.sr_ring_buff = xRingbufferCreateWithCaps(16 * 1024, RINGBUF_TYPE_BYTEBUF, MALLOC_CAP_SPIRAM);
    my_sr.is_running = true;
    xTaskCreateWithCaps(sr_feed, "feed", 4 * 1024, NULL, 5, NULL, MALLOC_CAP_SPIRAM);
    xTaskCreateWithCaps(sr_fetch, "fetch", 4 * 1024, NULL, 5, NULL, MALLOC_CAP_SPIRAM);
}

/**
 *  | AFE 版本 / 模式    | 输入采样率  | 每帧采样点数（每通道）| 每帧时长  |
    | ----------------- | -----------| ---------------     | ----- |
    | ESP-SR AFE（常用） | 16 kHz     | **480 samples**     | 30 ms |
    | 某些配置           | 16 kHz     | **256 samples**     | 16 ms |
 *  1. 16-bit = 音频每一个采样点用 2 字节表示（int16_t）
 *  2. AFE 要的是 sample 数，但你分配 buffer 时必须 sample × 2
 */
void sr_feed(void *args)
{
    // MY_LOGE("feed task.......................");
    // feed_chunksize: 每帧输入的样本数,返回的是 “采样点（samples）”，不是字节数，每一个采样点（sample）用 16 个二进制位表示
    int feed_chunksize = afe_handle->get_feed_chunksize(afe_data);
    // feed_nch：通道数，这里是单通道
    int feed_nch = afe_handle->get_feed_channel_num(afe_data);
    // feed_buff: 分配的音频数据缓冲区
    int buff_size = feed_chunksize * feed_nch * sizeof(int16_t);
    int16_t *feed_buff = (int16_t *)heap_caps_malloc(buff_size, MALLOC_CAP_SPIRAM);
    while (my_sr.is_running)
    {
        // 接收mic发来的语音并处理为pcm格式
        esp_err_t err = bsp_es88311_record((uint8_t *)feed_buff, buff_size);
        // 循环喂数据给sr
        if (err == ESP_OK)
        {
            // MY_LOGE("feed mic data");
            afe_handle->feed(afe_data, feed_buff);
        }
    }
    free(feed_buff);
    vTaskDelete(NULL);
}

/**
 * fetch到的数据放入ringbuf
 * 重点：
 * 1. 分清哪些是需要保存的数据，保存到结构体中
 * 2. xRingbufferSend 等待时间 = 0:
 *    (1). 语音识别（SR）高实时性任务
 *    (2). AFE（Audio Front-End）数据无法及时取走 → 音频丢帧
 *    (2). AFE 的 fetch 是连续流式处理, 要及时消费
 */
void sr_fetch(void *args)
{
    while (my_sr.is_running)
    {
        afe_fetch_result_t *result = afe_handle->fetch(afe_data);
        vad_state_t vad_state = result->vad_state;
        wakenet_state_t wakeup_state = result->wakeup_state;

        if (wakeup_state == WAKENET_DETECTED)
        {
            my_sr.is_wakenup = true;
            // 语音唤醒
            if (my_sr.wkup)
            {
                my_sr.wkup();
            }
        }
        
        if (my_sr.is_wakenup)
        {
            if (my_sr.speak_status != vad_state)
            {
                // 检测到人声
                if (my_sr.detect)
                {
                    my_sr.detect(vad_state);
                }
                my_sr.speak_status = vad_state;
            }
        }

        //只有检测到人声后才发送数据到ringbuff，过滤到其他声音
        if (my_sr.is_wakenup && my_sr.speak_status == VAD_SPEECH)
        {
            // if vad cache is exists, please attach the cache to the front of processed_audio to avoid data loss
            if (result->vad_cache_size > 0)
            {
                int16_t *vad_cache = result->vad_cache;
                xRingbufferSend(my_sr.sr_ring_buff, vad_cache, result->vad_cache_size, 0);
            }
    
            //ringbuff是一块内存空间，不是memcpy，内部自己会自动放到第二次的位置，不能也不需要指针偏移
            xRingbufferSend(my_sr.sr_ring_buff, result->data, result->data_size, 0);
        }
        
    }

    vTaskDelete(NULL);
}
