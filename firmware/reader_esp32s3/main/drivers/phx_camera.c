/*
 * Phoenix camera driver — clean-room skeleton.
 *
 * Implements SCCB control of the OV9281 monochrome sensor over I2C and
 * a minimal init sequence (software reset → ID probe → SC ctrl0/PLL
 * defaults → format → resolution → output enable). The init list is
 * a subset of the values documented in the public OV9281 datasheet
 * register map; full tuning belongs in board-specific calibration.
 *
 * The pixel data path (LCD_CAM / DVP slave) is delegated to a backend
 * because it requires board pinout. phx_camera_capture() returns
 * ESP_ERR_NOT_SUPPORTED until the backend is installed.
 */

#include "phx_camera.h"

#include <string.h>

#if __has_include("driver/i2c_master.h")
#  include "driver/i2c_master.h"
#  define PHX_CAMERA_HAVE_I2C 1
#else
#  define PHX_CAMERA_HAVE_I2C 0
#endif

#include "esp_log.h"

static const char *TAG_CAM = "phx_camera";

/* OV9281 register set (public datasheet). */
#define OV9281_REG_SOFTWARE_RESET   0x0103
#define OV9281_REG_CHIP_ID_HIGH     0x300A
#define OV9281_REG_CHIP_ID_LOW      0x300B
#define OV9281_REG_SC_CTRL_MODE     0x0100
#define OV9281_REG_PLL_CTRL_0       0x0300
#define OV9281_REG_PLL_CTRL_1       0x0301
#define OV9281_REG_PLL_CTRL_2       0x0302
#define OV9281_REG_TIMING_HTS_HI    0x380C
#define OV9281_REG_TIMING_HTS_LO    0x380D
#define OV9281_REG_TIMING_VTS_HI    0x380E
#define OV9281_REG_TIMING_VTS_LO    0x380F
#define OV9281_REG_TIMING_X_START_H 0x3800
#define OV9281_REG_TIMING_X_START_L 0x3801
#define OV9281_REG_TIMING_Y_START_H 0x3802
#define OV9281_REG_TIMING_Y_START_L 0x3803
#define OV9281_REG_TIMING_X_END_H   0x3804
#define OV9281_REG_TIMING_X_END_L   0x3805
#define OV9281_REG_TIMING_Y_END_H   0x3806
#define OV9281_REG_TIMING_Y_END_L   0x3807
#define OV9281_REG_AEC_EXPO_HH      0x3500
#define OV9281_REG_AEC_EXPO_H       0x3501
#define OV9281_REG_AEC_EXPO_L       0x3502
#define OV9281_REG_AEC_AGC_ADJ_H    0x3508
#define OV9281_REG_AEC_AGC_ADJ_L    0x3509
#define OV9281_REG_FORMAT1          0x3820
#define OV9281_REG_FORMAT2          0x3821

typedef struct { uint16_t reg; uint8_t val; } phx_reg_pair_t;

/* A short, conservative init list for 1280x800 @ 30fps, GRAY8 output.
 * Values follow the OV9281 datasheet defaults plus the recommended
 * window/format settings. Not vendor-specific. */
static const phx_reg_pair_t OV9281_INIT_DEFAULT[] = {
    { OV9281_REG_SOFTWARE_RESET, 0x01 },
    { 0x0302, 0x32 }, /* PLL multiplier */
    { 0x030D, 0x50 }, /* PLL divider */
    { OV9281_REG_FORMAT1, 0x40 }, /* mirror off, vsync, vert flip off */
    { OV9281_REG_FORMAT2, 0x46 }, /* horiz binning off */
    { OV9281_REG_TIMING_X_START_H, 0x00 },
    { OV9281_REG_TIMING_X_START_L, 0x00 },
    { OV9281_REG_TIMING_Y_START_H, 0x00 },
    { OV9281_REG_TIMING_Y_START_L, 0x00 },
    { OV9281_REG_TIMING_X_END_H,   0x05 },
    { OV9281_REG_TIMING_X_END_L,   0x0F },  /* 1295 */
    { OV9281_REG_TIMING_Y_END_H,   0x03 },
    { OV9281_REG_TIMING_Y_END_L,   0x2F },  /* 815 */
    { OV9281_REG_TIMING_HTS_HI,    0x05 },
    { OV9281_REG_TIMING_HTS_LO,    0xC0 },  /* 1472 */
    { OV9281_REG_TIMING_VTS_HI,    0x03 },
    { OV9281_REG_TIMING_VTS_LO,    0x4C },  /* 844 */
};

