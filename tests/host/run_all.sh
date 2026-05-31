#!/usr/bin/env bash
#
# Polaris One — host test runner (single source of truth).
#
# Compiles and runs every pure-logic host test suite under tests/host/.
# The CI workflow calls this script, so local runs and CI never drift.
#
# Usage:   bash tests/host/run_all.sh
# Exit:    0 if all suites pass, 1 otherwise.
# Env:     CC (default: cc) — compiler to use (cc == clang on macOS, gcc on Linux).
#
set -u

# Resolve repo root from this script's location (tests/host/ -> repo root).
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
cd "$ROOT"

CC="${CC:-cc}"
CFLAGS="-Wall -Wextra -std=c11"
RM="firmware/reader_esp32s3/main"
DM="firmware/display_esp32s3/main"
SP="firmware/shared_protocol"
H="tests/host"

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

PASS=0
FAIL=0
FAILED_NAMES=""

# run_c <name> <compile-args...>
# Compiles <name> from the given args, then runs it. Captures all output;
# prints it only on failure.
run_c() {
    local name="$1"; shift
    local log="$TMP/$name.log"
    if $CC $CFLAGS "$@" -o "$TMP/$name" >"$log" 2>&1 && "$TMP/$name" >>"$log" 2>&1; then
        printf '  \033[32mPASS\033[0m  %s\n' "$name"
        PASS=$((PASS + 1))
    else
        printf '  \033[31mFAIL\033[0m  %s\n' "$name"
        sed 's/^/        /' "$log"
        FAIL=$((FAIL + 1))
        FAILED_NAMES="$FAILED_NAMES $name"
    fi
}

echo "Polaris One host test suites ($CC):"

# ---- shared protocol ----
run_c protocol_codecs -I"$SP" -I"$RM/metadata" \
    "$H/test_protocol_codecs.c" \
    "$SP/phoenix_envelope.c" \
    "$SP/phoenix_error_compat.c" \
    "$RM/metadata/phx_cartridge_metadata.c"

run_c identity -I"$RM/metadata" \
    "$H/test_identity.c" \
    "$RM/metadata/phx_identity.c" \
    "$RM/metadata/phx_cartridge_metadata.c"

run_c barcode_scan -I"$RM/metadata" \
    "$H/test_barcode_scan.c" \
    "$RM/metadata/phx_barcode_scan.c" \
    "$RM/metadata/phx_identity.c" \
    "$RM/metadata/phx_cartridge_metadata.c"

run_c barcode_decode -I"$RM/metadata" \
    "$H/test_barcode_decode.c" \
    "$RM/metadata/phx_barcode_decode.c" \
    "$RM/metadata/phx_barcode_scan.c" \
    "$RM/metadata/phx_identity.c" \
    "$RM/metadata/phx_cartridge_metadata.c"

run_c metadata_cache -I"$RM/metadata" -I"$RM/store" -I"$H" \
    "$H/test_metadata_cache.c" \
    "$RM/store/phx_metadata_cache_store.c" \
    "$RM/metadata/phx_metadata_cache.c" \
    "$RM/metadata/phx_identity.c" \
    "$RM/metadata/phx_cartridge_metadata.c"

run_c cartridge_onboarding -I"$RM/metadata" \
    "$H/test_cartridge_onboarding.c" \
    "$RM/metadata/phx_cartridge_onboarding.c" \
    "$RM/metadata/phx_metadata_cache.c" \
    "$RM/metadata/phx_identity.c" \
    "$RM/metadata/phx_cartridge_metadata.c"

# ---- measurement & quantification ----
run_c concentration -I"$RM" -I"$RM/measurement" \
    "$H/test_concentration.c" \
    "$RM/measurement/phx_concentration.c" \
    "$RM/measurement/phx_cal_correct.c" -lm

run_c assay_catalog -I"$RM" -I"$RM/measurement" \
    "$H/test_assay_catalog.c" \
    "$RM/measurement/phx_assay_catalog.c" \
    "$RM/measurement/phx_concentration.c" \
    "$RM/measurement/phx_cal_correct.c" -lm

