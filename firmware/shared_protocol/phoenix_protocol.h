#pragma once

#define PHX_PROTO_VERSION "0.3.0"

/*
 * Phoenix protocol constants.
 *
 * Two namespaces live here:
 *
 *   PHX_CMD_* / PHX_EVT_*  — short ASCII tags used on the low-level UART
 *     link between the reader MCU and the display MCU. Compact, kept
 *     stable for the embedded bring-up tool.
 *
 *   PHX_M_*  / PHX_E_*     — public phx_* Phoenix names used on the host USB
 *     JSON envelope. Match docs/PROTOCOL_CONTRACT.md.
 *
 *   PHX_ERR_* — error code strings used in the JSON envelope error
 *     object. Match docs/PROTOCOL_CONTRACT.md error code list.
 *
 * No proprietary names from the Igloo Pb protocol or Dx Studio/Care
 * source were carried over; the phx_* names were chosen by Phoenix in
 * the clean-room contract document.
 */

#define PHX_CMD_HELLO "HELLO"
#define PHX_CMD_HELP "HELP"
#define PHX_CMD_STATUS "STATUS"
#define PHX_CMD_SELFTEST "SELFTEST"
#define PHX_CMD_BATTERY "BATTERY"
#define PHX_CMD_CALIBRATE "CALIBRATE"
#define PHX_CMD_CAPTURE "CAPTURE"
#define PHX_CMD_MEASURE "MEASURE"
#define PHX_CMD_NFC_READ "NFC_READ"
#define PHX_CMD_LED_TEST "LED_TEST"
#define PHX_CMD_PING_DISPLAY "PING_DISPLAY"
#define PHX_CMD_DISPLAY_IDLE "DISPLAY_IDLE"
#define PHX_CMD_DISPLAY_BUSY "DISPLAY_BUSY"
#define PHX_CMD_DISPLAY_UI_STATUS "DISPLAY_UI_STATUS"
#define PHX_CMD_DISPLAY_UI_SETTINGS "DISPLAY_UI_SETTINGS"
#define PHX_CMD_DISPLAY_UI_CALIBRATE "DISPLAY_UI_CALIBRATE"
#define PHX_CMD_DISPLAY_UI_MEASURE "DISPLAY_UI_MEASURE"
#define PHX_CMD_DISPLAY_UI_TIMER_STATUS "DISPLAY_UI_TIMER_STATUS"
#define PHX_CMD_DISPLAY_UI_TIMER_START "DISPLAY_UI_TIMER_START"
#define PHX_CMD_DISPLAY_UI_TIMER_STOP "DISPLAY_UI_TIMER_STOP"

#define PHX_DISPLAY_OP_UI_ACTION "ui_action"
#define PHX_DISPLAY_OP_UI_ACK "ui_ack"
#define PHX_DISPLAY_OP_TIMER_STATUS "timer_status"
#define PHX_DISPLAY_OP_INCUBATION_DONE "incubation_done"
#define PHX_UI_ACTION_MEASURE "measure"
#define PHX_UI_ACTION_CALIBRATE "calibrate"
#define PHX_UI_ACTION_STATUS "status"
#define PHX_UI_ACTION_SETTINGS "settings"
#define PHX_UI_ACTION_TIMER_STATUS "timer_status"
#define PHX_UI_ACTION_TIMER_START "timer_start"
#define PHX_UI_ACTION_TIMER_STOP "timer_stop"
#define PHX_UI_ACTION_RUN_CONTEXT_SET "run_context_set"
#define PHX_UI_ACTION_RUN_CONTEXT_CLEAR "run_context_clear"

#define PHX_EVT_BOOT "BOOT"
#define PHX_EVT_STATUS "STATUS"
#define PHX_EVT_SELFTEST "SELFTEST"
#define PHX_EVT_BATTERY "BATTERY"
#define PHX_EVT_CALIBRATE_STARTED "CALIBRATE_STARTED"
#define PHX_EVT_CALIBRATE_DONE "CALIBRATE_DONE"
#define PHX_EVT_CAPTURE_DONE "CAPTURE_DONE"
#define PHX_EVT_MEASURE_STARTED "MEASURE_STARTED"
#define PHX_EVT_MEASURE_DONE "MEASURE_DONE"
#define PHX_EVT_NFC_READ "NFC_READ"
#define PHX_EVT_LED_TEST "LED_TEST"
#define PHX_EVT_ERROR "ERROR"

