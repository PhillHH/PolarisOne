#pragma once

/*
 * Polaris One — incubation timer (clean-room).
 *
 * A lateral-flow / immunoassay test must be read after a defined
 * incubation time. This is a deterministic countdown that the operator
 * starts when the sample is applied; it fires exactly once when the
 * incubation interval elapses (cue to read the strip). The duration comes
 * from the assay's `typical_incubation_seconds` and may be overridden per
 * cartridge lot / calibration. The whole timer can be DISABLED so the
 * operator can run without it.
 *
 * Pure logic driven by a millisecond clock (no RTOS, no esp-idf symbols),
 * so it is fully host-testable. It is a workflow aid — non-diagnostic, it
 * does not touch the result — so it has no bearing on IVDR Class A
 * (Ground Rule 7).
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PHX_TIMER_DISABLED = 0,  /* master switch off — will not run or fire */
    PHX_TIMER_IDLE,          /* enabled, not started */
    PHX_TIMER_RUNNING,       /* counting down */
    PHX_TIMER_FIRED,         /* incubation elapsed (cue to read) */
} phx_timer_state_t;

typedef struct {
    bool              enabled;       /* master enable */
    uint32_t          duration_ms;   /* incubation interval */
    uint32_t          start_ms;      /* tick when started */
    phx_timer_state_t state;
    bool              fired_latched;  /* set on RUNNING->FIRED, until acked */
} phx_timer_t;

/* Initialise. `enabled` false starts in DISABLED. */
void phx_timer_init(phx_timer_t *t, bool enabled);

/* Master on/off. Turning off stops any countdown; turning on returns to
 * IDLE. This is the "switch the timer off" capability. */
void phx_timer_set_enabled(phx_timer_t *t, bool enabled);

/* Set the incubation duration from an assay/cartridge incubation time in
 * seconds (per test / per calibration). */
void phx_timer_configure(phx_timer_t *t, uint32_t incubation_seconds);

/* Start the countdown at `now_ms`. Returns false if disabled or the
 * duration is zero. */
bool phx_timer_start(phx_timer_t *t, uint32_t now_ms);

/* Stop / reset to IDLE (or DISABLED if the master switch is off). */
void phx_timer_stop(phx_timer_t *t);

/* Advance the timer. Returns true EXACTLY ONCE, on the tick that crosses
 * from RUNNING to FIRED (so the caller can raise a single cue). */
bool phx_timer_tick(phx_timer_t *t, uint32_t now_ms);

uint32_t phx_timer_remaining_ms(const phx_timer_t *t, uint32_t now_ms);
uint32_t phx_timer_elapsed_ms(const phx_timer_t *t, uint32_t now_ms);
phx_timer_state_t phx_timer_state(const phx_timer_t *t);

/* Clear the latched FIRED flag once the cue has been handled. Returns true
 * if a fired event was pending. */
bool phx_timer_ack_fired(phx_timer_t *t);

const char *phx_timer_state_str(phx_timer_state_t s);

#ifdef __cplusplus
}
#endif
