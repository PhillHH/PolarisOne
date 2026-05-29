/*
 * Phoenix concentration math — clean-room implementation.
 *
 * Implements the 5-parameter logistic binding-curve model and the
 * concentration classification logic used in lateral-flow / ELISA
 * quantitative analysis. Math is from open scientific literature.
 */

#include "phx_concentration.h"

#include <math.h>
#include <stddef.h>

static float safe_pow(float base, float expo) {
    if (base <= 0.0f) {
        /* x^expo for non-integer expo is undefined on negative base.
         * For our domain, clamping to a tiny positive value gives a
         * monotonic, finite result that matches the curve's intent. */
        base = 1e-9f;
    }
    return powf(base, expo);
}

float phx_5pl_eval(const phx_5pl_coeff_t *c, float x) {
    if (!c) return 0.0f;
    if (c->c == 0.0f) return c->d;
    if (x < 0.0f) x = 0.0f;
    float ratio = x / c->c;
    float inner = 1.0f + safe_pow(ratio, c->b);
    float scaled = safe_pow(inner, c->g);
    if (scaled == 0.0f) return c->a;
    return c->d + (c->a - c->d) / scaled;
}

float phx_5pl_invert(const phx_5pl_coeff_t *c, float y) {
    if (!c) return 0.0f;
    float a = c->a;
    float d = c->d;
    if (!isfinite(y)) return -1.0f;
    float low = (a < d) ? a : d;
    float high = (a > d) ? a : d;
    if (y > high || y < low) return -1.0f;

    /* Boundary values at the asymptote map to zero; strict out-of-range values
     * above returned the undefined sentinel already. */
    if (y == d) return 0.0f;
    if (a == d) return 0.0f;

    /* Direction: assay curves can be either monotonically increasing or
     * decreasing depending on whether A > D or A < D. We let the math
     * fall out either way by taking the absolute base for the outer
     * power and re-applying the sign of (y - d) through clamping. */
    float num = a - d;
    float den = y - d;

    /* Avoid division by tiny values. */
    if (fabsf(den) < 1e-12f) den = (den >= 0.0f) ? 1e-12f : -1e-12f;

    float outer = num / den;
    if (outer <= 0.0f) {
        /* y is on the wrong side of D, signal saturation. */
        return -1.0f;
    }

    if (c->g == 0.0f) return 0.0f;
    float root_g = safe_pow(outer, 1.0f / c->g);
    float minus_one = root_g - 1.0f;
    if (minus_one <= 0.0f) {
        /* Below the lower asymptote in the inverse direction. */
        return 0.0f;
    }

    if (c->b == 0.0f) return 0.0f;
    float root_b = safe_pow(minus_one, 1.0f / c->b);

    if (!isfinite(root_b) || root_b < 0.0f) return -1.0f;
    return c->c * root_b;
}

const phx_5pl_coeff_t *phx_5pl_channel_select(
    const phx_5pl_channel_set_t *set,
    phx_signal_channel_t channel) {
    if (!set) return NULL;
    switch (channel) {
        case PHX_SIGNAL_CHANNEL_RED:
            if (set->has_red) return &set->red;
            break;
        case PHX_SIGNAL_CHANNEL_GREEN:
            if (set->has_green) return &set->green;
            break;
        case PHX_SIGNAL_CHANNEL_BLUE:
            if (set->has_blue) return &set->blue;
            break;
        case PHX_SIGNAL_CHANNEL_ALL:
        default:
            break;
    }
    return set->has_all ? &set->all : NULL;
}

void phx_5pl_channel_set_all(phx_5pl_channel_set_t *set,
                             const phx_5pl_coeff_t *coeff) {
    if (!set || !coeff) return;
    set->all = *coeff;
    set->has_all = true;
}

void phx_5pl_channel_set_one(phx_5pl_channel_set_t *set,
                             phx_signal_channel_t channel,
                             const phx_5pl_coeff_t *coeff) {
    if (!set || !coeff) return;
    switch (channel) {
        case PHX_SIGNAL_CHANNEL_RED:
            set->red = *coeff;
            set->has_red = true;
            break;
        case PHX_SIGNAL_CHANNEL_GREEN:
            set->green = *coeff;
            set->has_green = true;
            break;
        case PHX_SIGNAL_CHANNEL_BLUE:
            set->blue = *coeff;
            set->has_blue = true;
            break;
        case PHX_SIGNAL_CHANNEL_ALL:
        default:
            phx_5pl_channel_set_all(set, coeff);
            break;
    }
}

