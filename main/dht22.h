/**
 * @file dht22.h
 * @brief Minimal single-bus DHT22 driver for ESP-IDF v5.x
 */

#pragma once
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** GPIO the DHT22 data line is connected to. Override in CMakeLists or Kconfig. */
#ifndef DHT22_GPIO
#define DHT22_GPIO  4
#endif

/**
 * @brief Read temperature and humidity from a DHT22 sensor.
 *
 * @param gpio_num   Data pin number.
 * @param out_temp   Pointer to receive temperature in °C.
 * @param out_hum    Pointer to receive relative humidity in %.
 * @return ESP_OK on success, ESP_ERR_TIMEOUT or ESP_ERR_INVALID_CRC on failure.
 */
esp_err_t dht22_read(int gpio_num, float *out_temp, float *out_hum);

#ifdef __cplusplus
}
#endif