run_c linear_quant -I"$RM/measurement" \
    "$H/test_linear_quant.c" \
    "$RM/measurement/phx_linear_quant.c" -lm

run_c cal_correct -I"$RM/measurement" \
    "$H/test_cal_correct.c" \
    "$RM/measurement/phx_cal_correct.c" -lm

run_c deconv -I"$RM/measurement" \
    "$H/test_deconv.c" \
    "$RM/measurement/phx_deconv.c" -lm

run_c signal_filters -I"$RM/measurement" \
    "$H/test_signal_filters.c" \
    "$RM/measurement/phx_signal_filters.c" -lm

run_c image_quality -I"$RM/measurement" -I"$RM" \
    "$H/test_image_quality.c" \
    "$RM/measurement/phx_image_quality.c" -lm

run_c qc -I"$RM/measurement" -I"$RM" \
    "$H/test_qc.c" \
    "$RM/measurement/phx_qc.c" -lm

run_c interpret -I"$RM/measurement" \
    "$H/test_interpret.c" \
    "$RM/measurement/phx_interpret.c" -lm

run_c temp_comp -I"$RM/measurement" \
    "$H/test_temp_comp.c" \
    "$RM/measurement/phx_temp_comp.c" -lm

run_c result_order -I"$RM/measurement" \
    "$H/test_result_order.c" \
    "$RM/measurement/phx_result_order.c"

run_c led -I"$RM/drivers" \
    "$H/test_led.c" \
    "$RM/drivers/phx_led.c" -lm

run_c acquire -I"$RM/measurement" \
    "$H/test_acquire.c" \
    "$RM/measurement/phx_acquire.c" -lm

run_c lens -I"$RM/measurement" -I"$RM" \
    "$H/test_lens.c" \
    "$RM/measurement/phx_lens.c" -lm

run_c roi_detect -I"$RM/measurement" -I"$RM" \
    "$H/test_roi_detect.c" \
    "$RM/measurement/phx_roi_detect.c" \
    "$RM/measurement/phx_lens.c" -lm

run_c color_chart -I"$RM/measurement" -I"$RM" -I"$H" \
    "$H/test_color_chart.c" \
    "$RM/measurement/phx_color_chart.c" -lm

run_c measurement_multipeak -I"$RM" -I"$RM/measurement" \
    "$H/test_measurement_multipeak.c" \
    "$RM/measurement/phx_measurement.c" \
    "$RM/measurement/phx_deconv.c" -lm

run_c measurement_derivative -I"$RM" -I"$RM/measurement" \
    "$H/test_measurement_derivative.c" \
    "$RM/measurement/phx_measurement.c" \
    "$RM/measurement/phx_deconv.c" -lm

run_c measurement_extensions -I"$RM" -I"$RM/measurement" -I"$H" \
    "$H/test_measurement_extensions.c" \
    "$RM/measurement/phx_kinetic.c" \
    "$RM/measurement/phx_trf.c" \
    "$RM/measurement/phx_dry_chem.c" \
    "$RM/measurement/phx_microarray.c" \
    "$RM/measurement/phx_concentration.c" \
    "$RM/measurement/phx_cal_correct.c" -lm

# ---- power / workflow ----
run_c selftest -I"$RM" \
    "$H/test_selftest.c" \
    "$RM/phx_selftest.c"

run_c factory_qc -I"$RM" -I"$RM/metadata" \
    "$H/test_factory_qc.c" \
    "$RM/phx_factory_qc.c" \
    "$RM/metadata/phx_identity.c" \
    "$RM/metadata/phx_cartridge_metadata.c"

run_c qc_validity -I"$RM" \
    "$H/test_qc_validity.c" \
    "$RM/phx_qc_validity.c"

run_c thermal_chamber -I"$RM" \
    "$H/test_thermal_chamber.c" \
    "$RM/phx_thermal_chamber.c" -lm

