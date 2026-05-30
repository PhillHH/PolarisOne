/*
 * Phoenix measurement pipeline — clean-room implementation.
 *
 * See phx_measurement.h for the public contract.
 *
 * Algorithmic basis (no proprietary reference):
 *   1. Average pixel intensity across the narrow strip axis to produce a
 *      1D brightness profile along the long axis.
 *   2. Smooth with a moving-average kernel.
 *   3. Estimate baseline from the local high-percentile window — a strip
 *      line is darker than its surroundings, so the baseline is the
 *      "bright background" rolling reference.
 *   4. Look for local minima (dark dips) inside a search window around
 *      the expected position of each line.
 *   5. Refine the peak position with parabolic interpolation of the three
 *      samples around the minimum.
 *   6. Integrate area-under-baseline over the full-width-half-maximum.
 *   7. SNR = depth / noise (residual stddev outside peaks).
 *   8. Ratio = test.area / control.area; control absence invalidates test.
 */

#include "phx_measurement.h"

#include "phx_deconv.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static uint16_t clamp_u16(int32_t v, uint16_t lo, uint16_t hi) {
    if (v < (int32_t)lo) return lo;
    if (v > (int32_t)hi) return hi;
    return (uint16_t)v;
}

phx_measurement_params_t phx_measurement_params_default(void) {
    phx_measurement_params_t p = {
        .expected_control_pos = 0,
        .expected_test_pos = 0,
        .search_window = 30,
        .smoothing_kernel = 5,
        .baseline_window = 31,
        .snr_threshold = 3.0f,
        .saturation_fraction = 0.02f,
    };
    return p;
}

phx_peak_scan_params_t phx_peak_scan_params_default(void) {
    phx_peak_scan_params_t p = {
        .min_position = 1,
        .max_position = 0,
        .min_spacing = 8,
        .max_peaks = PHX_MAX_PEAKS_PER_STRIP,
        .snr_threshold = 3.0f,
        .deconvolve_overlaps = true,
        .deconv_overlap_factor = 2.0f,
    };
    return p;
}

phx_derivative_peak_params_t phx_derivative_peak_params_default(void) {
    phx_derivative_peak_params_t p = {
        .min_position = 1,
        .max_position = 0,
        .min_spacing = 8,
        .max_peaks = PHX_MAX_PEAKS_PER_STRIP,
        .median_window = 15,
        .derivative_smoothing = 3,
        .snr_threshold = 3.0f,
        .min_depth = 0.0f,
        .boundary_fraction = 0.05f,
    };
    return p;
}

phx_measurement_error_t phx_extract_profile(
    const phx_image_t *image,
    const phx_strip_roi_t *roi,
    float *profile_out,
    uint16_t profile_capacity,
    uint16_t *profile_len_out) {

    if (!image || !roi || !profile_out || !profile_len_out) {
        return PHX_MEAS_ERR_NULL_INPUT;
    }
    if (!image->pixels || image->width == 0 || image->height == 0) {
        return PHX_MEAS_ERR_NULL_INPUT;
    }
    if (roi->width == 0 || roi->height == 0) {
        return PHX_MEAS_ERR_BAD_ROI;
    }
    if ((uint32_t)roi->x + roi->width > image->width ||
        (uint32_t)roi->y + roi->height > image->height) {
        return PHX_MEAS_ERR_BAD_ROI;
    }

    uint16_t long_len = (roi->axis == PHX_AXIS_HORIZONTAL) ? roi->width : roi->height;
    uint16_t cross_len = (roi->axis == PHX_AXIS_HORIZONTAL) ? roi->height : roi->width;

    if (long_len < 3) {
        return PHX_MEAS_ERR_TOO_FEW_PIXELS;
    }
    if (long_len > profile_capacity) {
        return PHX_MEAS_ERR_PROFILE_OVERFLOW;
    }
    if (cross_len < 3) {
        return PHX_MEAS_ERR_TOO_FEW_PIXELS;
    }

    for (uint16_t i = 0; i < long_len; ++i) {
        uint32_t sum = 0;
        for (uint16_t j = 0; j < cross_len; ++j) {
            uint16_t px = (roi->axis == PHX_AXIS_HORIZONTAL)
                ? (uint16_t)(roi->x + i)
                : (uint16_t)(roi->x + j);
            uint16_t py = (roi->axis == PHX_AXIS_HORIZONTAL)
                ? (uint16_t)(roi->y + j)
                : (uint16_t)(roi->y + i);
            sum += image->pixels[(uint32_t)py * image->width + px];
        }
        profile_out[i] = (float)sum / (float)cross_len;
    }
    *profile_len_out = long_len;
    return PHX_MEAS_OK;
}

