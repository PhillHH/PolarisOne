#pragma once

/*
 * Polaris One heated cartridge chamber policy (clean-room, C-144).
 *
 * This is a pure, host-testable controller for a future heated adapter /
 * measurement channel. It does not drive GPIO or ADC directly. Runtime code
 * feeds two temperature readings (heated chamber + electronics/battery zone)
 * and applies the returned PWM duty to a MOSFET/PTC/heater backend.
 *
 * Safety intent:
 *   - only heat the cartridge/adapter channel, never the whole device interior
 *   - fail closed on missing sensors, overheated chamber, overheated electronics
 *   - require a stable dwell at target temperature before reporting READY
 *   - keep diagnostic math separate; this is environmental control only
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PHX_THERMAL_DISABLED = 0,
    PHX_THERMAL_PREHEAT,
    PHX_THERMAL_STABILIZING,
    PHX_THERMAL_READY,
    PHX_THERMAL_HOLDING,
    PHX_THERMAL_FAULT,
} phx_thermal_state_t;

typedef enum {
    PHX_THERMAL_FAULT_NONE = 0,
    PHX_THERMAL_FAULT_CHAMBER_SENSOR,
    PHX_THERMAL_FAULT_SAFETY_SENSOR,
    PHX_THERMAL_FAULT_CHAMBER_OVERTEMP,
    PHX_THERMAL_FAULT_SAFETY_OVERTEMP,
    PHX_THERMAL_FAULT_PREHEAT_TIMEOUT,
} phx_thermal_fault_t;

typedef struct {
    float    target_c;             /* default 40.0 C */
    float    ready_tolerance_c;    /* +/- window for READY */
    float    chamber_max_c;        /* hard cutoff near heater */
    float    safety_max_c;         /* hard cutoff near battery/electronics */
    float    proportional_gain;    /* duty percent per degree C below target */
    uint8_t  max_duty_pct;         /* clamps heater output */
    uint32_t stable_required_ms;   /* dwell time inside ready window */
    uint32_t preheat_timeout_ms;   /* fault if target not reached in time */
} phx_thermal_config_t;

typedef struct {
    uint32_t now_ms;
    bool     enabled;
    bool     measurement_active;
    bool     chamber_sensor_valid;
    bool     safety_sensor_valid;
    float    chamber_temp_c;
    float    safety_temp_c;
} phx_thermal_input_t;

typedef struct {
    phx_thermal_state_t state;
    phx_thermal_fault_t fault;
    uint8_t             duty_pct;
    bool                ready;
    bool                heater_allowed;
} phx_thermal_output_t;

typedef struct {
    phx_thermal_config_t cfg;
    phx_thermal_output_t out;
    uint32_t             preheat_started_ms;
    uint32_t             stable_started_ms;
    bool                 preheat_started;
    bool                 stable_started;
} phx_thermal_controller_t;

phx_thermal_config_t phx_thermal_config_default(void);

void phx_thermal_init(phx_thermal_controller_t *ctl,
                      const phx_thermal_config_t *cfg);

phx_thermal_output_t phx_thermal_update(phx_thermal_controller_t *ctl,
                                        const phx_thermal_input_t *in);

void phx_thermal_clear_fault(phx_thermal_controller_t *ctl);

const char *phx_thermal_state_str(phx_thermal_state_t state);
const char *phx_thermal_fault_str(phx_thermal_fault_t fault);

#ifdef __cplusplus
}
#endif
