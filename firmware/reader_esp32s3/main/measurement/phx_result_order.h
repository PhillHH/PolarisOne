#pragma once

/*
 * Polaris One — multi-strip result ordering & validation (clean-room).
 *
 * A cartridge can carry several strips, and each strip has one or more
 * control markers plus one or more assays (test markers). The reader must
 * emit results in a STABLE, well-defined order and reject a run whose
 * results do not match the cartridge layout. The observed contract is:
 *
 *   - Results are ordered CONTROLS-FIRST per strip, then the assays of that
 *     strip, with strips taken in their declared order.
 *   - The result count MUST equal sum over strips of (controls + assays).
 *   - A run fails if a control marker is invalid or a test marker result is
 *     missing.
 *
 * This module is a PURE, deterministic encoding of that contract: it builds
 * the canonical result order from a layout and validates an actual result
 * set against it. It contains no image/measurement math and no AI — it only
 * orders and gates, so it stays inside IVDR Class A. reader_main can use it
 * to assemble/validate the MEASURE result list; it is independently
 * host-testable.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_RESULT_MAX_STRIPS 8
#define PHX_RESULT_MAX_ITEMS  64

typedef enum {
    PHX_RESULT_KIND_CONTROL = 0,
    PHX_RESULT_KIND_TEST    = 1,
} phx_result_kind_t;

typedef struct {
    uint8_t control_count;   /* control markers on this strip */
    uint8_t assay_count;     /* assays / test markers on this strip */
} phx_result_strip_t;

typedef struct {
    phx_result_strip_t strips[PHX_RESULT_MAX_STRIPS];
    uint8_t            strip_count;
} phx_result_layout_t;

/* One slot in the canonical ordering. `marker_index` is the index within its
 * kind on that strip (e.g. the 2nd control of strip 0). */
typedef struct {
    uint8_t           strip_index;
    phx_result_kind_t kind;
    uint8_t           marker_index;
} phx_result_slot_t;

typedef enum {
    PHX_RESULT_ORDER_OK = 0,
    PHX_RESULT_ORDER_BAD_INPUT,
    PHX_RESULT_ORDER_COUNT_MISMATCH,
    PHX_RESULT_ORDER_CONTROL_INVALID,
    PHX_RESULT_ORDER_TEST_MISSING,
} phx_result_order_status_t;

/* Sum of (controls + assays) over all strips. 0 on NULL/empty. */
uint16_t phx_result_expected_count(const phx_result_layout_t *layout);

/* Fill `out` with the canonical ordering (controls-first per strip, then that
 * strip's assays, strips in order). Returns the number of slots written
 * (== expected_count), or 0 on bad input / capacity overflow. */
uint16_t phx_result_order_build(const phx_result_layout_t *layout,
                                phx_result_slot_t *out, uint16_t cap);

/* Validate an actual result set against the layout + contract.
 *   actual_count  — number of results the pipeline produced
 *   control_valid — per control marker, in canonical control order
 *                   (length = total controls); NULL skips the control check
 *   test_present  — per assay test marker, in canonical assay order
 *                   (length = total assays); NULL skips the test check
 * Returns the first failing condition, or PHX_RESULT_ORDER_OK. */
phx_result_order_status_t phx_result_validate(const phx_result_layout_t *layout,
                                              uint16_t actual_count,
                                              const bool *control_valid,
                                              const bool *test_present);

uint16_t phx_result_total_controls(const phx_result_layout_t *layout);
uint16_t phx_result_total_assays(const phx_result_layout_t *layout);

const char *phx_result_order_status_str(phx_result_order_status_t s);

#ifdef __cplusplus
}
#endif
