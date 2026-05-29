/*
 * Polaris One — NVS namespace readability probe (clean-room).
 * See phx_nvs_probe.h.
 *
 * Namespace string source-of-truth (kept in sync manually; "phx_results" is
 * defined inside phx_results_store.c, not a public header):
 *   settings    "phx_set"      phx_settings_store.h  PHX_SETTINGS_NAMESPACE
 *   calibration "phoenix"      phx_calibration_store.h PHX_CAL_STORE_NAMESPACE
 *   results     "phx_results"  phx_results_store.c    PHX_RESULTS_NS
 *   metadata    "phx_meta"     phx_metadata_cache_store.h
 *   audit       "phx_log"      phx_audit_log.h        PHX_AUDIT_NAMESPACE
 */

#include "phx_nvs_probe.h"

#include <string.h>

#if defined(__has_include)
#  if __has_include("nvs.h")
#    define PHX_NVS_PROBE_HW 1
#  endif
#endif

#ifdef PHX_NVS_PROBE_HW

#include "nvs.h"
#include "esp_err.h"

static bool ns_readable(const char *ns) {
    nvs_handle_t h;
    esp_err_t e = nvs_open(ns, NVS_READONLY, &h);
    if (e == ESP_OK) {
        nvs_close(h);
        return true;
    }
    /* A namespace that has never been written is still readable — it just has
     * no entries yet. Only a real open failure is a fault. */
    if (e == ESP_ERR_NVS_NOT_FOUND) {
        return true;
    }
    return false;
}

void phx_nvs_probe(phx_nvs_probe_result_t *out) {
    if (!out) return;
    out->supported     = true;
    out->settings_ok    = ns_readable("phx_set");
    out->calibration_ok = ns_readable("phoenix");
    out->results_ok     = ns_readable("phx_results");
    out->metadata_cache_ok = ns_readable("phx_meta");
    out->audit_ok       = ns_readable("phx_log");
}

#else  /* host build: no NVS available */

void phx_nvs_probe(phx_nvs_probe_result_t *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->supported = false;
}

#endif