void phx_smooth_profile(float *profile, uint16_t len, uint8_t kernel_width) {
    if (!profile || len == 0 || kernel_width < 3) {
        return;
    }
    if ((kernel_width % 2) == 0) {
        kernel_width += 1;
    }
    uint16_t half = (uint16_t)(kernel_width / 2);

    float tmp[PHX_MAX_PROFILE_LEN];
    if (len > PHX_MAX_PROFILE_LEN) {
        return;
    }
    memcpy(tmp, profile, sizeof(float) * len);

    for (uint16_t i = 0; i < len; ++i) {
        int32_t lo = (int32_t)i - (int32_t)half;
        int32_t hi = (int32_t)i + (int32_t)half;
        if (lo < 0) lo = 0;
        if (hi >= (int32_t)len) hi = (int32_t)len - 1;

        float acc = 0.0f;
        uint16_t n = 0;
        for (int32_t k = lo; k <= hi; ++k) {
            acc += tmp[k];
            n++;
        }
        profile[i] = (n > 0) ? acc / (float)n : tmp[i];
    }
}

static int cmp_float(const void *a, const void *b) {
    float fa = *(const float *)a;
    float fb = *(const float *)b;
    if (fa < fb) return -1;
    if (fa > fb) return 1;
    return 0;
}

void phx_estimate_baseline(const float *profile, uint16_t len, uint8_t window, float *baseline_out) {
    if (!profile || !baseline_out || len == 0) {
        return;
    }
    if (window < 5) window = 5;
    if ((window % 2) == 0) window += 1;
    uint16_t half = (uint16_t)(window / 2);

    float buf[64];
    if (window > 64) window = 63;

    for (uint16_t i = 0; i < len; ++i) {
        int32_t lo = (int32_t)i - (int32_t)half;
        int32_t hi = (int32_t)i + (int32_t)half;
        if (lo < 0) lo = 0;
        if (hi >= (int32_t)len) hi = (int32_t)len - 1;

        uint16_t n = 0;
        for (int32_t k = lo; k <= hi && n < 64; ++k) {
            buf[n++] = profile[k];
        }
        qsort(buf, n, sizeof(float), cmp_float);
        // Bright background = upper portion of distribution.
        uint16_t pick = (uint16_t)((float)n * 0.75f);
        if (pick >= n) pick = (uint16_t)(n - 1);
        baseline_out[i] = buf[pick];
    }
}

void phx_estimate_median_baseline(const float *profile,
                                  uint16_t len,
                                  uint8_t window,
                                  float *baseline_out) {
    if (!profile || !baseline_out || len == 0) {
        return;
    }
    if (window < 5) window = 5;
    if ((window % 2) == 0) window += 1;
    if (window > 63) window = 63;
    uint16_t half = (uint16_t)(window / 2);
    float buf[64];

    for (uint16_t i = 0; i < len; ++i) {
        int32_t lo = (int32_t)i - (int32_t)half;
        int32_t hi = (int32_t)i + (int32_t)half;
        if (lo < 0) lo = 0;
        if (hi >= (int32_t)len) hi = (int32_t)len - 1;

        uint16_t n = 0;
        for (int32_t k = lo; k <= hi && n < 64; ++k) {
            buf[n++] = profile[k];
        }
        qsort(buf, n, sizeof(float), cmp_float);
        baseline_out[i] = buf[n / 2u];
    }
}

