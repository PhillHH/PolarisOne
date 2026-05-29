#pragma once

#include <stdbool.h>
#include <stdint.h>

#define PHX_MODEL_NAME "phoenix-clean-room-reader"
#define PHX_READER_MCU "ESP32-S3-WROOM-1"
#define PHX_DISPLAY_MCU "ESP32-S3-WROOM-1"
#define PHX_DISPLAY_PANEL "ST7701S_480x480_3SPI_18RGB"
#define PHX_CAMERA_PRIMARY "OV9281_candidate"
#define PHX_CAMERA_ALTERNATE "Supertek_SHWX01_OV2686_candidate"
#define PHX_CHARGER_CANDIDATE "BQ24296_or_BQ24297_candidate"

#define PHX_COLOR_CHART_STRIP_COUNT 11

typedef struct {
    uint8_t index;
    const char *hex;
    uint8_t r;
    uint8_t g;
    uint8_t b;
} phx_color_strip_t;

typedef struct {
    bool valid;
    float x_bias;
    float y_bias;
    float scale_factor;
    float color_matrix[9];
} phx_calibration_t;

typedef struct {
    float control_line;
    float test_line;
    float ratio;
    float concentration;
    uint8_t quality;
} phx_measurement_result_t;

extern const phx_color_strip_t PHX_COLOR_CHART[PHX_COLOR_CHART_STRIP_COUNT];

void phx_calibration_reset(phx_calibration_t *calibration);
void phx_calibration_set_factory_default(phx_calibration_t *calibration);
phx_measurement_result_t phx_compute_stub_measurement(const phx_calibration_t *calibration, int64_t uptime_ms);
