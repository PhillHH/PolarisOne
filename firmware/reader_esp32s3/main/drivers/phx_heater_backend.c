/*
 * Polaris One — heated-channel backend abstraction (clean-room, C-145).
 * See phx_heater_backend.h. No ESP-IDF headers here: the real LEDC/ADC driver
 * registers a backend via phx_heater_backend_set() at boot (gated by
 * PHX_BOARD_HAS_THERMAL_CHAMBER); host tests register a simulated one.
 */

#include "phx_heater_backend.h"

#include <stddef.h>

static phx_heater_backend_t s_backend;   /* zero-initialised: read/apply NULL */
static bool                 s_have;

void phx_heater_backend_set(const phx_heater_backend_t *backend) {
    if (backend && backend->read) {
        s_backend = *backend;
        s_have = true;
    } else {
        s_backend.read = NULL;
        s_backend.apply = NULL;
        s_backend.user = NULL;
        s_have = false;
    }
}

bool phx_heater_backend_available(void) {
    return s_have && s_backend.read != NULL;
}

bool phx_heater_backend_init(void) {
    /* Scaffold: NO hardware setup here. When PHX_BOARD_HAS_THERMAL_CHAMBER is
     * set and the PCB pins are final, a board init can install the real
     * LEDC-PWM + ADC backend via phx_heater_backend_set(). Until then this is a
     * no-op and the seam stays fail-closed (unavailable). */
    return phx_heater_backend_available();
}

void phx_heater_backend_read(float *chamber_c, bool *chamber_ok,
                             float *safety_c, bool *safety_ok) {
    /* fail-closed defaults */
    if (chamber_c) *chamber_c = 0.0f;
    if (safety_c)  *safety_c = 0.0f;
    if (chamber_ok) *chamber_ok = false;
    if (safety_ok)  *safety_ok = false;

    if (!phx_heater_backend_available()) return;

    float c = 0.0f, s = 0.0f;
    bool cok = false, sok = false;
    (void)s_backend.read(&c, &cok, &s, &sok, s_backend.user);
    if (chamber_c) *chamber_c = c;
    if (safety_c)  *safety_c = s;
    if (chamber_ok) *chamber_ok = cok;
    if (safety_ok)  *safety_ok = sok;
}

void phx_heater_backend_apply(uint8_t duty_pct) {
    if (duty_pct > 100) duty_pct = 100;
    if (s_have && s_backend.apply) {
        s_backend.apply(duty_pct, s_backend.user);
    }
    /* no backend -> no-op: the heater can never turn on */
}

void phx_heater_backend_shutdown(void) {
    phx_heater_backend_apply(0);
}
