/*
 * Phoenix battery / charger driver — clean-room skeleton.
 *
 * Implements the BQ24296M control registers per the public TI datasheet.
 *
 *   REG00 input source control       (input current limit, VBUS)
 *   REG01 power-on configuration     (charge enable, OTG, reset)
 *   REG02 charge current control
 *   REG03 pre-charge / termination
 *   REG04 charge voltage control
 *   REG05 charge termination / timer
 *   REG06 boost voltage / thermal
 *   REG07 misc operation control
 *   REG08 system status              (read-only)
 *   REG09 new fault register         (read-only)
 *   REG0A vendor/part/revision       (read-only)
 *
 * Values use the unit conversions documented in the datasheet:
 *   charge_current_ma = 512 + step(64 mA)
 *   charge_voltage_mv = 3504 + step(16 mV)
 *   input_current_ma  is one of {100, 150, 500, 900, 1000, 1500, 2000, 3000}
 */

#include "phx_battery.h"

#include <string.h>

#if __has_include("driver/i2c_master.h")
#  include "driver/i2c_master.h"
#  define PHX_BATTERY_HAVE_I2C_MASTER 1
#  define PHX_BATTERY_HAVE_I2C_LEGACY 0
#elif __has_include("driver/i2c.h")
#  include "driver/i2c.h"
#  include "freertos/FreeRTOS.h"
#  define PHX_BATTERY_HAVE_I2C_MASTER 0
#  define PHX_BATTERY_HAVE_I2C_LEGACY 1
#else
#  define PHX_BATTERY_HAVE_I2C_MASTER 0
#  define PHX_BATTERY_HAVE_I2C_LEGACY 0
#endif

#define REG00 0x00
#define REG01 0x01
#define REG02 0x02
#define REG03 0x03
#define REG04 0x04
#define REG05 0x05
#define REG06 0x06
#define REG07 0x07
#define REG08 0x08
#define REG09 0x09
#define REG0A 0x0A

static phx_battery_config_t s_cfg;
static bool s_initialized;

#if PHX_BATTERY_HAVE_I2C_MASTER
static i2c_master_bus_handle_t s_bus;
static i2c_master_dev_handle_t s_dev;

static esp_err_t ensure_dev(void) {
    if (s_dev) return ESP_OK;
    if (!s_bus) {
        i2c_master_bus_config_t bus_cfg = {
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .i2c_port = s_cfg.i2c_port,
            .scl_io_num = s_cfg.scl_gpio,
            .sda_io_num = s_cfg.sda_gpio,
            .glitch_ignore_cnt = 7,
            .flags.enable_internal_pullup = true,
        };
        esp_err_t e = i2c_new_master_bus(&bus_cfg, &s_bus);
        if (e != ESP_OK) return e;
    }
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = PHX_BATTERY_I2C_ADDR_BQ24296,
        .scl_speed_hz = s_cfg.freq_hz ? s_cfg.freq_hz : 100000,
    };
    return i2c_master_bus_add_device(s_bus, &dev_cfg, &s_dev);
}

static esp_err_t reg_write(uint8_t reg, uint8_t val) {
    esp_err_t e = ensure_dev();
    if (e != ESP_OK) return e;
    uint8_t tx[2] = { reg, val };
    return i2c_master_transmit(s_dev, tx, sizeof(tx), 100);
}

static esp_err_t reg_read(uint8_t reg, uint8_t *out) {
    esp_err_t e = ensure_dev();
    if (e != ESP_OK) return e;
    return i2c_master_transmit_receive(s_dev, &reg, 1, out, 1, 100);
}
#elif PHX_BATTERY_HAVE_I2C_LEGACY
static bool s_i2c_driver_installed;

static esp_err_t ensure_dev(void) {
    if (s_i2c_driver_installed) return ESP_OK;
    i2c_config_t bus_cfg = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = s_cfg.sda_gpio,
        .scl_io_num = s_cfg.scl_gpio,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = s_cfg.freq_hz ? s_cfg.freq_hz : 100000,
    };
    esp_err_t e = i2c_param_config(s_cfg.i2c_port, &bus_cfg);
    if (e != ESP_OK) return e;
    e = i2c_driver_install(s_cfg.i2c_port, I2C_MODE_MASTER, 0, 0, 0);
    if (e == ESP_ERR_INVALID_STATE) e = ESP_OK;
    if (e == ESP_OK) s_i2c_driver_installed = true;
    return e;
}

