/*
 * Phoenix color chart detection and 3x3 correction matrix solver.
 *
 * Math is standard linear-least-squares on a 3xN system. We don't
 * pull in BLAS — the 3x3 normal equations are small enough to invert
 * inline.
 */

#include "phx_color_chart.h"

#include <math.h>
#include <string.h>

static uint8_t clamp_u8(int v) {
    if (v < 0)   return 0;
    if (v > 255) return 255;
    return (uint8_t)v;
}

esp_err_t phx_chart_extract_means(const uint8_t *rgb888,
                                  uint16_t width, uint16_t height,
                                  const phx_chart_layout_t *layout,
                                  phx_chart_calibration_t *out) {
    if (!rgb888 || !layout || !out) return ESP_ERR_INVALID_ARG;
    if (layout->patch_count == 0 || layout->patch_count > PHX_COLOR_CHART_MAX_PATCHES) {
        return ESP_ERR_INVALID_ARG;
    }
    memset(out, 0, sizeof(*out));
    out->patch_count = layout->patch_count;

    for (uint8_t i = 0; i < layout->patch_count; ++i) {
        const phx_chart_patch_def_t *p = &layout->patches[i];
        out->patches[i].ref_r = p->ref_r;
        out->patches[i].ref_g = p->ref_g;
        out->patches[i].ref_b = p->ref_b;
        if ((uint32_t)p->rect.x + p->rect.w > width ||
            (uint32_t)p->rect.y + p->rect.h > height ||
            p->rect.w == 0 || p->rect.h == 0) {
            out->patches[i].too_few_pixels = true;
            continue;
        }

        uint64_t sumR = 0, sumG = 0, sumB = 0;
        uint32_t sat_n = 0;
        uint32_t n = (uint32_t)p->rect.w * p->rect.h;
        for (uint16_t y = 0; y < p->rect.h; ++y) {
            const uint8_t *row = &rgb888[((uint32_t)(p->rect.y + y) * width
                                          + p->rect.x) * 3u];
            for (uint16_t x = 0; x < p->rect.w; ++x) {
                uint8_t r = row[3 * x + 0];
                uint8_t g = row[3 * x + 1];
                uint8_t b = row[3 * x + 2];
                sumR += r; sumG += g; sumB += b;
                if (r >= 252 || g >= 252 || b >= 252 ||
                    r <= 3   || g <= 3   || b <= 3) sat_n++;
            }
        }
        out->patches[i].measured_r = (uint8_t)(sumR / n);
        out->patches[i].measured_g = (uint8_t)(sumG / n);
        out->patches[i].measured_b = (uint8_t)(sumB / n);
        out->patches[i].saturated = (sat_n * 100u / n) > 20u;
    }
    return ESP_OK;
}

/* Invert a 3x3 matrix in place. Returns false if singular. */
static bool invert_3x3(float m[9]) {
    float a = m[0], b = m[1], c = m[2];
    float d = m[3], e = m[4], f = m[5];
    float g = m[6], h = m[7], i = m[8];

    float A =  (e*i - f*h);
    float B = -(d*i - f*g);
    float C =  (d*h - e*g);
    float D = -(b*i - c*h);
    float E =  (a*i - c*g);
    float F = -(a*h - b*g);
    float G =  (b*f - c*e);
    float H = -(a*f - c*d);
    float I =  (a*e - b*d);

    float det = a * A + b * B + c * C;
    if (fabsf(det) < 1e-9f) return false;
    float inv = 1.0f / det;

    m[0] = A * inv; m[1] = D * inv; m[2] = G * inv;
    m[3] = B * inv; m[4] = E * inv; m[5] = H * inv;
    m[6] = C * inv; m[7] = F * inv; m[8] = I * inv;
    return true;
}