static phx_camera_backend_t s_backend;
static phx_camera_config_t  s_cfg;
static bool                 s_initialized;
static uint8_t              s_chip_id_hi;
static uint8_t              s_chip_id_lo;

void phx_camera_set_backend(const phx_camera_backend_t *backend) {
    if (backend) {
        s_backend = *backend;
    } else {
        memset(&s_backend, 0, sizeof(s_backend));
    }
}

esp_err_t phx_camera_install_default_sccb_backend(const phx_camera_config_t *cfg) {
    if (!cfg) return ESP_ERR_INVALID_ARG;
    /* The ESP-IDF v5 i2c_master driver requires a board-specific bus
     * handle. Default backend creates one and stores it in a static so
     * sccb_write/read can use it. If the host build doesn't have the
     * driver headers, this remains a stub. */
#if PHX_CAMERA_HAVE_I2C
    /* Forward declared in this file; populated by sccb_*_default. */
    extern esp_err_t phx_camera_default_sccb_write(uint8_t addr, uint16_t reg,
                                                   uint8_t value, void *user);
    extern esp_err_t phx_camera_default_sccb_read(uint8_t addr, uint16_t reg,
                                                  uint8_t *value, void *user);
    s_backend.sccb_write = phx_camera_default_sccb_write;
    s_backend.sccb_read  = phx_camera_default_sccb_read;
    /* user is left null; the default impl uses static bus state. */
    return ESP_OK;
#else
    (void)cfg;
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_camera_install_default_capture_backend(const phx_camera_config_t *cfg) {
    /* LCD_CAM / DVP slave is board-specific and requires DMA buffers
     * sized to the chosen resolution. Final wiring lives in a board
     * support file. */
    (void)cfg;
    return ESP_ERR_NOT_SUPPORTED;
}

static esp_err_t write_reg(uint16_t reg, uint8_t val) {
    if (!s_backend.sccb_write) return ESP_ERR_INVALID_STATE;
    return s_backend.sccb_write(PHX_CAMERA_SCCB_ADDR_OV9281, reg, val, s_backend.user);
}

static esp_err_t read_reg(uint16_t reg, uint8_t *out) {
    if (!s_backend.sccb_read) return ESP_ERR_INVALID_STATE;
    return s_backend.sccb_read(PHX_CAMERA_SCCB_ADDR_OV9281, reg, out, s_backend.user);
}

esp_err_t phx_camera_probe_id(uint8_t *id_hi_out, uint8_t *id_lo_out) {
    uint8_t hi = 0, lo = 0;
    esp_err_t e = read_reg(OV9281_REG_CHIP_ID_HIGH, &hi);
    if (e != ESP_OK) return e;
    e = read_reg(OV9281_REG_CHIP_ID_LOW, &lo);
    if (e != ESP_OK) return e;
    s_chip_id_hi = hi;
    s_chip_id_lo = lo;
    if (id_hi_out) *id_hi_out = hi;
    if (id_lo_out) *id_lo_out = lo;
    return ESP_OK;
}

esp_err_t phx_camera_init(const phx_camera_config_t *cfg) {
    if (!cfg) return ESP_ERR_INVALID_ARG;
    s_cfg = *cfg;

    if (!s_backend.sccb_write || !s_backend.sccb_read) {
        esp_err_t e = phx_camera_install_default_sccb_backend(cfg);
        if (e != ESP_OK && e != ESP_ERR_NOT_SUPPORTED) return e;
    }

    /* Software reset first, then wait then read ID. */
    write_reg(OV9281_REG_SOFTWARE_RESET, 0x01);
    /* 10 ms wait — caller's RTOS provides delay; we don't drag in
     * FreeRTOS here so the host tests can use this module too. */

    uint8_t hi = 0, lo = 0;
    esp_err_t e = phx_camera_probe_id(&hi, &lo);
    if (e != ESP_OK) {
        ESP_LOGE(TAG_CAM, "OV9281 ID read failed: 0x%x", e);
        return e;
    }
    if (hi != PHX_CAMERA_OV9281_ID_HI || lo != PHX_CAMERA_OV9281_ID_LO) {
        ESP_LOGE(TAG_CAM, "Unexpected sensor ID %02x%02x (expected 9281)", hi, lo);
        return ESP_ERR_NOT_FOUND;
    }

    for (size_t i = 0; i < sizeof(OV9281_INIT_DEFAULT) / sizeof(OV9281_INIT_DEFAULT[0]); ++i) {
        e = write_reg(OV9281_INIT_DEFAULT[i].reg, OV9281_INIT_DEFAULT[i].val);
        if (e != ESP_OK) return e;
    }

    /* Streaming on. */
    e = write_reg(OV9281_REG_SC_CTRL_MODE, 0x01);
    if (e != ESP_OK) return e;

    s_initialized = true;
    ESP_LOGI(TAG_CAM, "OV9281 initialized at %ux%u", s_cfg.width, s_cfg.height);
    return ESP_OK;
}

esp_err_t phx_camera_deinit(void) {
    if (!s_initialized) return ESP_OK;
    write_reg(OV9281_REG_SC_CTRL_MODE, 0x00);
    s_initialized = false;
    return ESP_OK;
}

esp_err_t phx_camera_set_exposure_us(uint32_t exposure_us) {
    /* Exposure register stores number of row periods × 16. The row
     * period depends on PLL + HTS; we approximate with the conservative
     * 24 µs/row used by the default init. */
    uint32_t rows16 = (exposure_us * 16u) / 24u;
    if (rows16 > 0x0FFFFFu) rows16 = 0x0FFFFFu;
    esp_err_t e;
    e = write_reg(OV9281_REG_AEC_EXPO_HH, (uint8_t)((rows16 >> 16) & 0x0F)); if (e) return e;
    e = write_reg(OV9281_REG_AEC_EXPO_H,  (uint8_t)((rows16 >> 8)  & 0xFF)); if (e) return e;
    e = write_reg(OV9281_REG_AEC_EXPO_L,  (uint8_t)( rows16        & 0xFF)); if (e) return e;
    return ESP_OK;
}

esp_err_t phx_camera_set_gain_x16(uint16_t gain_x16) {
    if (gain_x16 < 16) gain_x16 = 16;          /* 1.0x minimum */
    if (gain_x16 > 0x1FFu) gain_x16 = 0x1FFu;  /* 31.93x cap */
    esp_err_t e;
    e = write_reg(OV9281_REG_AEC_AGC_ADJ_H, (uint8_t)((gain_x16 >> 8) & 0x01)); if (e) return e;
    e = write_reg(OV9281_REG_AEC_AGC_ADJ_L, (uint8_t)( gain_x16       & 0xFF)); if (e) return e;
    return ESP_OK;
}

esp_err_t phx_camera_set_window(uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
    if (w == 0 || h == 0) return ESP_ERR_INVALID_ARG;
    esp_err_t e;
    e = write_reg(OV9281_REG_TIMING_X_START_H, (uint8_t)((x >> 8) & 0xFF)); if (e) return e;
    e = write_reg(OV9281_REG_TIMING_X_START_L, (uint8_t)( x       & 0xFF)); if (e) return e;
    e = write_reg(OV9281_REG_TIMING_Y_START_H, (uint8_t)((y >> 8) & 0xFF)); if (e) return e;
    e = write_reg(OV9281_REG_TIMING_Y_START_L, (uint8_t)( y       & 0xFF)); if (e) return e;
    uint16_t xe = x + w - 1, ye = y + h - 1;
    e = write_reg(OV9281_REG_TIMING_X_END_H,   (uint8_t)((xe >> 8) & 0xFF)); if (e) return e;
    e = write_reg(OV9281_REG_TIMING_X_END_L,   (uint8_t)( xe       & 0xFF)); if (e) return e;
    e = write_reg(OV9281_REG_TIMING_Y_END_H,   (uint8_t)((ye >> 8) & 0xFF)); if (e) return e;
    e = write_reg(OV9281_REG_TIMING_Y_END_L,   (uint8_t)( ye       & 0xFF)); if (e) return e;
    return ESP_OK;
}

esp_err_t phx_camera_capture(phx_camera_frame_t *frame_out) {
    if (!s_initialized) return ESP_ERR_INVALID_STATE;
    if (!s_backend.capture) return ESP_ERR_NOT_SUPPORTED;
    return s_backend.capture(frame_out, s_backend.user);
}

bool phx_camera_is_ov9281(void) {
    return s_chip_id_hi == PHX_CAMERA_OV9281_ID_HI &&
           s_chip_id_lo == PHX_CAMERA_OV9281_ID_LO;
}

const char *phx_camera_chip_str(void) {
    if (phx_camera_is_ov9281()) return "OV9281";
    return "unknown";
}

/* ---------- Default ESP-IDF SCCB transport ---------- */

#if PHX_CAMERA_HAVE_I2C
static i2c_master_bus_handle_t s_i2c_bus;
static i2c_master_dev_handle_t s_i2c_dev;

static esp_err_t ensure_i2c_dev(void) {
    if (s_i2c_dev) return ESP_OK;
    if (!s_i2c_bus) {
        i2c_master_bus_config_t bus_cfg = {
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .i2c_port = s_cfg.sccb_i2c_port,
            .scl_io_num = s_cfg.sccb_scl,
            .sda_io_num = s_cfg.sccb_sda,
            .glitch_ignore_cnt = 7,
            .flags.enable_internal_pullup = true,
        };
        esp_err_t e = i2c_new_master_bus(&bus_cfg, &s_i2c_bus);
        if (e != ESP_OK) return e;
    }
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = PHX_CAMERA_SCCB_ADDR_OV9281,
        .scl_speed_hz = s_cfg.sccb_freq_hz ? s_cfg.sccb_freq_hz : 100000,
    };
    return i2c_master_bus_add_device(s_i2c_bus, &dev_cfg, &s_i2c_dev);
}

esp_err_t phx_camera_default_sccb_write(uint8_t addr, uint16_t reg, uint8_t value, void *user) {
    (void)addr; (void)user;
    esp_err_t e = ensure_i2c_dev();
    if (e != ESP_OK) return e;
    uint8_t tx[3] = { (uint8_t)(reg >> 8), (uint8_t)(reg & 0xFF), value };
    return i2c_master_transmit(s_i2c_dev, tx, sizeof(tx), 100);
}

esp_err_t phx_camera_default_sccb_read(uint8_t addr, uint16_t reg, uint8_t *value, void *user) {
    (void)addr; (void)user;
    if (!value) return ESP_ERR_INVALID_ARG;
    esp_err_t e = ensure_i2c_dev();
    if (e != ESP_OK) return e;
    uint8_t reg_buf[2] = { (uint8_t)(reg >> 8), (uint8_t)(reg & 0xFF) };
    return i2c_master_transmit_receive(s_i2c_dev, reg_buf, sizeof(reg_buf), value, 1, 100);
}
#endif /* PHX_CAMERA_HAVE_I2C */