#define PHX_DISPLAY_STATE_BOOT "boot"
#define PHX_DISPLAY_STATE_IDLE "idle"
#define PHX_DISPLAY_STATE_BUSY "busy"
#define PHX_DISPLAY_STATE_CALIBRATING "calibrating"
#define PHX_DISPLAY_STATE_CAPTURING "capturing"
#define PHX_DISPLAY_STATE_MEASURING "measuring"
#define PHX_DISPLAY_STATE_DONE "done"
#define PHX_DISPLAY_STATE_ERROR "error"
#define PHX_DISPLAY_STATE_LED_TEST "led_test"

/* ---------- Phoenix command names (host USB envelope, A-04 = phx_*) ----- */

#define PHX_M_DEVICE_SELECT                 "phx_device_select"
#define PHX_M_DEVICE_UNSELECT               "phx_device_unselect"
#define PHX_M_BATTERY_READ                  "phx_battery_read"
#define PHX_M_CALIBRATION_READ              "phx_calibration_read"
#define PHX_M_CALIBRATION_RUN               "phx_calibration_run"
#define PHX_M_IMAGE_CAPTURE                 "phx_image_capture"
#define PHX_M_IMAGE_CROP                    "phx_image_crop"
#define PHX_M_MEASUREMENT_RUN               "phx_measurement_run"
#define PHX_M_MEASUREMENT_CONCENTRATION     "phx_measurement_concentration"
#define PHX_M_ANALYSIS_PL_RATIO             "phx_analysis_pl_ratio"
#define PHX_M_CARTRIDGE_NFC_READ            "phx_cartridge_nfc_read"
#define PHX_M_CARTRIDGE_NFC_WRITE           "phx_cartridge_nfc_write"
#define PHX_M_CARTRIDGE_STORE_BINARY        "phx_cartridge_store_binary"
#define PHX_M_CARTRIDGE_CLEAR_STORAGE       "phx_cartridge_clear_storage"
#define PHX_M_LED_INDICATION                "phx_led_indication"
#define PHX_M_SYSTEM_FACTORY_RESET          "phx_system_factory_reset"
#define PHX_M_SETTINGS_READ                 "phx_settings_read"
#define PHX_M_SETTINGS_READ_QC              "phx_settings_read_qc"
#define PHX_M_SETTINGS_WRITE                "phx_settings_write"
#define PHX_M_FIRMWARE_AVAILABLE_VERSION    "phx_firmware_available_version"
#define PHX_M_FIRMWARE_UPLOAD               "phx_firmware_upload"
#define PHX_M_FIRMWARE_APPLY                "phx_firmware_apply"
#define PHX_M_FIRMWARE_STATUS               "phx_firmware_status"
#define PHX_M_FIRMWARE_RELEASE_NOTES        "phx_firmware_release_notes"
#define PHX_M_FIRMWARE_LAST_UPDATE_TIME     "phx_firmware_last_update_time"
#define PHX_M_LOGS_DOWNLOAD                 "phx_logs_download"
#define PHX_M_RTC_WRITE                     "phx_rtc_write"
#define PHX_M_RTC_READ                      "phx_rtc_read"
#define PHX_M_FACTORY_TEST_START            "phx_factory_test_start"
#define PHX_M_FACTORY_TEST_STATUS           "phx_factory_test_status"
#define PHX_M_FACTORY_TEST_ABORT            "phx_factory_test_abort"
#define PHX_M_ASSAY_LIST                    "phx_assay_list"
#define PHX_M_ASSAY_GET                     "phx_assay_get"
#define PHX_M_CARTRIDGE_STATUS              "phx_cartridge_status"
#define PHX_M_PROGRESS_SUBSCRIBE            "phx_progress_subscribe"
#define PHX_M_PROGRESS_UNSUBSCRIBE          "phx_progress_unsubscribe"
#define PHX_M_WIFI_STATUS                   "phx_wifi_status"
#define PHX_M_WIFI_SCAN_ENABLE              "phx_wifi_scan_enable"
#define PHX_M_WIFI_CREDENTIALS_SET          "phx_wifi_credentials_set"
#define PHX_M_WIFI_CONNECT                  "phx_wifi_connect"
#define PHX_M_WIFI_DISCONNECT               "phx_wifi_disconnect"
#define PHX_M_WIFI_CREDENTIALS_CLEAR        "phx_wifi_credentials_clear"
#define PHX_M_RUN_CONTEXT_SET               "phx_run_context_set"
#define PHX_M_RUN_CONTEXT_READ              "phx_run_context_read"
#define PHX_M_RUN_CONTEXT_CLEAR             "phx_run_context_clear"
#define PHX_M_INCUBATION_TIMER_CONFIGURE    "phx_incubation_timer_configure"
#define PHX_M_INCUBATION_TIMER_START        "phx_incubation_timer_start"
#define PHX_M_INCUBATION_TIMER_STOP         "phx_incubation_timer_stop"
#define PHX_M_INCUBATION_TIMER_STATUS       "phx_incubation_timer_status"
#define PHX_M_RESULTS_LIST                  "phx_results_list"
#define PHX_M_RESULTS_GET                   "phx_results_get"
#define PHX_M_RESULTS_DELETE                "phx_results_delete"
#define PHX_M_RESULTS_CLEAR                 "phx_results_clear"

