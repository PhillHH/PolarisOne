/*
 * Polaris One — selectable 1D signal filters (clean-room).
 * See phx_signal_filters.h for the contract and regulatory note.
 */

#include "phx_signal_filters.h"

#include <math.h>
#include <string.h>

static int cmp_float(const void *a, const void *b) {
    float fa = *(const float *)a;
    float fb = *(const float *)b;
    if (fa < fb) return -1;
    if (fa > fb) return 1;
    return 0;
}

/* Insertion sort on a tiny stack buffer — cheaper than qsort for the
 * <= PHX_FILTER_MAX_WINDOW element windows we use here, and avoids the
 * function-pointer call overhead on the MCU. */
static void sort_small(float *a, uint16_t n) {
    for (uint16_t i = 1; i < n; ++i) {
        float key = a[i];
        int j = (int)i - 1;
        while (j >= 0 && a[j] > key) {
            a[j + 1] = a[j];
            --j;
        }
        a[j + 1] = key;
    }
    (void)cmp_float; /* kept available for callers that prefer qsort */
}

static uint8_t force_odd_min(uint8_t v, uint8_t min) {
    if (v < min) v = min;
    if ((v % 2) == 0) v += 1;
    return v;
}

/* ---------- smoothing ---------- */

static void smooth_moving_average(float *profile, uint16_t len, uint16_t half) {
    static float tmp[PHX_FILTER_MAX_LEN];
    memcpy(tmp, profile, sizeof(float) * len);

    for (uint16_t i = 0; i < len; ++i) {
        int32_t lo = (int32_t)i - (int32_t)half;
        int32_t hi = (int32_t)i + (int32_t)half;
        if (lo < 0) lo = 0;
        if (hi >= (int32_t)len) hi = (int32_t)len - 1;

        float acc = 0.0f;
        uint16_t n = 0;
        for (int32_t k = lo; k <= hi; ++k) { acc += tmp[k]; ++n; }
        profile[i] = (n > 0) ? acc / (float)n : tmp[i];
    }
}

static void smooth_gaussian(float *profile, uint16_t len,
                            uint16_t window, uint16_t half) {
    /* Build a normalised Gaussian kernel. sigma = window/6 puts roughly
     * +/-3 sigma at the window edge, the usual truncation point. */
    float kernel[PHX_FILTER_MAX_WINDOW];
    if (window > PHX_FILTER_MAX_WINDOW) window = PHX_FILTER_MAX_WINDOW;
    float sigma = (float)window / 6.0f;
    if (sigma < 1e-3f) sigma = 1e-3f;
    float two_sig2 = 2.0f * sigma * sigma;
    float ksum = 0.0f;
    for (uint16_t i = 0; i < window; ++i) {
        float x = (float)i - (float)half;
        kernel[i] = expf(-(x * x) / two_sig2);
        ksum += kernel[i];
    }
    if (ksum <= 0.0f) ksum = 1.0f;
    for (uint16_t i = 0; i < window; ++i) kernel[i] /= ksum;

    static float tmp[PHX_FILTER_MAX_LEN];
    memcpy(tmp, profile, sizeof(float) * len);

    for (uint16_t i = 0; i < len; ++i) {
        float acc = 0.0f;
        float wsum = 0.0f;            /* renormalise at the edges */
        for (int32_t j = -(int32_t)half; j <= (int32_t)half; ++j) {
            int32_t idx = (int32_t)i + j;
            if (idx >= 0 && idx < (int32_t)len) {
                float w = kernel[j + (int32_t)half];
                acc  += tmp[idx] * w;
                wsum += w;
            }
        }
        profile[i] = (wsum > 0.0f) ? acc / wsum : tmp[i];
    }
}

void phx_smooth_modal(float *profile, uint16_t len,
                      uint8_t kernel_width, phx_smooth_mode_t mode) {
    if (!profile || len == 0 || kernel_width < 3) return;
    if (len > PHX_FILTER_MAX_LEN) return;

    kernel_width = force_odd_min(kernel_width, 3);
    uint16_t window = kernel_width;
    if (window > PHX_FILTER_MAX_WINDOW) window = PHX_FILTER_MAX_WINDOW;
    uint16_t half = (uint16_t)(window / 2);

    switch (mode) {
        case PHX_SMOOTH_GAUSSIAN:
            smooth_gaussian(profile, len, window, half);
            break;
        case PHX_SMOOTH_MOVING_AVERAGE:
        default:
            smooth_moving_average(profile, len, half);
            break;
    }
}

/* ---------- baseline ---------- */

void phx_baseline_modal(const float *profile, uint16_t len,
                        uint8_t window, phx_baseline_mode_t mode,
                        float *baseline_out) {
    if (!profile || !baseline_out || len == 0) return;

    if (mode == PHX_BASELINE_NONE) {
        for (uint16_t i = 0; i < len; ++i) baseline_out[i] = 0.0f;
        return;
    }

    window = force_odd_min(window, 5);
    if (window > PHX_FILTER_MAX_WINDOW) window = PHX_FILTER_MAX_WINDOW;
    uint16_t half = (uint16_t)(window / 2);

    float buf[PHX_FILTER_MAX_WINDOW];
    for (uint16_t i = 0; i < len; ++i) {
        int32_t lo = (int32_t)i - (int32_t)half;
        int32_t hi = (int32_t)i + (int32_t)half;
        if (lo < 0) lo = 0;
        if (hi >= (int32_t)len) hi = (int32_t)len - 1;

        if (mode == PHX_BASELINE_MEDIAN) {
            uint16_t n = 0;
            for (int32_t k = lo; k <= hi && n < PHX_FILTER_MAX_WINDOW; ++k) {
                buf[n++] = profile[k];
            }
            sort_small(buf, n);
            baseline_out[i] = buf[n / 2];
        } else { /* PHX_BASELINE_MOVING_AVERAGE */
            float acc = 0.0f;
            uint16_t n = 0;
            for (int32_t k = lo; k <= hi; ++k) { acc += profile[k]; ++n; }
            baseline_out[i] = (n > 0) ? acc / (float)n : profile[i];
        }
    }
}

const char *phx_smooth_mode_str(phx_smooth_mode_t m) {
    switch (m) {
        case PHX_SMOOTH_MOVING_AVERAGE: return "moving_average";
        case PHX_SMOOTH_GAUSSIAN:       return "gaussian";
        default:                        return "unknown";
    }
}

const char *phx_baseline_mode_str(phx_baseline_mode_t m) {
    switch (m) {
        case PHX_BASELINE_NONE:           return "none";
        case PHX_BASELINE_MEDIAN:         return "median";
        case PHX_BASELINE_MOVING_AVERAGE: return "moving_average";
        default:                          return "unknown";
    }
}
