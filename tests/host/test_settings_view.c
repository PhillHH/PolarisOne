#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "phx_settings_view.h"

static void expect(int condition, const char *message) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", message);
        exit(1);
    }
}

int main(void) {
    phx_settings_view_t view;
    phx_settings_view_init(&view);
    expect(!view.visible, "initially hidden");
    expect(strcmp(view.locale, "en") == 0, "default locale");
    expect(view.sound_enabled, "default sound on");
    expect(view.display_brightness == 80, "default brightness");

    const char *line =
        "{\"op\":\"settings_snapshot\",\"locale\":\"de-DE\","
        "\"timezone\":\"Europe/Berlin\",\"dateFormat\":\"dd.MM.yyyy\","
        "\"timeFormat\":\"24h\",\"numberFormat\":\"comma\","
        "\"units\":\"metric\",\"employeeName\":\"Adriano\","
        "\"qcDate\":\"2026-05-29\",\"qcValidUntil\":\"2027-05-29\","
        "\"qcStatus\":\"valid\",\"wifiEnabled\":true,"
        "\"soundEnabled\":false,\"displayBrightness\":120}";
    expect(phx_settings_view_apply_reader_line(&view, line), "snapshot applied");
    expect(view.visible, "visible after snapshot");
    expect(strcmp(view.locale, "de-DE") == 0, "locale parsed");
    expect(strcmp(view.timezone, "Europe/Berlin") == 0, "timezone parsed");
    expect(strcmp(view.number_format, "comma") == 0, "number format parsed");
    expect(strcmp(view.employee_name, "Adriano") == 0, "employee parsed");
    expect(view.wifi_enabled, "wifi parsed");
    expect(!view.sound_enabled, "sound parsed");
    expect(view.display_brightness == 100, "brightness clamped");
    expect(strcmp(view.qc_date, "2026-05-29") == 0, "qc date parsed");
    expect(strcmp(view.qc_valid_until, "2027-05-29") == 0, "qc valid-until parsed (C-142)");
    expect(strcmp(view.qc_status, "valid") == 0, "qc status parsed (C-142)");

    phx_settings_view_clear(&view);
    expect(!view.visible, "clear hides view");
    expect(!phx_settings_view_apply_reader_line(&view, "{\"op\":\"status\"}"),
           "unrelated line ignored");

    puts("settings view tests passed");
    return 0;
}
