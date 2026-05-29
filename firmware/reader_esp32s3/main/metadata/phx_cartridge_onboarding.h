#pragma once

/*
 * Polaris One cartridge onboarding / preflight policy (clean-room, C-148).
 *
 * This pure module joins the decoded cartridge identity with the local LOT/REF
 * metadata cache and answers the runtime question: may a measurement start,
 * must metadata be imported first, or must the cartridge/run be blocked?
 *
 * It performs traceability and QC gating only. It does not decode barcode
 * pixels, does not access NVS/network, and stores no patient data.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "phx_identity.h"
#include "phx_metadata_cache.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_ONBOARD_HINT_MAX 80u

typedef enum {
    PHX_ONBOARD_READY_OFFLINE = 0,
    PHX_ONBOARD_NEED_METADATA_IMPORT,
    PHX_ONBOARD_BLOCK_BAD_IDENTITY,
    PHX_ONBOARD_BLOCK_EXPIRED_CARTRIDGE,
    PHX_ONBOARD_BLOCK_WRONG_TYPE,
    PHX_ONBOARD_BLOCK_METADATA_UNSUPPORTED,
    PHX_ONBOARD_BLOCK_METADATA_EXPIRED,
    PHX_ONBOARD_BLOCK_METADATA_INVALID,
    PHX_ONBOARD_BLOCK_METADATA_MISMATCH,
} phx_onboard_resolution_t;

typedef struct {
    const phx_meta_cache_t *cache;
    const phx_identity_t *identity;
    const char *test_name;
    phx_identity_cartridge_expect_t expected;
    uint16_t current_year;
    uint8_t current_month;
    uint8_t current_day;
} phx_onboard_input_t;

typedef struct {
    phx_onboard_resolution_t resolution;
    bool can_measure;
    bool needs_metadata_import;
    bool qc_run;
    phx_identity_cartridge_check_t identity_check;
    phx_meta_decision_t metadata_decision;
    char hint[PHX_ONBOARD_HINT_MAX];
} phx_onboard_result_t;

phx_onboard_result_t phx_cartridge_onboarding_evaluate(const phx_onboard_input_t *input);

int phx_cartridge_onboarding_to_json(const phx_onboard_result_t *result,
                                     char *buf,
                                     size_t cap);

const char *phx_onboard_resolution_str(phx_onboard_resolution_t resolution);

#ifdef __cplusplus
}
#endif