static float finite_or_zero(float v) {
    return isfinite(v) ? v : 0.0f;
}

phx_rgb_signal_t phx_dry_chem_rgb_signal(float height,
                                         float value,
                                         float integral) {
    return (phx_rgb_signal_t){
        .r = finite_or_zero(height),
        .g = finite_or_zero(value),
        .b = finite_or_zero(integral),
    };
}

phx_rgb_signal_t phx_dry_chem_rgb_signal_from_peak(const phx_peak_t *peak) {
    if (!peak || !peak->detected) {
        return (phx_rgb_signal_t){0};
    }
    float value = peak->baseline_at_peak - peak->depth;
    return phx_dry_chem_rgb_signal(peak->depth, value, peak->area);
}

static const phx_5pl_coeff_t *model_channel_coeff(
    const phx_assay_model_t *model,
    const phx_5pl_channel_set_t *set,
    const phx_5pl_coeff_t *fallback,
    bool fallback_valid) {
    if (!model) return NULL;
    if (model->has_channel_coeffs) {
        const phx_5pl_coeff_t *selected =
            phx_5pl_channel_select(set, model->signal_channel);
        if (selected) return selected;
    }
    return fallback_valid ? fallback : NULL;
}

static const phx_5pl_coeff_t *quant_inversion_coeff(
    const phx_assay_model_t *model) {
    if (!model) return NULL;
    const phx_5pl_channel_set_t *set = &model->channel_coeffs.test;
    if (model->signal_type == PHX_SIGNAL_TEST_DIV_BLANK) {
        set = &model->channel_coeffs.blank_div;
    }
    return model_channel_coeff(model, set, &model->test_coeff, true);
}

float phx_compute_signal(const phx_assay_model_t *model,
                         const phx_strip_result_t *m) {
    return phx_compute_signal_with_blank(model, m, NULL);
}

float phx_compute_tl_div_bl(float test_signal, float blank_signal) {
    if (!isfinite(test_signal) || !isfinite(blank_signal) || blank_signal <= 0.0f) {
        return 0.0f;
    }
    return (blank_signal - test_signal) / blank_signal;
}

phx_blank_match_t phx_find_corresponding_blank(
    const phx_blank_reference_t *blanks,
    uint8_t count,
    uint32_t test_measured_at_ms,
    uint32_t max_age_ms) {
    phx_blank_match_t out = {
        .found = false,
        .index = PHX_BLANK_NO_MATCH_INDEX,
        .age_ms = 0u,
        .signal = 0.0f,
    };
    if (!blanks || count == 0u) return out;
    if (max_age_ms == 0u) max_age_ms = PHX_BLANK_MAX_AGE_MS;

    uint32_t best_age = 0xFFFFFFFFu;
    for (uint8_t i = 0; i < count; ++i) {
        const phx_blank_reference_t *b = &blanks[i];
        if (!b->valid || !isfinite(b->signal) || b->signal <= 0.0f) continue;
        if (b->measured_at_ms > test_measured_at_ms) continue;

        uint32_t age = test_measured_at_ms - b->measured_at_ms;
        if (age > max_age_ms) continue;
        if (!out.found || age < best_age) {
            out.found = true;
            out.index = i;
            out.age_ms = age;
            out.signal = b->signal;
            best_age = age;
        }
    }
    return out;
}

float phx_compute_signal_with_blank(const phx_assay_model_t *model,
                                    const phx_strip_result_t *m,
                                    const phx_blank_reference_t *blank) {
    if (!model || !m) return 0.0f;
    float test = m->test.detected ? m->test.area : 0.0f;
    float ctrl = m->control.detected ? m->control.area : 0.0f;

    switch (model->signal_type) {
        case PHX_SIGNAL_TEST_ONLY:
            return test;
        case PHX_SIGNAL_TEST_DIV_CTRL:
            return (ctrl > 0.0f) ? (test / ctrl) : 0.0f;
        case PHX_SIGNAL_TEST_MINUS_CTRL:
            return test - ctrl;
        case PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL: {
            float ratio = (ctrl > 0.0f) ? (test / ctrl) : 0.0f;
            const phx_5pl_coeff_t *div_coeff = model_channel_coeff(
                model, &model->channel_coeffs.div, &model->div_coeff,
                model->has_div_coeff);
            return div_coeff ? phx_5pl_eval(div_coeff, ratio) : ratio;
        }
        case PHX_SIGNAL_TEST_DIV_BLANK:
            return (blank && blank->valid)
                       ? phx_compute_tl_div_bl(test, blank->signal)
                       : 0.0f;
        default:
            return 0.0f;
    }
}

