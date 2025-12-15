#include "my_audio_encode.h"

esp_audio_enc_handle_t encoder = NULL;

void my_audio_encode_func(void);

void my_sudio_encode_init(void)
{
    // 注册opus编码
    // esp_opus_enc_register();

    esp_opus_enc_config_t cfg = {
        .sample_rate = 16000,
        .channel = 1,
        .bits_per_sample = 16, // 采样深度
        .bitrate = 30000,
        .application_mode = ESP_OPUS_ENC_APPLICATION_AUDIO,
        .frame_duration = ESP_OPUS_ENC_FRAME_DURATION_60_MS,
        .complexity = 5,
        .enable_fec = false,
        .enable_dtx = false,
        .enable_vbr = false,
    };

    // Open encoder
    esp_opus_enc_open(&cfg, sizeof(esp_opus_enc_config_t), &encoder);
}

void my_sudio_encode_start(void)
{
    // 创建编码ringbuff
    my_encode.out_buffer = xRingbufferCreateWithCaps(16 * 1024, RINGBUF_TYPE_NOSPLIT, MALLOC_CAP_SPIRAM);
    // 生成解码任务
    xTaskCreatePinnedToCoreWithCaps(my_audio_encode_func, "encode", 32 * 1024, NULL, 5, NULL, 1, MALLOC_CAP_SPIRAM);
}

/**xRingbufferReceiveUpTo：
 * 1. 每次拿到的数据不一定是全部数据，所以要循环拿数据
 * 2. ****A call to vRingbufferReturnItem() is required after this to free up the data retrieved.
 *        Byte buffers do not allow multiple retrievals before returning an item
 *        综上两句话：每次xRingbufferReceiveUpTo，都要vRingbufferReturnItem，不能连续多次xRingbufferReceiveUpTo中间没有vRingbufferReturnItem
 * 3. ****This function should only be called on byte buffers
 *        接收的ringbuff必须是字节缓冲区类型
 * 4. ****Two calls to RingbufferReceiveUpTo() are required if the bytes wrap around the end of the ring buffer.
 *        结合第一条，每次拿到的不一定是全部数据，因为这里说明，如果ringbuff读到最后还没有读完，需要wrap到开头，那么不会在同一次读取中把剩下的读取，只有在第二次的时候才读取
 * 5. vRingbufferReturnItem() 不会把指针置成 NULL, 必须在函数结束之前，把需要的数据copy出去，而不是return！！！
 */
void copy_from_ringbuff(uint8_t * data,  int max_size)
{
    /**
     * 1. real_size要每次循环清空
     * 2. buffer必须每次循环的时候前面要写类型，因为每次循环结束后，buffer这个指针会悬空，因为vRingbufferReturnItem后会做一个逻辑上的“归还”
     * 3. vRingbufferReturnItem并没有做动态内存的分配或释放，
     * 4. Ringbuffer 的所有数据缓冲区是在创建时一次性分配好的：
     *    xRingbufferCreate(size, RINGBUF_TYPE_BYTEBUF);
     *    这里的 size 就是它的整个内存池，它内部用 pvPortMalloc() 在创建时分配一次。
     *    之后的各种操作函数，都只是在这块已经分配好的内存里移动读写指针，不会再分配新的内存。
     */
    while (max_size > 0)
    {
        size_t real_size = 0;
        void * buffer = xRingbufferReceiveUpTo(my_sr.sr_ring_buff, &real_size, portMAX_DELAY, max_size);
        memcpy(data, buffer, real_size);
        max_size -= real_size;
        data += real_size;
        vRingbufferReturnItem(my_sr.sr_ring_buff, buffer);
    }
}

void my_audio_encode_func(void)
{
    int in_size = 0, out_size = 0;
    // 分配缓冲
    esp_opus_enc_get_frame_size(encoder, &in_size, &out_size);
    uint8_t *in_buffer = (uint8_t *)heap_caps_malloc(in_size, MALLOC_CAP_SPIRAM);
    uint8_t *out_buffer = (uint8_t *)heap_caps_malloc(out_size, MALLOC_CAP_SPIRAM);

    esp_audio_enc_in_frame_t in_frame = {
        .buffer = in_buffer,
        .len = in_size};
    esp_audio_enc_out_frame_t out_frame = {
        .buffer = out_buffer,
        .len = out_size};

    // 输出打印 in_size 和 out_size
    printf("in_size: %d, out_size: %d\n", in_size, out_size);

    while (1)
    {
        copy_from_ringbuff(in_buffer, in_size);
        esp_opus_enc_process(encoder, &in_frame, &out_frame);
        xRingbufferSend(my_encode.out_buffer, out_frame.buffer, out_frame.encoded_bytes, 0);
        // printf("%d %lu\r\n",out_size, out_frame.encoded_bytes);
    }

    free(in_buffer);
    free(out_buffer);
    vTaskDelete(NULL);
}
