#include "phx_lens.h"

#include <math.h>
#include <string.h>

static float phx_lens_maxf(float a, float b) {
    return a > b ? a : b;
}

static float phx_lens_clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

phx_lens_config_t phx_lens_config_identity(uint16_t width, uint16_t height) {
    float w = width > 0 ? (float)width : 1.0f;
    float h = height > 0 ? (float)height : 1.0f;
    phx_lens_config_t cfg = {
        .enabled = false,
        .cx = (w - 1.0f) * 0.5f,
        .cy = (h - 1.0f) * 0.5f,
        .k1 = 0.0f,
        .k2 = 0.0f,
        .p1 = 0.0f,
        .p2 = 0.0f,
        .scale = phx_lens_maxf(w, h) * 0.5f,
    };
    if (cfg.scale <= 0.0f) cfg.scale = 1.0f;
    return cfg;
}

bool phx_lens_config_is_valid(const phx_lens_config_t *cfg,
                              uint16_t width,
                              uint16_t height) {
    if (!cfg || width == 0 || height == 0) {
        return false;
    }
    if (!cfg->enabled) {
        return true;
    }
    return isfinite(cfg->cx) &&
           isfinite(cfg->cy) &&
           isfinite(cfg->k1) &&
           isfinite(cfg->k2) &&
           isfinite(cfg->p1) &&
           isfinite(cfg->p2) &&
           isfinite(cfg->scale) &&
           cfg->scale > 0.0f &&
           cfg->cx >= 0.0f && cfg->cx <= (float)(width - 1U) &&
           cfg->cy >= 0.0f && cfg->cy <= (float)(height - 1U);
}

bool phx_lens_undistort_point(const phx_lens_config_t *cfg,
                              float x_corrected,
                              float y_corrected,
                              float *x_source,
                              float *y_source) {
    if (!cfg || !x_source || !y_source ||
        !isfinite(x_corrected) || !isfinite(y_corrected)) {
        return false;
    }
    if (!cfg->enabled) {
        *x_source = x_corrected;
        *y_source = y_corrected;
        return true;
    }
    if (!isfinite(cfg->cx) || !isfinite(cfg->cy) ||
        !isfinite(cfg->k1) || !isfinite(cfg->k2) ||
        !isfinite(cfg->p1) || !isfinite(cfg->p2) ||
        !isfinite(cfg->scale) || cfg->scale <= 0.0f) {
        return false;
    }

    const float x = (x_corrected - cfg->cx) / cfg->scale;
    const float y = (y_corrected - cfg->cy) / cfg->scale;
    const float r2 = x * x + y * y;
    const float radial = 1.0f + cfg->k1 * r2 + cfg->k2 * r2 * r2;
    const float x_tan = 2.0f * cfg->p1 * x * y + cfg->p2 * (r2 + 2.0f * x * x);
    const float y_tan = cfg->p1 * (r2 + 2.0f * y * y) + 2.0f * cfg->p2 * x * y;

    *x_source = cfg->cx + (x * radial + x_tan) * cfg->scale;
    *y_source = cfg->cy + (y * radial + y_tan) * cfg->scale;
    return isfinite(*x_source) && isfinite(*y_source);
}

static uint8_t phx_lens_sample_bilinear(const phx_image_t *src,
                                        float x,
                                        float y) {
    const float max_x = (float)(src->width - 1U);
    const float max_y = (float)(src->height - 1U);
    x = phx_lens_clampf(x, 0.0f, max_x);
    y = phx_lens_clampf(y, 0.0f, max_y);

    const uint16_t x0 = (uint16_t)floorf(x);
    const uint16_t y0 = (uint16_t)floorf(y);
    const uint16_t x1 = (x0 + 1U < src->width) ? (uint16_t)(x0 + 1U) : x0;
    const uint16_t y1 = (y0 + 1U < src->height) ? (uint16_t)(y0 + 1U) : y0;
    const float fx = x - (float)x0;
    const float fy = y - (float)y0;

    const uint8_t *p = src->pixels;
    const float p00 = (float)p[(uint32_t)y0 * src->width + x0];
    const float p10 = (float)p[(uint32_t)y0 * src->width + x1];
    const float p01 = (float)p[(uint32_t)y1 * src->width + x0];
    const float p11 = (float)p[(uint32_t)y1 * src->width + x1];
    const float top = p00 + (p10 - p00) * fx;
    const float bot = p01 + (p11 - p01) * fx;
    const float v = top + (bot - top) * fy + 0.5f;
    if (v <= 0.0f) return 0;
    if (v >= 255.0f) return 255;
    return (uint8_t)v;
}

phx_lens_result_t phx_lens_undistort_image(const phx_image_t *src,
                                           const phx_lens_config_t *cfg,
                                           uint8_t *dst,
                                           uint32_t dst_capacity) {
    phx_lens_result_t r = {0};
    if (!src || !src->pixels || !dst || src->width == 0 || src->height == 0) {
        return r;
    }
    const uint32_t n = (uint32_t)src->width * (uint32_t)src->height;
    if (dst_capacity < n) {
        return r;
    }
    if (cfg && !phx_lens_config_is_valid(cfg, src->width, src->height)) {
        return r;
    }

    r.valid = true;
    r.width = src->width;
    r.height = src->height;
    r.pixels_written = n;

    if (!cfg || !cfg->enabled) {
        if (dst != src->pixels) {
            memcpy(dst, src->pixels, n);
        }
        return r;
    }

    for (uint16_t y = 0; y < src->height; ++y) {
        for (uint16_t x = 0; x < src->width; ++x) {
            float sx = 0.0f;
            float sy = 0.0f;
            if (!phx_lens_undistort_point(cfg, (float)x, (float)y, &sx, &sy)) {
                return (phx_lens_result_t){0};
            }
            dst[(uint32_t)y * src->width + x] = phx_lens_sample_bilinear(src, sx, sy);
        }
    }
    r.applied = true;
    return r;
}
