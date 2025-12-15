#ifndef __BSP_WIFI_H__
#define __BSP_WIFI_H__

#include <stdio.h>
#include <string.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/event_groups.h>

#include <esp_log.h>
#include <esp_wifi.h>
#include <esp_event.h>
#include <nvs_flash.h>

#include <wifi_provisioning/manager.h>
#include "protocomm_ble.h"
#include "wifi_provisioning/scheme_ble.h"
#include "qrcode.h"
// #include "display.h"

#endif /* __BSP_WIFI_H__ */

void bsp_wifi_init(void (*mqtt_cb)());

void bsp_wifi_start(void);