esp_err_t phx_chart_solve_matrix(phx_chart_calibration_t *cal) {
    if (!cal) return ESP_ERR_INVALID_ARG;
    if (cal->patch_count < 3) return ESP_ERR_INVALID_ARG;

    float A[9] = {0}; /* P_m * P_m^T */
    float B[9] = {0}; /* P_ref * P_m^T */

    uint8_t used = 0;
    for (uint8_t i = 0; i < cal->patch_count; ++i) {
        const phx_chart_patch_result_t *p = &cal->patches[i];
        if (p->too_few_pixels || p->saturated) continue;

        float m[3] = { (float)p->measured_r, (float)p->measured_g, (float)p->measured_b };
        float r[3] = { (float)p->ref_r,      (float)p->ref_g,      (float)p->ref_b      };

        for (int row = 0; row < 3; ++row) {
            for (int col = 0; col < 3; ++col) {
                A[row * 3 + col] += m[row] * m[col];
                B[row * 3 + col] += r[row] * m[col];
            }
        }
        used++;
    }
    if (used < 3) return ESP_ERR_INVALID_STATE;
    if (!invert_3x3(A)) return ESP_ERR_INVALID_STATE;

    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            float acc = 0.0f;
            for (int k = 0; k < 3; ++k) acc += B[row * 3 + k] * A[k * 3 + col];
            cal->correction_matrix[row * 3 + col] = acc;
        }
    }

    float err_acc = 0.0f;
    used = 0;
    for (uint8_t i = 0; i < cal->patch_count; ++i) {
        const phx_chart_patch_result_t *p = &cal->patches[i];
        if (p->too_few_pixels || p->saturated) continue;
        uint8_t cr, cg, cb;
        phx_chart_apply_matrix(cal->correction_matrix,
                               p->measured_r, p->measured_g, p->measured_b,
                               &cr, &cg, &cb);
        float dr = (float)cr - (float)p->ref_r;
        float dg = (float)cg - (float)p->ref_g;
        float db = (float)cb - (float)p->ref_b;
        err_acc += dr * dr + dg * dg + db * db;
        used++;
    }
    cal->residual_rms = (used > 0) ? sqrtf(err_acc / (used * 3.0f)) : 0.0f;
    cal->matrix_valid = true;
    return ESP_OK;
}

void phx_chart_apply_matrix(const float matrix[9],
                            uint8_t in_r, uint8_t in_g, uint8_t in_b,
                            uint8_t *out_r, uint8_t *out_g, uint8_t *out_b) {
    if (!matrix) {
        if (out_r) *out_r = in_r;
        if (out_g) *out_g = in_g;
        if (out_b) *out_b = in_b;
        return;
    }
    float r = matrix[0] * in_r + matrix[1] * in_g + matrix[2] * in_b;
    float g = matrix[3] * in_r + matrix[4] * in_g + matrix[5] * in_b;
    float b = matrix[6] * in_r + matrix[7] * in_g + matrix[8] * in_b;
    if (out_r) *out_r = clamp_u8((int)(r + 0.5f));
    if (out_g) *out_g = clamp_u8((int)(g + 0.5f));
    if (out_b) *out_b = clamp_u8((int)(b + 0.5f));
}

typedef struct {
    float slope;
    float offset;
    float r2;
} phx_linear_fit_t;

static esp_err_t solve_channel_linear(const phx_chart_calibration_t *cal,
                                      uint8_t channel,
                                      phx_linear_fit_t *fit,
                                      uint8_t *used_out) {
    if (!cal || !fit || !used_out || channel > 2u) return ESP_ERR_INVALID_ARG;

    float sum_x = 0.0f, sum_y = 0.0f;
    uint8_t used = 0u;
    for (uint8_t i = 0; i < cal->patch_count; ++i) {
        const phx_chart_patch_result_t *p = &cal->patches[i];
        if (p->too_few_pixels || p->saturated) continue;
        const uint8_t measured[3] = {p->measured_r, p->measured_g, p->measured_b};
        const uint8_t reference[3] = {p->ref_r, p->ref_g, p->ref_b};
        sum_x += (float)measured[channel];
        sum_y += (float)reference[channel];
        used++;
    }
    if (used < 3u) return ESP_ERR_INVALID_STATE;

    float mean_x = sum_x / (float)used;
    float mean_y = sum_y / (float)used;
    float sxx = 0.0f, sxy = 0.0f, syy = 0.0f;
    for (uint8_t i = 0; i < cal->patch_count; ++i) {
        const phx_chart_patch_result_t *p = &cal->patches[i];
        if (p->too_few_pixels || p->saturated) continue;
        const uint8_t measured[3] = {p->measured_r, p->measured_g, p->measured_b};
        const uint8_t reference[3] = {p->ref_r, p->ref_g, p->ref_b};
        float dx = (float)measured[channel] - mean_x;
        float dy = (float)reference[channel] - mean_y;
        sxx += dx * dx;
        sxy += dx * dy;
        syy += dy * dy;
    }
    if (sxx < 1e-6f || syy < 1e-6f) return ESP_ERR_INVALID_STATE;

    fit->slope = sxy / sxx;
    fit->offset = mean_y - fit->slope * mean_x;
    fit->r2 = (sxy * sxy) / (sxx * syy);
    if (!isfinite(fit->slope) || !isfinite(fit->offset) || !isfinite(fit->r2)) {
        return ESP_ERR_INVALID_STATE;
    }
    if (fit->r2 < 0.0f) fit->r2 = 0.0f;
    if (fit->r2 > 1.0f) fit->r2 = 1.0f;
    *used_out = used;
    return ESP_OK;
}