run_c thermal_runtime -I"$RM" -I"$RM/drivers" \
    "$H/test_thermal_runtime.c" \
    "$RM/phx_thermal_runtime.c" \
    "$RM/phx_thermal_chamber.c" \
    "$RM/drivers/phx_heater_backend.c" -lm

run_c power -I"$RM" \
    "$H/test_power.c" \
    "$RM/phx_power.c" -lm

run_c timer -I"$RM" \
    "$H/test_timer.c" \
    "$RM/phx_timer.c" -lm

run_c run_context -I"$RM" \
    "$H/test_run_context.c" \
    "$RM/phx_run_context.c" -lm

# ---- OTA / stores / security ----
run_c ota -I"$RM/ota" \
    "$H/test_ota.c" \
    "$RM/ota/phx_ota.c"

run_c ota_state -I"$RM/ota" \
    "$H/test_ota_state.c" \
    "$RM/ota/phx_ota.c"

run_c stores_and_sig -I"$RM/store" -I"$RM/ota" -I"$RM" -I"$H" \
    "$H/test_stores_and_sig.c" \
    "$RM/store/phx_calibration_store.c" \
    "$RM/ota/phx_sig_verify.c"

run_c results_store -I"$RM/store" -I"$RM" \
    "$H/test_results_store.c" \
    "$RM/store/phx_results_store.c" -lm

run_c bulk_store -I"$RM/store" \
    "$H/test_bulk_store.c" \
    "$RM/store/phx_bulk_store.c"

# ---- display UI ----
run_c circular_menu -I"$DM/ui" \
    "$H/test_circular_menu.c" \
    "$DM/ui/phx_circular_menu.c" -lm

run_c a11y -I"$DM/ui" \
    "$H/test_a11y.c" \
    "$DM/ui/phx_a11y.c"

run_c run_workflow -I"$DM/ui" -I"$SP" \
    "$H/test_run_workflow.c" \
    "$DM/ui/phx_run_workflow.c"

run_c i18n -I"$DM/ui" -I"$SP" \
    "$H/test_i18n.c" \
    "$DM/ui/phx_i18n.c"

run_c results_view -I"$DM/ui" -I"$SP" \
    "$H/test_results_view.c" \
    "$DM/ui/phx_results_view.c"

run_c settings_view -I"$DM/ui" -I"$SP" \
    "$H/test_settings_view.c" \
    "$DM/ui/phx_settings_view.c"

