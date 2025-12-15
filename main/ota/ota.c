#include "ota.h"

/**URL的组成
 * 1. scheme（协议）：https
 * 2. host（域名）：api.tenclass.net
 * 3. path（路径）：/xiaozhi/ota/
 */

#define SERVER_URL "https://api.tenclass.net/xiaozhi/ota/"
#define ACTIVATED_BIT (1 << 0)

static const char *TAG = "ota";
nvs_handle_t uuid_handle;
ota_t my_ota;
esp_http_client_config_t ota_config;
esp_http_client_handle_t ota_handle;
static char *output_buffer; // Buffer to store response of http request from event handler
static int output_len;      // 已经存储的数据长度
EventGroupHandle_t ota_event;
char *ota_activated_code;
bool is_activated = false;

void ota_task(void);

static char *ota_rest_with_url(void);

esp_err_t _http_event_handler(esp_http_client_event_t *evt)
{
    switch (evt->event_id)
    {
    case HTTP_EVENT_ERROR:
        ESP_LOGD(TAG, "HTTP_EVENT_ERROR");
        break;
    case HTTP_EVENT_ON_CONNECTED:
        ESP_LOGD(TAG, "HTTP_EVENT_ON_CONNECTED");
        break;
    case HTTP_EVENT_HEADER_SENT:
        ESP_LOGD(TAG, "HTTP_EVENT_HEADER_SENT");
        break;
    case HTTP_EVENT_ON_HEADER:
        ESP_LOGI(TAG, "HTTP_EVENT_ON_HEADER, key=%s, value=%s", evt->header_key, evt->header_value);
        // 判断响应头中的Content-Length，拿到响应体的长度
        if (!strcmp(evt->header_key, "Content-Length"))
        {
            if (output_buffer)
            {
                free(output_buffer);
            }
            output_buffer = (char *)malloc(atoi(evt->header_value) + 1); // atoi:把字符串转换成整数
            output_len = 0;                                              // 已经存储的数据长度
        }
        break;
    case HTTP_EVENT_ON_DATA:
        ESP_LOGI(TAG, "HTTP_EVENT_ON_DATA, len=%d", evt->data_len);
        memcpy(output_buffer + output_len, evt->data, evt->data_len);
        output_len += evt->data_len;
        break;
    case HTTP_EVENT_ON_FINISH:
        ESP_LOGD(TAG, "HTTP_EVENT_ON_FINISH");
        break;
    case HTTP_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "HTTP_EVENT_DISCONNECTED");
        break;
    case HTTP_EVENT_REDIRECT:
        ESP_LOGD(TAG, "HTTP_EVENT_REDIRECT");
        break;
    }
    return ESP_OK;
}

/*************************************功能函数***************************************** */
/**关于MAC
 * 1. 一个 ESP32 芯片只有 一个 Base MAC
 * 2. ESP32 有多个功能，每个功能要用不同 MAC，是根据 base mac 算出来的
 * 3. 这里使用WiFi STA MAC，是设备连接路由器“联网”的 MAC
 */

/**关于什么时候使用malloc动态内存分配 + strdup函数
 * 在函数中创建了一段数据，而这段数据要返回，并不是返回整个数据段(数组)，而是返回指针，
 * 此时可以使用全局变量，或者是malloc，不会随着函数结束，而销毁
 * strdup(): 避免局部变量作用域消失导致野指针
 * 如果函数里要返回指针或数组，务必保证是全局或者是malloc，否则空指针崩溃
 */

// 获取设备ID
char *ota_get_device_id(void)
{
    uint8_t wifi_mac[6] = {0};
    esp_read_mac(wifi_mac, ESP_MAC_WIFI_STA);

    char *wifi_mac_str = (char *)malloc(18);
    sprintf(wifi_mac_str, "%02x:%02x:%02x:%02x:%02x:%02x",
            wifi_mac[0],
            wifi_mac[1],
            wifi_mac[2],
            wifi_mac[3],
            wifi_mac[4],
            wifi_mac[5]);
    printf("mac: %s\n", wifi_mac_str);
    return wifi_mac_str;
}

