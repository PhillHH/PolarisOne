/*
 * Polaris One — adaptive test-strip / ROI auto-detection (clean-room).
 * See phx_roi_detect.h for the contract and regulatory note.
 */

#include "phx_roi_detect.h"

#include <math.h>

phx_roi_config_t phx_roi_config_default(void) {
    phx_roi_config_t c = {
        .flow_axis               = PHX_AXIS_HORIZONTAL,
        .strip_brighter_than_bg  = true,
        .min_area_fraction       = 0.03f,
        .max_area_fraction       = 0.85f,
        .min_aspect              = 1.5f,
        .max_aspect              = 12.0f,
        .roi_center_fraction     = 0.5f,
        .saliency_threshold_frac = 0.30f,
    };
    return c;
}

/* Largest contiguous run of samples above `thr` in sal[0..n). Writes the
 * inclusive [start,end] of the best run and returns its length (0 if
 * none). Also reports the fill fraction (above-thr samples within the
 * run, which is 1.0 for a solid band). */
static uint16_t largest_run(const float *sal, uint16_t n, float thr,
                            uint16_t *start, uint16_t *end, float *fill) {
    uint16_t best_len = 0, best_s = 0, best_e = 0;
    uint16_t cur_s = 0; uint16_t cur_len = 0;
    for (uint16_t i = 0; i < n; ++i) {
        if (sal[i] >= thr) {
            if (cur_len == 0) cur_s = i;
            ++cur_len;
            if (cur_len > best_len) {
                best_len = cur_len; best_s = cur_s; best_e = i;
            }
        } else {
            cur_len = 0;
        }
    }
    if (best_len == 0) { if (fill) *fill = 0.0f; return 0; }
    if (start) *start = best_s;
    if (end)   *end = best_e;
    if (fill)  *fill = 1.0f;   /* run is contiguous-above-thr by construction */
    return best_len;
}

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

