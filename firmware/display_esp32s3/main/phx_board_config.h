#pragma once

/*
 * Display board placeholder configuration.
 *
 * These values are safe bring-up defaults only. The final ST7701S
 * SPI/RGB/touch/backlight pins must be confirmed before PCB lock.
 */

#include "driver/gpio.h"
#include "driver/uart.h"

#define PHX_DISPLAY_READER_UART          UART_NUM_1
#define PHX_DISPLAY_READER_UART_TX_GPIO  GPIO_NUM_17
#define PHX_DISPLAY_READER_UART_RX_GPIO  GPIO_NUM_18
#define PHX_DISPLAY_UART_BUF_SIZE        1024

/* RESOLVED C-1 / A15 (see docs/BOARD_CONFIG_REVIEW.md §3): GPIO 2 is RGB565
 * data line R1 (HARDWARE_DECISION_BRIEF.md §6). The discrete status LED moves
 * to GPIO 44 — the reader link uses UART1 (17/18), so the display's UART0 pin
 * 44 is free. Proposal for the PCB designer to validate before netlist lock. */
#define PHX_DISPLAY_STATUS_LED_GPIO      GPIO_NUM_44

#define PHX_DISPLAY_SPI_HOST             1
#define PHX_DISPLAY_SPI_CLK_HZ           (1 * 1000 * 1000)
#define PHX_DISPLAY_SPI_CS_GPIO          10
#define PHX_DISPLAY_SPI_SCK_GPIO         12
#define PHX_DISPLAY_SPI_SDA_GPIO         11
#define PHX_DISPLAY_RESET_GPIO           14
#define PHX_DISPLAY_BACKLIGHT_GPIO       13

/* Hardware decision brief A-01 uses a quad-PSRAM display board and reserves
 * these pins for GT911 / FT6336U touch. */
#define PHX_DISPLAY_TOUCH_I2C_PORT       0
#define PHX_DISPLAY_TOUCH_SDA_GPIO       47
#define PHX_DISPLAY_TOUCH_SCL_GPIO       48
#define PHX_DISPLAY_TOUCH_IRQ_GPIO       45
#define PHX_DISPLAY_TOUCH_RESET_GPIO     46
#define PHX_DISPLAY_TOUCH_I2C_HZ         400000u
