#pragma once

/*
 * Phoenix battery / charger driver — clean-room skeleton for the
 * TI BQ24296 / BQ24297 family. Register map and bit definitions from
 * the public TI BQ24296M datasheet (rev SLUSBP4F, 2017-04). No vendor
 * register lists from the original firmware were carried over.
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_BATTERY_I2C_ADDR_BQ24296   0x6B

typedef struct {
    int      i2c_port;
    int      sda_gpio;
    int      scl_gpio;
    uint32_t freq_hz;            /* 100_000 typical, 400_000 supported */
    int      int_gpio;           /* /INT, -1 if not wired */
    int      otg_gpio;           /* OTG enable, -1 if not used */
    uint16_t charge_current_ma;  /* target fast-charge current */
    uint16_t charge_voltage_mv;  /* battery full voltage, typ 4200 */
    uint16_t input_current_ma;   /* USB current limit */
} phx_battery_config_t;

typedef enum {
    PHX_BATTERY_VBUS_UNKNOWN = 0,
    PHX_BATTERY_VBUS_NONE,
    PHX_BATTERY_VBUS_USB_HOST,
    PHX_BATTERY_VBUS_ADAPTER,
    PHX_BATTERY_VBUS_OTG,
} phx_battery_vbus_t;

typedef enum {
    PHX_BATTERY_CHG_NOT_CHARGING = 0,
    PHX_BATTERY_CHG_PRE_CHARGE,
    PHX_BATTERY_CHG_FAST_CHARGE,
    PHX_BATTERY_CHG_DONE,
} phx_battery_charge_state_t;

typedef struct {
    phx_battery_vbus_t          vbus;
    phx_battery_charge_state_t  charge_state;
    bool                        dpm_active;        /* input current limited */
    bool                        power_good;
    bool                        thermal_regulating;
    bool                        watchdog_fault;
    bool                        boost_fault;
    bool                        battery_fault;
    bool                        ntc_warm;
    bool                        ntc_cool;
    bool                        ntc_hot;
    bool                        ntc_cold;
    uint8_t                     raw_status;        /* REG08 */
    uint8_t                     raw_fault;         /* REG09 */
} phx_battery_status_t;

esp_err_t phx_battery_init(const phx_battery_config_t *cfg);
esp_err_t phx_battery_deinit(void);

esp_err_t phx_battery_probe(uint8_t *part_revision_out);

esp_err_t phx_battery_read_status(phx_battery_status_t *status_out);
esp_err_t phx_battery_set_charge_current_ma(uint16_t ma);
esp_err_t phx_battery_set_charge_voltage_mv(uint16_t mv);
esp_err_t phx_battery_set_input_current_ma(uint16_t ma);
esp_err_t phx_battery_enable_charging(bool enable);
esp_err_t phx_battery_enable_otg(bool enable);
esp_err_t phx_battery_reset_watchdog(void);

/* Estimate battery voltage from the BQ's host-read register; the real
 * voltage comes from a separate fuel gauge if installed. Returns mV. */
esp_err_t phx_battery_read_voltage_mv_estimate(uint16_t *mv_out);

const char *phx_battery_vbus_str(phx_battery_vbus_t v);
const char *phx_battery_charge_state_str(phx_battery_charge_state_t s);

#ifdef __cplusplus
}
#endif
