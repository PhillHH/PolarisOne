/*
 * Polaris One — multi-stage calibration correction (clean-room).
 * See phx_cal_correct.h for the contract and regulatory note.
 */

#include "phx_cal_correct.h"

#include <math.h>

phx_cal_poly_t phx_cal_poly_identity(void) {
    phx_cal_poly_t p = {0};
    p.c[0] = 0.0f;
    p.c[1] = 1.0f;
    p.c[2] = 0.0f;
    p.degree = 1;
    p.valid = true;
    return p;
}

float phx_cal_poly_eval(const phx_cal_poly_t *p, float x) {
    if (!p || !p->valid) return x;            /* absent stage = identity */
    float y = p->c[0] + p->c[1] * x;
    if (p->degree >= 2) y += p->c[2] * x * x;
    return y;
}

/* Solve an m x m linear system A·c = b in place by Gaussian elimination
 * with partial pivoting. m is 2 or 3. Returns false if singular. */
static bool solve_small(float A[3][3], float b[3], uint8_t m, float out[3]) {
    /* Scale-aware singularity threshold: float round-off after elimination
     * is proportional to the matrix magnitude, so an absolute epsilon
     * (e.g. 1e-12) wrongly accepts a singular system whose residual pivot
     * is ~1e-6 of large entries. Use a relative tolerance. */
    float scale = 0.0f;
    for (uint8_t i = 0; i < m; ++i)
        for (uint8_t j = 0; j < m; ++j) {
            float v = fabsf(A[i][j]);
            if (v > scale) scale = v;
        }
    float tol = (scale > 0.0f) ? (1e-6f * scale) : 1e-12f;

    for (uint8_t col = 0; col < m; ++col) {
        /* pivot */
        uint8_t piv = col;
        float best = fabsf(A[col][col]);
        for (uint8_t r = col + 1; r < m; ++r) {
            float v = fabsf(A[r][col]);
            if (v > best) { best = v; piv = r; }
        }
        if (best < tol) return false;          /* singular (relative) */
        if (piv != col) {
            for (uint8_t k = 0; k < m; ++k) {
                float t = A[col][k]; A[col][k] = A[piv][k]; A[piv][k] = t;
            }
            float tb = b[col]; b[col] = b[piv]; b[piv] = tb;
        }
        /* eliminate */
        for (uint8_t r = col + 1; r < m; ++r) {
            float f = A[r][col] / A[col][col];
            for (uint8_t k = col; k < m; ++k) A[r][k] -= f * A[col][k];
            b[r] -= f * b[col];
        }
    }
    /* back-substitute */
    for (int i = (int)m - 1; i >= 0; --i) {
        float s = b[i];
        for (uint8_t k = (uint8_t)(i + 1); k < m; ++k) s -= A[i][k] * out[k];
        out[i] = s / A[i][i];
    }
    return true;
}

bool phx_cal_fit(const phx_cal_valid_point_t *points, uint8_t n,
                 uint8_t degree, phx_cal_poly_t *out) {
    if (!points || !out) return false;
    if (degree < 1 || degree > PHX_CAL_MAX_DEGREE) return false;
    if (n < (uint8_t)(degree + 1) || n > PHX_CAL_MAX_VALID_POINTS) return false;

    out->valid = false;
    out->degree = degree;
    for (uint8_t i = 0; i <= PHX_CAL_MAX_DEGREE; ++i) out->c[i] = 0.0f;

    const uint8_t m = (uint8_t)(degree + 1);  /* number of coefficients */

    /* Build the normal-equations matrix for polynomial least squares:
     *   A[j][k] = sum_i x_i^(j+k)
     *   b[j]    = sum_i y_i * x_i^j
     * with x = raw_x, y = expected_x. */
    double S[5] = {0};   /* power sums x^0..x^(2*degree), max 2*2=4 */
    double T[3] = {0};   /* sum y*x^j, j=0..degree */
    for (uint8_t i = 0; i < n; ++i) {
        double x = (double)points[i].raw_x;
        double y = (double)points[i].expected_x;
        double xp = 1.0;
        for (uint8_t p = 0; p <= (uint8_t)(2 * degree); ++p) {
            S[p] += xp;
            xp *= x;
        }
        xp = 1.0;
        for (uint8_t j = 0; j <= degree; ++j) {
            T[j] += y * xp;
            xp *= x;
        }
    }

    float A[3][3] = {{0}};
    float b[3] = {0};
    for (uint8_t j = 0; j < m; ++j) {
        for (uint8_t k = 0; k < m; ++k) A[j][k] = (float)S[j + k];
        b[j] = (float)T[j];
    }

    float sol[3] = {0};
    if (!solve_small(A, b, m, sol)) return false;
    for (uint8_t j = 0; j < m; ++j) {
        if (!isfinite(sol[j])) return false;
        out->c[j] = sol[j];
    }
    out->valid = true;
    return true;
}

float phx_cal_apply(const phx_cal_correction_t *corr, float x_raw) {
    if (!corr) return x_raw;
    float x1 = phx_cal_poly_eval(&corr->device, x_raw);
    float x2 = phx_cal_poly_eval(&corr->assay, x1);
    return x2;
}

bool phx_cal_build_assay_stage(phx_cal_correction_t *corr,
                               const phx_cal_valid_point_t *points,
                               uint8_t n, uint8_t degree) {
    if (!corr) return false;
    return phx_cal_fit(points, n, degree, &corr->assay);
}