static float residual_stddev(const float *profile, const float *baseline, uint16_t len) {
    if (len < 4) return 1.0f;
    double mean = 0.0;
    for (uint16_t i = 0; i < len; ++i) {
        mean += (double)(profile[i] - baseline[i]);
    }
    mean /= (double)len;

    double var = 0.0;
    for (uint16_t i = 0; i < len; ++i) {
        double d = (double)(profile[i] - baseline[i]) - mean;
        var += d * d;
    }
    var /= (double)(len - 1);
    float sd = (float)sqrt(var);
    return (sd < 0.5f) ? 0.5f : sd;
}

static int cmp_peak_area_desc(const void *a, const void *b);
static int cmp_peak_pos_asc(const void *a, const void *b);

static float peak_depth_at(const float *profile, const float *baseline, uint16_t idx) {
    float d = baseline[idx] - profile[idx];
    return (d > 0.0f) ? d : 0.0f;
}

static float local_depth_mean(const float *profile,
                              const float *baseline,
                              uint16_t len,
                              uint16_t center,
                              uint8_t window) {
    if (window < 1) window = 1;
    if ((window % 2) == 0) window += 1;
    uint16_t half = (uint16_t)(window / 2u);
    int32_t lo = (int32_t)center - (int32_t)half;
    int32_t hi = (int32_t)center + (int32_t)half;
    if (lo < 0) lo = 0;
    if (hi >= (int32_t)len) hi = (int32_t)len - 1;

    float acc = 0.0f;
    uint16_t n = 0u;
    for (int32_t i = lo; i <= hi; ++i) {
        acc += peak_depth_at(profile, baseline, (uint16_t)i);
        n++;
    }
    return (n > 0u) ? acc / (float)n : 0.0f;
}

static phx_peak_t derivative_peak_from_center(const float *profile,
                                              const float *baseline,
                                              uint16_t len,
                                              uint16_t center,
                                              float noise,
                                              const phx_derivative_peak_params_t *p) {
    phx_peak_t peak = {0};
    if (!profile || !baseline || !p || len < 3u || center == 0u || center >= len - 1u) {
        return peak;
    }

    float height = peak_depth_at(profile, baseline, center);
    if (height <= 0.0f || height < p->min_depth) {
        return peak;
    }

    float snr = height / ((noise > 0.5f) ? noise : 0.5f);
    if (snr < p->snr_threshold) {
        return peak;
    }

    float boundary = height * p->boundary_fraction;
    if (boundary < noise) boundary = noise;
    if (boundary < 0.5f) boundary = 0.5f;

    uint16_t left = center;
    while (left > 0u && peak_depth_at(profile, baseline, left) > boundary) {
        left--;
    }
    uint16_t right = center;
    while (right < len - 1u && peak_depth_at(profile, baseline, right) > boundary) {
        right++;
    }
    if (right <= left) {
        return peak;
    }

    float area = 0.0f;
    float weighted = 0.0f;
    for (uint16_t i = left; i <= right; ++i) {
        float d = peak_depth_at(profile, baseline, i);
        if (d <= 0.0f) continue;
        area += d;
        weighted += d * (float)i;
    }
    if (area <= 0.0f) {
        return peak;
    }

    peak.detected = true;
    peak.position = (uint16_t)(weighted / area + 0.5f);
    peak.depth = height;
    peak.area = area;
    peak.snr = snr;
    peak.fwhm = (float)(right - left + 1u);
    peak.baseline_at_peak = baseline[center];
    return peak;
}

