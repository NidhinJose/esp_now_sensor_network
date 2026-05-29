/**
 * @file gateway_main.c
 * @brief ESP-NOW Gateway — receives packets from sensor nodes and
 *        prints a formatted log.  Drop-in for a second ESP32 that
 *        will later forward data to MQTT/cloud.
 *
 * Build this firmware separately (rename to main.c in a sibling project
 * or use a Kconfig CONFIG_ROLE_GATEWAY flag to select at compile time).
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

static const char *TAG = "GATEWAY";

/* Queue between ISR-context receive callback and the processing task */
#define RX_QUEUE_DEPTH  16
static QueueHandle_t s_rx_queue = NULL;

typedef struct {
    uint8_t                 src_mac[ESP_NOW_ETH_ALEN];
    espnow_sensor_packet_t  pkt;
    int                     rssi;    /* not available in v5.x recv_info, kept for reference */
} rx_event_t;

/* ── Receive callback (runs in Wi-Fi task context) ───────────── */
static void espnow_recv_cb(const esp_now_recv_info_t *recv_info,
                           const uint8_t *data, int len)
{
    if (len != sizeof(espnow_sensor_packet_t)) {
        ESP_LOGW(TAG, "Unexpected packet length %d (expected %zu)", len,
                 sizeof(espnow_sensor_packet_t));
        return;
    }

    rx_event_t evt;
    memcpy(evt.src_mac, recv_info->src_addr, ESP_NOW_ETH_ALEN);
    memcpy(&evt.pkt, data, sizeof(espnow_sensor_packet_t));
    evt.rssi = recv_info->rx_ctrl->rssi;

    /* Non-blocking send; drop if queue is full rather than block the Wi-Fi task */
    xQueueSendFromISR(s_rx_queue, &evt, NULL);
}

/* ── Processing task ─────────────────────────────────────────── */
static void gateway_task(void *pvParameters)
{
    rx_event_t evt;

    while (1) {
        if (xQueueReceive(s_rx_queue, &evt, portMAX_DELAY) == pdTRUE) {
            ESP_LOGI(TAG,
                     "[Node 0x%02X | seq:%3u] "
                     "T: %5.1f°C  H: %5.1f%%  "
                     "RSSI: %d dBm  "
                     "SRC: " MACSTR,
                     evt.pkt.node_id,
                     evt.pkt.seq_num,
                     evt.pkt.temperature,
                     evt.pkt.humidity,
                     evt.rssi,
                     MAC2STR(evt.src_mac));
        }
    }
}

/* ── Application entry point ─────────────────────────────────── */
void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_ERROR_CHECK(esp_now_init());
    ESP_ERROR_CHECK(esp_now_register_recv_cb(espnow_recv_cb));

    s_rx_queue = xQueueCreate(RX_QUEUE_DEPTH, sizeof(rx_event_t));
    configASSERT(s_rx_queue);

    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    ESP_LOGI(TAG, "Gateway MAC: " MACSTR, MAC2STR(mac));
    ESP_LOGI(TAG, "Listening for sensor packets…");

    xTaskCreate(gateway_task, "gateway_task", 4096, NULL, 5, NULL);
}
