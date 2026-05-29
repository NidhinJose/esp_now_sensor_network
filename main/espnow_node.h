/**
 * @file espnow_node.h
 * @brief Shared definitions for the ESP-NOW sensor network.
 *        Include this in both the sensor node and the gateway.
 */

#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ── Timing ──────────────────────────────────────────────────── */
/** How often a node sends a reading (milliseconds). */
#define SENSOR_INTERVAL_MS   5000

/* ── Packet definition ───────────────────────────────────────── */
/**
 * Fixed-size packet sent over ESP-NOW from sensor node → gateway.
 * Keep it under 250 bytes (ESP-NOW payload limit).
 */
typedef struct __attribute__((packed)) {
    uint8_t  node_id;       /**< Last MAC octet used as simple node ID */
    uint8_t  seq_num;       /**< Rolling sequence counter             */
    float    temperature;   /**< °C                                   */
    float    humidity;      /**< %RH                                  */
    int16_t  rssi;          /**< Filled by gateway from recv info     */
} espnow_sensor_packet_t;

#ifdef __cplusplus
}
#endif