/**生成ClientId
 * 1. Client ID 是设备在 MQTT 或云平台上的 唯一身份标识。
 * 2. 只要 这个设备不变，它的 Client ID 就应该永远保持一样。
 * 3. 正确操作方式：
 *    (1). 设备首次启动时生成一次
 *    (2). 存到 NVS（或 Flash）中
 *    (3). 后面启动直接读取，不再重新生成
 * 4. UUID（Universally Unique Identifier）= 通用唯一识别符,它是一个 128 bit（16 字节,32个16进制字符）的数字
 */
char *ota_get_client_id(void)
{
    char *uuid = (char *)malloc(37);
    size_t size = 0;

    // 读取nvs，是否已经生成过uuid
    if (nvs_get_str(uuid_handle, "uuid", uuid, &size) == ESP_OK)
    {
        // 检索到已经写过uuid，那么就不要重复生成，拿到uuid后返回
        return uuid;
    }

    // 首次上电，生成uuid
    // 生成UUID
    uint8_t buffer[16];

    // 生成16字节随机数
    for (int i = 0; i < 16; i++)
    {
        buffer[i] = esp_random() & 0xFF;
    }

    // 设置版本、变体
    buffer[6] = (buffer[6] & 0x0F) | 0x40; // version 4
    buffer[8] = (buffer[8] & 0x3F) | 0x80; // variant

    // 格式化成UUID字符串
    sprintf(uuid,
            "%02x%02x%02x%02x-"
            "%02x%02x-"
            "%02x%02x-"
            "%02x%02x-"
            "%02x%02x%02x%02x%02x%02x",
            buffer[0], buffer[1], buffer[2], buffer[3],
            buffer[4], buffer[5],
            buffer[6], buffer[7],
            buffer[8], buffer[9],
            buffer[10], buffer[11], buffer[12], buffer[13], buffer[14], buffer[15]);

    printf("uuid:%.*s\n", 37, uuid);

    // 存储到nvs
    nvs_set_str(uuid_handle, "uuid", uuid);
    nvs_commit(uuid_handle);

    return uuid;
}

// 设置请求头
void ota_set_post_header(esp_http_client_handle_t client)
{
    // 1. 内容格式为JSON
    esp_http_client_set_header(client, "Content-Type", "application/json");
    // 2. 配置用户代理
    esp_http_client_set_header(client, "User-Agent", "bread-compact-wifi-128x64/1.0.1");
    // 3. 配置设备ID, 即MAC地址
    char *device_id = ota_get_device_id();
    esp_http_client_set_header(client, "Device-Id", device_id);
    my_ota.device_id = strdup(device_id);
    free(device_id);
    // 4. 配置用户ID
    // 4.1 生成用户ID
    char *client_id = ota_get_client_id();
    esp_http_client_set_header(client, "Client-Id", client_id);
    my_ota.client_id = strdup(client_id);
    free(client_id);
}

// 设置请求体:JSON格式
// esp_app_get_elf_sha256_str： 获取当前 ESP32 应用程序（固件）的 ELF 文件的 SHA-256 哈希值，用来做 固件校验、OTA 比对、版本验证
// ELF 文件是 编译后生成的可执行固件, SHA-256 哈希值是对 整个 ELF 内容进行计算得到的唯一标识
char *ota_set_post_body(esp_http_client_handle_t client)
{
    cJSON *root = cJSON_CreateObject();

    cJSON *application = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "application", application);
    cJSON_AddStringToObject(application, "version", "1.0.1");
    cJSON_AddStringToObject(application, "elf_sha256", esp_app_get_elf_sha256_str());

    cJSON *board = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "board", board);
    cJSON_AddStringToObject(board, "type", "bread-compact-wifi");
    cJSON_AddStringToObject(board, "name", "bread-compact-wifi-128x64");
    cJSON_AddStringToObject(board, "ssid", "booboo");
    cJSON_AddNumberToObject(board, "rssi", -55);
    cJSON_AddNumberToObject(board, "channel", 1);
    cJSON_AddStringToObject(board, "ip", "192.168.1.11");    // 服务器通常不把 IP 当作设备唯一标识,可随意写
    cJSON_AddStringToObject(board, "mac", my_ota.device_id); // MAC 是 固定硬件 ID → 必须真实

    char *root_format = cJSON_PrintUnformatted(root);                                 // 把 cJSON 对象 转换成紧凑的 JSON 字符串--没有多余空格和换行
    esp_http_client_set_post_field(client, (char *)root_format, strlen(root_format)); // 发送到 HTTP POST,\0不计入实际数据长度
    printf("body: %.*s\n", strlen(root_format), root_format);
    cJSON_Delete(root);
    // free(root_format);
    return root_format;
}