phx_quant_result_t phx_classify_concentration(const phx_assay_model_t *model,
                                              float concentration) {
    phx_quant_result_t out = {0};
    if (!model) return out;

    out.concentration = concentration;
    out.valid = true;

    if (concentration < model->low_boundary) {
        out.below_low_boundary = true;
        out.result_code = 0;
        return out;
    }

    uint8_t range_count = model->range_count;
    if (range_count > 8) range_count = 8;

    for (uint8_t i = 0; i < range_count; ++i) {
        if (concentration < model->ranges[i].high_boundary) {
            out.result_code = model->ranges[i].result_code;
            out.is_normal = model->ranges[i].is_normal;
            out.hide_concentration = model->ranges[i].hide_concentration;
            return out;
        }
    }
    /* Above all defined ranges. */
    if (range_count > 0) {
        const phx_range_t *last = &model->ranges[range_count - 1];
        out.result_code = last->result_code;
        out.is_normal = false;
    }
    return out;
}

/* ------------------------------------------------------------------ *
 * Levenberg-Marquardt 5PL fitter.
 *
 * Classical textbook algorithm:
 *   solve  (J^T J + λI) δ = J^T r
 *   where  r_i = y_i - f(x_i; θ)  and  J_ij = ∂f/∂θ_j
 *
 * Steps:
 *   1. Initialise θ from heuristics on the point set
 *      (a = min(y), d = max(y), c = mean(x), b = 1, g = 1).
 *   2. At each iteration, build the 5x5 normal-equations system,
 *      add the damping term λ on the diagonal, and solve by Gaussian
 *      elimination with partial pivoting.
 *   3. Trial-accept: if the new residual is smaller, keep it and
 *      halve λ; otherwise revert and double λ.
 *   4. Enforce sign constraints (b,c,g > 0).
 *   5. Terminate on max_iter or when RSS < 1e-8.
 * ------------------------------------------------------------------ */

float phx_5pl_residual_ss(const phx_5pl_coeff_t      *coeff,
                          const phx_5pl_cal_point_t  *points,
                          uint8_t                     n) {
    if (!coeff || !points || n == 0) return 0.0f;
    float sum = 0.0f;
    for (uint8_t i = 0; i < n; ++i) {
        float pred = phx_5pl_eval(coeff, points[i].concentration);
        float diff = points[i].signal - pred;
        sum += diff * diff;
    }
    return sum;
}

static void lm_solve_5x5(float aug[5][6], float delta_p[5]) {
    /* Gaussian elimination with partial pivoting. */
    for (int col = 0; col < 5; ++col) {
        int max_row = col;
        for (int row = col + 1; row < 5; ++row) {
            if (fabsf(aug[row][col]) > fabsf(aug[max_row][col])) {
                max_row = row;
            }
        }
        if (max_row != col) {
            for (int j = 0; j < 6; ++j) {
                float tmp = aug[col][j];
                aug[col][j] = aug[max_row][j];
                aug[max_row][j] = tmp;
            }
        }
        if (fabsf(aug[col][col]) < 1e-12f) continue;
        for (int row = col + 1; row < 5; ++row) {
            float factor = aug[row][col] / aug[col][col];
            for (int j = col; j < 6; ++j) {
                aug[row][j] -= factor * aug[col][j];
            }
        }
    }
    /* Back-substitution. */
    for (int i = 4; i >= 0; --i) {
        delta_p[i] = aug[i][5];
        for (int j = i + 1; j < 5; ++j) {
            delta_p[i] -= aug[i][j] * delta_p[j];
        }
        if (fabsf(aug[i][i]) > 1e-12f) {
            delta_p[i] /= aug[i][i];
        }
    }
}

