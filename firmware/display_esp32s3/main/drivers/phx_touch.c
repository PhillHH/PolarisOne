/*
 * Phoenix capacitive touch driver — clean-room.
 */

#include "phx_touch.h"

#include <string.h>

#if __has_include("driver/i2c_master.h")
#  include "driver/i2c_master.h"
#  define PHX_TOUCH_HAVE_I2C 1
#else
#  define PHX_TOUCH_HAVE_I2C 0
#endif

#include "esp_log.h"

#if PHX_TOUCH_HAVE_I2C
static const char *TAG = "phx_touch";
#endif

#define FT6X36_I2C_ADDR  0x38
#define GT911_I2C_ADDR_1 0x14
#define GT911_I2C_ADDR_2 0x5D

#define FT6X36_REG_NUM_TOUCHES 0x02
#define FT6X36_REG_TOUCH_DATA  0x03
#define FT6X36_REG_CHIPID      0xA8
#define FT6X36_CHIPID_VALUE    0x11

#define GT911_REG_STATUS      0x814E
#define GT911_REG_POINTS_BASE 0x814F
#define GT911_REG_PRODUCT_ID  0x8140

static phx_touch_config_t s_cfg;
static phx_touch_chip_t   s_chip = PHX_TOUCH_CHIP_UNKNOWN;
static phx_touch_cb_t     s_cb;
static void              *s_cb_user;

#if PHX_TOUCH_HAVE_I2C
static i2c_master_bus_handle_t s_bus;
static i2c_master_dev_handle_t s_ft6x36_dev;
static i2c_master_dev_handle_t s_gt911_dev;

static esp_err_t open_bus(void) {
    if (s_bus) return ESP_OK;
    i2c_master_bus_config_t bus_cfg = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = s_cfg.i2c_port,
        .scl_io_num = s_cfg.scl_gpio,
        .sda_io_num = s_cfg.sda_gpio,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    return i2c_new_master_bus(&bus_cfg, &s_bus);
}

static esp_err_t attach_dev(uint8_t addr, i2c_master_dev_handle_t *out) {
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = s_cfg.freq_hz ? s_cfg.freq_hz : 400000,
    };
    return i2c_master_bus_add_device(s_bus, &dev_cfg, out);
}

static esp_err_t probe_ft6x36(void) {
    if (attach_dev(FT6X36_I2C_ADDR, &s_ft6x36_dev) != ESP_OK) return ESP_ERR_NOT_FOUND;
    uint8_t reg = FT6X36_REG_CHIPID, val = 0;
    if (i2c_master_transmit_receive(s_ft6x36_dev, &reg, 1, &val, 1, 50) != ESP_OK) {
        return ESP_ERR_NOT_FOUND;
    }
    if (val == FT6X36_CHIPID_VALUE) return ESP_OK;
    return ESP_ERR_NOT_FOUND;
}

static esp_err_t probe_gt911(uint8_t addr) {
    if (attach_dev(addr, &s_gt911_dev) != ESP_OK) return ESP_ERR_NOT_FOUND;
    uint8_t reg[2] = { (GT911_REG_PRODUCT_ID >> 8) & 0xFF,
                       GT911_REG_PRODUCT_ID & 0xFF };
    uint8_t pid[4] = {0};
    if (i2c_master_transmit_receive(s_gt911_dev, reg, 2, pid, 4, 50) != ESP_OK) {
        return ESP_ERR_NOT_FOUND;
    }
    if (pid[0] == '9' && pid[1] == '1' && pid[2] == '1') return ESP_OK;
    return ESP_ERR_NOT_FOUND;
}

static int poll_ft6x36(phx_touch_point_t *out, uint8_t cap) {
    if (!s_ft6x36_dev) return 0;
    uint8_t reg = FT6X36_REG_NUM_TOUCHES, num = 0;
    if (i2c_master_transmit_receive(s_ft6x36_dev, &reg, 1, &num, 1, 50) != ESP_OK) return 0;
    if (num == 0 || num > PHX_TOUCH_MAX_POINTS) return 0;

    uint8_t data[PHX_TOUCH_MAX_POINTS * 6];
    reg = FT6X36_REG_TOUCH_DATA;
    if (i2c_master_transmit_receive(s_ft6x36_dev, &reg, 1, data, num * 6u, 50) != ESP_OK) return 0;

    uint8_t emit = num < cap ? num : cap;
    for (uint8_t i = 0; i < emit; ++i) {
        uint8_t *p = &data[i * 6];
        out[i].event  = (p[0] >> 6) == 0x01 ? PHX_TOUCH_EVENT_UP
                      : (p[0] >> 6) == 0x00 ? PHX_TOUCH_EVENT_DOWN
                                            : PHX_TOUCH_EVENT_MOVE;
        out[i].x      = ((uint16_t)(p[0] & 0x0F) << 8) | p[1];
        out[i].y      = ((uint16_t)(p[2] & 0x0F) << 8) | p[3];
        out[i].id     = p[2] >> 4;
        out[i].weight = p[4];
        out[i].area   = p[5] >> 4;
    }
    return emit;
}

