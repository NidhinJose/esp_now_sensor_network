/**
 * @file dht22.c
 * @brief Single-bus DHT22 driver — bit-banged, no external library.
 *
 * Protocol timing reference:
 *   Host start  : pull low ≥ 18 ms, release, wait 20–40 µs
 *   Sensor ack  : pull low 80 µs, release 80 µs
 *   Bit 0       : 50 µs low + ~28 µs high
 *   Bit 1       : 50 µs low + ~70 µs high
 *   Total frame : 5 bytes (humidity×2, temp×2, checksum)
 */

#include "dht22.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "rom/ets_sys.h"   /* ets_delay_us */

static const char *TAG = "DHT22";

/* ── Timing constants (µs) ───────────────────────────────────── */
#define DHT_START_LOW_US   18000   /* Host pull-low duration       */
#define DHT_RELEASE_US     40     /* Wait after releasing          */
#define DHT_BIT_HIGH_THRESH_US 50 /* > 50 µs high → bit is '1'   */
#define DHT_TIMEOUT_US     100    /* Generic per-phase timeout     */

/* ── Internal helpers ────────────────────────────────────────── */

/** Waits up to @p timeout_us µs for @p gpio to reach @p level.
 *  Returns elapsed µs, or -1 on timeout. */
static int wait_for_level(int gpio_num, int level, int timeout_us)
{
    int elapsed = 0;
    while (gpio_get_level(gpio_num) != level) {
        if (elapsed >= timeout_us) return -1;
        ets_delay_us(1);
        elapsed++;
    }
    return elapsed;
}

/* ── Public API ──────────────────────────────────────────────── */
esp_err_t dht22_read(int gpio_num, float *out_temp, float *out_hum)
{
    uint8_t data[5] = {0};

    /* Configure as output, pull low to start communication */
    gpio_set_direction(gpio_num, GPIO_MODE_OUTPUT);
    gpio_set_level(gpio_num, 0);
    ets_delay_us(DHT_START_LOW_US);

    /* Release and switch to input */
    gpio_set_level(gpio_num, 1);
    ets_delay_us(DHT_RELEASE_US);
    gpio_set_direction(gpio_num, GPIO_MODE_INPUT);

    /* Wait for sensor ack — low pulse ~80 µs */
    if (wait_for_level(gpio_num, 0, DHT_TIMEOUT_US) < 0) {
        ESP_LOGW(TAG, "No ack low");
        return ESP_ERR_TIMEOUT;
    }
    if (wait_for_level(gpio_num, 1, DHT_TIMEOUT_US) < 0) {
        ESP_LOGW(TAG, "No ack high");
        return ESP_ERR_TIMEOUT;
    }
    if (wait_for_level(gpio_num, 0, DHT_TIMEOUT_US) < 0) {
        ESP_LOGW(TAG, "No data start");
        return ESP_ERR_TIMEOUT;
    }

    /* Read 40 bits (5 bytes) */
    for (int i = 0; i < 40; i++) {
        /* Each bit starts with a ~50 µs low */
        if (wait_for_level(gpio_num, 1, DHT_TIMEOUT_US) < 0) {
            ESP_LOGW(TAG, "Timeout on bit %d low phase", i);
            return ESP_ERR_TIMEOUT;
        }
        /* Measure high duration to distinguish 0 vs 1 */
        int high_us = wait_for_level(gpio_num, 0, DHT_TIMEOUT_US);
        if (high_us < 0) {
            ESP_LOGW(TAG, "Timeout on bit %d high phase", i);
            return ESP_ERR_TIMEOUT;
        }
        data[i / 8] <<= 1;
        if (high_us > DHT_BIT_HIGH_THRESH_US) {
            data[i / 8] |= 1;
        }
    }

    /* Checksum */
    uint8_t checksum = data[0] + data[1] + data[2] + data[3];
    if (checksum != data[4]) {
        ESP_LOGW(TAG, "CRC mismatch: calc=0x%02X got=0x%02X",
                 checksum, data[4]);
        return ESP_ERR_INVALID_CRC;
    }

    /* Decode (DHT22 sends big-endian 16-bit values, 0.1 resolution) */
    uint16_t raw_hum  = ((uint16_t)data[0] << 8) | data[1];
    uint16_t raw_temp = ((uint16_t)(data[2] & 0x7F) << 8) | data[3];

    *out_hum  = raw_hum  / 10.0f;
    *out_temp = raw_temp / 10.0f;
    if (data[2] & 0x80) {   /* negative temperature */
        *out_temp = -*out_temp;
    }

    return ESP_OK;
}