bool phx_5pl_fit(const phx_5pl_cal_point_t *points,
                 uint8_t                    n,
                 uint16_t                   max_iter,
                 phx_5pl_fit_result_t      *out) {
    if (!points || !out) return false;
    /* Zero-init for the failure path. */
    out->coeff = (phx_5pl_coeff_t){0};
    out->r_squared = 0.0f;
    out->rss = 0.0f;
    out->iterations = 0;
    out->converged = false;

    /* 5 free parameters — require at least 4 points; cap at table size. */
    if (n < 4 || n > PHX_5PL_MAX_FIT_POINTS) return false;
    if (max_iter == 0) max_iter = 100;

    /* ---- Initial guess from point statistics ---- */
    float min_sig = points[0].signal;
    float max_sig = points[0].signal;
    float mean_x  = points[0].concentration;
    float mean_y  = points[0].signal;
    for (uint8_t i = 1; i < n; ++i) {
        if (points[i].signal < min_sig) min_sig = points[i].signal;
        if (points[i].signal > max_sig) max_sig = points[i].signal;
        mean_x += points[i].concentration;
        mean_y += points[i].signal;
    }
    mean_x /= (float)n;
    mean_y /= (float)n;

    phx_5pl_coeff_t p = {
        .a = min_sig,
        .b = 1.0f,
        .c = (mean_x > 0.0f) ? mean_x : 1.0f,
        .d = max_sig,
        .g = 1.0f,
    };

    float lambda = 0.01f;
    float prev_residual = phx_5pl_residual_ss(&p, points, n);

    uint16_t iter;
    for (iter = 0; iter < max_iter; ++iter) {
        const float delta = 1e-4f;
        float J[PHX_5PL_MAX_FIT_POINTS][5] = {{0}};
        float r[PHX_5PL_MAX_FIT_POINTS]    = {0};

        /* Numerical Jacobian — forward difference. */
        for (uint8_t i = 0; i < n; ++i) {
            float y_pred = phx_5pl_eval(&p, points[i].concentration);
            r[i] = points[i].signal - y_pred;

            float params[5] = { p.a, p.b, p.c, p.d, p.g };
            for (int j = 0; j < 5; ++j) {
                float saved = params[j];
                params[j] += delta;
                phx_5pl_coeff_t pt = {
                    .a = params[0], .b = params[1], .c = params[2],
                    .d = params[3], .g = params[4],
                };
                float y_pert = phx_5pl_eval(&pt, points[i].concentration);
                J[i][j] = (y_pert - y_pred) / delta;
                params[j] = saved;
            }
        }

        /* Normal equations: JTJ + λI, JTr. */
        float JTJ[5][5] = {{0}};
        float JTr[5]    = {0};
        for (int j = 0; j < 5; ++j) {
            for (int k = 0; k < 5; ++k) {
                float s = 0.0f;
                for (uint8_t i = 0; i < n; ++i) s += J[i][j] * J[i][k];
                JTJ[j][k] = s;
            }
            JTJ[j][j] += lambda;
            float s = 0.0f;
            for (uint8_t i = 0; i < n; ++i) s += J[i][j] * r[i];
            JTr[j] = s;
        }

        /* Augmented matrix [JTJ | JTr]. */
        float aug[5][6];
        for (int i = 0; i < 5; ++i) {
            for (int j = 0; j < 5; ++j) aug[i][j] = JTJ[i][j];
            aug[i][5] = JTr[i];
        }
        float delta_p[5] = {0};
        lm_solve_5x5(aug, delta_p);

        /* Trial step. */
        phx_5pl_coeff_t p_new = {
            .a = p.a + delta_p[0],
            .b = p.b + delta_p[1],
            .c = p.c + delta_p[2],
            .d = p.d + delta_p[3],
            .g = p.g + delta_p[4],
        };
        /* Sign constraints: b, c, g must stay positive for the formula to
         * remain well-defined over the physical domain x >= 0. */
        if (p_new.b <= 0.0f) p_new.b = 0.01f;
        if (p_new.c <= 0.0f) p_new.c = 0.01f;
        if (p_new.g <= 0.0f) p_new.g = 0.01f;

        float new_residual = phx_5pl_residual_ss(&p_new, points, n);
        if (new_residual < prev_residual) {
            p = p_new;
            prev_residual = new_residual;
            lambda *= 0.5f;
        } else {
            lambda *= 2.0f;
            /* Bail if damping has saturated — no further improvement
             * possible at single precision. */
            if (lambda > 1e12f) {
                ++iter;
                break;
            }
        }

        if (prev_residual < 1e-8f) {
            ++iter;
            out->converged = true;
            break;
        }
    }

    /* R² against the mean-signal model. */
    float ss_res = 0.0f, ss_tot = 0.0f;
    for (uint8_t i = 0; i < n; ++i) {
        float pred = phx_5pl_eval(&p, points[i].concentration);
        float res  = points[i].signal - pred;
        float tot  = points[i].signal - mean_y;
        ss_res += res * res;
        ss_tot += tot * tot;
    }
    out->coeff      = p;
    out->rss        = ss_res;
    out->r_squared  = (ss_tot > 1e-10f) ? (1.0f - ss_res / ss_tot) : 0.0f;
    out->iterations = iter;
    /* The converged flag is set strictly on the RSS gate above; the
     * R² is informational. */
    return true;
}

