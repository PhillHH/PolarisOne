/*
 * Polaris One — 2-point linear runtime quantitation (clean-room, A18).
 * See phx_linear_quant.h.
 */

#include "phx_linear_quant.h"

#include <math.h>

static bool fin(float v) { return isfinite(v) != 0; }

phx_linear_cal_t phx_linear_fit_2point(phx_linear_anchor_t low,
                                       phx_linear_anchor_t high) {
    phx_linear_cal_t cal = { 0.0f, 0.0f, false };
    if (!fin(low.y) || !fin(low.x) || !fin(high.y) || !fin(high.x)) return cal;

    float dy = high.y - low.y;
    if (fabsf(dy) < 1e-9f) return cal;     /* anchors at the same signal -> undefined */

    cal.slope  = (high.x - low.x) / dy;
    cal.offset = low.x - cal.slope * low.y;
    cal.valid  = fin(cal.slope) && fin(cal.offset);
    return cal;
}

float phx_linear_apply(const phx_linear_cal_t *cal, float y_raw) {
    if (!cal || !cal->valid || !fin(y_raw)) return -1.0f;
    float x = cal->slope * y_raw + cal->offset;
    if (!fin(x)) return -1.0f;
    return (x < 0.0f) ? 0.0f : x;          /* clamp to >= 0 per the QC procedure */
}

const char *phx_quant_mode_str(phx_quant_mode_t mode) {
    switch (mode) {
        case PHX_QUANT_MODE_5PL_RAW:       return "5pl_raw";
        case PHX_QUANT_MODE_5PL_ADAPTIVE:  return "5pl_adaptive";
        case PHX_QUANT_MODE_LINEAR_2POINT: return "linear_2point";
        default:                           return "unknown";
    }
}
