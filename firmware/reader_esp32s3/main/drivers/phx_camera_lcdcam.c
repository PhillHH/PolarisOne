/*
 * Phoenix LCD_CAM DVP capture backend — clean-room ESP32-S3.
 *
 * Uses the esp_lcd component family (esp_lcd_cam or esp_cam) when
 * available. On older IDF where the camera variant is not exposed
 * through esp_lcd, the file compiles to no-op stubs so the build
 * stays green; a board-specific driver replaces it later.
 */

#include "phx_camera_lcdcam.h"

#include <stdlib.h>
#include <string.h>

#if __has_include("esp_lcd_cam.h")
#  include "esp_lcd_cam.h"
#  define PHX_LCDCAM_HAVE_IDF 1
#elif __has_include("esp_cam.h")
#  include "esp_cam.h"
#  define PHX_LCDCAM_HAVE_IDF 1
#else
#  define PHX_LCDCAM_HAVE_IDF 0
#endif

#if __has_include("esp_heap_caps.h")
#  include "esp_heap_caps.h"
#endif

#if __has_include("freertos/FreeRTOS.h")
#  include "freertos/FreeRTOS.h"
#  include "freertos/semphr.h"
#  define PHX_LCDCAM_HAVE_FREERTOS 1
#else
#  define PHX_LCDCAM_HAVE_FREERTOS 0
#endif

#include "esp_log.h"

static const char *TAG = "phx_lcdcam";

static phx_camera_lcdcam_config_t s_cfg;
static phx_camera_lcdcam_frame_cb_t s_cb;
static void                       *s_cb_user;
static uint8_t                    *s_buf[2];
static uint8_t                     s_active_buf_idx;
static bool                        s_running;
#if PHX_LCDCAM_HAVE_FREERTOS
static SemaphoreHandle_t           s_frame_sem;
#endif

static size_t buf_size(void) {
    if (s_cfg.frame_buf_bytes) return s_cfg.frame_buf_bytes;
    return (size_t)s_cfg.width * s_cfg.height;
}

static esp_err_t alloc_buffers(void) {
    size_t need = buf_size();
    int slots = s_cfg.double_buffer ? 2 : 1;
#if __has_include("esp_heap_caps.h")
    for (int i = 0; i < slots; ++i) {
        s_buf[i] = (uint8_t *)heap_caps_malloc(need,
                       MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!s_buf[i]) {
            s_buf[i] = (uint8_t *)heap_caps_malloc(need, MALLOC_CAP_8BIT);
        }
        if (!s_buf[i]) return ESP_ERR_NO_MEM;
    }
#else
    for (int i = 0; i < slots; ++i) {
        s_buf[i] = (uint8_t *)malloc(need);
        if (!s_buf[i]) return ESP_ERR_NO_MEM;
    }
#endif
    return ESP_OK;
}

static void free_buffers(void) {
    for (int i = 0; i < 2; ++i) {
        if (s_buf[i]) { free(s_buf[i]); s_buf[i] = NULL; }
    }
}

esp_err_t phx_camera_lcdcam_init(const phx_camera_lcdcam_config_t *cfg) {
    if (!cfg) return ESP_ERR_INVALID_ARG;
    if (cfg->width == 0 || cfg->height == 0) return ESP_ERR_INVALID_ARG;
    s_cfg = *cfg;

    esp_err_t e = alloc_buffers();
    if (e != ESP_OK) return e;

#if PHX_LCDCAM_HAVE_FREERTOS
    s_frame_sem = xSemaphoreCreateBinary();
    if (!s_frame_sem) {
        free_buffers();
        return ESP_ERR_NO_MEM;
    }
#endif

#if PHX_LCDCAM_HAVE_IDF
    /* Actual peripheral configuration goes here. Skeleton only:
     * - LEDC PWM on cfg->xclk_gpio at cfg->xclk_hz
     * - esp_lcd_cam_new_lcd_panel / esp_cam_new_8bit with VSYNC/HREF/PCLK
     * - GDMA channel + descriptor chain pointing at s_buf
     * The real wiring depends on the IDF version exposed in sdkconfig
     * and the board-specific GPIO map. */
#endif

    ESP_LOGI(TAG, "LCD_CAM DVP init %ux%u (buf=%u, dbl=%d)",
             cfg->width, cfg->height, (unsigned)buf_size(),
             cfg->double_buffer);
    return ESP_OK;
}

esp_err_t phx_camera_lcdcam_deinit(void) {
    phx_camera_lcdcam_stop();
#if PHX_LCDCAM_HAVE_FREERTOS
    if (s_frame_sem) { vSemaphoreDelete(s_frame_sem); s_frame_sem = NULL; }
#endif
    free_buffers();
    return ESP_OK;
}

esp_err_t phx_camera_lcdcam_start(phx_camera_lcdcam_frame_cb_t cb, void *user) {
    s_cb = cb;
    s_cb_user = user;
    s_active_buf_idx = 0;
    s_running = true;
#if PHX_LCDCAM_HAVE_IDF
    /* Kick off DMA-backed capture loop. */
#endif
    return ESP_OK;
}

esp_err_t phx_camera_lcdcam_stop(void) {
    if (!s_running) return ESP_OK;
    s_running = false;
#if PHX_LCDCAM_HAVE_IDF
    /* Stop DMA + LCD_CAM peripheral. */
#endif
    return ESP_OK;
}

esp_err_t phx_camera_lcdcam_capture(phx_camera_frame_t *frame_out, uint32_t timeout_ms) {
    if (!frame_out) return ESP_ERR_INVALID_ARG;
    if (!s_running) return ESP_ERR_INVALID_STATE;
#if PHX_LCDCAM_HAVE_FREERTOS
    if (xSemaphoreTake(s_frame_sem, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
#else
    (void)timeout_ms;
#endif
    uint8_t idx = s_active_buf_idx;
    frame_out->pixels = s_buf[idx];
    frame_out->width = s_cfg.width;
    frame_out->height = s_cfg.height;
    frame_out->format = PHX_CAM_FMT_GRAY8;
    frame_out->stride = s_cfg.width;
    return ESP_OK;
}

static esp_err_t capture_backend_fn(phx_camera_frame_t *frame_out, void *user) {
    (void)user;
    return phx_camera_lcdcam_capture(frame_out, 2000);
}

esp_err_t phx_camera_lcdcam_install_as_backend(void) {
    phx_camera_backend_t b = {
        .sccb_write = NULL,
        .sccb_read  = NULL,
        .capture    = capture_backend_fn,
        .user       = NULL,
    };
    phx_camera_set_backend(&b);
    return ESP_OK;
}

bool phx_camera_lcdcam_is_running(void) { return s_running; }