static esp_err_t reg_write(uint8_t reg, uint8_t val) {
    esp_err_t e = ensure_dev();
    if (e != ESP_OK) return e;
    uint8_t tx[2] = { reg, val };
    return i2c_master_write_to_device(s_cfg.i2c_port, PHX_BATTERY_I2C_ADDR_BQ24296,
                                      tx, sizeof(tx), pdMS_TO_TICKS(100));
}

static esp_err_t reg_read(uint8_t reg, uint8_t *out) {
    if (!out) return ESP_ERR_INVALID_ARG;
    esp_err_t e = ensure_dev();
    if (e != ESP_OK) return e;
    return i2c_master_write_read_device(s_cfg.i2c_port, PHX_BATTERY_I2C_ADDR_BQ24296,
                                        &reg, 1, out, 1, pdMS_TO_TICKS(100));
}
#else
static esp_err_t reg_write(uint8_t reg, uint8_t val) { (void)reg; (void)val; return ESP_ERR_NOT_SUPPORTED; }
static esp_err_t reg_read(uint8_t reg, uint8_t *out) { (void)reg; (void)out; return ESP_ERR_NOT_SUPPORTED; }
#endif

static uint8_t encode_input_current(uint16_t ma) {
    /* Per datasheet table 8. */
    if (ma <  150) return 0;
    if (ma <  500) return 1;
    if (ma <  900) return 2;
    if (ma < 1000) return 3;
    if (ma < 1500) return 4;
    if (ma < 2000) return 5;
    if (ma < 3000) return 6;
    return 7;
}

esp_err_t phx_battery_init(const phx_battery_config_t *cfg) {
    if (!cfg) return ESP_ERR_INVALID_ARG;
    s_cfg = *cfg;

    /* Trigger register reset bit so we start from a known state. */
    esp_err_t e = reg_write(REG01, 0x80);
    if (e != ESP_OK && e != ESP_ERR_NOT_SUPPORTED) return e;

    if (cfg->input_current_ma) {
        e = phx_battery_set_input_current_ma(cfg->input_current_ma);
        if (e != ESP_OK && e != ESP_ERR_NOT_SUPPORTED) return e;
    }
    if (cfg->charge_current_ma) {
        e = phx_battery_set_charge_current_ma(cfg->charge_current_ma);
        if (e != ESP_OK && e != ESP_ERR_NOT_SUPPORTED) return e;
    }
    if (cfg->charge_voltage_mv) {
        e = phx_battery_set_charge_voltage_mv(cfg->charge_voltage_mv);
        if (e != ESP_OK && e != ESP_ERR_NOT_SUPPORTED) return e;
    }

    s_initialized = true;
    return ESP_OK;
}

esp_err_t phx_battery_deinit(void) {
    s_initialized = false;
    return ESP_OK;
}

esp_err_t phx_battery_probe(uint8_t *part_revision_out) {
    uint8_t val = 0;
    esp_err_t e = reg_read(REG0A, &val);
    if (e != ESP_OK) return e;
    if (part_revision_out) *part_revision_out = val;
    return ESP_OK;
}

esp_err_t phx_battery_set_input_current_ma(uint16_t ma) {
    uint8_t cur = 0;
    esp_err_t e = reg_read(REG00, &cur);
    if (e != ESP_OK) return e;
    cur = (cur & 0xF8) | (encode_input_current(ma) & 0x07);
    return reg_write(REG00, cur);
}

esp_err_t phx_battery_set_charge_current_ma(uint16_t ma) {
    if (ma < 512) ma = 512;
    if (ma > 3008) ma = 3008;
    uint8_t step = (uint8_t)((ma - 512) / 64);
    /* REG02 [7:2] holds ICHG, [1:0] reserved. */
    uint8_t cur = 0;
    esp_err_t e = reg_read(REG02, &cur);
    if (e != ESP_OK) return e;
    cur = (cur & 0x03) | (uint8_t)((step & 0x3F) << 2);
    return reg_write(REG02, cur);
}

esp_err_t phx_battery_set_charge_voltage_mv(uint16_t mv) {
    if (mv < 3504) mv = 3504;
    if (mv > 4400) mv = 4400;
    uint8_t step = (uint8_t)((mv - 3504) / 16);
    uint8_t cur = 0;
    esp_err_t e = reg_read(REG04, &cur);
    if (e != ESP_OK) return e;
    cur = (cur & 0x03) | (uint8_t)((step & 0x3F) << 2);
    return reg_write(REG04, cur);
}