# ---- python host tools (best-effort; SKIP if interpreter/deps missing) ----
if command -v python3 >/dev/null 2>&1; then
    pylog="$TMP/ota_tool.log"
    if python3 "$H/test_ota_tool.py" >"$pylog" 2>&1; then
        printf '  \033[32mPASS\033[0m  ota_tool.py\n'
        PASS=$((PASS + 1))
    else
        # Distinguish a real failure from a missing-dependency skip.
        if grep -qiE "ModuleNotFoundError|No module named|cryptography" "$pylog"; then
            printf '  \033[33mSKIP\033[0m  ota_tool.py (missing python deps)\n'
        else
            printf '  \033[31mFAIL\033[0m  ota_tool.py\n'
            sed 's/^/        /' "$pylog"
            FAIL=$((FAIL + 1))
            FAILED_NAMES="$FAILED_NAMES ota_tool.py"
        fi
    fi

    pylog="$TMP/lims_export.log"
    if python3 "$H/test_lims_export.py" >"$pylog" 2>&1; then
        printf '  \033[32mPASS\033[0m  lims_export.py\n'
        PASS=$((PASS + 1))
    else
        printf '  \033[31mFAIL\033[0m  lims_export.py\n'
        sed 's/^/        /' "$pylog"
        FAIL=$((FAIL + 1))
        FAILED_NAMES="$FAILED_NAMES lims_export.py"
    fi

    pylog="$TMP/metadata_resolver.log"
    if python3 "$H/test_metadata_resolver.py" >"$pylog" 2>&1; then
        printf '  \033[32mPASS\033[0m  metadata_resolver.py\n'
        PASS=$((PASS + 1))
    else
        printf '  \033[31mFAIL\033[0m  metadata_resolver.py\n'
        sed 's/^/        /' "$pylog"
        FAIL=$((FAIL + 1))
        FAILED_NAMES="$FAILED_NAMES metadata_resolver.py"
    fi

    pylog="$TMP/studio_export.log"
    if python3 "$H/test_studio_export.py" >"$pylog" 2>&1; then
        printf '  \033[32mPASS\033[0m  studio_export.py\n'
        PASS=$((PASS + 1))
    else
        printf '  \033[31mFAIL\033[0m  studio_export.py\n'
        sed 's/^/        /' "$pylog"
        FAIL=$((FAIL + 1))
        FAILED_NAMES="$FAILED_NAMES studio_export.py"
    fi

    pylog="$TMP/onboarding_smoke.log"
    if python3 "$H/test_onboarding_smoke.py" >"$pylog" 2>&1; then
        printf '  \033[32mPASS\033[0m  onboarding_smoke.py\n'
        PASS=$((PASS + 1))
    else
        printf '  \033[31mFAIL\033[0m  onboarding_smoke.py\n'
        sed 's/^/        /' "$pylog"
        FAIL=$((FAIL + 1))
        FAILED_NAMES="$FAILED_NAMES onboarding_smoke.py"
    fi

    # report tool self-skips (exit 0) if reportlab is absent
    pylog="$TMP/report_tool.log"
    if python3 "$H/test_report_tool.py" >"$pylog" 2>&1; then
        if grep -qi "SKIP" "$pylog"; then
            printf '  \033[33mSKIP\033[0m  report_tool.py (reportlab not installed)\n'
        else
            printf '  \033[32mPASS\033[0m  report_tool.py\n'
            PASS=$((PASS + 1))
        fi
    else
        printf '  \033[31mFAIL\033[0m  report_tool.py\n'
        sed 's/^/        /' "$pylog"
        FAIL=$((FAIL + 1))
        FAILED_NAMES="$FAILED_NAMES report_tool.py"
    fi

    pylog="$TMP/phoenix_host_cli.log"
    if python3 "$H/test_phoenix_host_cli.py" >"$pylog" 2>&1; then
        printf '  \033[32mPASS\033[0m  phoenix_host_cli.py\n'
        PASS=$((PASS + 1))
    else
        printf '  \033[31mFAIL\033[0m  phoenix_host_cli.py\n'
        sed 's/^/        /' "$pylog"
        FAIL=$((FAIL + 1))
        FAILED_NAMES="$FAILED_NAMES phoenix_host_cli.py"
    fi

    pylog="$TMP/hardware_bringup.log"
    if python3 "$H/test_hardware_bringup.py" >"$pylog" 2>&1; then
        printf '  \033[32mPASS\033[0m  hardware_bringup.py\n'
        PASS=$((PASS + 1))
    else
        printf '  \033[31mFAIL\033[0m  hardware_bringup.py\n'
        sed 's/^/        /' "$pylog"
        FAIL=$((FAIL + 1))
        FAILED_NAMES="$FAILED_NAMES hardware_bringup.py"
    fi
else
    printf '  \033[33mSKIP\033[0m  ota_tool.py (no python3)\n'
    printf '  \033[33mSKIP\033[0m  lims_export.py (no python3)\n'
    printf '  \033[33mSKIP\033[0m  metadata_resolver.py (no python3)\n'
    printf '  \033[33mSKIP\033[0m  studio_export.py (no python3)\n'
    printf '  \033[33mSKIP\033[0m  onboarding_smoke.py (no python3)\n'
    printf '  \033[33mSKIP\033[0m  report_tool.py (no python3)\n'
    printf '  \033[33mSKIP\033[0m  phoenix_host_cli.py (no python3)\n'
    printf '  \033[33mSKIP\033[0m  hardware_bringup.py (no python3)\n'
fi

echo ""
echo "Summary: $PASS passed, $FAIL failed."
if [ "$FAIL" -ne 0 ]; then
    echo "Failed:$FAILED_NAMES"
    exit 1
fi
echo "All host test suites passed."