phx_measurement_error_t phx_find_peaks_median_derivative(
    const float *profile,
    uint16_t len,
    const phx_derivative_peak_params_t *params,
    float *baseline_out,
    phx_peak_set_t *peaks_out) {

    if (!profile || !baseline_out || !peaks_out) {
        return PHX_MEAS_ERR_NULL_INPUT;
    }
    memset(peaks_out, 0, sizeof(*peaks_out));
    if (len < 5u) {
        return PHX_MEAS_ERR_TOO_FEW_PIXELS;
    }
    if (len > PHX_MAX_PROFILE_LEN) {
        return PHX_MEAS_ERR_PROFILE_OVERFLOW;
    }

    phx_derivative_peak_params_t p = params ? *params : phx_derivative_peak_params_default();
    if (p.min_position < 2u) p.min_position = 2u;
    uint16_t max_pos = (p.max_position == 0u || p.max_position >= len - 2u)
        ? (uint16_t)(len - 3u)
        : p.max_position;
    if (max_pos <= p.min_position) {
        return PHX_MEAS_ERR_BAD_ROI;
    }
    if (p.min_spacing == 0u) p.min_spacing = 1u;
    if (p.max_peaks == 0u || p.max_peaks > PHX_MAX_PEAKS_PER_STRIP) {
        p.max_peaks = PHX_MAX_PEAKS_PER_STRIP;
    }
    if (p.median_window < 5u) p.median_window = 5u;
    if ((p.median_window % 2u) == 0u) p.median_window++;
    if (p.derivative_smoothing < 1u) p.derivative_smoothing = 1u;
    if ((p.derivative_smoothing % 2u) == 0u) p.derivative_smoothing++;
    if (p.snr_threshold <= 0.0f) p.snr_threshold = 3.0f;
    if (p.boundary_fraction <= 0.0f || p.boundary_fraction > 0.5f) {
        p.boundary_fraction = 0.05f;
    }

    phx_estimate_median_baseline(profile, len, p.median_window, baseline_out);
    float noise = residual_stddev(profile, baseline_out, len);

    phx_peak_t candidates[PHX_MAX_PEAKS_PER_STRIP * 4u];
    uint8_t candidate_count = 0u;
    for (uint16_t i = p.min_position; i <= max_pos; ++i) {
        float left = local_depth_mean(profile, baseline_out, len,
                                      (uint16_t)(i - 1u), p.derivative_smoothing);
        float mid = local_depth_mean(profile, baseline_out, len, i,
                                     p.derivative_smoothing);
        float right = local_depth_mean(profile, baseline_out, len,
                                       (uint16_t)(i + 1u), p.derivative_smoothing);
        bool zero_crossing_peak = (mid >= left) && (mid > right) &&
                                  (mid - left >= -0.01f) && (right - mid < 0.0f);
        if (!zero_crossing_peak) {
            continue;
        }

        phx_peak_t pk = derivative_peak_from_center(profile, baseline_out, len,
                                                    i, noise, &p);
        if (!pk.detected) {
            continue;
        }

        if (candidate_count < (uint8_t)(sizeof(candidates) / sizeof(candidates[0]))) {
            candidates[candidate_count++] = pk;
        } else {
            uint8_t weakest = 0u;
            for (uint8_t k = 1u; k < candidate_count; ++k) {
                if (candidates[k].area < candidates[weakest].area) weakest = k;
            }
            if (pk.area > candidates[weakest].area) {
                candidates[weakest] = pk;
            }
        }
    }

    qsort(candidates, candidate_count, sizeof(candidates[0]), cmp_peak_area_desc);
    for (uint8_t i = 0u; i < candidate_count && peaks_out->count < p.max_peaks; ++i) {
        bool too_close = false;
        for (uint8_t j = 0u; j < peaks_out->count; ++j) {
            int32_t d = (int32_t)candidates[i].position -
                        (int32_t)peaks_out->peaks[j].position;
            if (d < 0) d = -d;
            if ((uint16_t)d < p.min_spacing) {
                too_close = true;
                break;
            }
        }
        if (!too_close) {
            peaks_out->peaks[peaks_out->count++] = candidates[i];
        }
    }
    qsort(peaks_out->peaks, peaks_out->count, sizeof(peaks_out->peaks[0]), cmp_peak_pos_asc);
    return PHX_MEAS_OK;
}