esp_err_t phx_chart_solve_linear_rgb(const phx_chart_calibration_t *cal,
                                     float min_r2,
                                     phx_chart_linear_rgb_cal_t *out) {
    if (!cal || !out) return ESP_ERR_INVALID_ARG;
    if (cal->patch_count < 3u || cal->patch_count > PHX_COLOR_CHART_MAX_PATCHES) {
        return ESP_ERR_INVALID_ARG;
    }
    memset(out, 0, sizeof(*out));
    out->min_r2 = (min_r2 > 0.0f && min_r2 <= 1.0f) ? min_r2 : 0.98f;

    phx_linear_fit_t r = {0}, g = {0}, b = {0};
    uint8_t used_r = 0u, used_g = 0u, used_b = 0u;
    esp_err_t e = solve_channel_linear(cal, 0u, &r, &used_r);
    if (e != ESP_OK) return e;
    e = solve_channel_linear(cal, 1u, &g, &used_g);
    if (e != ESP_OK) return e;
    e = solve_channel_linear(cal, 2u, &b, &used_b);
    if (e != ESP_OK) return e;

    out->slope_r = r.slope;
    out->offset_r = r.offset;
    out->r2_r = r.r2;
    out->slope_g = g.slope;
    out->offset_g = g.offset;
    out->r2_g = g.r2;
    out->slope_b = b.slope;
    out->offset_b = b.offset;
    out->r2_b = b.r2;
    out->used_patches = used_r;
    if (used_g < out->used_patches) out->used_patches = used_g;
    if (used_b < out->used_patches) out->used_patches = used_b;
    out->valid = out->r2_r >= out->min_r2 &&
                 out->r2_g >= out->min_r2 &&
                 out->r2_b >= out->min_r2;
    return ESP_OK;
}

void phx_chart_apply_linear_rgb(const phx_chart_linear_rgb_cal_t *cal,
                                uint8_t in_r, uint8_t in_g, uint8_t in_b,
                                uint8_t *out_r, uint8_t *out_g, uint8_t *out_b) {
    if (!cal) {
        if (out_r) *out_r = in_r;
        if (out_g) *out_g = in_g;
        if (out_b) *out_b = in_b;
        return;
    }
    if (out_r) *out_r = clamp_u8((int)(cal->slope_r * in_r + cal->offset_r + 0.5f));
    if (out_g) *out_g = clamp_u8((int)(cal->slope_g * in_g + cal->offset_g + 0.5f));
    if (out_b) *out_b = clamp_u8((int)(cal->slope_b * in_b + cal->offset_b + 0.5f));
}

esp_err_t phx_chart_calibrate(const uint8_t *rgb888,
                              uint16_t width, uint16_t height,
                              const phx_chart_layout_t *layout,
                              phx_chart_calibration_t *out) {
    esp_err_t e = phx_chart_extract_means(rgb888, width, height, layout, out);
    if (e != ESP_OK) return e;
    return phx_chart_solve_matrix(out);
}

/* ----- quality metrics ----- */

static float patch_grey(const phx_chart_patch_result_t *p) {
    /* Rec.601 luma — standard greyscale approximation. */
    return 0.299f * (float)p->measured_r
         + 0.587f * (float)p->measured_g
         + 0.114f * (float)p->measured_b;
}

static float ref_grey(const phx_chart_patch_result_t *p) {
    return 0.299f * (float)p->ref_r
         + 0.587f * (float)p->ref_g
         + 0.114f * (float)p->ref_b;
}

/* Max pairwise drift across the indexed patches, normalised by the
 * mean intensity of the group. Returns 0 if fewer than 2 patches. */