static int poll_gt911(phx_touch_point_t *out, uint8_t cap) {
    if (!s_gt911_dev) return 0;
    uint8_t reg[2] = { (GT911_REG_STATUS >> 8) & 0xFF,
                       GT911_REG_STATUS & 0xFF };
    uint8_t status = 0;
    if (i2c_master_transmit_receive(s_gt911_dev, reg, 2, &status, 1, 50) != ESP_OK) return 0;
    if ((status & 0x80) == 0) return 0;
    uint8_t num = status & 0x0F;
    if (num == 0 || num > PHX_TOUCH_MAX_POINTS) {
        uint8_t clear[3] = { reg[0], reg[1], 0 };
        i2c_master_transmit(s_gt911_dev, clear, 3, 50);
        return 0;
    }

    uint8_t base[2] = { (GT911_REG_POINTS_BASE >> 8) & 0xFF,
                        GT911_REG_POINTS_BASE & 0xFF };
    uint8_t data[PHX_TOUCH_MAX_POINTS * 8];
    if (i2c_master_transmit_receive(s_gt911_dev, base, 2, data, num * 8u, 50) != ESP_OK) {
        return 0;
    }

    uint8_t emit = num < cap ? num : cap;
    for (uint8_t i = 0; i < emit; ++i) {
        uint8_t *p = &data[i * 8];
        out[i].id     = p[0];
        out[i].x      = (uint16_t)p[1] | ((uint16_t)p[2] << 8);
        out[i].y      = (uint16_t)p[3] | ((uint16_t)p[4] << 8);
        out[i].area   = (uint16_t)p[5] | ((uint16_t)p[6] << 8);
        out[i].weight = 255;
        out[i].event  = PHX_TOUCH_EVENT_DOWN;
    }

    /* Acknowledge — clear status. */
    uint8_t clear[3] = { reg[0], reg[1], 0 };
    i2c_master_transmit(s_gt911_dev, clear, 3, 50);
    return emit;
}
#endif

esp_err_t phx_touch_init(const phx_touch_config_t *cfg) {
    if (!cfg) return ESP_ERR_INVALID_ARG;
    s_cfg = *cfg;
#if PHX_TOUCH_HAVE_I2C
    esp_err_t e = open_bus();
    if (e != ESP_OK) return e;
    if (probe_ft6x36() == ESP_OK) {
        s_chip = PHX_TOUCH_CHIP_FT6X36;
        ESP_LOGI(TAG, "FT6x36 detected");
        return ESP_OK;
    }
    if (probe_gt911(GT911_I2C_ADDR_1) == ESP_OK ||
        probe_gt911(GT911_I2C_ADDR_2) == ESP_OK) {
        s_chip = PHX_TOUCH_CHIP_GT911;
        ESP_LOGI(TAG, "GT911 detected");
        return ESP_OK;
    }
    s_chip = PHX_TOUCH_CHIP_UNKNOWN;
    return ESP_ERR_NOT_FOUND;
#else
    s_chip = PHX_TOUCH_CHIP_UNKNOWN;
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_touch_deinit(void) {
    s_chip = PHX_TOUCH_CHIP_UNKNOWN;
    return ESP_OK;
}

esp_err_t phx_touch_set_callback(phx_touch_cb_t cb, void *user) {
    s_cb = cb;
    s_cb_user = user;
    return ESP_OK;
}

int phx_touch_poll(phx_touch_point_t *out, uint8_t cap) {
    if (!out || cap == 0) return 0;
#if PHX_TOUCH_HAVE_I2C
    int n = 0;
    if (s_chip == PHX_TOUCH_CHIP_FT6X36) n = poll_ft6x36(out, cap);
    else if (s_chip == PHX_TOUCH_CHIP_GT911) n = poll_gt911(out, cap);
    if (n > 0 && s_cb) s_cb(out, (uint8_t)n, s_cb_user);
    return n;
#else
    return 0;
#endif
}

phx_touch_chip_t phx_touch_active_chip(void) { return s_chip; }

const char *phx_touch_chip_str(phx_touch_chip_t c) {
    switch (c) {
        case PHX_TOUCH_CHIP_FT6X36: return "FT6x36";
        case PHX_TOUCH_CHIP_GT911:  return "GT911";
        default:                    return "unknown";
    }
}