static phx_peak_t peak_from_minimum(
    const float *profile,
    const float *baseline,
    uint16_t len,
    uint16_t min_idx,
    float snr_threshold) {

    phx_peak_t peak = {0};
    peak.detected = false;

    if (!profile || !baseline || len < 3 || min_idx == 0 || min_idx >= len - 1) {
        return peak;
    }

    float min_diff = profile[min_idx] - baseline[min_idx];
    if (min_diff >= 0.0f) {
        return peak;
    }

    float ym1 = profile[min_idx - 1] - baseline[min_idx - 1];
    float y0  = profile[min_idx]     - baseline[min_idx];
    float yp1 = profile[min_idx + 1] - baseline[min_idx + 1];
    float denom = (ym1 - 2.0f * y0 + yp1);
    float offset = 0.0f;
    if (fabsf(denom) > 1e-6f) {
        offset = 0.5f * (ym1 - yp1) / denom;
        offset = clampf(offset, -1.0f, 1.0f);
    }
    float refined_pos = (float)min_idx + offset;
    float refined_depth = -y0 + 0.25f * (ym1 - yp1) * offset;

    float noise = residual_stddev(profile, baseline, len);
    float snr = refined_depth / noise;
    if (snr < snr_threshold) {
        return peak;
    }

    float half_depth = 0.5f * refined_depth;
    uint16_t left = min_idx;
    while (left > 0 && (baseline[left] - profile[left]) >= half_depth) {
        left--;
    }
    uint16_t right = min_idx;
    while (right < len - 1 && (baseline[right] - profile[right]) >= half_depth) {
        right++;
    }
    float fwhm = (float)(right - left);

    float area = 0.0f;
    for (uint16_t i = left; i <= right; ++i) {
        float d = baseline[i] - profile[i];
        if (d > 0.0f) area += d;
    }

    peak.detected = true;
    peak.position = (uint16_t)(refined_pos + 0.5f);
    peak.depth = refined_depth;
    peak.area = area;
    peak.snr = snr;
    peak.fwhm = fwhm;
    peak.baseline_at_peak = baseline[min_idx];
    return peak;
}

phx_peak_t phx_find_peak(
    const float *profile,
    const float *baseline,
    uint16_t len,
    uint16_t expected_pos,
    uint16_t search_window,
    float snr_threshold) {

    phx_peak_t peak = {0};
    peak.detected = false;

    if (!profile || !baseline || len == 0) {
        return peak;
    }

    uint16_t lo = clamp_u16((int32_t)expected_pos - (int32_t)search_window, 1, (uint16_t)(len - 2));
    uint16_t hi = clamp_u16((int32_t)expected_pos + (int32_t)search_window, 1, (uint16_t)(len - 2));
    if (hi <= lo) {
        return peak;
    }

    uint16_t min_idx = lo;
    float min_diff = profile[lo] - baseline[lo];
    for (uint16_t i = lo + 1; i <= hi; ++i) {
        float d = profile[i] - baseline[i];
        if (d < min_diff) {
            min_diff = d;
            min_idx = i;
        }
    }

    if (min_diff >= 0.0f) {
        return peak;
    }

    return peak_from_minimum(profile, baseline, len, min_idx, snr_threshold);
}

static int cmp_peak_area_desc(const void *a, const void *b) {
    const phx_peak_t *pa = (const phx_peak_t *)a;
    const phx_peak_t *pb = (const phx_peak_t *)b;
    if (pa->area > pb->area) return -1;
    if (pa->area < pb->area) return 1;
    return 0;
}

static int cmp_peak_pos_asc(const void *a, const void *b) {
    const phx_peak_t *pa = (const phx_peak_t *)a;
    const phx_peak_t *pb = (const phx_peak_t *)b;
    if (pa->position < pb->position) return -1;
    if (pa->position > pb->position) return 1;
    return 0;
}

static bool peak_set_has_overlap(const phx_peak_set_t *peaks, float overlap_factor) {
    if (!peaks || peaks->count < 2) {
        return false;
    }
    if (overlap_factor <= 0.0f) {
        overlap_factor = 2.0f;
    }
    for (uint8_t i = 1; i < peaks->count; ++i) {
        const phx_peak_t *a = &peaks->peaks[i - 1];
        const phx_peak_t *b = &peaks->peaks[i];
        uint16_t spacing = (a->position > b->position)
            ? (uint16_t)(a->position - b->position)
            : (uint16_t)(b->position - a->position);
        float fwhm = (a->fwhm > b->fwhm) ? a->fwhm : b->fwhm;
        if (fwhm > 0.0f && (float)spacing < overlap_factor * fwhm) {
            return true;
        }
    }
    return false;
}

