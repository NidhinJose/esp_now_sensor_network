/**
 * @file main.c
 * @brief ESP-NOW Sensor Network — Sensor Node
 *
 * Reads a DHT22 (temperature + humidity) and periodically broadcasts
 * a structured data packet via ESP-NOW to a gateway node.
 *
 * Board: ESP32 / ESP32-S3 (any variant)
 * IDF:   ESP-IDF v5.x
 *
 * Wiring:
 *   DHT22 DATA  → GPIO4
 *   DHT22 VCC   → 3.3 V
 *   DHT22 GND   → GND
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_now.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_mac.h"

#include "espnow_node.h"
#include "dht22.h"

static const char *TAG = "SENSOR_NODE";

/* ── Broadcast address (FF:FF:FF:FF:FF:FF sends to all peers) ── */
static const uint8_t BROADCAST_MAC[ESP_NOW_ETH_ALEN] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
};

/* ── Delivery acknowledgement flag set from ESP-NOW send callback ── */
static volatile bool s_send_success = false;

/* ── Send callback ─────────────────────────────────────────────── */
static void espnow_send_cb(const uint8_t *mac_addr,
                           esp_now_send_status_t status)
{
    s_send_success = (status == ESP_NOW_SEND_SUCCESS);
    if (!s_send_success) {
        ESP_LOGW(TAG, "ESP-NOW send failed to " MACSTR, MAC2STR(mac_addr));
    }
}

/* ── Sensor task ───────────────────────────────────────────────── */
static void sensor_task(void *pvParameters)
{
    espnow_sensor_packet_t pkt;
    uint8_t my_mac[6];
    esp_read_mac(my_mac, ESP_MAC_WIFI_STA);

    while (1) {
        float temperature = 0.0f;
        float humidity    = 0.0f;

        esp_err_t ret = dht22_read(DHT22_GPIO, &temperature, &humidity);
        if (ret == ESP_OK) {
            pkt.node_id     = my_mac[5];   /* last octet as simple ID */
            pkt.temperature = temperature;
            pkt.humidity    = humidity;
            pkt.seq_num++;

            ESP_LOGI(TAG, "Sending — T: %.1f°C  H: %.1f%%  seq:%u",
                     temperature, humidity, pkt.seq_num);

            ret = esp_now_send(BROADCAST_MAC,
                               (const uint8_t *)&pkt,
                               sizeof(pkt));
            if (ret != ESP_OK) {
                ESP_LOGE(TAG, "esp_now_send error: %s", esp_err_to_name(ret));
            }
        } else {
            ESP_LOGW(TAG, "DHT22 read failed: %s", esp_err_to_name(ret));
        }

        vTaskDelay(pdMS_TO_TICKS(SENSOR_INTERVAL_MS));
    }
}

/* ── Application entry point ───────────────────────────────────── */
void app_main(void)
{
    /* NVS (required by Wi-Fi driver) */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    /* Wi-Fi — station mode, no connection needed for ESP-NOW */
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());

    /* ESP-NOW */
    ESP_ERROR_CHECK(esp_now_init());
    ESP_ERROR_CHECK(esp_now_register_send_cb(espnow_send_cb));

    /* Add broadcast peer */
    esp_now_peer_info_t peer = {
        .channel  = 0,
        .ifidx    = ESP_IF_WIFI_STA,
        .encrypt  = false,
    };
    memcpy(peer.peer_addr, BROADCAST_MAC, ESP_NOW_ETH_ALEN);
    ESP_ERROR_CHECK(esp_now_add_peer(&peer));

    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    ESP_LOGI(TAG, "Node MAC: " MACSTR, MAC2STR(mac));

    xTaskCreate(sensor_task, "sensor_task",
                4096, NULL, 5, NULL);
}