bool phx_5pl_fit_dxstudio_policy(const phx_5pl_cal_point_t *points,
                                 uint8_t                    n,
                                 uint16_t                   max_iter,
                                 phx_5pl_fit_result_t      *out) {
    if (out) {
        out->coeff = (phx_5pl_coeff_t){0};
        out->r_squared = 0.0f;
        out->rss = 0.0f;
        out->iterations = 0;
        out->converged = false;
    }
    if (n < PHX_5PL_DXSTUDIO_MIN_FIT_POINTS) {
        return false;
    }
    return phx_5pl_fit(points, n, max_iter, out);
}

static bool signal_requires_control(phx_signal_type_t signal_type) {
    return signal_type == PHX_SIGNAL_TEST_DIV_CTRL ||
           signal_type == PHX_SIGNAL_TEST_MINUS_CTRL ||
           signal_type == PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL;
}

phx_quant_result_t phx_quantify(const phx_assay_model_t *model,
                                const phx_strip_result_t *m) {
    return phx_quantify_with_blank(model, m, NULL);
}

phx_quant_result_t phx_quantify_with_blank(const phx_assay_model_t *model,
                                           const phx_strip_result_t *m,
                                           const phx_blank_reference_t *blank) {
    phx_quant_result_t out = {0};
    if (!model || !m) return out;

    if (signal_requires_control(model->signal_type) && !m->control.detected) {
        out.valid = false;
        out.result_code = 0;
        return out;
    }

    if (model->signal_type == PHX_SIGNAL_TEST_DIV_BLANK) {
        out.blank_required = true;
        if (!blank || !blank->valid || !isfinite(blank->signal) || blank->signal <= 0.0f) {
            out.blank_missing = true;
            out.valid = false;
            out.result_code = 0;
            out.hide_concentration = true;
            return out;
        }
        out.blank_signal = blank->signal;
    }

    float signal = phx_compute_signal_with_blank(model, m, blank);
    const phx_5pl_coeff_t *coeff = quant_inversion_coeff(model);
    float concentration = phx_5pl_invert(coeff, signal);

    if (concentration < 0.0f) {
        out.raw_signal = signal;
        out.blank_signal = blank ? blank->signal : 0.0f;
        out.blank_required = model->signal_type == PHX_SIGNAL_TEST_DIV_BLANK;
        out.above_curve = true;
        out.valid = false;
        out.result_code = 0;
        out.hide_concentration = true;
        return out;
    }

    if (model->has_cal_correction) {
        concentration = phx_cal_apply(&model->cal_correction, concentration);
        if (!isfinite(concentration)) {
            out.raw_signal = signal;
            out.valid = false;
            out.result_code = 0;
            out.hide_concentration = true;
            return out;
        }
        if (concentration < 0.0f) {
            concentration = 0.0f;
        }
    }

    if (model->cutoff_mode == PHX_CUTOFF_THRESHOLD) {
        out.result_code = (concentration >= model->cutoff_threshold) ? 1 : 0;
        out.is_normal = (concentration < model->cutoff_threshold);
        out.concentration = concentration;
        out.raw_signal = signal;
        out.valid = true;
        return out;
    }

    out = phx_classify_concentration(model, concentration);
    out.raw_signal = signal;
    out.blank_required = model->signal_type == PHX_SIGNAL_TEST_DIV_BLANK;
    out.blank_signal = blank ? blank->signal : 0.0f;
    return out;
}