static bool deconvolve_peak_set(
    const float *profile,
    const float *baseline,
    uint16_t len,
    const phx_peak_scan_params_t *params,
    phx_peak_set_t *peaks) {

    if (!profile || !baseline || !params || !peaks) {
        return false;
    }
    if (!params->deconvolve_overlaps ||
        peaks->count < 2 ||
        peaks->count > PHX_DECONV_MAX_COMPONENTS ||
        len > PHX_DECONV_MAX_LEN ||
        !peak_set_has_overlap(peaks, params->deconv_overlap_factor)) {
        return false;
    }

    float depth_profile[PHX_MAX_PROFILE_LEN];
    for (uint16_t i = 0; i < len; ++i) {
        float depth = baseline[i] - profile[i];
        depth_profile[i] = (depth > 0.0f) ? depth : 0.0f;
    }

    phx_gauss_comp_t init[PHX_DECONV_MAX_COMPONENTS] = {0};
    for (uint8_t i = 0; i < peaks->count; ++i) {
        const phx_peak_t *pk = &peaks->peaks[i];
        uint16_t pos = (pk->position < len) ? pk->position : (uint16_t)(len - 1);
        float sigma = (pk->fwhm > 0.0f) ? (pk->fwhm / 2.35482f) : 3.0f;
        if (sigma < 0.75f) sigma = 0.75f;
        if (sigma > (float)len * 0.25f) sigma = (float)len * 0.25f;
        init[i].amplitude = (depth_profile[pos] > pk->depth) ? depth_profile[pos] : pk->depth;
        init[i].center = (float)pk->position;
        init[i].sigma = sigma;
    }

    phx_deconv_config_t cfg = phx_deconv_config_default();
    cfg.seed ^= ((uint32_t)len << 8) ^ (uint32_t)peaks->count;

    phx_deconv_result_t fit = {0};
    if (!phx_deconv_fit(depth_profile, len, init, peaks->count, &cfg, &fit) ||
        !fit.ok ||
        fit.r_squared < 0.75f) {
        return false;
    }

    float noise = residual_stddev(profile, baseline, len);
    phx_peak_set_t refined = {0};
    for (uint8_t i = 0; i < fit.n && refined.count < peaks->count; ++i) {
        const phx_gauss_comp_t *c = &fit.comp[i];
        if (c->amplitude <= 0.0f || c->sigma <= 0.0f) {
            continue;
        }
        uint16_t pos = clamp_u16((int32_t)(c->center + 0.5f), 1, (uint16_t)(len - 2));
        phx_peak_t pk = {0};
        pk.detected = true;
        pk.position = pos;
        pk.depth = c->amplitude;
        pk.fwhm = 2.35482f * c->sigma;
        pk.area = 1.907f * c->amplitude * c->sigma; /* Gaussian area inside FWHM. */
        pk.snr = c->amplitude / noise;
        pk.baseline_at_peak = baseline[pos];
        refined.peaks[refined.count++] = pk;
    }

    if (refined.count != peaks->count) {
        return false;
    }
    qsort(refined.peaks, refined.count, sizeof(refined.peaks[0]), cmp_peak_pos_asc);
    *peaks = refined;
    return true;
}

