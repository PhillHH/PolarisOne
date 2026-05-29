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

/* RESOLVED C-1 / A15 (see docs/BOARD_CONFIG_REVIEW.md §3): GPIO 2 is the camera
 * DVP data line D1 (HARDWARE_DECISION_BRIEF.md §5) and that takes priority — a
 * data line cannot share the pin with the status LED. Resolution: move the five
 * measurement-illumination channels onto a PCA9685 I2C LED driver on the
 * peripheral I2C bus (frees GPIO 43-47 and gives proper constant-current
 * control), and put the discrete onboard status LED on the freed GPIO 47.
 * Proposal for the PCB designer to validate before netlist lock. */
#define PHX_READER_STATUS_LED_GPIO       GPIO_NUM_47
#define PHX_READER_STATUS_RING_PIXELS    12

/* Optional real WS2812/SK6812 backend. Negative keeps the dummy (no-op)
 * backend, which SELFTEST reports as led.warning="dummy_backend" (WARN).
 * Set to GPIO 42 (HARDWARE_DECISION_BRIEF.md §5) once the ring is fitted. */
#define PHX_READER_STATUS_RING_DATA_GPIO (-1)

/* OTA authenticity. Development builds keep unsigned OTA disabled at runtime
 * by using require_signature=false. Production builds must set this true and
 * replace the zero key with the 64-byte raw ECDSA-P256 public key exported by
 * host_tools/phoenix_ota_tool.py public-key/generate-key. */
#define PHX_READER_OTA_REQUIRE_SIGNATURE false
#define PHX_READER_OTA_PUBLIC_KEY_P256_BYTES { 0 }

/* Heated cartridge/adapter channel (C-145) — OPTIONAL and OFF by default until
 * the PCB is confirmed. Only the cartridge/measurement channel is heated, never
 * the whole device interior. Feature is compiled in only when a board variant
 * sets PHX_BOARD_HAS_THERMAL_CHAMBER to 1; the heater is still disabled at
 * runtime until explicitly enabled and a valid backend + both NTCs are present
 * (fail-closed). The PCB designer MUST set the final PWM GPIO and ADC channels;
 * the values below are safe placeholders (-1 = unassigned), NOT a final netlist.
 * See docs/HARDWARE_SPECIFICATION.md and docs/HARDWARE_BRINGUP_GUIDE.md. */
#ifndef PHX_BOARD_HAS_THERMAL_CHAMBER
#define PHX_BOARD_HAS_THERMAL_CHAMBER         0
#endif
#ifndef PHX_BOARD_HEATER_PWM_GPIO
#define PHX_BOARD_HEATER_PWM_GPIO             (-1)   /* TODO PCB: heater MOSFET/PTC gate */
#endif
#ifndef PHX_BOARD_THERMAL_CHAMBER_ADC_CHANNEL
#define PHX_BOARD_THERMAL_CHAMBER_ADC_CHANNEL (-1)   /* TODO PCB: chamber NTC ADC channel */
#endif
#ifndef PHX_BOARD_THERMAL_SAFETY_ADC_CHANNEL
#define PHX_BOARD_THERMAL_SAFETY_ADC_CHANNEL  (-1)   /* TODO PCB: battery/electronics-zone NTC */
#endif
#ifndef PHX_BOARD_HEATER_PWM_FREQ_HZ
#define PHX_BOARD_HEATER_PWM_FREQ_HZ          1000u  /* LEDC PWM frequency for the heater */
#endif