esp_err_t phx_battery_enable_charging(bool enable) {
    uint8_t cur = 0;
    esp_err_t e = reg_read(REG01, &cur);
    if (e != ESP_OK) return e;
    cur = (cur & ~(uint8_t)0x30) | (enable ? 0x10 : 0x00);
    return reg_write(REG01, cur);
}

esp_err_t phx_battery_enable_otg(bool enable) {
    uint8_t cur = 0;
    esp_err_t e = reg_read(REG01, &cur);
    if (e != ESP_OK) return e;
    cur = (cur & ~(uint8_t)0x30) | (enable ? 0x20 : 0x00);
    return reg_write(REG01, cur);
}

esp_err_t phx_battery_reset_watchdog(void) {
    uint8_t cur = 0;
    esp_err_t e = reg_read(REG01, &cur);
    if (e != ESP_OK) return e;
    cur |= 0x40; /* WD_RST */
    return reg_write(REG01, cur);
}

esp_err_t phx_battery_read_status(phx_battery_status_t *out) {
    if (!out) return ESP_ERR_INVALID_ARG;
    memset(out, 0, sizeof(*out));
    uint8_t status = 0, fault = 0;
    esp_err_t e = reg_read(REG08, &status);
    if (e != ESP_OK) return e;
    e = reg_read(REG09, &fault);
    if (e != ESP_OK) return e;
    out->raw_status = status;
    out->raw_fault = fault;

    uint8_t vbus = (status >> 6) & 0x03;
    switch (vbus) {
        case 0: out->vbus = PHX_BATTERY_VBUS_NONE;     break;
        case 1: out->vbus = PHX_BATTERY_VBUS_USB_HOST; break;
        case 2: out->vbus = PHX_BATTERY_VBUS_ADAPTER;  break;
        case 3: out->vbus = PHX_BATTERY_VBUS_OTG;      break;
    }

    uint8_t chg = (status >> 4) & 0x03;
    switch (chg) {
        case 0: out->charge_state = PHX_BATTERY_CHG_NOT_CHARGING; break;
        case 1: out->charge_state = PHX_BATTERY_CHG_PRE_CHARGE;   break;
        case 2: out->charge_state = PHX_BATTERY_CHG_FAST_CHARGE;  break;
        case 3: out->charge_state = PHX_BATTERY_CHG_DONE;         break;
    }

    out->dpm_active         = (status & 0x08) != 0;
    out->power_good         = (status & 0x04) != 0;
    out->thermal_regulating = (status & 0x02) != 0;

    out->watchdog_fault = (fault & 0x80) != 0;
    out->boost_fault    = (fault & 0x40) != 0;
    out->battery_fault  = (fault & 0x08) != 0;
    uint8_t ntc = fault & 0x07;
    out->ntc_cold = (ntc == 5);
    out->ntc_cool = (ntc == 1);
    out->ntc_warm = (ntc == 2);
    out->ntc_hot  = (ntc == 6);
    return ESP_OK;
}

esp_err_t phx_battery_read_voltage_mv_estimate(uint16_t *mv_out) {
    /* The BQ24296 itself doesn't expose VBAT readback; this stub
     * placeholders 3700 mV until a real fuel gauge is wired. */
    if (mv_out) *mv_out = 3700;
    if (!s_initialized) return ESP_ERR_INVALID_STATE;
    return ESP_OK;
}

const char *phx_battery_vbus_str(phx_battery_vbus_t v) {
    switch (v) {
        case PHX_BATTERY_VBUS_NONE:     return "none";
        case PHX_BATTERY_VBUS_USB_HOST: return "usb_host";
        case PHX_BATTERY_VBUS_ADAPTER:  return "adapter";
        case PHX_BATTERY_VBUS_OTG:      return "otg";
        default:                        return "unknown";
    }
}

const char *phx_battery_charge_state_str(phx_battery_charge_state_t s) {
    switch (s) {
        case PHX_BATTERY_CHG_NOT_CHARGING: return "not_charging";
        case PHX_BATTERY_CHG_PRE_CHARGE:   return "pre_charge";
        case PHX_BATTERY_CHG_FAST_CHARGE:  return "fast_charge";
        case PHX_BATTERY_CHG_DONE:         return "done";
        default:                           return "unknown";
    }
}