static float pairwise_drift(const phx_chart_calibration_t *cal,
                            const uint8_t *idx, uint8_t n) {
    if (n < 2) return 0.0f;
    float vals[4];
    if (n > 4) n = 4;
    for (uint8_t i = 0; i < n; ++i) {
        vals[i] = patch_grey(&cal->patches[idx[i]]);
    }
    float sum = 0.0f;
    for (uint8_t i = 0; i < n; ++i) sum += vals[i];
    float mean = sum / (float)n;
    if (mean < 1.0f) mean = 1.0f;  /* avoid div-by-zero on pure black */
    float max_diff = 0.0f;
    for (uint8_t i = 0; i < n; ++i) {
        for (uint8_t j = i + 1; j < n; ++j) {
            float d = fabsf(vals[i] - vals[j]);
            if (d > max_diff) max_diff = d;
        }
    }
    return max_diff / mean;
}

esp_err_t phx_chart_compute_quality(const phx_chart_calibration_t *cal,
                                    const uint8_t *dark_indices, uint8_t n_dark,
                                    const uint8_t *white_indices, uint8_t n_white,
                                    uint8_t gold_index,
                                    uint8_t hemoglobin_index,
                                    phx_chart_quality_t *out) {
    if (!cal || !out) return ESP_ERR_INVALID_ARG;
    memset(out, 0, sizeof(*out));
    if (cal->patch_count == 0) return ESP_ERR_INVALID_ARG;

    /* Validate indices. */
    if (n_dark > 0 && !dark_indices)   return ESP_ERR_INVALID_ARG;
    if (n_white > 0 && !white_indices) return ESP_ERR_INVALID_ARG;
    for (uint8_t i = 0; i < n_dark; ++i)
        if (dark_indices[i] >= cal->patch_count)  return ESP_ERR_INVALID_ARG;
    for (uint8_t i = 0; i < n_white; ++i)
        if (white_indices[i] >= cal->patch_count) return ESP_ERR_INVALID_ARG;

    out->dark_drift  = pairwise_drift(cal, dark_indices,  n_dark);
    out->white_drift = pairwise_drift(cal, white_indices, n_white);

    /* White reference mean for ratio anchoring. */
    float white_mean = 0.0f;
    if (n_white > 0) {
        for (uint8_t i = 0; i < n_white; ++i) {
            white_mean += patch_grey(&cal->patches[white_indices[i]]);
        }
        white_mean /= (float)n_white;
    }

    if (gold_index != 0xFFu && gold_index < cal->patch_count) {
        out->gold_np_reference     = patch_grey(&cal->patches[gold_index]);
        out->gold_np_to_white_ratio = (white_mean > 1.0f)
            ? (out->gold_np_reference / white_mean) : 0.0f;
    }
    if (hemoglobin_index != 0xFFu && hemoglobin_index < cal->patch_count) {
        out->hemoglobin_reference = (float)cal->patches[hemoglobin_index].measured_r;
    }

    /* Linearity R² of measured-grey vs ref-grey across all patches. */
    float sum_m = 0.0f, sum_r = 0.0f;
    for (uint8_t i = 0; i < cal->patch_count; ++i) {
        sum_m += patch_grey(&cal->patches[i]);
        sum_r += ref_grey(&cal->patches[i]);
    }
    float mean_m = sum_m / (float)cal->patch_count;
    float mean_r = sum_r / (float)cal->patch_count;
    float sxx = 0.0f, sxy = 0.0f, syy = 0.0f;
    for (uint8_t i = 0; i < cal->patch_count; ++i) {
        float dx = ref_grey(&cal->patches[i])      - mean_r;
        float dy = patch_grey(&cal->patches[i])    - mean_m;
        sxx += dx * dx;
        sxy += dx * dy;
        syy += dy * dy;
    }
    if (sxx > 1e-6f && syy > 1e-6f) {
        float r = sxy / sqrtf(sxx * syy);
        out->linearity_r_squared = r * r;
    } else {
        out->linearity_r_squared = 0.0f;
    }

    /* Validity gate: drift below 10% and linearity above 0.95. */
    out->is_valid = (out->dark_drift  < 0.10f)
                 && (out->white_drift < 0.10f)
                 && (out->linearity_r_squared > 0.95f);
    return ESP_OK;
}

esp_err_t phx_chart_quality_11strip(const phx_chart_calibration_t *cal,
                                    phx_chart_quality_t *out) {
    if (!cal || !out) return ESP_ERR_INVALID_ARG;
    if (cal->patch_count != 11) return ESP_ERR_INVALID_ARG;
    static const uint8_t dark[2]  = { 0, 5 };
    static const uint8_t white[3] = { 1, 6, 10 };
    return phx_chart_compute_quality(cal, dark, 2, white, 3,
                                     2 /*gold*/, 9 /*hemoglobin*/, out);
}
