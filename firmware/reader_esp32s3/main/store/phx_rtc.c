/*
 * Phoenix RTC manager — clean-room.
 */

#include "phx_rtc.h"

#include <string.h>

#if __has_include("esp_timer.h")
#  include "esp_timer.h"
#endif

#if __has_include("nvs.h")
#  include "nvs.h"
#  define PHX_RTC_HAVE_NVS 1
#else
#  define PHX_RTC_HAVE_NVS 0
#endif

#define PHX_RTC_NS "phx_rtc"

static int64_t                   s_anchor_unix;
static int64_t                   s_anchor_uptime_ms;
static phx_rtc_status_t          s_status;
static phx_rtc_read_backend_fn   s_hw_read;
static phx_rtc_write_backend_fn  s_hw_write;
static void                     *s_hw_user;

static int64_t uptime_ms_now(void) {
#if __has_include("esp_timer.h")
    return esp_timer_get_time() / 1000;
#else
    return 0;
#endif
}

static void capture_anchor(int64_t unix_seconds) {
    s_anchor_unix = unix_seconds;
    s_anchor_uptime_ms = uptime_ms_now();
    s_status.unix_seconds = unix_seconds;
    s_status.millis = 0;
    s_status.age_ms = 0;
}

#if PHX_RTC_HAVE_NVS
static void persist_anchor(void) {
    nvs_handle_t h;
    if (nvs_open(PHX_RTC_NS, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_i64(h, "anchor", s_anchor_unix);
    nvs_commit(h);
    nvs_close(h);
}

static void load_anchor(void) {
    nvs_handle_t h;
    if (nvs_open(PHX_RTC_NS, NVS_READONLY, &h) != ESP_OK) return;
    int64_t v = 0;
    if (nvs_get_i64(h, "anchor", &v) == ESP_OK && v > 0) {
        capture_anchor(v);
    }
    nvs_close(h);
}
#endif

esp_err_t phx_rtc_init(void) {
    memset(&s_status, 0, sizeof(s_status));
    s_anchor_unix = 0;
    s_anchor_uptime_ms = 0;
#if PHX_RTC_HAVE_NVS
    load_anchor();
#endif
    return ESP_OK;
}

esp_err_t phx_rtc_register_hw_backend(phx_rtc_read_backend_fn read_fn,
                                      phx_rtc_write_backend_fn write_fn,
                                      void *user) {
    s_hw_read = read_fn;
    s_hw_write = write_fn;
    s_hw_user = user;
    return ESP_OK;
}

esp_err_t phx_rtc_set_from_host(int64_t unix_seconds) {
    if (unix_seconds <= 0) return ESP_ERR_INVALID_ARG;
    capture_anchor(unix_seconds);
    s_status.set_by_host = true;
    if (s_hw_write) s_hw_write(unix_seconds, s_hw_user);
#if PHX_RTC_HAVE_NVS
    persist_anchor();
#endif
    return ESP_OK;
}

esp_err_t phx_rtc_set_from_sntp(int64_t unix_seconds) {
    if (unix_seconds <= 0) return ESP_ERR_INVALID_ARG;
    capture_anchor(unix_seconds);
    s_status.set_by_sntp = true;
    if (s_hw_write) s_hw_write(unix_seconds, s_hw_user);
#if PHX_RTC_HAVE_NVS
    persist_anchor();
#endif
    return ESP_OK;
}

esp_err_t phx_rtc_set_from_hw(void) {
    if (!s_hw_read) return ESP_ERR_NOT_SUPPORTED;
    int64_t v = 0;
    esp_err_t e = s_hw_read(&v, s_hw_user);
    if (e != ESP_OK) return e;
    if (v <= 0) return ESP_ERR_INVALID_RESPONSE;
    capture_anchor(v);
    s_status.set_by_hw_rtc = true;
#if PHX_RTC_HAVE_NVS
    persist_anchor();
#endif
    return ESP_OK;
}

int64_t phx_rtc_now_unix(void) {
    if (s_anchor_unix == 0) return 0;
    int64_t now_uptime = uptime_ms_now();
    int64_t delta_s = (now_uptime - s_anchor_uptime_ms) / 1000;
    return s_anchor_unix + delta_s;
}

int64_t phx_rtc_now_unix_ms(void) {
    if (s_anchor_unix == 0) return 0;
    int64_t now_uptime = uptime_ms_now();
    int64_t delta = now_uptime - s_anchor_uptime_ms;
    return (int64_t)s_anchor_unix * 1000 + delta;
}

phx_rtc_status_t phx_rtc_status(void) {
    s_status.unix_seconds = phx_rtc_now_unix();
    s_status.age_ms = (uint32_t)(uptime_ms_now() - s_anchor_uptime_ms);
    return s_status;
}

bool phx_rtc_is_valid(void) { return s_anchor_unix > 0; }
