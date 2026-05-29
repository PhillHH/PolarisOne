#pragma once

/*
 * Reader board placeholder configuration.
 *
 * These values are dev-board bring-up defaults only. Keep production
 * pin decisions in hardware/PINMAP_TODO.md until A-01/A-02/A-03 and
 * the charger/LED wiring are locked on the physical board.
 */

#include <stdbool.h>

#include "driver/gpio.h"
#include "driver/uart.h"

#define PHX_READER_DEVICE_ID             "phoenix-reader-001"

#define PHX_READER_DISPLAY_UART          UART_NUM_1
#define PHX_READER_DISPLAY_UART_TX_GPIO  GPIO_NUM_17
#define PHX_READER_DISPLAY_UART_RX_GPIO  GPIO_NUM_18
#define PHX_READER_UART_BUF_SIZE         1024

#define PHX_READER_STATUS_LED_GPIO       GPIO_NUM_2
#define PHX_READER_STATUS_RING_PIXELS    12

/* Optional real WS2812/SK6812 backend. Negative keeps dummy backend. */
#define PHX_READER_STATUS_RING_DATA_GPIO (-1)

/* OTA authenticity. Development builds keep unsigned OTA disabled at runtime
 * by using require_signature=false. Production builds must set this true and
 * replace the zero key with the 64-byte raw ECDSA-P256 public key exported by
 * host_tools/phoenix_ota_tool.py public-key/generate-key. */
#define PHX_READER_OTA_REQUIRE_SIGNATURE false
#define PHX_READER_OTA_PUBLIC_KEY_P256_BYTES { 0 }
