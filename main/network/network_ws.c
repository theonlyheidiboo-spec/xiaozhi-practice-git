#include "network_ws.h"

const char *TAG = "network_ws";
esp_websocket_client_handle_t client;
EventGroupHandle_t connected_event;
EventGroupHandle_t event_wait_hello;
my_ws_t my_ws;

static void network_ws_send_header(void);
void netwrok_ws_send_hello(void);
void network_ws_recv_txt(char *data, int size);
void network_ws_recv_hello();
void network_ws_recv_tts(char *state, char *txt);
void network_ws_recv_llm(char *txt, char *emotion);
void network_ws_recv_stt(char *txt);

static void websocket_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    esp_websocket_event_data_t *data = (esp_websocket_event_data_t *)event_data;
    switch (event_id)
    {
    case WEBSOCKET_EVENT_BEGIN:
        ESP_LOGI(TAG, "WEBSOCKET_EVENT_BEGIN");
        my_ws.is_ws_connected = false;
        break;

    case WEBSOCKET_EVENT_CONNECTED:
        my_ws.is_ws_connected = true;
        ESP_LOGI(TAG, "WEBSOCKET_EVENT_CONNECTED");
        xEventGroupSetBits(connected_event, WS_CONNECTED_BIT);
        break;
    case WEBSOCKET_EVENT_DISCONNECTED:
        my_ws.is_ws_connected = false;
        ESP_LOGI(TAG, "WEBSOCKET_EVENT_DISCONNECTED");
        break;
    case WEBSOCKET_EVENT_DATA:
        my_ws.is_ws_connected = true;
        // ESP_LOGI(TAG, "WEBSOCKET_EVENT_DATA");
        // ESP_LOGI(TAG, "Received opcode=%d", data->op_code);
        if (data->op_code == 0x2)
        { // Opcode 0x2 indicates binary data
            // MY_LOGE("recv audio data");
            // network_ws_play(data->data_ptr, data->data_len);
            if (my_ws.play_cb)
            {
                my_ws.play_cb(data->data_ptr, data->data_len);
            }
        }
        else if (data->op_code == 0x1)
        { // 收到文本帧
            ESP_LOGW(TAG, "Received text code = %.*s", data->data_len, data->data_ptr);
            network_ws_recv_txt(data->data_ptr, data->data_len);
        }
        else if (data->op_code == 0x08 && data->data_len == 2)
        {
            ESP_LOGW(TAG, "Received closed message with code=%d", 256 * data->data_ptr[0] + data->data_ptr[1]);
        }
        else
        {
            ESP_LOGW(TAG, "Received=%.*s\n\n", data->data_len, (char *)data->data_ptr);
        }
        break;
    case WEBSOCKET_EVENT_ERROR:
        my_ws.is_ws_connected = false;
        ESP_LOGI(TAG, "WEBSOCKET_EVENT_ERROR");
        break;
    case WEBSOCKET_EVENT_FINISH:
        my_ws.is_ws_connected = false;
        // 回调，唤醒状态关闭
        if (my_ws.close_wkup_cb)
        {
            my_ws.close_wkup_cb();
        }
        ESP_LOGI(TAG, "WEBSOCKET_EVENT_FINISH");
        break;
    }
}

void network_ws_init(void)
{
    esp_websocket_client_config_t websocket_cfg = {
        .uri = my_ota.url,                          // 在首次https连接服务器时，服务器返回的ws_url
        .crt_bundle_attach = esp_crt_bundle_attach, // 校验证书，因为使用wss协议
        .reconnect_timeout_ms = 5000,               // 掉线后重连时间间隔
        .network_timeout_ms = 5000,                 // 判断网络超时的时间，避免连接或收发卡住太久
        .transport = WEBSOCKET_TRANSPORT_OVER_SSL,  // wss必须使用SSL
        .buffer_size = 1 * 1024,                    // WebSocket 内部接收缓冲区大小 1KB
    };
    client = esp_websocket_client_init(&websocket_cfg);

    connected_event = xEventGroupCreate();
    event_wait_hello = xEventGroupCreate();

    esp_websocket_register_events(client, WEBSOCKET_EVENT_ANY, websocket_event_handler, (void *)client);

    // 在发送websocket请求前添加请求头
    network_ws_send_header();
}
static void network_ws_send_header(void)
{
    char *ptr = NULL;
    asprintf(&ptr, "Bearer %s", my_ota.token);
    esp_websocket_client_append_header(client, "Authorization", ptr);
    esp_websocket_client_append_header(client, "Protocol-Version", "1");
    esp_websocket_client_append_header(client, "Device-Id", my_ota.device_id);
    esp_websocket_client_append_header(client, "Client-Id", my_ota.client_id);
    free(ptr);
}