phx_measurement_error_t phx_find_peaks(
    const float *profile,
    const float *baseline,
    uint16_t len,
    const phx_peak_scan_params_t *params,
    phx_peak_set_t *peaks_out) {

    if (!profile || !baseline || !peaks_out) {
        return PHX_MEAS_ERR_NULL_INPUT;
    }
    memset(peaks_out, 0, sizeof(*peaks_out));
    if (len < 3) {
        return PHX_MEAS_ERR_TOO_FEW_PIXELS;
    }

    phx_peak_scan_params_t p = params ? *params : phx_peak_scan_params_default();
    if (p.min_position < 1) p.min_position = 1;
    uint16_t max_pos = (p.max_position == 0 || p.max_position >= len - 1)
        ? (uint16_t)(len - 2)
        : p.max_position;
    if (max_pos <= p.min_position) {
        return PHX_MEAS_ERR_BAD_ROI;
    }
    if (p.min_spacing == 0) p.min_spacing = 1;
    if (p.max_peaks == 0 || p.max_peaks > PHX_MAX_PEAKS_PER_STRIP) {
        p.max_peaks = PHX_MAX_PEAKS_PER_STRIP;
    }
    if (p.snr_threshold <= 0.0f) p.snr_threshold = 3.0f;

    phx_peak_t candidates[PHX_MAX_PEAKS_PER_STRIP * 4u];
    uint8_t candidate_count = 0;
    for (uint16_t i = p.min_position; i <= max_pos; ++i) {
        bool local_min = profile[i] <= profile[i - 1] &&
                         profile[i] < profile[i + 1] &&
                         profile[i] < baseline[i];
        if (!local_min) continue;

        phx_peak_t pk = peak_from_minimum(profile, baseline, len, i, p.snr_threshold);
        if (!pk.detected) continue;

        if (candidate_count < (uint8_t)(sizeof(candidates) / sizeof(candidates[0]))) {
            candidates[candidate_count++] = pk;
        } else {
            uint8_t weakest = 0;
            for (uint8_t k = 1; k < candidate_count; ++k) {
                if (candidates[k].area < candidates[weakest].area) weakest = k;
            }
            if (pk.area > candidates[weakest].area) {
                candidates[weakest] = pk;
            }
        }
    }

    qsort(candidates, candidate_count, sizeof(candidates[0]), cmp_peak_area_desc);
    for (uint8_t i = 0; i < candidate_count && peaks_out->count < p.max_peaks; ++i) {
        bool too_close = false;
        for (uint8_t j = 0; j < peaks_out->count; ++j) {
            int32_t d = (int32_t)candidates[i].position - (int32_t)peaks_out->peaks[j].position;
            if (d < 0) d = -d;
            if ((uint16_t)d < p.min_spacing) {
                too_close = true;
                break;
            }
        }
        if (!too_close) {
            peaks_out->peaks[peaks_out->count++] = candidates[i];
        }
    }

    qsort(peaks_out->peaks, peaks_out->count, sizeof(peaks_out->peaks[0]), cmp_peak_pos_asc);
    (void)deconvolve_peak_set(profile, baseline, len, &p, peaks_out);
    return PHX_MEAS_OK;
}

static uint8_t score_quality(const phx_peak_t *ctrl, const phx_peak_t *test, float saturation_frac) {
    if (!ctrl || !ctrl->detected) return 0;
    float q = 0.0f;
    // SNR contribution (0..50)
    float snr_score = clampf(ctrl->snr / 12.0f, 0.0f, 1.0f) * 50.0f;
    q += snr_score;
    // Peak shape contribution (0..20)
    float shape_score = clampf((ctrl->fwhm > 0.0f ? 10.0f / ctrl->fwhm : 0.0f), 0.0f, 1.0f) * 20.0f;
    q += shape_score;
    // Symmetry / test SNR if present (0..30)
    if (test && test->detected) {
        float test_score = clampf(test->snr / 12.0f, 0.0f, 1.0f) * 30.0f;
        q += test_score;
    } else {
        q += 15.0f;
    }
    // Saturation penalty
    q -= saturation_frac * 100.0f;
    return (uint8_t)clampf(q, 0.0f, 100.0f);
}

