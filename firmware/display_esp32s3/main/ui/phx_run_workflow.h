#pragma once

/*
 * Polaris One display-side run workflow.
 *
 * This is pure, host-testable glue between the touch/menu UI and the
 * reader MCU. It never persists patient/run context; it only formats
 * short UART JSON commands and keeps a transient countdown view model.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_DISPLAY_PATIENT_NUMBER_MAX 32

typedef struct {
    bool     context_present;
    char     patient_number[PHX_DISPLAY_PATIENT_NUMBER_MAX];
    char     sex;       /* U, M, F, O */
    uint16_t age_years;
    bool     age_set;

    bool     timer_visible;
    bool     timer_enabled;
    bool     timer_fired;
    bool     timer_running;
    uint32_t timer_duration_ms;
    uint32_t timer_remaining_ms;
} phx_run_workflow_t;

void phx_run_workflow_init(phx_run_workflow_t *wf);

bool phx_run_workflow_set_context(phx_run_workflow_t *wf,
                                  const char *patient_number,
                                  const char *sex,
                                  uint16_t age_years,
                                  bool age_set);
void phx_run_workflow_clear_context(phx_run_workflow_t *wf);

bool phx_run_workflow_build_context_set(const phx_run_workflow_t *wf,
                                        char *out,
                                        size_t out_cap);
bool phx_run_workflow_build_context_clear(char *out, size_t out_cap);

bool phx_run_workflow_build_timer_status(char *out, size_t out_cap);
bool phx_run_workflow_build_timer_start(uint32_t incubation_seconds,
                                        char *out,
                                        size_t out_cap);
bool phx_run_workflow_build_timer_stop(char *out, size_t out_cap);

bool phx_run_workflow_apply_reader_line(phx_run_workflow_t *wf,
                                        const char *line);

#ifdef __cplusplus
}
#endif
