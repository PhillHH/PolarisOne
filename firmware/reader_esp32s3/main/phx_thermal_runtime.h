#pragma once

/*
 * Polaris One — heated-channel runtime manager (clean-room, C-145).
 *
 * Wraps the pure phx_thermal_chamber controller (C-144) with the injectable
 * phx_heater_backend (sensors + PWM) into a runtime the reader can tick and
 * drive over host/envelope commands. Safety posture (fail-closed):
 *   - heater is OFF by default; enable() only succeeds when a backend is
 *     available (board feature flag + registered driver);
 *   - every tick re-reads both NTCs and lets the controller decide duty; a
 *     missing/over-temp sensor forces duty 0 + FAULT (controller policy);
 *   - disable() and shutdown force duty 0 immediately.
 *
 * Pure/host-testable: with a simulated backend the whole state machine runs on
 * the host. No patient data, no measurement interpretation — environmental
 * control only.
 */

#include <stdbool.h>
#include <stdint.h>

#include "phx_thermal_chamber.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool                     enabled;            /* operator/runtime enable */
    bool                     feature_available;  /* board feature flag + backend present */
    phx_thermal_controller_t ctl;
    /* last-cycle snapshot for status/JSON */
    float                    chamber_temp_c;
    float                    safety_temp_c;
    bool                     chamber_ok;
    bool                     safety_ok;
    phx_thermal_output_t     last;
} phx_thermal_runtime_t;

/* Initialise: heater disabled, default controller config; queries the heater
 * backend for availability. Always safe to call. */
void phx_thermal_runtime_init(phx_thermal_runtime_t *rt);

/* Enable heating. Returns false (and stays disabled) when no backend is
 * available — heating can never be turned on without real hardware. */
bool phx_thermal_runtime_enable(phx_thermal_runtime_t *rt);

/* Disable heating and force the heater off immediately. */
void phx_thermal_runtime_disable(phx_thermal_runtime_t *rt);

/* Clear a latched fault (operator/service action). */
void phx_thermal_runtime_clear_fault(phx_thermal_runtime_t *rt);

/* Set the chamber target temperature (clamped to (0, chamber_max_c]). */
void phx_thermal_runtime_set_target(phx_thermal_runtime_t *rt, float target_c);

/* One control cycle: read sensors, run the controller, apply the resulting
 * PWM duty (0 when disabled/unavailable/fault). Returns the controller output. */
phx_thermal_output_t phx_thermal_runtime_tick(phx_thermal_runtime_t *rt,
                                              uint32_t now_ms,
                                              bool measurement_active);

/* JSON status — NO patient data. Returns bytes written or -1. */
int phx_thermal_runtime_to_json(const phx_thermal_runtime_t *rt, char *buf, int cap);

#ifdef __cplusplus
}
#endif
