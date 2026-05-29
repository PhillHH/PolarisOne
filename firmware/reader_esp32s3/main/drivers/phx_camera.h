#pragma once

/*
 * Phoenix camera driver — clean-room skeleton targeting OV9281
 * (global-shutter monochrome 1MP CMOS sensor).
 *
 * Sensor register set + SCCB protocol from the public OV9281 datasheet
 * rev 2.04. The pixel data path uses the ESP32-S3 LCD_CAM DVP slave
 * interface, which is configured by a backend plug-in so the driver
 * stays portable across boards/pinouts.
 *
 * No proprietary register lists or vendor sequences were carried over.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_CAMERA_SCCB_ADDR_OV9281  0x60  /* 7-bit SCCB address */
#define PHX_CAMERA_OV9281_ID_HI      0x92
#define PHX_CAMERA_OV9281_ID_LO      0x81

typedef enum {
    PHX_CAM_FMT_GRAY8 = 0,
    PHX_CAM_FMT_GRAY10,
    PHX_CAM_FMT_RAW10,
} phx_camera_format_t;

typedef struct {
    int      sccb_i2c_port;          /* I2C port number (0..1) */
    int      sccb_sda;
    int      sccb_scl;
    uint32_t sccb_freq_hz;           /* typically 100_000 or 400_000 */
    int      power_down_gpio;        /* PWDN, -1 if hardwired */
    int      reset_gpio;             /* RESETB, -1 if hardwired */
    int      xclk_gpio;              /* MCLK in, -1 if external osc */
    uint32_t xclk_freq_hz;           /* typically 24_000_000 */
    uint16_t width;                  /* 1280 default */
    uint16_t height;                 /* 800 default */
    uint8_t  framerate;              /* 30, 60, 120 */
    phx_camera_format_t format;
} phx_camera_config_t;

typedef struct {
    uint16_t width;
    uint16_t height;
    phx_camera_format_t format;
    uint8_t *pixels;
    size_t   stride;
    uint32_t exposure_us;
    uint16_t gain_x16;     /* analog gain * 16 */
    uint32_t frame_index;
} phx_camera_frame_t;

/* I2C / SCCB transport backend. The driver registers its own ESP-IDF
 * implementation by default; tests / alternate transports can replace
 * it with a hook before init. */
typedef esp_err_t (*phx_camera_sccb_write_fn)(uint8_t addr, uint16_t reg, uint8_t value, void *user);
typedef esp_err_t (*phx_camera_sccb_read_fn)(uint8_t addr, uint16_t reg, uint8_t *value, void *user);

typedef esp_err_t (*phx_camera_capture_fn)(phx_camera_frame_t *frame_out, void *user);

typedef struct {
    phx_camera_sccb_write_fn sccb_write;
    phx_camera_sccb_read_fn  sccb_read;
    phx_camera_capture_fn    capture;
    void                    *user;
} phx_camera_backend_t;

/* Default backend: configures I2C peripheral on the supplied pins. */
esp_err_t phx_camera_install_default_sccb_backend(const phx_camera_config_t *cfg);
esp_err_t phx_camera_install_default_capture_backend(const phx_camera_config_t *cfg);

void      phx_camera_set_backend(const phx_camera_backend_t *backend);

esp_err_t phx_camera_init(const phx_camera_config_t *cfg);
esp_err_t phx_camera_deinit(void);

esp_err_t phx_camera_probe_id(uint8_t *id_hi_out, uint8_t *id_lo_out);
esp_err_t phx_camera_set_exposure_us(uint32_t exposure_us);
esp_err_t phx_camera_set_gain_x16(uint16_t gain_x16);
esp_err_t phx_camera_set_window(uint16_t x, uint16_t y, uint16_t w, uint16_t h);
esp_err_t phx_camera_capture(phx_camera_frame_t *frame_out);

bool      phx_camera_is_ov9281(void);
const char *phx_camera_chip_str(void);

#ifdef __cplusplus
}
#endif
