#pragma once

/*
 * Phoenix RTC manager — clean-room wrapper.
 *
 * Provides a single source of truth for "current time" across the
 * audit log, OTA journal, measurement timestamps, and the
 * `phx_rtc_write` envelope command. The wrapper accepts time updates
 * from any of:
 *
 *   - host JSON command (host sets time at session start);
 *   - SNTP once Wi-Fi connects;
 *   - hardware RTC chip if a backend is registered.
 *
 * Persistence: the last known epoch is stored in NVS so the device
 * has a coarse estimate after power loss.
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int64_t  unix_seconds;    /* 0 = not set */
    uint32_t millis;
    bool     set_by_host;
    bool     set_by_sntp;
    bool     set_by_hw_rtc;
    uint32_t age_ms;          /* ms since last update */
} phx_rtc_status_t;

typedef esp_err_t (*phx_rtc_read_backend_fn)(int64_t *epoch_out, void *user);
typedef esp_err_t (*phx_rtc_write_backend_fn)(int64_t epoch, void *user);

esp_err_t phx_rtc_init(void);
esp_err_t phx_rtc_register_hw_backend(phx_rtc_read_backend_fn read_fn,
                                      phx_rtc_write_backend_fn write_fn,
                                      void *user);

/* Update / query the in-memory clock. */
esp_err_t phx_rtc_set_from_host(int64_t unix_seconds);
esp_err_t phx_rtc_set_from_sntp(int64_t unix_seconds);
esp_err_t phx_rtc_set_from_hw(void);   /* pulls from backend */

int64_t   phx_rtc_now_unix(void);      /* returns 0 if never set */
int64_t   phx_rtc_now_unix_ms(void);   /* milliseconds since epoch */
phx_rtc_status_t phx_rtc_status(void);

bool      phx_rtc_is_valid(void);

#ifdef __cplusplus
}
#endif