/* ---------- Phoenix event names ---------- */

#define PHX_E_DEVICE_CONNECTION                 "phx_device_connection"
#define PHX_E_BATTERY_STATE                     "phx_battery_state"
#define PHX_E_CARTRIDGE_PRESENCE                "phx_cartridge_presence"
#define PHX_E_CALIBRATION_READY                 "phx_calibration_ready"
#define PHX_E_IMAGE_READY                       "phx_image_ready"
#define PHX_E_IMAGE_CROP_READY                  "phx_image_crop_ready"
#define PHX_E_MEASUREMENT_READY                 "phx_measurement_ready"
#define PHX_E_MEASUREMENT_CONCENTRATION_READY   "phx_measurement_concentration_ready"
#define PHX_E_CARTRIDGE_NFC_READ_READY          "phx_cartridge_nfc_read_ready"
#define PHX_E_CARTRIDGE_NFC_WRITE_READY         "phx_cartridge_nfc_write_ready"
#define PHX_E_SYSTEM_FACTORY_RESET_READY        "phx_system_factory_reset_ready"
#define PHX_E_STORAGE_WRITE_FILE_READY          "phx_storage_write_file_ready"
#define PHX_E_FIRMWARE_APPLY_READY              "phx_firmware_apply_ready"
#define PHX_E_FIRMWARE_RELEASE_NOTES_READY      "phx_firmware_release_notes_ready"
#define PHX_E_FIRMWARE_STATUS_READY             "phx_firmware_status_ready"
#define PHX_E_FIRMWARE_LAST_UPDATE_TIME_READY   "phx_firmware_last_update_time_ready"
#define PHX_E_WIFI_STATUS_READY                 "phx_wifi_status_ready"
#define PHX_E_WIFI_SCAN_RESULT                  "phx_wifi_scan_result"
#define PHX_E_WIFI_CREDENTIALS_SET_READY        "phx_wifi_credentials_set_ready"
#define PHX_E_WIFI_CONNECT_READY                "phx_wifi_connect_ready"
#define PHX_E_WIFI_CREDENTIALS_CLEAR_READY      "phx_wifi_credentials_clear_ready"
#define PHX_E_WIFI_DISCONNECT_READY             "phx_wifi_disconnect_ready"
#define PHX_E_LOGS_DOWNLOAD_READY               "phx_logs_download_ready"
#define PHX_E_PROGRESS                          "phx_progress"

/* ---------- Envelope error codes (envelope.error.code) ---------- */

#define PHX_ERR_BUSY                "BUSY"
#define PHX_ERR_INVALID_PARAM       "INVALID_PARAM"
#define PHX_ERR_NOT_SUPPORTED       "NOT_SUPPORTED"
#define PHX_ERR_TIMEOUT             "TIMEOUT"
#define PHX_ERR_IO_ERROR            "IO_ERROR"
#define PHX_ERR_NO_CARTRIDGE        "NO_CARTRIDGE"
#define PHX_ERR_CALIBRATION_MISSING "CALIBRATION_MISSING"
#define PHX_ERR_CALIBRATION_INVALID "CALIBRATION_INVALID"
#define PHX_ERR_IMAGE_FAILED        "IMAGE_FAILED"
#define PHX_ERR_CONTROL_FAILED      "CONTROL_FAILED"
#define PHX_ERR_UPDATE_INVALID      "UPDATE_INVALID"
#define PHX_ERR_UPDATE_FAILED       "UPDATE_FAILED"