phx_strip_result_t phx_run_measurement(
    const phx_image_t *image,
    const phx_strip_roi_t *roi,
    const phx_measurement_params_t *params,
    const phx_calibration_t *calibration) {

    phx_strip_result_t result = {0};
    result.error_code = PHX_MEAS_OK;
    result.control.detected = false;
    result.test.detected = false;

    static float profile[PHX_MAX_PROFILE_LEN];
    static float baseline[PHX_MAX_PROFILE_LEN];
    uint16_t profile_len = 0;

    phx_measurement_error_t err = phx_extract_profile(
        image, roi, profile, PHX_MAX_PROFILE_LEN, &profile_len);
    if (err != PHX_MEAS_OK) {
        result.error_code = err;
        return result;
    }

    // Saturation check: count near-black and near-white pixels in profile.
    uint32_t sat_n = 0;
    for (uint16_t i = 0; i < profile_len; ++i) {
        if (profile[i] <= 2.0f || profile[i] >= 253.0f) sat_n++;
    }
    float sat_frac = (float)sat_n / (float)profile_len;
    if (params && sat_frac > params->saturation_fraction * 4.0f) {
        result.error_code = PHX_MEAS_ERR_SATURATED;
        return result;
    }

    uint8_t smooth = (params && params->smoothing_kernel >= 3) ? params->smoothing_kernel : 5;
    uint8_t base_w = (params && params->baseline_window >= 5) ? params->baseline_window : 31;
    float snr_thr = (params && params->snr_threshold > 0.0f) ? params->snr_threshold : 3.0f;

    phx_smooth_profile(profile, profile_len, smooth);
    phx_estimate_baseline(profile, profile_len, base_w, baseline);

    uint16_t exp_ctrl = params ? params->expected_control_pos : (uint16_t)(profile_len * 3 / 4);
    uint16_t exp_test = params ? params->expected_test_pos : (uint16_t)(profile_len / 4);
    uint16_t win = (params && params->search_window > 0) ? params->search_window : 30;

    result.control = phx_find_peak(profile, baseline, profile_len, exp_ctrl, win, snr_thr);
    result.test = phx_find_peak(profile, baseline, profile_len, exp_test, win, snr_thr);

    if (!result.control.detected) {
        result.error_code = PHX_MEAS_ERR_NO_CONTROL;
        result.ratio = 0.0f;
        result.concentration = 0.0f;
        result.quality = 0;
        return result;
    }

    if (result.test.detected && result.control.area > 0.0f) {
        result.ratio = result.test.area / result.control.area;
    } else {
        result.ratio = 0.0f;
    }

    float scale = (calibration && calibration->valid) ? calibration->scale_factor : 1.0f;
    result.concentration = result.ratio * 100.0f * scale;

    result.quality = score_quality(&result.control, &result.test, sat_frac);
    return result;
}

void phx_synthesize_strip_image(
    uint8_t *pixels,
    uint16_t width,
    uint16_t height,
    uint16_t control_pos,
    uint16_t test_pos,
    float    control_strength,
    float    test_strength,
    uint8_t  baseline_level,
    uint8_t  noise_amplitude) {

    if (!pixels) return;

    for (uint16_t y = 0; y < height; ++y) {
        for (uint16_t x = 0; x < width; ++x) {
            float v = (float)baseline_level;

            // Two gaussian dips along x at control_pos and test_pos.
            float dx_c = (float)x - (float)control_pos;
            float dx_t = (float)x - (float)test_pos;
            const float sigma = 4.0f;
            float dip_c = control_strength * expf(-(dx_c * dx_c) / (2.0f * sigma * sigma));
            float dip_t = test_strength    * expf(-(dx_t * dx_t) / (2.0f * sigma * sigma));
            v -= (dip_c + dip_t);

            // Pseudo-random additive noise (LCG) — deterministic per pixel.
            uint32_t seed = (uint32_t)y * 1103515245u + (uint32_t)x * 12345u;
            seed = seed * 1103515245u + 12345u;
            int32_t noise = (int32_t)((seed >> 16) & 0xFF) - 128;
            v += ((float)noise / 128.0f) * (float)noise_amplitude;

            if (v < 0.0f) v = 0.0f;
            if (v > 255.0f) v = 255.0f;
            pixels[(uint32_t)y * width + x] = (uint8_t)(v + 0.5f);
        }
    }
}

const char *phx_measurement_error_str(phx_measurement_error_t code) {
    switch (code) {
        case PHX_MEAS_OK: return "OK";
        case PHX_MEAS_ERR_BAD_ROI: return "BAD_ROI";
        case PHX_MEAS_ERR_NULL_INPUT: return "NULL_INPUT";
        case PHX_MEAS_ERR_NO_CONTROL: return "NO_CONTROL";
        case PHX_MEAS_ERR_LOW_SNR: return "LOW_SNR";
        case PHX_MEAS_ERR_SATURATED: return "SATURATED";
        case PHX_MEAS_ERR_TOO_FEW_PIXELS: return "TOO_FEW_PIXELS";
        case PHX_MEAS_ERR_PROFILE_OVERFLOW: return "PROFILE_OVERFLOW";
        case PHX_MEAS_ERR_BAD_IMAGE: return "BAD_IMAGE";
        default: return "UNKNOWN";
    }
}
