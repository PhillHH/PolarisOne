/*
 * Phoenix dry-chemistry two-stage measurement — clean-room.
 */

#include "phx_dry_chem.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

struct phx_drychem {
    phx_drychem_params_t  params;
    phx_drychem_stage_t   stage;
    uint32_t              incubation_started_ms;
    bool                  incubation_clock_started;
    phx_drychem_result_t  result;
};

phx_drychem_t *phx_drychem_create(const phx_drychem_params_t *params) {
    if (!params) return NULL;
    phx_drychem_t *d = (phx_drychem_t *)calloc(1, sizeof(*d));
    if (!d) return NULL;
    d->params = *params;
    d->stage = PHX_DRYCHEM_STAGE_IDLE;
    return d;
}

void phx_drychem_destroy(phx_drychem_t *d) { free(d); }
phx_drychem_stage_t phx_drychem_stage(const phx_drychem_t *d) {
    return d ? d->stage : PHX_DRYCHEM_STAGE_FAILED;
}

esp_err_t phx_drychem_begin_baseline(phx_drychem_t *d) {
    if (!d) return ESP_ERR_INVALID_ARG;
    d->stage = PHX_DRYCHEM_STAGE_BASELINE_PENDING;
    d->incubation_started_ms = 0;
    d->incubation_clock_started = false;
    memset(&d->result, 0, sizeof(d->result));
    return ESP_OK;
}

static esp_err_t capture_pad(const phx_drychem_params_t *p,
                             const phx_image_t *image,
                             phx_drychem_capture_t *out) {
    if (!p || !image || !out) return ESP_ERR_INVALID_ARG;
    if ((uint32_t)p->pad_x + p->pad_w > image->width ||
        (uint32_t)p->pad_y + p->pad_h > image->height) {
        return ESP_ERR_INVALID_ARG;
    }

    uint64_t sum = 0, sum_sq = 0;
    uint32_t n = (uint32_t)p->pad_w * p->pad_h;
    uint32_t sat = 0;
    for (uint16_t y = 0; y < p->pad_h; ++y) {
        const uint8_t *row = &image->pixels[(uint32_t)(p->pad_y + y) * image->width
                                            + p->pad_x];
        for (uint16_t x = 0; x < p->pad_w; ++x) {
            uint8_t v = row[x];
            sum += v;
            sum_sq += (uint32_t)v * v;
            if (v >= 250 || v <= 5) sat++;
        }
    }
    float mean = (float)sum / (float)n;
    float var = (float)sum_sq / (float)n - mean * mean;
    out->mean_gray = (uint8_t)mean;
    out->std_gray = (uint8_t)sqrtf(var < 0.0f ? 0.0f : var);
    out->saturated = (sat * 100u / n) > 10u;

    float white = (p->white_reference > 0) ? (float)p->white_reference : 250.0f;
    float r = mean / white;
    if (r > 1.0f) r = 1.0f;
    if (r < 1e-4f) r = 1e-4f;
    out->reflectance = r;
    out->absorbance = -log10f(r);
    /* Kubelka-Munk remission function: f(R) = (1-R)^2 / (2R). */
    out->km_remission = ((1.0f - r) * (1.0f - r)) / (2.0f * r);
    return ESP_OK;
}

esp_err_t phx_drychem_submit_frame(phx_drychem_t *d, const phx_image_t *image) {
    if (!d || !image) return ESP_ERR_INVALID_ARG;
    if (d->stage == PHX_DRYCHEM_STAGE_BASELINE_PENDING) {
        esp_err_t e = capture_pad(&d->params, image, &d->result.baseline);
        if (e != ESP_OK) {
            d->stage = PHX_DRYCHEM_STAGE_FAILED;
            return e;
        }
        d->stage = PHX_DRYCHEM_STAGE_INCUBATING;
        d->incubation_started_ms = 0;
        d->incubation_clock_started = false;
        return ESP_OK;
    }
    if (d->stage == PHX_DRYCHEM_STAGE_ENDPOINT_PENDING) {
        esp_err_t e = capture_pad(&d->params, image, &d->result.endpoint);
        if (e != ESP_OK) {
            d->stage = PHX_DRYCHEM_STAGE_FAILED;
            return e;
        }
        d->result.delta_reflectance = d->result.endpoint.reflectance
                                    - d->result.baseline.reflectance;
        d->result.delta_absorbance = d->result.endpoint.absorbance
                                   - d->result.baseline.absorbance;
        d->result.valid = !(d->result.baseline.saturated ||
                            d->result.endpoint.saturated);
        d->stage = PHX_DRYCHEM_STAGE_DONE;
        return ESP_OK;
    }
    return ESP_ERR_INVALID_STATE;
}

esp_err_t phx_drychem_tick(phx_drychem_t *d, uint32_t now_ms) {
    if (!d) return ESP_ERR_INVALID_ARG;
    if (d->stage != PHX_DRYCHEM_STAGE_INCUBATING) return ESP_OK;
    if (!d->incubation_clock_started) {
        d->incubation_started_ms = now_ms;
        d->incubation_clock_started = true;
    }
    if (now_ms - d->incubation_started_ms >= d->params.incubation_ms) {
        d->stage = PHX_DRYCHEM_STAGE_ENDPOINT_PENDING;
    }
    return ESP_OK;
}

esp_err_t phx_drychem_get_result(const phx_drychem_t *d, phx_drychem_result_t *out) {
    if (!d || !out) return ESP_ERR_INVALID_ARG;
    *out = d->result;
    return d->stage == PHX_DRYCHEM_STAGE_DONE ? ESP_OK : ESP_ERR_INVALID_STATE;
}

const char *phx_drychem_stage_str(phx_drychem_stage_t s) {
    switch (s) {
        case PHX_DRYCHEM_STAGE_IDLE:               return "idle";
        case PHX_DRYCHEM_STAGE_BASELINE_PENDING:   return "baseline_pending";
        case PHX_DRYCHEM_STAGE_INCUBATING:         return "incubating";
        case PHX_DRYCHEM_STAGE_ENDPOINT_PENDING:   return "endpoint_pending";
        case PHX_DRYCHEM_STAGE_DONE:               return "done";
        case PHX_DRYCHEM_STAGE_FAILED:             return "failed";
        default:                                   return "unknown";
    }
}
