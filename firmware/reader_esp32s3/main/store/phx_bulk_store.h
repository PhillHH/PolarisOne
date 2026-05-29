#pragma once

/*
 * Polaris One — bulk storage tier (clean-room skeleton, A14).
 *
 * The pseudonymous results history (phx_results_store) stays small and lives
 * in NVS/RAM. Raw camera frames, audit-trail exports and large diagnostic
 * logs are far too big for NVS — they belong on a FAT filesystem on the
 * embedded SD/eMMC the reader carries. This module is the BACKEND INTERFACE
 * for that bulk tier; it is intentionally decoupled from the results store so
 * enabling real SD later requires NO change to phx_results_store.
 *
 * Two interchangeable backends sit behind one API:
 *   - RAM  (default, always available): a small bounded in-memory store —
 *     the host-test stub and the fallback on a board with no card mounted.
 *   - FAT  (stdio under a mount point, e.g. "/sdcard"): the real SD path. The
 *     BOARD layer mounts the FAT volume (ESP-IDF esp_vfs_fat_sdmmc_mount) and
 *     then calls phx_bulk_set_fat_mount(true, "/sdcard"); from then on objects
 *     are plain files under <base>/<kind>/<name>. Uses only <stdio.h>/<dirent.h>
 *     so it compiles on host (a temp dir) and on ESP-IDF (the SD VFS) alike —
 *     no SDMMC headers or board pins are pulled into this module.
 *
 * REGULATORY (IVDR Class A): this is storage plumbing — no measurement math,
 * no interpretation, no AI. Object names must be caller-sanitised; this module
 * rejects path separators to keep writes inside the kind directory.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_BULK_NAME_MAX   48
/* RAM-stub bounds (the real volume is the SD card; the RAM tier is a fallback
 * and the host-test backend, so it is deliberately modest). */
#ifndef PHX_BULK_RAM_OBJECTS
#define PHX_BULK_RAM_OBJECTS 8
#endif
#ifndef PHX_BULK_RAM_OBJECT_BYTES
#define PHX_BULK_RAM_OBJECT_BYTES 4096
#endif

typedef enum {
    PHX_BULK_OK = 0,
    PHX_BULK_ERR_PARAM,
    PHX_BULK_ERR_BACKEND,    /* no usable backend */
    PHX_BULK_ERR_NOSPACE,    /* RAM tier full / object too large */
    PHX_BULK_ERR_NOTFOUND,
    PHX_BULK_ERR_IO,
} phx_bulk_status_t;

typedef enum {
    PHX_BULK_BACKEND_RAM = 0,
    PHX_BULK_BACKEND_FAT,
} phx_bulk_backend_t;

/* Object class — namespaces objects and lets a future retention policy treat
 * images, audit exports and logs differently. */
typedef enum {
    PHX_BULK_KIND_IMAGE = 0,
    PHX_BULK_KIND_AUDIT,
    PHX_BULK_KIND_LOG,
    PHX_BULK_KIND_COUNT,
} phx_bulk_kind_t;

/* Reset to the RAM backend and clear the RAM store. Call once at boot before
 * the board has mounted the SD. */
void phx_bulk_init(void);

/* The board calls this AFTER mounting a FAT volume (e.g. via
 * esp_vfs_fat_sdmmc_mount("/sdcard", ...)). `mounted=true` switches writes to
 * files under `base_path`; `mounted=false` reverts to the RAM tier. The RAM
 * store is left intact across a switch (not migrated — this is a skeleton). */
void phx_bulk_set_fat_mount(bool mounted, const char *base_path);

phx_bulk_backend_t phx_bulk_active_backend(void);

phx_bulk_status_t phx_bulk_write(phx_bulk_kind_t kind, const char *name,
                                 const void *data, size_t len);
phx_bulk_status_t phx_bulk_read(phx_bulk_kind_t kind, const char *name,
                                void *buf, size_t cap, size_t *read_out);
bool              phx_bulk_exists(phx_bulk_kind_t kind, const char *name);
phx_bulk_status_t phx_bulk_delete(phx_bulk_kind_t kind, const char *name);

/* Number of stored objects of a kind (RAM: exact; FAT: counts files in the
 * kind directory). */
uint32_t phx_bulk_count(phx_bulk_kind_t kind);

/* Free bytes available. RAM: remaining tier capacity. FAT: best-effort via
 * statvfs, or UINT64_MAX when unknown. */
phx_bulk_status_t phx_bulk_free_space(uint64_t *bytes_out);

const char *phx_bulk_status_str(phx_bulk_status_t s);
const char *phx_bulk_backend_str(phx_bulk_backend_t b);
const char *phx_bulk_kind_dir(phx_bulk_kind_t kind);

#ifdef __cplusplus
}
#endif