void network_ws_start(void)
{
    if (client && !esp_websocket_client_is_connected(client))
    {
        esp_websocket_client_start(client);
    }
}

static void network_ws_send_text(char *data)
{
    if (client && esp_websocket_client_is_connected(client) && data && strlen(data) > 0)
    {
        esp_websocket_client_send_text(client, data, strlen(data), 2000);
    }
}

void network_ws_send_binary(char *data, size_t len)
{

    if (client && esp_websocket_client_is_connected(client) && data && len > 0)
    {
        esp_websocket_client_send_bin(client, data, len, portMAX_DELAY);
    }
}

void netwrok_ws_send_hello(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "hello");
    cJSON_AddNumberToObject(root, "version", 1);
    cJSON_AddStringToObject(root, "transport", "websocket");

    cJSON *features = cJSON_CreateObject();
    cJSON_AddBoolToObject(features, "mcp", true);
    cJSON_AddItemToObject(root, "features", features);

    cJSON *audio_params = cJSON_CreateObject();
    cJSON_AddStringToObject(audio_params, "format", "opus");
    cJSON_AddNumberToObject(audio_params, "sample_rate", 16000);
    cJSON_AddNumberToObject(audio_params, "channels", 1);
    cJSON_AddNumberToObject(audio_params, "frame_duration", 60);
    cJSON_AddItemToObject(root, "audio_params", audio_params);

    char *root_unformat = cJSON_PrintUnformatted(root);
    network_ws_send_text(root_unformat);

    cJSON_Delete(root);
}

// 处理文本消息
void network_ws_recv_txt(char *data, int size)
{
    cJSON *root = cJSON_ParseWithLength(data, size);
    if (root == NULL)
    {
        MY_LOGE("recv hello root null");
        return;
    }

    cJSON *type = cJSON_GetObjectItemCaseSensitive(root, "type");
    if (!strcmp(type->valuestring, "hello"))
    {
        // 处理hello消息
        network_ws_recv_hello();
    }
    else if (!strcmp(type->valuestring, "tts"))
    {
        cJSON *state = cJSON_GetObjectItemCaseSensitive(root, "state");
        cJSON *text = cJSON_GetObjectItemCaseSensitive(root, "text");

        network_ws_recv_tts(state->valuestring, text != NULL ? text->valuestring : "");
    }
    else if (!strcmp(type->valuestring, "llm"))
    {
        cJSON *text = cJSON_GetObjectItemCaseSensitive(root, "text");
        cJSON *emotion = cJSON_GetObjectItemCaseSensitive(root, "emotion");

        network_ws_recv_llm(text ? text->valuestring : "", emotion ? emotion->valuestring : "");
    }
    else if (!strcmp(type->valuestring, "stt"))
    {
        cJSON *text = cJSON_GetObjectItemCaseSensitive(root, "text");

        network_ws_recv_stt(text ? text->valuestring : "");
    }
    else if (!strcmp(type->valuestring, "iot"))
    {
        cJSON *commands = cJSON_GetObjectItemCaseSensitive(root, "commands");
        int size = cJSON_GetArraySize(commands);
        for (int i = 0; i < size; i++)
        {
            cJSON *cmd = cJSON_GetArrayItem(commands, i);
            cJSON *method = cJSON_GetObjectItemCaseSensitive(cmd, "method")->valuestring;
            if (!strcmp(method, "SetMute"))
            {
                cJSON *params = cJSON_GetObjectItemCaseSensitive(cmd, "parameters");
                cJSON *mute = cJSON_GetObjectItemCaseSensitive(params, "mute");
                bool is_mute = cJSON_IsTrue(mute);
                if (my_ws.set_mute_cb)
                {
                    my_ws.set_mute_cb(is_mute);
                }
            }else if(!strcmp(method, "SetVolume")){
                cJSON *params = cJSON_GetObjectItemCaseSensitive(cmd, "parameters");
                cJSON *volume = cJSON_GetObjectItemCaseSensitive(params, "volume");
                if (my_ws.set_volume_cb)
                {
                    my_ws.set_volume_cb(volume->valueint);
                }
            }else if(!strcmp(method, "SetBright")){
                cJSON *params = cJSON_GetObjectItemCaseSensitive(cmd, "parameters");
                cJSON *bright = cJSON_GetObjectItemCaseSensitive(params, "bright");
                if (my_ws.set_bright_cb)
                {
                    my_ws.set_bright_cb(bright->valueint);
                }
            }else if(!strcmp(method, "OpenLED")){
                cJSON *params = cJSON_GetObjectItemCaseSensitive(cmd, "parameters");
                cJSON *bright = cJSON_GetObjectItemCaseSensitive(params, "bright");
                bool is_led_open = cJSON_IsTrue(bright);
                if (my_ws.open_led_cb)
                {
                    my_ws.open_led_cb(is_led_open);
                }
            }else if(!strcmp(method, "SetLEDColor")){
                cJSON *params = cJSON_GetObjectItemCaseSensitive(cmd, "parameters");
                cJSON *color = cJSON_GetObjectItemCaseSensitive(params, "bright");
                if (my_ws.set_led_color)
                {
                    my_ws.set_led_color(color->valuestring);
                }
            }else if(!strcmp(method, "SetLEDBright")){
                cJSON *params = cJSON_GetObjectItemCaseSensitive(cmd, "parameters");
                cJSON *bright = cJSON_GetObjectItemCaseSensitive(params, "bright");
                if (my_ws.set_led_bright)
                {
                    my_ws.set_led_bright(bright->valueint);
                }
            }
        }
    }

    cJSON_Delete(root);
}