phx_roi_result_t phx_roi_detect(const phx_image_t *image,
                                const phx_roi_config_t *cfg) {
    phx_roi_result_t r = {0};
    phx_roi_config_t c = cfg ? *cfg : phx_roi_config_default();

    if (!image || !image->pixels || image->width == 0 || image->height == 0) {
        return r;
    }
    const uint16_t W = image->width, H = image->height;
    if (W > PHX_ROI_MAX_DIM || H > PHX_ROI_MAX_DIM || W < 4 || H < 4) {
        return r;
    }

    /* --- background level from a 2-pixel border frame --- */
    double bsum = 0.0; uint32_t bn = 0;
    const uint16_t b = 2;
    for (uint16_t y = 0; y < H; ++y) {
        for (uint16_t x = 0; x < W; ++x) {
            if (x < b || x >= W - b || y < b || y >= H - b) {
                bsum += image->pixels[(uint32_t)y * W + x];
                ++bn;
            }
        }
    }
    float bg = (bn > 0) ? (float)(bsum / bn) : 0.0f;

    /* --- column and row means --- */
    static float col_mean[PHX_ROI_MAX_DIM];
    static float row_mean[PHX_ROI_MAX_DIM];
    for (uint16_t x = 0; x < W; ++x) col_mean[x] = 0.0f;
    for (uint16_t y = 0; y < H; ++y) {
        float rsum = 0.0f;
        const uint8_t *row = &image->pixels[(uint32_t)y * W];
        for (uint16_t x = 0; x < W; ++x) {
            float p = (float)row[x];
            col_mean[x] += p;
            rsum += p;
        }
        row_mean[y] = rsum / (float)W;
    }
    for (uint16_t x = 0; x < W; ++x) col_mean[x] /= (float)H;

    /* --- saliency in the configured polarity --- */
    static float sal_col[PHX_ROI_MAX_DIM];
    static float sal_row[PHX_ROI_MAX_DIM];
    float maxc = 0.0f, maxr = 0.0f;
    for (uint16_t x = 0; x < W; ++x) {
        float dev = c.strip_brighter_than_bg ? (col_mean[x] - bg) : (bg - col_mean[x]);
        if (dev < 0.0f) dev = 0.0f;
        sal_col[x] = dev;
        if (dev > maxc) maxc = dev;
    }
    for (uint16_t y = 0; y < H; ++y) {
        float dev = c.strip_brighter_than_bg ? (row_mean[y] - bg) : (bg - row_mean[y]);
        if (dev < 0.0f) dev = 0.0f;
        sal_row[y] = dev;
        if (dev > maxr) maxr = dev;
    }
    if (maxc < 1.0f || maxr < 1.0f) {
        return r;   /* no salient band — strip not distinguishable */
    }

    /* --- largest above-threshold run on each axis --- */
    float frac = clampf(c.saliency_threshold_frac, 0.05f, 0.95f);
    uint16_t x0, x1, y0, y1; float fill_c, fill_r;
    uint16_t wrun = largest_run(sal_col, W, frac * maxc, &x0, &x1, &fill_c);
    uint16_t hrun = largest_run(sal_row, H, frac * maxr, &y0, &y1, &fill_r);
    if (wrun == 0 || hrun == 0) return r;

    uint16_t bw = (uint16_t)(x1 - x0 + 1);
    uint16_t bh = (uint16_t)(y1 - y0 + 1);

    r.x = x0; r.y = y0; r.w = bw; r.h = bh;
    r.area_fraction = (float)bw * (float)bh / ((float)W * (float)H);

    float lng = (bw >= bh) ? (float)bw : (float)bh;
    float shrt = (bw >= bh) ? (float)bh : (float)bw;
    r.aspect = (shrt > 0.0f) ? (lng / shrt) : 0.0f;

    /* --- validate + confidence --- */
    bool aspect_ok = (r.aspect >= c.min_aspect && r.aspect <= c.max_aspect);
    bool area_ok   = (r.area_fraction >= c.min_area_fraction &&
                      r.area_fraction <= c.max_area_fraction);

    float aspect_score = aspect_ok ? 1.0f : 0.0f;
    float area_score   = area_ok ? 1.0f : 0.0f;
    float fill_score   = 0.5f * (fill_c + fill_r);
    r.confidence = clampf(0.4f * aspect_score + 0.3f * area_score
                          + 0.3f * fill_score, 0.0f, 1.0f);
    r.detected = aspect_ok && area_ok && (r.confidence >= 0.5f);

    /* --- derive the line-analysis ROI --- */
    float cf = clampf(c.roi_center_fraction, 0.1f, 1.0f);
    if (c.flow_axis == PHX_AXIS_HORIZONTAL) {
        uint16_t roi_w = (uint16_t)((float)bw * cf);
        if (roi_w < 1) roi_w = 1;
        uint16_t roi_x = (uint16_t)(x0 + (bw - roi_w) / 2);
        r.line_roi.x = roi_x;
        r.line_roi.y = y0;
        r.line_roi.width = roi_w;
        r.line_roi.height = bh;
        r.line_roi.axis = PHX_AXIS_HORIZONTAL;
    } else {
        uint16_t roi_h = (uint16_t)((float)bh * cf);
        if (roi_h < 1) roi_h = 1;
        uint16_t roi_y = (uint16_t)(y0 + (bh - roi_h) / 2);
        r.line_roi.x = x0;
        r.line_roi.y = roi_y;
        r.line_roi.width = bw;
        r.line_roi.height = roi_h;
        r.line_roi.axis = PHX_AXIS_VERTICAL;
    }
    return r;
}

phx_roi_result_t phx_roi_detect_with_lens(const phx_image_t *image,
                                          const phx_lens_config_t *lens,
                                          uint8_t *scratch,
                                          uint32_t scratch_capacity,
                                          const phx_roi_config_t *cfg) {
    if (!lens || !lens->enabled) {
        return phx_roi_detect(image, cfg);
    }

    phx_lens_result_t lr = phx_lens_undistort_image(image, lens, scratch, scratch_capacity);
    if (!lr.valid || !lr.applied || !image) {
        return (phx_roi_result_t){0};
    }

    phx_image_t corrected = {
        .pixels = scratch,
        .width = image->width,
        .height = image->height,
    };
    phx_roi_result_t r = phx_roi_detect(&corrected, cfg);
    r.lens_compensated = true;
    return r;
}
