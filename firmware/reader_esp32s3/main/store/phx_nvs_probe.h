#pragma once

/*
 * Polaris One — NVS namespace readability probe (clean-room).
 *
 * SELFTEST needs to know whether the persistent stores can be opened. This
 * helper opens each store's NVS namespace read-only and reports per-namespace
 * readability. A never-written namespace counts as readable (it simply has no
 * entries yet) — only a genuine open failure (missing/corrupt partition) is a
 * fault. The real nvs_open path sits behind __has_include("nvs.h"); on a host
 * build the probe reports `supported = false` and does nothing else.
 */

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool supported;        /* false on a build that cannot probe NVS (host) */
    bool settings_ok;      /* namespace "phx_set"     */
    bool calibration_ok;   /* namespace "phoenix"     */
    bool results_ok;       /* namespace "phx_results" */
    bool metadata_cache_ok;/* namespace "phx_meta"    */
    bool audit_ok;         /* namespace "phx_log"     */
} phx_nvs_probe_result_t;

void phx_nvs_probe(phx_nvs_probe_result_t *out);

#ifdef __cplusplus
}
#endif