/*********************************************执行回调**********************************/
void network_ws_recv_hello(void)
{
    if (my_ws.hello_cb)
    {
        my_ws.hello_cb();
    }

    network_ws_send_text(get_device_descriptor());
    network_ws_send_text(get_device_status());

    // bsp_lcd_set_bright(100);
}

void network_ws_recv_tts(char *state, char *txt)
{
    if (my_ws.tts_cb)
    {
        my_ws.tts_cb(state, txt);
    }
}

void network_ws_recv_llm(char *txt, char *emotion)
{
    if (my_ws.llm_cb)
    {
        my_ws.llm_cb(txt, emotion);
    }
}

void network_ws_recv_stt(char *txt)
{
    if (my_ws.stt_cb)
    {
        my_ws.stt_cb(txt);
    }
}
/********************************************发送指令数据*******************************/
void network_ws_start_listen(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "session_id", "");
    cJSON_AddStringToObject(root, "type", "listen");
    cJSON_AddStringToObject(root, "state", "start");
    cJSON_AddStringToObject(root, "mode", "manual");

    char *root_unformat = cJSON_PrintUnformatted(root);
    network_ws_send_text(root_unformat);

    cJSON_Delete(root);
}

void network_ws_stop_listen(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "session_id", "");
    cJSON_AddStringToObject(root, "type", "listen");
    cJSON_AddStringToObject(root, "state", "stop");

    char *root_unformat = cJSON_PrintUnformatted(root);
    network_ws_send_text(root_unformat);

    cJSON_Delete(root);
}

void network_ws_abort_speaking(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "session_id", "");
    cJSON_AddStringToObject(root, "type", "abort");
    cJSON_AddStringToObject(root, "reason", "wake_word_detected");

    char *root_unformat = cJSON_PrintUnformatted(root);
    network_ws_send_text(root_unformat);

    cJSON_Delete(root);
}

void network_ws_send_wkupword(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "session_id", "");
    cJSON_AddStringToObject(root, "type", "listen");
    cJSON_AddStringToObject(root, "state", "detect");
    cJSON_AddStringToObject(root, "mode", "你好，小智");

    char *root_unformat = cJSON_PrintUnformatted(root);
    network_ws_send_text(root_unformat);

    cJSON_Delete(root);
}

/**********************************注册回调************************************/
// hello消息回调
void netwrok_ws_register_hello(void (*cb)(void))
{
    my_ws.hello_cb = cb;
}

// 播放小智语音回调
void netwrok_ws_register_play(void (*cb)(char *, int))
{
    my_ws.play_cb = cb;
}

// tts回调
//  播放小智语音回调
void netwrok_ws_register_tts(void (*cb)(char *, char *))
{
    my_ws.tts_cb = cb;
}

// llm回调
void netwrok_ws_register_llm(void (*cb)(char *, char *))
{
    my_ws.llm_cb = cb;
}

// stt回调
void netwrok_ws_register_stt(void (*cb)(char *))
{
    my_ws.stt_cb = cb;
}

// 关闭唤醒状态回调
void netwrok_ws_register_close_wkup(void (*cb)(char *))
{
    my_ws.close_wkup_cb = cb;
}

// 设置静音回调
void netwrok_ws_register_set_mute(void (*cb)(bool))
{
    my_ws.set_mute_cb = cb;
}

//注册设置音量回调
void netwrok_ws_register_set_volume(void (*cb)(int))
{
    my_ws.set_volume_cb = cb;
}

//注册屏幕亮度回调
void netwrok_ws_register_set_bright(void (*cb)(int))
{
    my_ws.set_bright_cb = cb;
}

//注册led回调
void netwrok_ws_register_open_led(void (*cb)(bool))
{
    my_ws.open_led_cb = cb;
}

//注册led颜色设置回调
void netwrok_ws_register_set_led_color(void (*cb)(char *))
{
    my_ws.set_led_color = cb;
}

//注册led亮度回调
void netwrok_ws_register_set_led_bright(void (*cb)(int))
{
    my_ws.set_led_bright = cb;
}
