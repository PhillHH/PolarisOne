#!/usr/bin/env python3
"""Dry-run tests for the Phoenix serial bring-up CLI."""

import json
import subprocess
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
CLI = ROOT / "host_tools" / "phoenix_host.py"


def run_cli(*args: str, ok: bool = True) -> subprocess.CompletedProcess[str]:
    proc = subprocess.run(
        [sys.executable, str(CLI), *args],
        cwd=ROOT,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    if ok and proc.returncode != 0:
        raise AssertionError(f"CLI failed: {proc.stderr}")
    if not ok and proc.returncode == 0:
        raise AssertionError("CLI unexpectedly succeeded")
    return proc


def expect(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def test_run_context_set() -> None:
    proc = run_cli(
        "--dry-run",
        "--req-id",
        "test-1",
        "run-context-set",
        "--patient-number",
        "PT-001",
        "--sex",
        "f",
        "--age",
        "42",
    )
    wire = json.loads(proc.stdout)
    expect(wire["reqId"] == "test-1", "req id preserved")
    expect(wire["method"] == "phx_run_context_set", "method mapped")
    expect(wire["params"]["patientNumber"] == "PT-001", "patient number mapped")
    expect(wire["params"]["sex"] == "F", "sex normalized")
    expect(wire["params"]["age"] == 42, "age mapped")


def test_timer_start() -> None:
    proc = run_cli(
        "--dry-run",
        "--req-id",
        "timer-1",
        "timer-start",
        "--incubation-seconds",
        "900",
    )
    wire = json.loads(proc.stdout)
    expect(wire["method"] == "phx_incubation_timer_start", "timer method mapped")
    expect(wire["params"]["incubationSeconds"] == 900, "timer seconds mapped")


def test_low_level_display_timer() -> None:
    proc = run_cli("--dry-run", "display-ui-timer-status")
    expect(proc.stdout.strip() == "DISPLAY_UI_TIMER_STATUS", "low-level timer status")

    proc = run_cli("--dry-run", "display-ui-results")
    expect(proc.stdout.strip() == "DISPLAY_UI_RESULTS", "low-level results view")


def test_system_health() -> None:
    proc = run_cli("--dry-run", "health")
    expect(proc.stdout.strip() == "HEALTH", "low-level health command")

    proc = run_cli("--dry-run", "--req-id", "health-1", "system-health")
    wire = json.loads(proc.stdout)
    expect(wire["reqId"] == "health-1", "health req id preserved")
    expect(wire["method"] == "phx_system_health_read", "health method mapped")
    expect(wire["params"] == {}, "health has empty params")


def test_results_list_and_get() -> None:
    proc = run_cli(
        "--dry-run",
        "--req-id",
        "results-1",
        "results-list",
        "--page",
        "1",
        "--page-size",
        "4",
    )
    wire = json.loads(proc.stdout)
    expect(wire["method"] == "phx_results_list", "results list method mapped")
    expect(wire["params"]["page"] == 1, "results page mapped")
    expect(wire["params"]["pageSize"] == 4, "results page size mapped")

    proc = run_cli("--dry-run", "results-get", "--record-id", "7")
    wire = json.loads(proc.stdout)
    expect(wire["method"] == "phx_results_get", "results get method mapped")
    expect(wire["params"]["recordId"] == 7, "record id mapped")


def test_metadata_cache_commands() -> None:
    proc = run_cli("--dry-run", "--req-id", "meta-1", "metadata-cache-status")
    wire = json.loads(proc.stdout)
    expect(wire["reqId"] == "meta-1", "metadata status req id preserved")
    expect(wire["method"] == "phx_metadata_cache_status", "metadata status mapped")
    expect(wire["params"] == {}, "metadata status has empty params")

    proc = run_cli(
        "--dry-run",
        "metadata-cache-lookup",
        "--params-json",
        '{"identityPayload":"role=cartridge;lot=LOT26A;ref=CRP001","testName":"CRP"}',
    )
    wire = json.loads(proc.stdout)
    expect(wire["method"] == "phx_metadata_cache_lookup", "metadata lookup mapped")
    expect(wire["params"]["testName"] == "CRP", "metadata lookup params passed")


def test_cartridge_preflight_command() -> None:
    proc = run_cli(
        "--dry-run",
        "--req-id",
        "preflight-1",
        "cartridge-preflight",
        "--params-json",
        '{"identityPayload":"role=cartridge;type=patient;lot=LOT26A;ref=CRP001","testName":"CRP","expected":"patient"}',
    )
    wire = json.loads(proc.stdout)
    expect(wire["reqId"] == "preflight-1", "preflight req id preserved")
    expect(wire["method"] == "phx_cartridge_preflight", "preflight mapped")
    expect(wire["params"]["expected"] == "patient", "preflight params passed")


def test_barcode_scan_parse_command() -> None:
    proc = run_cli(
        "--dry-run",
        "--req-id",
        "scan-1",
        "barcode-scan-parse",
        "--params-json",
        '{"payload":"role=cartridge;lot=LOT26A;ref=CRP001","symbology":"datamatrix","purpose":"cartridge","confidencePct":91}',
    )
    wire = json.loads(proc.stdout)
    expect(wire["reqId"] == "scan-1", "scan req id preserved")
    expect(wire["method"] == "phx_barcode_scan_parse", "scan parse mapped")
    expect(wire["params"]["confidencePct"] == 91, "scan confidence passed")


def test_barcode_decode_command() -> None:
    proc = run_cli(
        "--dry-run",
        "--req-id",
        "decode-1",
        "barcode-decode",
        "--params-json",
        '{"purpose":"cartridge","minConfidencePct":60,'
        '"payload":"(01)04251766300002(17)260529(10)LOT26A(21)SN-123",'
        '"symbology":"datamatrix","confidencePct":92,"source":"camera_roi"}',
    )
    wire = json.loads(proc.stdout)
    expect(wire["reqId"] == "decode-1", "decode req id preserved")
    expect(wire["method"] == "phx_barcode_decode", "barcode decode mapped")
    expect(wire["params"]["purpose"] == "cartridge", "decode purpose passed")
    expect(wire["params"]["minConfidencePct"] == 60, "decode min confidence passed")


def test_thermal_commands() -> None:
    # status: no params, method mapped, req id preserved
    proc = run_cli("--dry-run", "--req-id", "th-1", "thermal-status")
    wire = json.loads(proc.stdout)
    expect(wire["reqId"] == "th-1", "thermal status req id preserved")
    expect(wire["method"] == "phx_thermal_status", "thermal status mapped")
    expect(wire["params"] == {}, "thermal status has empty params")

    # enable with optional targetC
    proc = run_cli("--dry-run", "thermal-enable", "--target-c", "40")
    wire = json.loads(proc.stdout)
    expect(wire["method"] == "phx_thermal_enable", "thermal enable mapped")
    expect(wire["params"]["targetC"] == 40.0, "thermal enable targetC mapped")

    # enable without target omits targetC entirely (runtime keeps its default)
    proc = run_cli("--dry-run", "thermal-enable")
    wire = json.loads(proc.stdout)
    expect(wire["method"] == "phx_thermal_enable", "thermal enable (no target) mapped")
    expect("targetC" not in wire["params"], "no targetC key when --target-c omitted")

    # disable + clear-fault map cleanly with empty params
    proc = run_cli("--dry-run", "thermal-disable")
    wire = json.loads(proc.stdout)
    expect(wire["method"] == "phx_thermal_disable", "thermal disable mapped")
    expect(wire["params"] == {}, "thermal disable has empty params")

    proc = run_cli("--dry-run", "thermal-clear-fault")
    wire = json.loads(proc.stdout)
    expect(wire["method"] == "phx_thermal_clear_fault", "thermal clear-fault mapped")
    expect(wire["params"] == {}, "thermal clear-fault has empty params")

    # a non-positive target is rejected before any wire frame is built
    proc = run_cli("--dry-run", "thermal-enable", "--target-c", "-5", ok=False)
    expect("--target-c must be positive" in proc.stderr, "non-positive target rejected")


def test_invalid_age_rejected() -> None:
    proc = run_cli(
        "--dry-run",
        "run-context-set",
        "--patient-number",
        "PT-001",
        "--age",
        "200",
        ok=False,
    )
    expect("--age must be between 0 and 150" in proc.stderr, "invalid age error")


def main() -> int:
    test_run_context_set()
    test_timer_start()
    test_low_level_display_timer()
    test_system_health()
    test_results_list_and_get()
    test_metadata_cache_commands()
    test_cartridge_preflight_command()
    test_barcode_scan_parse_command()
    test_barcode_decode_command()
    test_thermal_commands()
    test_invalid_age_rejected()
    print("phoenix_host CLI tests passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
