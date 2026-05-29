/*
 * Phoenix microarray / microfluidic spot quantification.
 */

#include "phx_microarray.h"

#include <math.h>
#include <string.h>

typedef struct {
    double sum;
    double sum_sq;
    uint32_t n;
} phx_accum_t;

static void accum_add(phx_accum_t *a, float v) {
    a->sum += (double)v;
    a->sum_sq += (double)v * (double)v;
    a->n++;
}

static float accum_mean(const phx_accum_t *a) {
    return a && a->n ? (float)(a->sum / (double)a->n) : 0.0f;
}

static float accum_cv(const phx_accum_t *a) {
    if (!a || a->n < 2) return 0.0f;
    double mean = a->sum / (double)a->n;
    if (mean <= 0.0) return 0.0f;
    double var = (a->sum_sq / (double)a->n) - (mean * mean);
    if (var < 0.0) var = 0.0;
    return (float)(sqrt(var) / mean);
}

static bool spot_in_bounds(const phx_image_t *image,
                           const phx_microarray_spot_t *spot) {
    if (!image || !spot || !image->pixels) return false;
    if (image->width == 0 || image->height == 0 || spot->radius == 0) return false;
    if (spot->x >= image->width || spot->y >= image->height) return false;
    if (spot->x < spot->bg_outer_radius || spot->y < spot->bg_outer_radius) return false;
    if ((uint32_t)spot->x + spot->bg_outer_radius >= image->width) return false;
    if ((uint32_t)spot->y + spot->bg_outer_radius >= image->height) return false;
    if (spot->bg_inner_radius < spot->radius) return false;
    if (spot->bg_outer_radius <= spot->bg_inner_radius) return false;
    return true;
}

static esp_err_t measure_spot(const phx_image_t *image,
                              const phx_microarray_spot_t *spot,
                              phx_microarray_spot_result_t *out) {
    if (!spot_in_bounds(image, spot) || !out) return ESP_ERR_INVALID_ARG;
    memset(out, 0, sizeof(*out));

    phx_accum_t fg = {0};
    phx_accum_t bg = {0};
    int32_t r = (int32_t)spot->bg_outer_radius;
    int32_t fg_r2 = (int32_t)spot->radius * (int32_t)spot->radius;
    int32_t bg_in2 = (int32_t)spot->bg_inner_radius * (int32_t)spot->bg_inner_radius;
    int32_t bg_out2 = (int32_t)spot->bg_outer_radius * (int32_t)spot->bg_outer_radius;

    for (int32_t dy = -r; dy <= r; ++dy) {
        int32_t py = (int32_t)spot->y + dy;
        for (int32_t dx = -r; dx <= r; ++dx) {
            int32_t px = (int32_t)spot->x + dx;
            int32_t d2 = dx * dx + dy * dy;
            uint8_t p = image->pixels[(uint32_t)py * image->width + (uint32_t)px];
            if (d2 <= fg_r2) {
                accum_add(&fg, (float)p);
            } else if (d2 >= bg_in2 && d2 <= bg_out2) {
                accum_add(&bg, (float)p);
            }
        }
    }

    if (fg.n < 8 || bg.n < 8) return ESP_ERR_INVALID_ARG;
    out->foreground_mean = accum_mean(&fg);
    out->background_mean = accum_mean(&bg);
    out->background_cv = accum_cv(&bg);
    out->net_signal = out->background_mean - out->foreground_mean;
    if (out->net_signal < 0.0f) out->net_signal = 0.0f;
    out->normalized_signal = out->net_signal;
    out->valid = true;
    return ESP_OK;
}

phx_microarray_layout_t phx_microarray_layout_default(void) {
    phx_microarray_layout_t l;
    memset(&l, 0, sizeof(l));
    l.min_control_signal = 5.0f;
    l.max_background_cv = 0.15f;
    return l;
}

esp_err_t phx_microarray_analyze(const phx_image_t *image,
                                 const phx_microarray_layout_t *layout,
                                 phx_microarray_result_t *out) {
    if (!image || !layout || !out || layout->spot_count > PHX_MICROARRAY_MAX_SPOTS) {
        return ESP_ERR_INVALID_ARG;
    }
    memset(out, 0, sizeof(*out));
    out->spot_count = layout->spot_count;

    float control_sum = 0.0f;
    uint16_t control_count = 0;
    bool any_valid = false;

    for (uint16_t i = 0; i < layout->spot_count; ++i) {
        const phx_microarray_spot_t *spot = &layout->spots[i];
        if (!spot->enabled) continue;
        if (measure_spot(image, spot, &out->spots[i]) != ESP_OK) {
            continue;
        }
        if (out->spots[i].background_cv > layout->max_background_cv) {
            out->spots[i].valid = false;
            continue;
        }
        any_valid = true;
        if (spot->role == PHX_MICROARRAY_SPOT_CONTROL) {
            control_sum += out->spots[i].net_signal;
            control_count++;
        }
    }

    out->control_mean = control_count ? control_sum / (float)control_count : 0.0f;
    out->controls_valid = control_count == 0 ||
        out->control_mean >= layout->min_control_signal;

    for (uint16_t i = 0; i < layout->spot_count; ++i) {
        const phx_microarray_spot_t *spot = &layout->spots[i];
        phx_microarray_spot_result_t *r = &out->spots[i];
        if (!spot->enabled || !r->valid) continue;
        if (spot->role == PHX_MICROARRAY_SPOT_ASSAY &&
            out->controls_valid && out->control_mean > 0.0f) {
            r->normalized_signal = r->net_signal / out->control_mean;
        }
        if (spot->role == PHX_MICROARRAY_SPOT_ASSAY && spot->has_assay_model) {
            phx_strip_result_t pseudo = {0};
            pseudo.control.detected = true;
            pseudo.control.area = out->control_mean > 0.0f ? out->control_mean : 1.0f;
            pseudo.test.detected = true;
            pseudo.test.area = r->net_signal;
            pseudo.ratio = r->normalized_signal;
            r->quant = phx_quantify(&spot->assay_model, &pseudo);
        }
    }

    out->valid = any_valid && out->controls_valid;
    return ESP_OK;
}
