/*
 * Polaris One — multi-strip result ordering & validation (clean-room).
 * See phx_result_order.h for the contract.
 */

#include "phx_result_order.h"

static uint8_t clamp_strips(const phx_result_layout_t *layout) {
    uint8_t n = layout->strip_count;
    if (n > PHX_RESULT_MAX_STRIPS) n = PHX_RESULT_MAX_STRIPS;
    return n;
}

uint16_t phx_result_total_controls(const phx_result_layout_t *layout) {
    if (!layout) return 0;
    uint16_t total = 0;
    uint8_t n = clamp_strips(layout);
    for (uint8_t i = 0; i < n; ++i) total += layout->strips[i].control_count;
    return total;
}

uint16_t phx_result_total_assays(const phx_result_layout_t *layout) {
    if (!layout) return 0;
    uint16_t total = 0;
    uint8_t n = clamp_strips(layout);
    for (uint8_t i = 0; i < n; ++i) total += layout->strips[i].assay_count;
    return total;
}

uint16_t phx_result_expected_count(const phx_result_layout_t *layout) {
    if (!layout) return 0;
    return (uint16_t)(phx_result_total_controls(layout) +
                      phx_result_total_assays(layout));
}

uint16_t phx_result_order_build(const phx_result_layout_t *layout,
                                phx_result_slot_t *out, uint16_t cap) {
    if (!layout || !out) return 0;
    uint16_t need = phx_result_expected_count(layout);
    if (need == 0 || need > cap) return 0;

    uint16_t k = 0;
    uint8_t n = clamp_strips(layout);
    for (uint8_t s = 0; s < n; ++s) {
        /* controls first ... */
        for (uint8_t c = 0; c < layout->strips[s].control_count; ++c) {
            out[k].strip_index  = s;
            out[k].kind         = PHX_RESULT_KIND_CONTROL;
            out[k].marker_index = c;
            ++k;
        }
        /* ... then this strip's assays */
        for (uint8_t a = 0; a < layout->strips[s].assay_count; ++a) {
            out[k].strip_index  = s;
            out[k].kind         = PHX_RESULT_KIND_TEST;
            out[k].marker_index = a;
            ++k;
        }
    }
    return k;
}

phx_result_order_status_t phx_result_validate(const phx_result_layout_t *layout,
                                              uint16_t actual_count,
                                              const bool *control_valid,
                                              const bool *test_present) {
    if (!layout || layout->strip_count == 0) return PHX_RESULT_ORDER_BAD_INPUT;

    uint16_t expected = phx_result_expected_count(layout);
    if (expected == 0) return PHX_RESULT_ORDER_BAD_INPUT;
    if (actual_count != expected) return PHX_RESULT_ORDER_COUNT_MISMATCH;

    if (control_valid) {
        uint16_t nc = phx_result_total_controls(layout);
        for (uint16_t i = 0; i < nc; ++i) {
            if (!control_valid[i]) return PHX_RESULT_ORDER_CONTROL_INVALID;
        }
    }
    if (test_present) {
        uint16_t na = phx_result_total_assays(layout);
        for (uint16_t i = 0; i < na; ++i) {
            if (!test_present[i]) return PHX_RESULT_ORDER_TEST_MISSING;
        }
    }
    return PHX_RESULT_ORDER_OK;
}

const char *phx_result_order_status_str(phx_result_order_status_t s) {
    switch (s) {
        case PHX_RESULT_ORDER_OK:               return "ok";
        case PHX_RESULT_ORDER_BAD_INPUT:        return "bad_input";
        case PHX_RESULT_ORDER_COUNT_MISMATCH:   return "count_mismatch";
        case PHX_RESULT_ORDER_CONTROL_INVALID:  return "control_invalid";
        case PHX_RESULT_ORDER_TEST_MISSING:     return "test_missing";
        default:                                return "unknown";
    }
}
