# ESP-NOW Sensor Network

Peer-to-peer wireless sensor network using ESP-NOW — no router required.
One or more **sensor nodes** broadcast DHT22 readings to a **gateway node**
that logs them to the serial console (and can forward them to MQTT / cloud).

## Hardware

| Role         | Board               | Sensor      | GPIO |
|--------------|---------------------|-------------|------|
| Sensor node  | ESP32 / ESP32-S3    | DHT22       | 4    |
| Gateway      | ESP32 / ESP32-S3    | —           | —    |

## Architecture

```
[Sensor Node A] ──┐
[Sensor Node B] ──┼──(ESP-NOW broadcast)──► [Gateway]
[Sensor Node C] ──┘
```

* Nodes operate in **STA mode** but never associate with an AP.
* `espnow_sensor_packet_t` is a compact 12-byte struct sent every 5 s.
* The gateway enqueues packets into a FreeRTOS queue (ISR-safe) and
  processes them in a dedicated task.

## Files

| File              | Description                              |
|-------------------|------------------------------------------|
| `main.c`          | Sensor node firmware entry point         |
| `gateway_main.c`  | Gateway firmware (rename to `main.c`)    |
| `dht22.c/h`       | Bit-banged DHT22 driver (no 3rd-party)   |
| `espnow_node.h`   | Shared packet struct, shared by both     |

## Build

```bash
# Sensor node
idf.py build flash monitor

# Gateway — swap the source file first
cp main/gateway_main.c main/main.c   # or adjust CMakeLists.txt
idf.py build flash monitor
```

## Extending

* Add more sensors by duplicating the node firmware on additional boards.
* MAC address filtering can be added in `espnow_recv_cb` for security.
* Forward `rx_event_t` data to an MQTT task — see the `mqtt_over_gsm` project.
