#pragma once

/*
 * Polaris One — heated-channel backend abstraction (clean-room, C-145).
 *
 * Hardware-independent seam between phx_thermal_runtime / phx_thermal_chamber
 * and the physical heater + two NTC temperature sensors (heated chamber and
 * battery/electronics safety zone). A backend is INJECTED:
 *   - the real ESP-IDF LEDC-PWM + ADC driver registers one at boot, gated by
 *     PHX_BOARD_HAS_THERMAL_CHAMBER (the final PWM GPIO / ADC channels are set
 *     by the PCB designer in phx_board_config.h — not hard-coded here);
 *   - host tests register a simulated backend.
 *
 * This file pulls in NO ESP-IDF headers, so host and IDF builds stay green.
 * With no backend registered the seam is fail-closed: both sensors read
 * invalid and apply() is a no-op (the heater never turns on). No real ADC
 * calibration is claimed; the default install is a documented TODO.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    /* Fill chamber/safety temps (deg C) + validity. Return value is advisory
     * (false signals a hard backend fault); the runtime treats !*_ok as a
     * sensor fault regardless. */
    bool (*read)(float *chamber_c, bool *chamber_ok,
                 float *safety_c, bool *safety_ok, void *user);
    /* Drive the heater at `duty_pct` (already clamped 0..100). */
    void (*apply)(uint8_t duty_pct, void *user);
    void *user;
} phx_heater_backend_t;

/* Register/replace the backend; pass NULL to clear it (-> unavailable). */
void phx_heater_backend_set(const phx_heater_backend_t *backend);

/* True only when a backend with a read() function is registered. */
bool phx_heater_backend_available(void);

/* Optional init hook; returns availability. The scaffold performs NO hardware
 * setup (the real LEDC/ADC install is a TODO gated by the board feature flag);
 * it exists so reader_main can call it uniformly. */
bool phx_heater_backend_init(void);

/* Read both sensors. With no backend: both invalid (ok=false), temps 0. */
void phx_heater_backend_read(float *chamber_c, bool *chamber_ok,
                             float *safety_c, bool *safety_ok);

/* Apply PWM duty (clamped to 0..100). With no backend: no-op (heater off). */
void phx_heater_backend_apply(uint8_t duty_pct);

/* Force the heater off (duty 0). Safe to call when no backend is present. */
void phx_heater_backend_shutdown(void);

#ifdef __cplusplus
}
#endif