static char *ota_rest_with_url(void)
{
    ota_config.url = SERVER_URL;
    ota_config.event_handler = _http_event_handler;
    ota_config.method = HTTP_METHOD_POST;
    ota_config.crt_bundle_attach = esp_crt_bundle_attach; // 验证证书

    ota_handle = esp_http_client_init(&ota_config);

    // POST
    // 设置请求头
    ota_set_post_header(ota_handle);

    // 配置请求体
    return ota_set_post_body(ota_handle);
}

// 判断设备是否已经被激活
bool ota_is_activated(void)
{
    MY_LOGE("answer data: %.*s", output_len, output_buffer);
    cJSON *root = cJSON_ParseWithLength(output_buffer, output_len);

    cJSON *websocket = cJSON_GetObjectItemCaseSensitive(root, "websocket");
    my_ota.url = cJSON_GetObjectItemCaseSensitive(websocket, "url")->valuestring;
    my_ota.token = cJSON_GetObjectItemCaseSensitive(websocket, "token")->valuestring;
    MY_LOGI("url: %s; toker: %s", my_ota.url, my_ota.token);

    //如果未激活，进行如下操作
    cJSON *activation = cJSON_GetObjectItemCaseSensitive(root, "activation");
    if (!activation)
    {
        MY_LOGI("JSON parse failed: already activated");
        return true;
    }
    cJSON *code = cJSON_GetObjectItemCaseSensitive(activation, "code");
    if (!code)
    {
        MY_LOGE("JSON parse failed: code");
        return false;
    }
    else
    {
        ota_activated_code = strdup(code->valuestring);
        MY_LOGI("code: %s", ota_activated_code);
    }

    cJSON_Delete(root);

    if (ota_activated_code)
    {
        return false;
    }
    else
    {
        return true;
    }
}

/********************************************************************************* */
void ota_task(void)
{
    // char* user_data[]
    // 配置客户端信息
    int status_code = 0;
    char *json = ota_rest_with_url();

    while (!is_activated)
    {
        esp_err_t err = esp_http_client_perform(ota_handle);
        if (err == ESP_OK)
        {
            ESP_LOGI(TAG, "HTTP POST Status = %d, content_length = %" PRId64,
                     esp_http_client_get_status_code(ota_handle),
                     esp_http_client_get_content_length(ota_handle));
            status_code = esp_http_client_get_status_code(ota_handle);
            if (status_code == 200)
            {
                if (ota_is_activated())
                {
                    // 设备激活后，事件标志组置位，继续接下来的工作
                    is_activated = true;
                    my_ota.code = ota_activated_code;
                    xEventGroupSetBits(ota_event, ACTIVATED_BIT);
                }
            }
        }
        else
        {
            MY_LOGI("request failed");
        }

        vTaskDelay(10000 / portTICK_PERIOD_MS);
    }

    if (json)
    {
        MY_LOGE("FREE JSON");
        free(json);
        json = NULL;
    }

    vTaskDelete(NULL);
}

// OTA 获取激活码--创建任务获取
void ota_check(void)
{
    // 创建事件标志组
    ota_event = xEventGroupCreate();

    xTaskCreate(ota_task, "ota_task", 4 * 1024, NULL, 5, NULL);

    // 等待事件标志组激活位置位，继续加下来的工作,这里会阻塞很久，所以ota_check不应该出现在其他任务，如wifi任务的回调中
    xEventGroupWaitBits(ota_event, ACTIVATED_BIT, pdTRUE, pdTRUE, portMAX_DELAY);

    MY_LOGI("already activated, go on..........");
}
