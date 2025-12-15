#ifndef __OTA_H__
#define __OTA_H__

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_mac.h"
#include "esp_random.h"
#include "nvs.h"
#include "common_debug.h"
#include "cJSON.h"
#include "esp_app_desc.h"
#include "string.h"

typedef struct{
    char* device_id;
    char* client_id;
    char* url;
    char* token;
    char* code;
}ota_t;

extern ota_t my_ota;

void ota_check(void);

#endif /* __OTA_H__ */
