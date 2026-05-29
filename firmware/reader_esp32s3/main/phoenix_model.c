#include "phoenix_model.h"

const phx_color_strip_t PHX_COLOR_CHART[PHX_COLOR_CHART_STRIP_COUNT] = {
    {0, "#000000", 0, 0, 0},
    {1, "#FFFFFF", 255, 255, 255},
    {2, "#755E05", 117, 94, 5},
    {3, "#FF00FF", 255, 0, 255},
    {4, "#FFFF00", 255, 255, 0},
    {5, "#000000", 0, 0, 0},
    {6, "#FFFFFF", 255, 255, 255},
    {7, "#0000FF", 0, 0, 255},
    {8, "#00FF00", 0, 255, 0},
    {9, "#FF0000", 255, 0, 0},
    {10, "#FFFFFF", 255, 255, 255},
};

void phx_calibration_reset(phx_calibration_t *calibration) {
    if (!calibration) {
        return;
    }

    calibration->valid = false;
    calibration->x_bias = 0.0f;
    calibration->y_bias = 0.0f;
    calibration->scale_factor = 1.0f;

    for (int i = 0; i < 9; ++i) {
        calibration->color_matrix[i] = (i % 4 == 0) ? 1.0f : 0.0f;
    }
}

void phx_calibration_set_factory_default(phx_calibration_t *calibration) {
    if (!calibration) {
        return;
    }

    /* Factory-default geometry from PolarisDX validation runs
     * (Calibration_Curves_Rohdaten, 2025-03). The same xBias/yBias/
     * scaleFactor was observed across CRP, HbA1c, VitD, Ferritin and
     * D-Dimer projects, so it is a reasonable starting point for the
     * Phoenix reader optical bench. Re-derive per board during
     * factory bring-up via phx_color_chart_calibrate(). */
    calibration->valid = true;
    calibration->x_bias = 656.0f;
    calibration->y_bias = 404.0f;
    calibration->scale_factor = 0.035185184f;

    for (int i = 0; i < 9; ++i) {
        calibration->color_matrix[i] = (i % 4 == 0) ? 1.0f : 0.0f;
    }
}

phx_measurement_result_t phx_compute_stub_measurement(const phx_calibration_t *calibration, int64_t uptime_ms) {
    const float scale = calibration && calibration->valid ? calibration->scale_factor : 0.1f;
    const float phase = (float)(uptime_ms % 1000) / 1000.0f;
    phx_measurement_result_t result = {
        .control_line = 820.0f + (phase * 10.0f),
        .test_line = 256.0f + (scale * 100.0f),
        .ratio = 0.0f,
        .concentration = 0.0f,
        .quality = calibration && calibration->valid ? 94 : 72,
    };

    result.ratio = result.test_line / result.control_line;
    result.concentration = result.ratio * 100.0f;
    return result;
}
