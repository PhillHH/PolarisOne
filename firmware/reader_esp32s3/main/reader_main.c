#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "phx_board_config.h"
#include "phoenix_envelope.h"
#include "phoenix_locales.h"
#include "phoenix_model.h"
#include "phoenix_protocol.h"
#include "phx_audit_log.h"
#include "phx_battery.h"
#include "phx_boot.h"
#include "phx_barcode_scan.h"
#include "phx_barcode_decode.h"
#include "phx_camera.h"
#include "phx_acquire.h"
#include "phx_cartridge_onboarding.h"
#include "phx_calibration_store.h"
#include "phx_cartridge.h"
#include "phx_cartridge_metadata.h"
#include "phx_cmd_handlers.h"
#include "phx_factory.h"
#include "phx_image_quality.h"
#include "phx_identity.h"
#include "phx_interpret.h"
#include "phx_led.h"
#include "phx_lens.h"
#include "phx_metadata_cache.h"
#include "phx_metadata_cache_store.h"
#include "phx_measurement.h"
#include "phx_nfc.h"
#include "phx_ota.h"
#include "phx_power.h"
#include "phx_qc.h"
#include "phx_roi_detect.h"
#include "phx_run_context.h"
#include "phx_results_store.h"
#include "phx_timer.h"
#include "phx_temp_comp.h"
#include "phx_rtc.h"
#include "phx_settings_store.h"
#include "phx_selftest.h"
#include "phx_nvs_probe.h"
#include "phx_thermal_runtime.h"
#include "network/phx_wifi.h"

#define PHX_SYNTH_IMAGE_WIDTH  400
#define PHX_SYNTH_IMAGE_HEIGHT 40
#define PHX_SYNTH_STRIP_X      20
#define PHX_SYNTH_STRIP_Y      8
#define PHX_SYNTH_STRIP_WIDTH  360
#define PHX_SYNTH_STRIP_HEIGHT 24
#define PHX_SYNTH_CONTROL_POS  300
#define PHX_SYNTH_TEST_POS     120
#define PHX_FW_UPLOAD_CHUNK_MAX 512
#define PHX_FW_UPLOAD_B64_MAX (((PHX_FW_UPLOAD_CHUNK_MAX + 2) / 3) * 4)
#define PHX_FW_SIGNATURE_LEN   64
#define PHX_NFC_B64_MAX (((PHX_NFC_MAX_PAYLOAD_BYTES + 2) / 3) * 4 + 1)
#define PHX_HOST_LINE_MAX 8192
#define PHX_EMPLOYEE_NAME_MAX_LEN 96

static const char *TAG = "phoenix_reader";
static bool measurement_busy = false;
static bool calibration_busy = false;
static phx_calibration_t calibration;
static phx_led_engine_t *led_engine;
/* Transient patient run context (RAM only, never persisted to NVS — see
 * phx_run_context.h) and the per-test incubation timer. */
static phx_run_context_t s_run_ctx;
static phx_timer_t       s_incubation_timer;
static phx_meta_cache_t  s_metadata_cache;
static esp_err_t         s_metadata_cache_load_err = ESP_ERR_NOT_FOUND;
static bool              s_metadata_cache_loaded = false;
static uint8_t s_binary_metadata_buffer[PHX_NFC_MAX_PAYLOAD_BYTES];
static int64_t s_display_last_tx_ms = -1;
static int64_t s_display_last_rx_ms = -1;
/* Heated cartridge-channel runtime (C-145/C-149). Heater stays OFF until a real
 * phx_heater_backend is registered (none is on this build — see C-145), so all
 * commands are safe no-ops on hardware without the heated adapter fitted. */
static phx_thermal_runtime_t s_thermal_runtime;

typedef struct {
    bool sensor_present;
    bool checked;
    float temp_c;
    float exposure;
    phx_temp_comp_result_t correction;
} phx_reader_environment_t;

static phx_reader_environment_t s_last_environment;

static void make_timer_status_result(char *buf, size_t cap);
static bool reader_environment_sample(phx_reader_environment_t *out);
static void display_send_result_detail(const phx_result_record_t *rec);
static void display_send_results_list_page(uint16_t page);
static void display_send_settings_snapshot(void);

static void power_apply_backend(phx_power_mode_t mode, void *user) {
    (void)user;
    ESP_LOGI(TAG, "power mode -> %s", phx_power_mode_str(mode));
}

static void led_dummy_backend(const phx_rgbw_t *pixels, uint16_t count, void *user) {
    /* No hardware yet; backend hook lives here for the WS2812 RMT driver. */
    (void)pixels; (void)count; (void)user;
}

static int64_t uptime_ms(void) {
    return esp_timer_get_time() / 1000;
}

static void json_event(const char *event, const char *detail) {
    printf("{\"device\":\"reader\",\"event\":\"%s\",\"detail\":\"%s\",\"uptime_ms\":%lld}\n",
           event,
           detail ? detail : "",
           (long long)uptime_ms());
    fflush(stdout);
}

static void display_send_line(const char *line) {
    s_display_last_tx_ms = uptime_ms();
    uart_write_bytes(PHX_READER_DISPLAY_UART, line, strlen(line));
    uart_write_bytes(PHX_READER_DISPLAY_UART, "\n", 1);
}

static void display_send_locale(const char *locale) {
    if (!locale || !locale[0]) return;
    char line[64];
    int n = snprintf(line, sizeof(line),
                     "{\"op\":\"set_locale\",\"locale\":\"%s\"}", locale);
    if (n > 0 && n < (int)sizeof(line)) {
        display_send_line(line);
    }
}

static void led_state_for_display_state(const char *state) {
    if (!led_engine || !state) return;
    if (strcmp(state, PHX_DISPLAY_STATE_BOOT) == 0)
        phx_led_engine_set_state(led_engine, PHX_LED_BUSY);
    else if (strcmp(state, PHX_DISPLAY_STATE_IDLE) == 0)
        phx_led_engine_set_state(led_engine, PHX_LED_IDLE);
    else if (strcmp(state, PHX_DISPLAY_STATE_BUSY) == 0)
        phx_led_engine_set_state(led_engine, PHX_LED_BUSY);
    else if (strcmp(state, PHX_DISPLAY_STATE_CALIBRATING) == 0)
        phx_led_engine_set_state(led_engine, PHX_LED_BUSY);
    else if (strcmp(state, PHX_DISPLAY_STATE_CAPTURING) == 0)
        phx_led_engine_set_state(led_engine, PHX_LED_MEASURING);
    else if (strcmp(state, PHX_DISPLAY_STATE_MEASURING) == 0)
        phx_led_engine_set_state(led_engine, PHX_LED_MEASURING);
    else if (strcmp(state, PHX_DISPLAY_STATE_DONE) == 0)
        phx_led_engine_set_state(led_engine, PHX_LED_ASSAY_COMPLETE);
    else if (strcmp(state, PHX_DISPLAY_STATE_ERROR) == 0)
        phx_led_engine_set_state(led_engine, PHX_LED_ERROR);
    else if (strcmp(state, PHX_DISPLAY_STATE_LED_TEST) == 0)
        phx_led_engine_set_state(led_engine, PHX_LED_FACTORY_TEST);
}

static void display_set_state(const char *state) {
    char line[96];
    snprintf(line, sizeof(line), "{\"op\":\"set_state\",\"value\":\"%s\"}", state);
    display_send_line(line);
    led_state_for_display_state(state);
}

static void display_send_ui_ack(const char *action, bool accepted, const char *reason) {
    char line[160];
    snprintf(line, sizeof(line),
             "{\"op\":\"" PHX_DISPLAY_OP_UI_ACK "\",\"action\":\"%s\","
             "\"accepted\":%s,\"reason\":\"%s\"}",
             action ? action : "",
             accepted ? "true" : "false",
             reason ? reason : "");
    display_send_line(line);
}

static void display_send_timer_status(void) {
    char status[160];
    char line[224];
    make_timer_status_result(status, sizeof(status));
    int n = snprintf(line, sizeof(line),
                     "{\"op\":\"" PHX_DISPLAY_OP_TIMER_STATUS "\",\"timer\":%s}",
                     status);
    if (n > 0 && n < (int)sizeof(line)) {
        display_send_line(line);
    }
}

static void handle_display_ui_action(const char *line);

static void print_color_chart(void) {
    printf("\"color_chart\":[");
    for (size_t i = 0; i < PHX_COLOR_CHART_STRIP_COUNT; ++i) {
        const phx_color_strip_t *strip = &PHX_COLOR_CHART[i];
        printf("%s{\"index\":%u,\"hex\":\"%s\",\"rgb\":[%u,%u,%u]}",
               i == 0 ? "" : ",",
               strip->index,
               strip->hex,
               strip->r,
               strip->g,
               strip->b);
    }
    printf("]");
}

static void print_calibration_json(void) {
    printf("\"calibration\":{\"valid\":%s,\"x_bias\":%.3f,\"y_bias\":%.3f,\"scale_factor\":%.6f,"
           "\"stored\":%s,\"color_matrix\":[%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f]}",
           calibration.valid ? "true" : "false",
           calibration.x_bias,
           calibration.y_bias,
           calibration.scale_factor,
           phx_calibration_store_present() ? "true" : "false",
           calibration.color_matrix[0],
           calibration.color_matrix[1],
           calibration.color_matrix[2],
           calibration.color_matrix[3],
           calibration.color_matrix[4],
           calibration.color_matrix[5],
           calibration.color_matrix[6],
           calibration.color_matrix[7],
           calibration.color_matrix[8]);
}

static void print_device_profile_json(void) {
    printf("\"profile\":{\"model\":\"%s\",\"reader_mcu\":\"%s\",\"display_mcu\":\"%s\","
           "\"display\":\"%s\",\"camera_primary\":\"%s\",\"camera_alternate\":\"%s\","
           "\"charger\":\"%s\",\"source\":\"clean_room_document_scan\"}",
           PHX_MODEL_NAME,
           PHX_READER_MCU,
           PHX_DISPLAY_MCU,
           PHX_DISPLAY_PANEL,
           PHX_CAMERA_PRIMARY,
           PHX_CAMERA_ALTERNATE,
           PHX_CHARGER_CANDIDATE);
}

static bool cartridge_codec_selftest(size_t *encoded_len_out,
                                     uint16_t *crc_out,
                                     const char **status_out) {
    phx_cart_metadata_t meta;
    phx_cart_metadata_init(&meta);
    meta.metadata_id = 0;
    strncpy(meta.name, "PHX-LFT", sizeof(meta.name) - 1);
    meta.manufacturer_ref = 1;
    strncpy(meta.lot, "LOT26A", sizeof(meta.lot) - 1);
    strncpy(meta.ref_number, "REF001", sizeof(meta.ref_number) - 1);
    meta.expiration_year = 26;
    meta.expiration_month = 12;
    meta.cartridge_family = PHX_CART_FAMILY_CASSETTE;
    meta.detection_family = PHX_DETECTION_COLORIMETRIC;
    meta.strip_count = 1;

    phx_cart_strip_t *strip = &meta.strips[0];
    strip->control_marker_count = 1;
    strip->controls[0] = (phx_cart_marker_t){ .left = 190, .deviation = 16, .size = 24 };
    strip->roi_x_mm100 = 0;
    strip->roi_y_mm100 = 0;
    strip->roi_w_mm100 = 6000;
    strip->roi_h_mm100 = 800;
    strip->threshold = 100;
    strip->assay_count = 1;

    phx_cart_assay_t *assay = &strip->assays[0];
    strncpy(assay->code, "TEST", sizeof(assay->code) - 1);
    assay->algorithm = phx_cart_algorithm_pack(PHX_CART_ALGO_KIND_5PL,
                                               PHX_CART_ALGO_CHANNEL_ALL,
                                               false);
    assay->coefficients[0] = 1.0f;
    assay->coefficients[1] = 0.0f;
    assay->coefficients[2] = 0.0f;
    assay->coefficients[3] = 0.0f;
    assay->coefficients[4] = 0.0f;
    assay->test_marker_count = 1;
    assay->test_markers[0] = (phx_cart_marker_t){ .left = 80, .deviation = 16, .size = 24 };
    assay->low_boundary = 0.0f;
    assay->measure_unit = 1;
    assay->range_count = 1;
    assay->ranges[0] = (phx_cart_range_t){
        .high_boundary = 1.0f,
        .result_code = 1,
        .is_normal = true,
        .hide_concentration = false,
    };

    uint8_t encoded[256];
    size_t written = 0;
    phx_cart_status_t status =
        phx_cart_metadata_encode(&meta, encoded, sizeof(encoded), &written);
    if (status != PHX_CART_OK) {
        if (status_out) *status_out = phx_cart_status_str(status);
        return false;
    }
    phx_cart_metadata_t decoded;
    status = phx_cart_metadata_decode(encoded, written, &decoded);
    if (status != PHX_CART_OK) {
        if (status_out) *status_out = phx_cart_status_str(status);
        return false;
    }
    bool ok = decoded.strip_count == meta.strip_count &&
              decoded.strips[0].assay_count == meta.strips[0].assay_count &&
              strcmp(decoded.name, meta.name) == 0;
    if (encoded_len_out) *encoded_len_out = written;
    if (crc_out) *crc_out = phx_cart_crc16_xmodem(encoded, written - 2);
    if (status_out) *status_out = ok ? "OK" : "ROUNDTRIP_MISMATCH";
    return ok;
}

static void json_escape_value(const char *src, char *dst, size_t dst_cap);

static const char *cart_family_str(phx_cart_family_t family) {
    switch (family) {
        case PHX_CART_FAMILY_CASSETTE:      return "cassette";
        case PHX_CART_FAMILY_DIPSTICK:      return "dipstick";
        case PHX_CART_FAMILY_DRY_CHEMISTRY: return "dry_chemistry";
        case PHX_CART_FAMILY_MICROFLUIDIC:  return "microfluidic";
        default:                            return "unknown";
    }
}

static const char *detection_family_str(phx_detection_family_t family) {
    switch (family) {
        case PHX_DETECTION_COLORIMETRIC:                 return "colorimetric";
        case PHX_DETECTION_FLUORESCENCE:                 return "fluorescence";
        case PHX_DETECTION_TIME_RESOLVED_FLUORESCENCE:   return "time_resolved_fluorescence";
        default:                                         return "unknown";
    }
}

static const char *nfc_tag_kind_str(phx_nfc_tag_kind_t kind) {
    switch (kind) {
        case PHX_NFC_TAG_NTAG21X:            return "ntag21x";
        case PHX_NFC_TAG_MIFARE_ULTRALIGHT:  return "mifare_ultralight";
        case PHX_NFC_TAG_ISO14443A_4:        return "iso14443a_4";
        default:                             return "unknown";
    }
}

static void tag_uid_hex(const phx_nfc_tag_t *tag, char *dst, size_t dst_cap) {
    if (!dst || dst_cap == 0) return;
    dst[0] = 0;
    if (!tag) return;
    size_t pos = 0;
    for (uint8_t i = 0; i < tag->uid_len && i < sizeof(tag->uid); ++i) {
        int n = snprintf(dst + pos, dst_cap - pos, "%02X", tag->uid[i]);
        if (n < 0 || (size_t)n >= dst_cap - pos) {
            dst[dst_cap - 1] = 0;
            return;
        }
        pos += (size_t)n;
    }
}

static void make_cart_metadata_summary_json(const phx_cart_metadata_t *meta,
                                            char *buf,
                                            size_t cap) {
    if (!meta || !buf || cap == 0) return;
    char name[PHX_CART_NAME_LEN * 2 + 2];
    char lot[PHX_CART_LOT_LEN * 2 + 2];
    char ref[PHX_CART_REF_LEN * 2 + 2];
    json_escape_value(meta->name, name, sizeof(name));
    json_escape_value(meta->lot, lot, sizeof(lot));
    json_escape_value(meta->ref_number, ref, sizeof(ref));

    uint16_t control_count = 0;
    uint16_t assay_count = 0;
    uint16_t test_marker_count = 0;
    for (uint8_t si = 0; si < meta->strip_count; ++si) {
        const phx_cart_strip_t *strip = &meta->strips[si];
        control_count += strip->control_marker_count;
        assay_count += strip->assay_count;
        for (uint8_t ai = 0; ai < strip->assay_count; ++ai) {
            test_marker_count += strip->assays[ai].test_marker_count;
        }
    }

    snprintf(buf, cap,
             "{\"metadataId\":%u,\"name\":\"%s\",\"lot\":\"%s\","
             "\"ref\":\"%s\",\"manufacturerRef\":%u,"
             "\"expirationYear\":%u,\"expirationMonth\":%u,"
             "\"cartridgeFamily\":\"%s\",\"detectionFamily\":\"%s\","
             "\"stripCount\":%u,\"assayCount\":%u,"
             "\"controlMarkerCount\":%u,\"testMarkerCount\":%u}",
             (unsigned)meta->metadata_id,
             name,
             lot,
             ref,
             (unsigned)meta->manufacturer_ref,
             (unsigned)meta->expiration_year,
             (unsigned)meta->expiration_month,
             cart_family_str(meta->cartridge_family),
             detection_family_str(meta->detection_family),
             (unsigned)meta->strip_count,
             (unsigned)assay_count,
             (unsigned)control_count,
             (unsigned)test_marker_count);
}

static void print_status_json(void) {
    printf("{\"device\":\"reader\",\"event\":\"%s\",\"busy\":%s,\"calibration_busy\":%s,"
           "\"proto\":\"%s\",\"uptime_ms\":%lld,\"power_mode\":\"%s\",",
           PHX_EVT_STATUS,
           measurement_busy ? "true" : "false",
           calibration_busy ? "true" : "false",
           PHX_PROTO_VERSION,
           (long long)uptime_ms(),
           phx_power_mode_str(phx_power_current()));
    print_calibration_json();
    printf(",");
    print_device_profile_json();
    printf("}\n");
    fflush(stdout);
}

static void configure_display_uart(void) {
    const uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    ESP_ERROR_CHECK(uart_driver_install(PHX_READER_DISPLAY_UART, PHX_READER_UART_BUF_SIZE,
                                        PHX_READER_UART_BUF_SIZE, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(PHX_READER_DISPLAY_UART, &uart_config));
    ESP_ERROR_CHECK(uart_set_pin(PHX_READER_DISPLAY_UART,
                                 PHX_READER_DISPLAY_UART_TX_GPIO,
                                 PHX_READER_DISPLAY_UART_RX_GPIO,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
}

static void configure_status_led(void) {
    gpio_config_t io_conf = {
        .pin_bit_mask = 1ULL << PHX_READER_STATUS_LED_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io_conf));
}

static void heartbeat_task(void *arg) {
    (void)arg;
    while (true) {
        gpio_set_level(PHX_READER_STATUS_LED_GPIO, measurement_busy ? 1 : 0);
        vTaskDelay(pdMS_TO_TICKS(measurement_busy ? 100 : 500));
        gpio_set_level(PHX_READER_STATUS_LED_GPIO, 0);
        vTaskDelay(pdMS_TO_TICKS(measurement_busy ? 100 : 500));
    }
}

static void led_tick_task(void *arg) {
    (void)arg;
    while (true) {
        if (led_engine) {
            phx_led_engine_tick(led_engine, (uint32_t)uptime_ms());
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

static void boot_tick_task(void *arg) {
    (void)arg;
    while (true) {
        uint32_t now = (uint32_t)uptime_ms();
        phx_boot_periodic_tick(now);
        phx_factory_tick(now);
        phx_power_set_measurement_active(measurement_busy || calibration_busy);
        phx_power_tick(now, false, 100, false);
        /* Heated-channel control cycle: fail-closed, no-op without a backend. */
        phx_thermal_runtime_tick(&s_thermal_runtime, now,
                                 measurement_busy || calibration_busy);
        if (phx_timer_tick(&s_incubation_timer, now)) {
            /* Incubation elapsed — cue the operator to read the strip. */
            json_event("INCUBATION_DONE", "ready_to_read");
            display_send_line("{\"op\":\"" PHX_DISPLAY_OP_INCUBATION_DONE "\",\"detail\":\"ready_to_read\"}");
            phx_timer_ack_fired(&s_incubation_timer);
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

static bool reader_camera_capture_gray8(uint8_t *buf, uint16_t width,
                                        uint16_t height, void *user) {
    (void)user;
    phx_camera_frame_t frame = {
        .width = width,
        .height = height,
        .format = PHX_CAM_FMT_GRAY8,
        .pixels = buf,
        .stride = width,
    };
    return phx_camera_capture(&frame) == ESP_OK;
}

static void reader_synth_measurement_frame(uint8_t *buf, uint16_t width,
                                           uint16_t height, void *user) {
    (void)user;
    if (!buf) return;
    memset(buf, 40, (size_t)width * (size_t)height);
    if (width < PHX_SYNTH_IMAGE_WIDTH || height < PHX_SYNTH_IMAGE_HEIGHT) return;

    static uint8_t strip_buf[PHX_SYNTH_STRIP_WIDTH * PHX_SYNTH_STRIP_HEIGHT];
    phx_synthesize_strip_image(
        strip_buf,
        PHX_SYNTH_STRIP_WIDTH,
        PHX_SYNTH_STRIP_HEIGHT,
        (uint16_t)(PHX_SYNTH_CONTROL_POS - PHX_SYNTH_STRIP_X),
        (uint16_t)(PHX_SYNTH_TEST_POS - PHX_SYNTH_STRIP_X),
        90.0f,
        45.0f,
        220,
        4);
    for (uint16_t y = 0; y < PHX_SYNTH_STRIP_HEIGHT; ++y) {
        memcpy(&buf[(uint32_t)(PHX_SYNTH_STRIP_Y + y) * width + PHX_SYNTH_STRIP_X],
               &strip_buf[(uint32_t)y * PHX_SYNTH_STRIP_WIDTH],
               PHX_SYNTH_STRIP_WIDTH);
    }
}

static const phx_cart_assay_t *primary_assay_from_mount(const phx_cart_mount_status_t *cart) {
    if (!cart || !cart->metadata_present || cart->metadata.strip_count == 0) return NULL;
    const phx_cart_strip_t *strip = &cart->metadata.strips[0];
    if (strip->assay_count == 0) return NULL;
    return &strip->assays[0];
}

static const char *cart_measure_unit_str(uint8_t unit) {
    switch (unit) {
        case 2:  return "%";
        case 3:  return "mg/L";
        case 4:  return "/uL";
        default: return "arb";
    }
}

static bool assay_normal_window(const phx_cart_assay_t *assay, float *low, float *high) {
    if (!assay || !low || !high) return false;
    float lower = assay->low_boundary;
    uint8_t count = assay->range_count;
    if (count > PHX_CART_MAX_RANGES) count = PHX_CART_MAX_RANGES;
    for (uint8_t i = 0; i < count; ++i) {
        const phx_cart_range_t *range = &assay->ranges[i];
        if (range->is_normal && range->high_boundary > lower) {
            *low = lower;
            *high = range->high_boundary;
            return true;
        }
        if (range->high_boundary > lower) lower = range->high_boundary;
    }
    return false;
}

static uint8_t assay_result_code_for_value(const phx_cart_assay_t *assay,
                                           float value,
                                           uint8_t fallback) {
    if (!assay || assay->range_count == 0) return fallback;
    uint8_t count = assay->range_count;
    if (count > PHX_CART_MAX_RANGES) count = PHX_CART_MAX_RANGES;
    for (uint8_t i = 0; i < count; ++i) {
        if (value < assay->ranges[i].high_boundary) {
            return assay->ranges[i].result_code;
        }
    }
    return assay->ranges[count - 1].result_code;
}

static phx_interp_t interpret_measurement_result(const phx_strip_result_t *result,
                                                 bool reportable,
                                                 const phx_cart_assay_t *assay,
                                                 const char *unit) {
    float low = 0.0f;
    float high = 0.0f;
    if (!assay_normal_window(assay, &low, &high)) {
        low = 0.0f;
        high = 0.0f;
    }
    phx_interp_input_t in = {
        .qualitative = false,
        .value = result ? result->concentration : 0.0f,
        .low = low,
        .high = high,
        .cutoff = 0.0f,
        .unit = unit,
        .valid = result && result->error_code == PHX_MEAS_OK,
        .reportable = reportable,
    };
    return phx_interpret(&in);
}

static void run_measurement_task(void *arg) {
    (void)arg;
    measurement_busy = true;
    phx_power_set_measurement_active(true);
    phx_audit_append(PHX_AUDIT_MEASUREMENT_START, PHX_AUDIT_SEVERITY_INFO, 0,
                     "synthetic measurement started");
    display_set_state(PHX_DISPLAY_STATE_MEASURING);
    json_event(PHX_EVT_MEASURE_STARTED, "synth_image_pipeline");

    static uint8_t image_buf[PHX_SYNTH_IMAGE_WIDTH * PHX_SYNTH_IMAGE_HEIGHT];
    static uint8_t lens_buf[PHX_SYNTH_IMAGE_WIDTH * PHX_SYNTH_IMAGE_HEIGHT];
    vTaskDelay(pdMS_TO_TICKS(200));
    json_event("ILLUMINATION", "stub_white_channel_active");

    vTaskDelay(pdMS_TO_TICKS(200));
    phx_acquire_config_t acq_cfg = phx_acquire_config_default();
    acq_cfg.camera = reader_camera_capture_gray8;
    acq_cfg.synth = reader_synth_measurement_frame;
    acq_cfg.allow_synthetic_fallback = true; /* bring-up mode; source is reported below */
    phx_acquire_result_t acq = phx_acquire(&acq_cfg, image_buf,
                                           PHX_SYNTH_IMAGE_WIDTH,
                                           PHX_SYNTH_IMAGE_HEIGHT);
    if (!acq.ok) {
        memset(image_buf, 0, sizeof(image_buf));
    }
    json_event("CAPTURE", phx_acquire_source_str(acq.source));

    const phx_image_t image = {
        .pixels = image_buf,
        .width = PHX_SYNTH_IMAGE_WIDTH,
        .height = PHX_SYNTH_IMAGE_HEIGHT,
    };
    const phx_image_t *analysis_image = &image;
    phx_lens_result_t lens_result = {
        .valid = true,
        .applied = false,
        .width = image.width,
        .height = image.height,
    };
    phx_lens_config_t lens_cfg = phx_lens_config_identity(image.width, image.height);
    /* Bench/production optical coefficients will enable this feed point. */
    lens_cfg.enabled = false;
    if (lens_cfg.enabled) {
        lens_result = phx_lens_undistort_image(&image, &lens_cfg, lens_buf, sizeof(lens_buf));
        if (lens_result.valid && lens_result.applied) {
            static phx_image_t corrected_image;
            corrected_image.pixels = lens_buf;
            corrected_image.width = image.width;
            corrected_image.height = image.height;
            analysis_image = &corrected_image;
        }
    }

    phx_img_quality_result_t image_quality = phx_img_quality_eval(analysis_image, NULL);
    phx_roi_config_t roi_cfg = phx_roi_config_default();
    roi_cfg.roi_center_fraction = 1.0f;
    phx_roi_result_t roi_auto = phx_roi_detect(analysis_image, &roi_cfg);
    roi_auto.lens_compensated = lens_result.applied;
    phx_strip_roi_t roi = roi_auto.detected ? roi_auto.line_roi : (phx_strip_roi_t){
        .x = PHX_SYNTH_STRIP_X,
        .y = PHX_SYNTH_STRIP_Y,
        .width = PHX_SYNTH_STRIP_WIDTH,
        .height = PHX_SYNTH_STRIP_HEIGHT,
        .axis = PHX_AXIS_HORIZONTAL,
    };
    phx_measurement_params_t params = phx_measurement_params_default();
    params.expected_control_pos = PHX_SYNTH_CONTROL_POS > roi.x
                                      ? (uint16_t)(PHX_SYNTH_CONTROL_POS - roi.x)
                                      : 0;
    params.expected_test_pos = PHX_SYNTH_TEST_POS > roi.x
                                   ? (uint16_t)(PHX_SYNTH_TEST_POS - roi.x)
                                   : 0;
    params.search_window = 40;
    params.snr_threshold = 3.0f;

    vTaskDelay(pdMS_TO_TICKS(200));
    json_event("ANALYSIS", "profile_smooth_baseline_peaks");

    phx_strip_result_t result = {0};
    if (image_quality.passed) {
        result = phx_run_measurement(analysis_image, &roi, &params, &calibration);
    } else {
        result.error_code = PHX_MEAS_ERR_BAD_IMAGE;
        result.quality = 0;
    }

    /* ---- C-112: deterministic QC gate before a reportable result.
     * Technical validity only — no diagnosis, no patient data. A FAIL
     * verdict blocks the result from being reported. */
    phx_cart_mount_status_t qc_cart = phx_cart_mount_status();
    phx_qc_input_t qc_in = phx_qc_input_default();
    qc_in.image_quality_passed = image_quality.passed;
    qc_in.image_quality_score  = image_quality.quality_score;
    qc_in.image_quality_flags  = image_quality.flags;
    qc_in.control_detected     = result.control.detected;
    qc_in.control_snr          = result.control.snr;
    qc_in.test_detected        = result.test.detected;
    qc_in.measurement_error    = result.error_code;
    qc_in.calibration_valid    = calibration.valid;
    qc_in.calibration_stored   = phx_calibration_store_present();
    qc_in.calibration_stale    = false;   /* TODO: recal-interval tracking */
    qc_in.cartridge_present    = qc_cart.cartridge_present;
    qc_in.metadata_present     = qc_cart.metadata_present;
    qc_in.cartridge_expired    = qc_cart.metadata_present &&
                                 phx_cart_metadata_is_expired(&qc_cart.metadata,
                                                              phx_rtc_now_unix());
    qc_in.color_chart_checked  = false;   /* optical QC not run during MEASURE */
    qc_in.color_chart_valid    = false;
    /* No fuel gauge yet (BQ24296 is a charger, no SoC%): leave battery rules
     * inactive until MAX17048 is fitted (HARDWARE_DECISION_BRIEF §10.2). */
    qc_in.battery_valid        = false;
    /* Camera produced a frame this cycle and NFC presence is reflected
     * above; cached self-test probe wiring into QC is a follow-up. */
    qc_in.camera_ok            = true;
    qc_in.nfc_ok               = true;
    qc_in.battery_probe_ok     = true;
    qc_in.frame_synthetic      = acq.source != PHX_ACQUIRE_SOURCE_CAMERA;
    qc_in.require_real_frame   = true;

    phx_reader_environment_t env = {0};
    float raw_ratio = result.ratio;
    if (reader_environment_sample(&env)) {
        phx_temp_comp_cfg_t env_cfg = phx_temp_comp_cfg_default();
        env.checked = true;
        env.correction = phx_temp_comp_apply(&env_cfg, result.ratio,
                                             env.temp_c, env.exposure);
        if (env.correction.valid && result.error_code == PHX_MEAS_OK) {
            float scale = calibration.valid ? calibration.scale_factor : 1.0f;
            result.ratio = env.correction.corrected_signal;
            result.concentration = result.ratio * 100.0f * scale;
        }
        qc_in.environment_checked = true;
        qc_in.environment_out_of_range = env.correction.env_status == PHX_TEMP_ENV_FAIL;
        qc_in.environment_marginal = env.correction.env_status == PHX_TEMP_ENV_WARN;
    }
    s_last_environment = env;

    phx_qc_result_t qc = phx_qc_evaluate(&qc_in);
    bool reportable = !qc.block_reportable_result &&
                      acq.source == PHX_ACQUIRE_SOURCE_CAMERA;
    const phx_cart_assay_t *primary_assay = primary_assay_from_mount(&qc_cart);
    const char *assay_code = (primary_assay && primary_assay->code[0])
                                 ? primary_assay->code
                                 : "TEST";
    const char *unit = primary_assay ? cart_measure_unit_str(primary_assay->measure_unit)
                                     : "arb";
    phx_interp_t interpretation =
        interpret_measurement_result(&result, reportable, primary_assay, unit);
    char interp_label_json[sizeof(interpretation.label) * 2];
    char interp_range_json[sizeof(interpretation.range_text) * 2];
    json_escape_value(interpretation.label, interp_label_json, sizeof(interp_label_json));
    json_escape_value(interpretation.range_text, interp_range_json, sizeof(interp_range_json));
    char env_json[192] = "";
    if (env.checked) {
        snprintf(env_json, sizeof(env_json),
                 ",\"environment\":{\"tempC\":%.2f,\"exposure\":%.3f,"
                 "\"envStatus\":\"%s\",\"rawRatio\":%.6f,"
                 "\"correctedRatio\":%.6f,\"tempFactor\":%.6f,"
                 "\"exposureFactor\":%.6f}",
                 (double)env.temp_c,
                 (double)env.exposure,
                 phx_temp_env_status_str(env.correction.env_status),
                 (double)raw_ratio,
                 (double)env.correction.corrected_signal,
                 (double)env.correction.temp_factor,
                 (double)env.correction.exposure_factor);
    }

    /* Transient run context (pseudonymous patient number / sex / age) is
     * attached to the emitted result, then scrubbed from RAM — it is never
     * persisted on the device (phx_run_context.h). */
    char rc_json[96];
    phx_run_context_to_json(&s_run_ctx, rc_json, sizeof(rc_json));
    phx_result_record_t stored_result = {
        .ts_unix = phx_rtc_now_unix(),
        .value = result.concentration,
        .result_code = (uint8_t)(result.error_code == PHX_MEAS_OK
                                     ? assay_result_code_for_value(primary_assay,
                                                                   result.concentration, 0)
                                     : result.error_code),
        .reportable = reportable,
    };
    snprintf(stored_result.assay_code, sizeof(stored_result.assay_code), "%s", assay_code);
    snprintf(stored_result.unit, sizeof(stored_result.unit), "%s", unit);
    snprintf(stored_result.qc_verdict, sizeof(stored_result.qc_verdict), "%s",
             phx_qc_verdict_str(qc.verdict));
    snprintf(stored_result.interpretation_status,
             sizeof(stored_result.interpretation_status), "%s",
             phx_interp_status_str(interpretation.status));
    snprintf(stored_result.interpretation_severity,
             sizeof(stored_result.interpretation_severity), "%s",
             phx_interp_severity_str(interpretation.severity));
    snprintf(stored_result.interpretation_label,
             sizeof(stored_result.interpretation_label), "%s", interpretation.label);
    snprintf(stored_result.reference_range, sizeof(stored_result.reference_range), "%s",
             interpretation.range_text);
    if (s_run_ctx.present) {
        snprintf(stored_result.patient_number, sizeof(stored_result.patient_number), "%s",
                 s_run_ctx.patient_number);
    }
    uint32_t result_record_id = phx_results_add(&stored_result);
    stored_result.record_id = result_record_id;

    measurement_busy = false;
    phx_power_set_measurement_active(false);
    phx_audit_append(PHX_AUDIT_MEASUREMENT_DONE,
                     result.error_code == PHX_MEAS_OK ? PHX_AUDIT_SEVERITY_INFO :
                     PHX_AUDIT_SEVERITY_WARNING,
                     (uint32_t)result.error_code,
                     phx_measurement_error_str(result.error_code));
    if (qc.verdict == PHX_QC_FAIL) {
        phx_audit_append(PHX_AUDIT_MEASUREMENT_DONE, PHX_AUDIT_SEVERITY_ERROR,
                         qc.flags, "QC FAIL: result not reportable");
    }
    display_set_state(PHX_DISPLAY_STATE_DONE);
    display_send_result_detail(&stored_result);
    printf("{\"device\":\"reader\",\"event\":\"%s\","
           "\"acquisition\":{\"source\":\"%s\",\"ok\":%s,\"cameraAttempts\":%u,"
           "\"mean\":%.3f,\"stddev\":%.3f},"
           "\"imageQuality\":{\"passed\":%s,\"score\":%.3f,\"brightness\":%.3f,"
           "\"contrast\":%.3f,\"saturatedFraction\":%.5f,\"flags\":%u,"
           "\"recommendation\":\"%s\"},"
           "\"lens\":{\"configured\":%s,\"applied\":%s,\"valid\":%s},"
           "\"roi\":{\"autoDetected\":%s,\"x\":%u,\"y\":%u,\"w\":%u,\"h\":%u,"
           "\"confidence\":%.3f,\"lensCompensated\":%s},"
           "\"control\":{\"detected\":%s,\"pos\":%u,\"depth\":%.3f,\"area\":%.3f,\"snr\":%.3f,\"fwhm\":%.3f},"
           "\"test\":{\"detected\":%s,\"pos\":%u,\"depth\":%.3f,\"area\":%.3f,\"snr\":%.3f,\"fwhm\":%.3f},"
           "\"ratio\":%.6f,\"concentration\":%.3f,\"quality\":%u,\"error\":\"%s\"%s,"
           "\"qc\":{\"verdict\":\"%s\",\"score\":%.3f,\"flags\":%u,\"hint\":\"%s\","
           "\"blockReportableResult\":%s},\"reportable\":%s,"
           "\"interpretation\":{\"status\":\"%s\",\"severity\":\"%s\","
           "\"label\":\"%s\",\"referenceRange\":\"%s\"},"
           "\"resultRecordId\":%u,"
           "\"runContext\":%s,"
           "\"calibrated\":%s,\"uptime_ms\":%lld}\n",
           PHX_EVT_MEASURE_DONE,
           phx_acquire_source_str(acq.source),
           acq.ok ? "true" : "false",
           (unsigned)acq.camera_attempts,
           acq.mean,
           acq.stddev,
           image_quality.passed ? "true" : "false",
           image_quality.quality_score,
           image_quality.brightness,
           image_quality.contrast,
           image_quality.saturated_fraction,
           (unsigned)image_quality.flags,
           phx_img_recommendation_str(image_quality.recommendation),
           lens_cfg.enabled ? "true" : "false",
           lens_result.applied ? "true" : "false",
           lens_result.valid ? "true" : "false",
           roi_auto.detected ? "true" : "false",
           (unsigned)roi.x,
           (unsigned)roi.y,
           (unsigned)roi.width,
           (unsigned)roi.height,
           roi_auto.confidence,
           roi_auto.lens_compensated ? "true" : "false",
           result.control.detected ? "true" : "false",
           result.control.position,
           result.control.depth,
           result.control.area,
           result.control.snr,
           result.control.fwhm,
           result.test.detected ? "true" : "false",
           result.test.position,
           result.test.depth,
           result.test.area,
           result.test.snr,
           result.test.fwhm,
           result.ratio,
           result.concentration,
           result.quality,
           phx_measurement_error_str(result.error_code),
           env_json,
           phx_qc_verdict_str(qc.verdict),
           qc.qc_score,
           (unsigned)qc.flags,
           phx_qc_hint_str(qc.hint),
           qc.block_reportable_result ? "true" : "false",
           reportable ? "true" : "false",
           phx_interp_status_str(interpretation.status),
           phx_interp_severity_str(interpretation.severity),
           interp_label_json,
           interp_range_json,
           (unsigned)result_record_id,
           rc_json,
           calibration.valid ? "true" : "false",
           (long long)uptime_ms());
    fflush(stdout);
    /* Scrub the patient run context now that it has been emitted. */
    phx_run_context_clear(&s_run_ctx);
    display_set_state(PHX_DISPLAY_STATE_IDLE);
    vTaskDelete(NULL);
}

static void calibration_task(void *arg) {
    (void)arg;
    calibration_busy = true;
    phx_power_set_measurement_active(true);
    phx_audit_append(PHX_AUDIT_CALIBRATION_START, PHX_AUDIT_SEVERITY_INFO, 0,
                     "calibration started");
    display_set_state(PHX_DISPLAY_STATE_CALIBRATING);
    json_event(PHX_EVT_CALIBRATE_STARTED, "white_colorimetric_fluorescent_adapter_sequence");

    vTaskDelay(pdMS_TO_TICKS(500));
    json_event("CAL_STEP", "white_reference_stub");
    vTaskDelay(pdMS_TO_TICKS(500));
    json_event("CAL_STEP", "color_chart_stub");
    vTaskDelay(pdMS_TO_TICKS(500));
    json_event("CAL_STEP", "fluorescent_reference_stub");
    vTaskDelay(pdMS_TO_TICKS(500));

    phx_calibration_set_factory_default(&calibration);
    esp_err_t store_err = phx_calibration_store_save(&calibration);
    phx_audit_append(PHX_AUDIT_CALIBRATION_DONE,
                     store_err == ESP_OK ? PHX_AUDIT_SEVERITY_INFO :
                     PHX_AUDIT_SEVERITY_ERROR,
                     (uint32_t)store_err,
                     store_err == ESP_OK ? "calibration stored" : "calibration store failed");
    calibration_busy = false;
    phx_power_set_measurement_active(false);
    display_set_state(PHX_DISPLAY_STATE_DONE);

    printf("{\"device\":\"reader\",\"event\":\"%s\",\"stored\":%s,\"store_error\":%d,",
           PHX_EVT_CALIBRATE_DONE,
           store_err == ESP_OK ? "true" : "false",
           (int)store_err);
    print_calibration_json();
    printf(",");
    print_color_chart();
    printf(",\"uptime_ms\":%lld}\n", (long long)uptime_ms());
    fflush(stdout);
    display_set_state(PHX_DISPLAY_STATE_IDLE);
    vTaskDelete(NULL);
}

static void envelope_put_response(const char *req_id, const char *result_json) {
    char out[4096];
    int n = phx_envelope_emit_response(out, sizeof(out), req_id, result_json,
                                       PHX_READER_DEVICE_ID, "reader");
    if (n > 0 && n < (int)sizeof(out)) {
        puts(out);
        fflush(stdout);
    }
}

static void envelope_put_error(const char *req_id, const char *code, const char *message) {
    char out[1024];
    int n = phx_envelope_emit_error(out, sizeof(out), req_id, code, message,
                                    PHX_READER_DEVICE_ID, "reader");
    if (n > 0 && n < (int)sizeof(out)) {
        puts(out);
        fflush(stdout);
    }
}

static void make_status_result(char *buf, size_t cap) {
    snprintf(buf, cap,
             "{\"deviceId\":\"%s\",\"protocol\":\"%s\",\"busy\":%s,"
             "\"calibrationBusy\":%s,\"uptimeMs\":%lld,"
             "\"powerMode\":\"%s\","
             "\"profile\":{\"model\":\"%s\",\"readerMcu\":\"%s\","
             "\"displayMcu\":\"%s\",\"display\":\"%s\",\"cameraPrimary\":\"%s\","
             "\"cameraAlternate\":\"%s\",\"charger\":\"%s\"}}",
             PHX_READER_DEVICE_ID,
             PHX_PROTO_VERSION,
             measurement_busy ? "true" : "false",
             calibration_busy ? "true" : "false",
             (long long)uptime_ms(),
             phx_power_mode_str(phx_power_current()),
             PHX_MODEL_NAME,
             PHX_READER_MCU,
             PHX_DISPLAY_MCU,
             PHX_DISPLAY_PANEL,
             PHX_CAMERA_PRIMARY,
             PHX_CAMERA_ALTERNATE,
             PHX_CHARGER_CANDIDATE);
}

static void make_battery_result(char *buf, size_t cap) {
    snprintf(buf, cap,
             "{\"percent\":74,\"voltageMv\":3820,\"charging\":false,"
             "\"ntcPresent\":true,\"charger\":\"%s\",\"stub\":true}",
             PHX_CHARGER_CANDIDATE);
}

static void make_selftest_fields(char *buf, size_t cap) {
    uint8_t cam_hi = 0, cam_lo = 0;
    esp_err_t cam_err = phx_camera_probe_id(&cam_hi, &cam_lo);
    uint8_t bat_rev = 0;
    esp_err_t bat_err = phx_battery_probe(&bat_rev);
    phx_nfc_tag_t nfc_tag = {0};
    bool nfc_present = false;
    esp_err_t nfc_err = phx_nfc_detect_tag(&nfc_tag, &nfc_present);
    size_t codec_len = 0;
    uint16_t codec_crc = 0;
    const char *codec_status = "NOT_RUN";
    bool codec_ok = cartridge_codec_selftest(&codec_len, &codec_crc, &codec_status);
    phx_nvs_probe_result_t nvs_probe = {0};
    phx_nvs_probe(&nvs_probe);

    phx_selftest_input_t selftest_in = phx_selftest_input_default();
    selftest_in.camera_probe_ran = true;
    selftest_in.camera_probe_err = (int)cam_err;
    selftest_in.camera_id_hi = cam_hi;
    selftest_in.camera_id_lo = cam_lo;
    selftest_in.nfc_frontend = (int)phx_nfc_active_frontend();
    selftest_in.nfc_probe_ran = true;
    selftest_in.nfc_probe_err = (int)nfc_err;
    selftest_in.nfc_tag_present = nfc_present;
    selftest_in.battery_probe_ran = true;
    selftest_in.battery_probe_err = (int)bat_err;
    selftest_in.battery_part_rev = bat_rev;
    selftest_in.led_engine_ready = led_engine != NULL;
    selftest_in.led_backend_real = false;
    selftest_in.led_pixel_count = PHX_READER_STATUS_RING_PIXELS;
    selftest_in.nvs_probe_ran = true;
    selftest_in.nvs_supported = nvs_probe.supported;
    selftest_in.nvs_settings_ok = nvs_probe.settings_ok;
    selftest_in.nvs_calibration_ok = nvs_probe.calibration_ok;
    selftest_in.nvs_results_ok = nvs_probe.results_ok;
    selftest_in.nvs_metadata_cache_ok = nvs_probe.metadata_cache_ok;
    selftest_in.nvs_audit_ok = nvs_probe.audit_ok;
    selftest_in.display_uart_ping_ran = s_display_last_tx_ms >= 0;
    selftest_in.display_uart_pong_ok = s_display_last_rx_ms >= 0;
    selftest_in.display_uart_timeout_ms = 250;
    selftest_in.measurement_ok = true;
    selftest_in.cartridge_codec_ran = true;
    selftest_in.cartridge_codec_ok = codec_ok;

    phx_selftest_report_t selftest = phx_selftest_evaluate(&selftest_in);
    char selftest_json[2048];
    if (phx_selftest_report_to_json(&selftest, selftest_json,
                                    (int)sizeof(selftest_json)) < 0) {
        snprintf(selftest_json, sizeof(selftest_json),
                 "{\"modules\":{},\"verdict\":\"FAIL\"}");
    }

    snprintf(buf, cap,
             "\"selftest\":%s,"
             "\"checks\":{\"readerMcu\":true,\"displayUart\":true,"
             "\"ledEngine\":%s,\"measurement\":true,"
             "\"camera\":{\"built\":true,\"chip\":\"%s\",\"probed\":%s,"
             "\"idHi\":\"0x%02X\",\"idLo\":\"0x%02X\",\"error\":%d},"
             "\"battery\":{\"built\":true,\"chip\":\"BQ24296\",\"probed\":%s,"
             "\"partRev\":\"0x%02X\",\"error\":%d},"
             "\"nfc\":{\"built\":true,\"frontend\":\"%s\",\"probed\":%s,"
             "\"tagPresent\":%s,\"error\":%d},"
             "\"cartridgeCodec\":{\"selftest\":%s,\"binaryVersion\":%u,"
             "\"encodedBytes\":%u,\"crc16Xmodem\":\"0x%04X\",\"status\":\"%s\"}},"
             "\"profile\":{\"model\":\"%s\",\"readerMcu\":\"%s\",\"displayMcu\":\"%s\"}",
             selftest_json,
             led_engine ? "true" : "false",
             phx_camera_chip_str(),
             cam_err == ESP_OK ? "true" : "false",
             cam_hi,
             cam_lo,
             (int)cam_err,
             bat_err == ESP_OK ? "true" : "false",
             bat_rev,
             (int)bat_err,
             phx_nfc_frontend_str(phx_nfc_active_frontend()),
             nfc_err == ESP_OK ? "true" : "false",
             nfc_present ? "true" : "false",
             (int)nfc_err,
             codec_ok ? "true" : "false",
             PHX_CART_BINARY_VERSION,
             (unsigned)codec_len,
             codec_crc,
             codec_status,
             PHX_MODEL_NAME,
             PHX_READER_MCU,
             PHX_DISPLAY_MCU);
}

static void make_selftest_result(char *buf, size_t cap) {
    char fields[3072];
    make_selftest_fields(fields, sizeof(fields));
    snprintf(buf, cap, "{%s,\"uptimeMs\":%lld}", fields, (long long)uptime_ms());
}

static bool reader_environment_sample(phx_reader_environment_t *out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    /* No ambient-temperature sensor is fitted in the current board config.
     * Leave the environmental QC gate opt-in: sensor-less readers must not
     * block otherwise valid results. When A-02/power-tree hardware adds a
     * temperature source, this is the single feed point. */
    out->sensor_present = false;
    out->checked = false;
    return false;
}

static const char *health_overall_status(void) {
    if (measurement_busy || calibration_busy) return "busy";
    if (!calibration.valid || !phx_calibration_store_present()) return "setup_needed";
    return "ready";
}

static void make_system_health_result(char *buf, size_t cap) {
    phx_boot_status_t boot = phx_boot_status();
    phx_ota_t *ota = phx_boot_ota();
    char timer[192];
    make_timer_status_result(timer, sizeof(timer));

    const char *ota_enabled = ota ? "true" : "false";
    const char *ota_status = ota ? phx_ota_status_str(phx_ota_status(ota)) : "FAIL";
    const char *ota_phase = ota ? phx_ota_state_str(phx_ota_state(ota)) : "unavailable";
    const char *ota_error = ota ? phx_ota_err_str(phx_ota_last_error(ota)) : "NO_BACKEND";
    double ota_progress = ota ? (double)phx_ota_progress_fraction(ota) : 0.0;
    uint32_t free_heap = esp_get_free_heap_size();
    uint32_t min_free_heap = esp_get_minimum_free_heap_size();

    snprintf(buf, cap,
             "{\"overall\":\"%s\",\"deviceId\":\"%s\",\"protocol\":\"%s\","
             "\"uptimeMs\":%lld,"
             "\"busy\":{\"measurement\":%s,\"calibration\":%s},"
             "\"memory\":{\"freeHeap\":%u,\"minFreeHeap\":%u},"
             "\"calibration\":{\"valid\":%s,\"stored\":%s},"
             "\"results\":{\"count\":%u,\"persistence\":\"%s\"},"
             "\"environment\":{\"sensorPresent\":%s,\"checkedLastMeasure\":%s,"
             "\"status\":\"%s\"},"
             "\"runContext\":{\"present\":%s},"
             "\"timer\":%s,"
             "\"firmware\":{\"version\":\"%s\",\"ota\":{\"enabled\":%s,"
             "\"status\":\"%s\",\"phase\":\"%s\",\"progress\":%.3f,"
             "\"lastError\":\"%s\"}},"
             "\"boot\":{\"rtcLoadedFromNvs\":%s,\"auditInitialized\":%s,"
             "\"cartridgePolling\":%s,\"otaBackendInstalled\":%s,"
             "\"wifiInitialized\":%s,\"bleProvisioningActive\":%s,"
             "\"cloudInitialized\":%s},"
             "\"displayLink\":{\"lastTxMs\":%lld,\"lastRxMs\":%lld,"
             "\"txSeen\":%s,\"rxSeen\":%s},"
             "\"safety\":{\"requireRealCameraForReportable\":true,"
             "\"syntheticFramesReportable\":false}}",
             health_overall_status(),
             PHX_READER_DEVICE_ID,
             PHX_PROTO_VERSION,
             (long long)uptime_ms(),
             measurement_busy ? "true" : "false",
             calibration_busy ? "true" : "false",
             (unsigned)free_heap,
             (unsigned)min_free_heap,
             calibration.valid ? "true" : "false",
             phx_calibration_store_present() ? "true" : "false",
             (unsigned)phx_results_count(),
             phx_results_persistence_enabled() ? "nvs" : "ram",
             s_last_environment.sensor_present ? "true" : "false",
             s_last_environment.checked ? "true" : "false",
             s_last_environment.checked
                 ? phx_temp_env_status_str(s_last_environment.correction.env_status)
                 : "not_checked",
             s_run_ctx.present ? "true" : "false",
             timer,
             PHX_PROTO_VERSION,
             ota_enabled,
             ota_status,
             ota_phase,
             ota_progress,
             ota_error,
             boot.rtc_loaded_from_nvs ? "true" : "false",
             boot.audit_initialized ? "true" : "false",
             boot.cartridge_polling ? "true" : "false",
             boot.ota_backend_installed ? "true" : "false",
             boot.wifi_initialized ? "true" : "false",
             boot.ble_provisioning_active ? "true" : "false",
             boot.cloud_initialized ? "true" : "false",
             (long long)s_display_last_tx_ms,
             (long long)s_display_last_rx_ms,
             s_display_last_tx_ms >= 0 ? "true" : "false",
             s_display_last_rx_ms >= 0 ? "true" : "false");
}

static void make_calibration_result(char *buf, size_t cap) {
    snprintf(buf, cap,
             "{\"valid\":%s,\"stored\":%s,\"xBias\":%.3f,\"yBias\":%.3f,\"scaleFactor\":%.6f,"
             "\"colorMatrix\":[%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f]}",
             calibration.valid ? "true" : "false",
             phx_calibration_store_present() ? "true" : "false",
             calibration.x_bias,
             calibration.y_bias,
             calibration.scale_factor,
             calibration.color_matrix[0],
             calibration.color_matrix[1],
             calibration.color_matrix[2],
             calibration.color_matrix[3],
             calibration.color_matrix[4],
             calibration.color_matrix[5],
             calibration.color_matrix[6],
             calibration.color_matrix[7],
             calibration.color_matrix[8]);
}

static void make_nfc_result(char *buf, size_t cap) {
    size_t codec_len = 0;
    uint16_t codec_crc = 0;
    const char *codec_status = "NOT_RUN";
    bool codec_ok = cartridge_codec_selftest(&codec_len, &codec_crc, &codec_status);

    phx_nfc_tag_t tag = {0};
    bool present = false;
    esp_err_t detect_err = phx_nfc_detect_tag(&tag, &present);
    esp_err_t read_err = ESP_OK;
    size_t bytes_read = 0;
    size_t metadata_len = 0;
    phx_cart_status_t decode_status = PHX_CART_ERR_LENGTH;
    bool metadata_present = false;
    char uid_hex[sizeof(tag.uid) * 2 + 1];
    char metadata_json[768] = "null";
    tag_uid_hex(&tag, uid_hex, sizeof(uid_hex));

    if (detect_err == ESP_OK && present) {
        read_err = phx_nfc_read_cartridge_metadata(s_binary_metadata_buffer,
                                                   sizeof(s_binary_metadata_buffer),
                                                   &bytes_read);
        if (read_err == ESP_OK && bytes_read > 0) {
            decode_status = phx_cart_metadata_total_length_from_header(
                s_binary_metadata_buffer, bytes_read, &metadata_len);
            if (decode_status == PHX_CART_OK) {
                phx_cart_metadata_t meta;
                decode_status = phx_cart_metadata_decode(s_binary_metadata_buffer,
                                                         metadata_len,
                                                         &meta);
                if (decode_status == PHX_CART_OK) {
                    metadata_present = true;
                    make_cart_metadata_summary_json(&meta, metadata_json, sizeof(metadata_json));
                }
            }
        }
    }

    const char *decode_status_str =
        bytes_read > 0 ? phx_cart_status_str(decode_status) : "NO_METADATA";

    snprintf(buf, cap,
             "{\"present\":%s,\"frontend\":\"%s\","
             "\"tag\":{\"kind\":\"%s\",\"uid\":\"%s\"},"
             "\"bytesRead\":%u,\"decodedBytes\":%u,"
             "\"metadataPresent\":%s,\"decodeStatus\":\"%s\","
             "\"metadata\":%s,\"nfcError\":%d,\"readError\":%d,"
             "\"transport\":\"nfc_or_mock\","
             "\"metadataCodec\":{\"ready\":true,\"binaryVersion\":%u,"
             "\"selftest\":%s,\"encodedBytes\":%u,\"crc16Xmodem\":\"0x%04X\","
             "\"status\":\"%s\"}}",
             present ? "true" : "false",
             phx_nfc_frontend_str(phx_nfc_active_frontend()),
             nfc_tag_kind_str(tag.kind),
             uid_hex,
             (unsigned)bytes_read,
             (unsigned)metadata_len,
             metadata_present ? "true" : "false",
             decode_status_str,
             metadata_json,
             (int)detect_err,
             (int)read_err,
             PHX_CART_BINARY_VERSION,
             codec_ok ? "true" : "false",
             (unsigned)codec_len,
             codec_crc,
             codec_status);
}

static const char *json_find_key(const char *json, size_t len, const char *key) {
    size_t key_len = strlen(key);
    for (size_t i = 0; i + key_len + 2 < len; ++i) {
        if (json[i] != '"') continue;
        if (memcmp(&json[i + 1], key, key_len) != 0) continue;
        if (json[i + 1 + key_len] != '"') continue;
        size_t j = i + 2 + key_len;
        while (j < len && (json[j] == ' ' || json[j] == '\t')) j++;
        if (j >= len || json[j] != ':') continue;
        j++;
        while (j < len && (json[j] == ' ' || json[j] == '\t')) j++;
        return &json[j];
    }
    return NULL;
}

static bool json_copy_string_value(const char *start, size_t remaining,
                                   char *dst, size_t dst_cap) {
    if (!start || !dst || dst_cap == 0 || remaining == 0 || start[0] != '"') {
        return false;
    }
    size_t i = 1;
    size_t o = 0;
    while (i < remaining && o + 1 < dst_cap) {
        char c = start[i];
        if (c == '"') {
            dst[o] = 0;
            return true;
        }
        if (c == '\\' && i + 1 < remaining) {
            char n = start[i + 1];
            switch (n) {
                case 'n': c = '\n'; break;
                case 't': c = '\t'; break;
                case 'r': c = '\r'; break;
                case '"': c = '"'; break;
                case '\\': c = '\\'; break;
                default: c = n; break;
            }
            i += 2;
        } else {
            i++;
        }
        dst[o++] = c;
    }
    dst[o] = 0;
    return false;
}

static bool request_get_string_param(const phx_request_t *req, const char *key,
                                     char *dst, size_t dst_cap) {
    if (!req || !req->has_params) return false;
    const char *value = json_find_key(req->params_ptr, req->params_len, key);
    if (!value) return false;
    size_t remaining = req->params_len - (size_t)(value - req->params_ptr);
    return json_copy_string_value(value, remaining, dst, dst_cap);
}

static bool request_get_bool_param(const phx_request_t *req, const char *key, bool *out) {
    if (!req || !req->has_params || !out) return false;
    const char *value = json_find_key(req->params_ptr, req->params_len, key);
    if (!value) return false;
    size_t remaining = req->params_len - (size_t)(value - req->params_ptr);
    if (remaining >= 4 && memcmp(value, "true", 4) == 0) {
        *out = true;
        return true;
    }
    if (remaining >= 5 && memcmp(value, "false", 5) == 0) {
        *out = false;
        return true;
    }
    return false;
}

static bool request_copy_scalar_param(const phx_request_t *req, const char *key,
                                      char *dst, size_t dst_cap) {
    if (!req || !req->has_params || !dst || dst_cap == 0) return false;
    const char *value = json_find_key(req->params_ptr, req->params_len, key);
    if (!value) return false;
    size_t remaining = req->params_len - (size_t)(value - req->params_ptr);
    if (remaining == 0) return false;
    if (value[0] == '"') {
        return json_copy_string_value(value, remaining, dst, dst_cap);
    }

    size_t o = 0;
    while (o + 1 < dst_cap && o < remaining) {
        char c = value[o];
        if (c == ',' || c == '}' || c == ']' ||
            c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            break;
        }
        dst[o] = c;
        o++;
    }
    dst[o] = 0;
    return o > 0;
}

static bool request_get_u32_param(const phx_request_t *req, const char *key,
                                  uint32_t *out) {
    char tmp[24];
    if (!out || !request_copy_scalar_param(req, key, tmp, sizeof(tmp))) return false;
    char *end = NULL;
    unsigned long value = strtoul(tmp, &end, 0);
    if (!end || *end != 0 || value > UINT32_MAX) return false;
    *out = (uint32_t)value;
    return true;
}

static bool request_get_i64_param(const phx_request_t *req, const char *key,
                                  int64_t *out) {
    char tmp[32];
    if (!out || !request_copy_scalar_param(req, key, tmp, sizeof(tmp))) return false;
    char *end = NULL;
    long long value = strtoll(tmp, &end, 0);
    if (!end || *end != 0) return false;
    *out = (int64_t)value;
    return true;
}

static int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

static bool decode_hex_fixed(const char *hex, uint8_t *out, size_t out_len) {
    if (!hex || !out || strlen(hex) != out_len * 2u) return false;
    for (size_t i = 0; i < out_len; ++i) {
        int hi = hex_value(hex[i * 2u]);
        int lo = hex_value(hex[i * 2u + 1u]);
        if (hi < 0 || lo < 0) return false;
        out[i] = (uint8_t)((hi << 4) | lo);
    }
    return true;
}

static bool request_get_hex_param(const phx_request_t *req, const char *key,
                                  uint8_t *out, size_t out_len) {
    char tmp[PHX_FW_SIGNATURE_LEN * 2 + 1];
    if (out_len > PHX_FW_SIGNATURE_LEN) return false;
    if (!request_get_string_param(req, key, tmp, sizeof(tmp))) return false;
    return decode_hex_fixed(tmp, out, out_len);
}

static int base64_value(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return 26 + (c - 'a');
    if (c >= '0' && c <= '9') return 52 + (c - '0');
    if (c == '+') return 62;
    if (c == '/') return 63;
    if (c == '=') return -2;
    return -1;
}

static bool decode_base64(const char *src, uint8_t *out, size_t out_cap,
                          size_t *out_len) {
    if (!src || !out || !out_len) return false;
    size_t written = 0;
    int quad[4];
    int q = 0;
    bool saw_pad = false;

    for (size_t i = 0; src[i]; ++i) {
        int v = base64_value(src[i]);
        if (v < -1) {
            saw_pad = true;
        } else if (v < 0) {
            return false;
        } else if (saw_pad) {
            return false;
        }
        quad[q++] = v;
        if (q != 4) continue;

        if (quad[0] < 0 || quad[1] < 0 || (quad[2] == -2 && quad[3] != -2)) {
            return false;
        }
        if (written + 3u > out_cap && quad[2] != -2 && quad[3] != -2) return false;
        if (written + 2u > out_cap && quad[2] != -2 && quad[3] == -2) return false;
        if (written + 1u > out_cap) return false;

        uint32_t a = (uint32_t)quad[0];
        uint32_t b = (uint32_t)quad[1];
        uint32_t c = quad[2] == -2 ? 0u : (uint32_t)quad[2];
        uint32_t d = quad[3] == -2 ? 0u : (uint32_t)quad[3];
        uint32_t triple = (a << 18) | (b << 12) | (c << 6) | d;
        out[written++] = (uint8_t)((triple >> 16) & 0xFFu);
        if (quad[2] != -2) out[written++] = (uint8_t)((triple >> 8) & 0xFFu);
        if (quad[3] != -2) out[written++] = (uint8_t)(triple & 0xFFu);
        q = 0;
    }

    if (q != 0) return false;
    *out_len = written;
    return true;
}

static bool json_is_ws(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static bool request_get_u8_array_param(const phx_request_t *req, const char *key,
                                       uint8_t *out, size_t out_cap,
                                       size_t *out_len) {
    if (!req || !req->has_params || !out || !out_len) return false;
    const char *value = json_find_key(req->params_ptr, req->params_len, key);
    if (!value) return false;
    size_t remaining = req->params_len - (size_t)(value - req->params_ptr);
    size_t pos = 0;
    size_t count = 0;
    bool expect_value = true;

    while (pos < remaining && json_is_ws(value[pos])) pos++;
    if (pos >= remaining || value[pos] != '[') return false;
    pos++;

    while (pos < remaining) {
        while (pos < remaining && json_is_ws(value[pos])) pos++;
        if (pos >= remaining) return false;
        if (value[pos] == ']') {
            if (expect_value && count > 0) return false;
            *out_len = count;
            return true;
        }
        if (!expect_value) return false;
        if (value[pos] < '0' || value[pos] > '9') return false;

        unsigned value_u = 0;
        while (pos < remaining && value[pos] >= '0' && value[pos] <= '9') {
            value_u = value_u * 10u + (unsigned)(value[pos] - '0');
            if (value_u > 255u) return false;
            pos++;
        }
        if (count >= out_cap) return false;
        out[count++] = (uint8_t)value_u;
        expect_value = false;

        while (pos < remaining && json_is_ws(value[pos])) pos++;
        if (pos >= remaining) return false;
        if (value[pos] == ',') {
            expect_value = true;
            pos++;
        } else if (value[pos] == ']') {
            *out_len = count;
            return true;
        } else {
            return false;
        }
    }
    return false;
}

static bool request_get_binary_metadata_param(const phx_request_t *req,
                                              uint8_t *out,
                                              size_t out_cap,
                                              size_t *out_len,
                                              const char **source_out) {
    if (request_get_u8_array_param(req, "binaryMetadata", out, out_cap, out_len)) {
        if (source_out) *source_out = "binaryMetadata";
        return true;
    }

    char b64[PHX_NFC_B64_MAX];
    if (request_get_string_param(req, "binaryMetadataBase64", b64, sizeof(b64)) ||
        request_get_string_param(req, "metadataBase64", b64, sizeof(b64))) {
        if (!decode_base64(b64, out, out_cap, out_len)) return false;
        if (source_out) *source_out = "base64";
        return true;
    }
    return false;
}

static void json_escape_value(const char *src, char *dst, size_t dst_cap) {
    if (!dst || dst_cap == 0) return;
    if (!src) src = "";
    size_t o = 0;
    for (size_t i = 0; src[i] && o + 1 < dst_cap; ++i) {
        unsigned char c = (unsigned char)src[i];
        const char *esc = NULL;
        switch (c) {
            case '"': esc = "\\\""; break;
            case '\\': esc = "\\\\"; break;
            case '\n': esc = "\\n"; break;
            case '\r': esc = "\\r"; break;
            case '\t': esc = "\\t"; break;
            default: break;
        }
        if (esc) {
            for (size_t k = 0; esc[k] && o + 1 < dst_cap; ++k) {
                dst[o++] = esc[k];
            }
        } else if (c >= 0x20) {
            dst[o++] = (char)c;
        }
    }
    dst[o] = 0;
}

static char ascii_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

static bool locale_token_matches(const char *code, const char *token, size_t token_len) {
    if (!code || !token || token_len == 0) return false;
    for (size_t i = 0; i < token_len; ++i) {
        if (ascii_lower(code[i]) != token[i]) return false;
    }
    return code[token_len] == 0 || code[token_len] == '-' || code[token_len] == '_';
}

static bool settings_locale_supported(const char *code) {
    const char *p = PHX_SUPPORTED_LOCALES_CSV;
    while (*p) {
        const char *start = p;
        while (*p && *p != ',') ++p;
        if (locale_token_matches(code, start, (size_t)(p - start))) return true;
        if (*p == ',') ++p;
    }
    return false;
}

static bool settings_value_allowed(const char *value,
                                   const char *const *allowed,
                                   size_t allowed_count) {
    if (!value || !allowed) return false;
    for (size_t i = 0; i < allowed_count; ++i) {
        if (strcmp(value, allowed[i]) == 0) return true;
    }
    return false;
}

static void settings_mark_invalid(esp_err_t *first_err, bool *invalid_config) {
    if (invalid_config) *invalid_config = true;
    if (first_err && *first_err == ESP_OK) *first_err = ESP_ERR_INVALID_ARG;
}

static bool settings_text_allowed(const char *value, size_t max_len) {
    if (!value) return false;
    for (size_t i = 0; value[i]; ++i) {
        unsigned char c = (unsigned char)value[i];
        if (i >= max_len || c < 0x20 || c == 0x7f) return false;
    }
    return true;
}

static void make_settings_result(char *buf, size_t cap) {
    char locale[PHX_SETTINGS_MAX_VALUE_LEN] = PHX_DEFAULT_LOCALE;
    char timezone[PHX_SETTINGS_MAX_VALUE_LEN] = "UTC";
    char date_format[PHX_SETTINGS_MAX_VALUE_LEN] = "yyyy-MM-dd";
    char time_format[PHX_SETTINGS_MAX_VALUE_LEN] = "24h";
    char number_format[PHX_SETTINGS_MAX_VALUE_LEN] = "dot";
    char units[PHX_SETTINGS_MAX_VALUE_LEN] = "metric";
    char employee_name[PHX_SETTINGS_MAX_VALUE_LEN] = {0};
    char qc_date[PHX_SETTINGS_MAX_VALUE_LEN] = {0};
    size_t len = 0;
    uint8_t wifi_enabled = 0;
    uint8_t sound_enabled = 1;
    uint8_t display_brightness = 80;

    phx_settings_get_str(PHX_SETTINGS_GROUP_USER, "locale", locale, sizeof(locale), &len);
    phx_settings_get_str(PHX_SETTINGS_GROUP_USER, "timezone", timezone, sizeof(timezone), &len);
    phx_settings_get_str(PHX_SETTINGS_GROUP_USER, "dateFormat", date_format, sizeof(date_format), &len);
    phx_settings_get_str(PHX_SETTINGS_GROUP_USER, "timeFormat", time_format, sizeof(time_format), &len);
    phx_settings_get_str(PHX_SETTINGS_GROUP_USER, "numberFormat", number_format, sizeof(number_format), &len);
    phx_settings_get_str(PHX_SETTINGS_GROUP_USER, "units", units, sizeof(units), &len);
    phx_settings_get_str(PHX_SETTINGS_GROUP_USER, "employeeName", employee_name, sizeof(employee_name), &len);
    phx_settings_get_str(PHX_SETTINGS_GROUP_QC, "qcDate", qc_date, sizeof(qc_date), &len);
    phx_settings_get_u8(PHX_SETTINGS_GROUP_USER, "wifiEnabled", &wifi_enabled);
    phx_settings_get_u8(PHX_SETTINGS_GROUP_USER, "soundEnabled", &sound_enabled);
    phx_settings_get_u8(PHX_SETTINGS_GROUP_USER, "displayBrightness", &display_brightness);
    if (display_brightness > 100) display_brightness = 100;

    char locale_json[PHX_SETTINGS_MAX_VALUE_LEN * 2];
    char timezone_json[PHX_SETTINGS_MAX_VALUE_LEN * 2];
    char date_format_json[PHX_SETTINGS_MAX_VALUE_LEN * 2];
    char time_format_json[PHX_SETTINGS_MAX_VALUE_LEN * 2];
    char number_format_json[PHX_SETTINGS_MAX_VALUE_LEN * 2];
    char units_json[PHX_SETTINGS_MAX_VALUE_LEN * 2];
    char employee_name_json[PHX_SETTINGS_MAX_VALUE_LEN * 2];
    char qc_json[PHX_SETTINGS_MAX_VALUE_LEN * 2];
    char qc_field[PHX_SETTINGS_MAX_VALUE_LEN * 2 + 4];
    json_escape_value(locale, locale_json, sizeof(locale_json));
    json_escape_value(timezone, timezone_json, sizeof(timezone_json));
    json_escape_value(date_format, date_format_json, sizeof(date_format_json));
    json_escape_value(time_format, time_format_json, sizeof(time_format_json));
    json_escape_value(number_format, number_format_json, sizeof(number_format_json));
    json_escape_value(units, units_json, sizeof(units_json));
    json_escape_value(employee_name, employee_name_json, sizeof(employee_name_json));
    json_escape_value(qc_date, qc_json, sizeof(qc_json));
    if (qc_date[0]) {
        snprintf(qc_field, sizeof(qc_field), "\"%s\"", qc_json);
    } else {
        snprintf(qc_field, sizeof(qc_field), "null");
    }

    snprintf(buf, cap,
             "{\"settings\":{\"locale\":\"%s\",\"timezone\":\"%s\","
             "\"dateFormat\":\"%s\",\"timeFormat\":\"%s\","
             "\"numberFormat\":\"%s\",\"units\":\"%s\","
             "\"employeeName\":\"%s\","
             "\"qcDate\":%s,\"wifiEnabled\":%s,\"soundEnabled\":%s,"
             "\"displayBrightness\":%u},"
             "\"capabilities\":{\"supportedLocales\":" PHX_SUPPORTED_LOCALES_JSON ","
             "\"rtlLocales\":" PHX_RTL_LOCALES_JSON ","
             "\"employeeNameMaxLen\":%u,"
             "\"dateFormats\":[\"yyyy-MM-dd\",\"dd.MM.yyyy\",\"dd/MM/yyyy\",\"MM/dd/yyyy\"],"
             "\"timeFormats\":[\"24h\",\"12h\"],"
             "\"numberFormats\":[\"dot\",\"comma\"],"
             "\"units\":[\"metric\",\"si\"]},"
             "\"source\":\"nvs_with_defaults\"}",
             locale_json,
             timezone_json,
             date_format_json,
             time_format_json,
             number_format_json,
             units_json,
             employee_name_json,
             qc_field,
             wifi_enabled ? "true" : "false",
             sound_enabled ? "true" : "false",
             (unsigned)display_brightness,
             (unsigned)PHX_EMPLOYEE_NAME_MAX_LEN);
}

static void make_settings_write_result(const phx_request_t *req, char *buf, size_t cap) {
    char value[PHX_SETTINGS_MAX_VALUE_LEN];
    bool bool_value = false;
    uint8_t written = 0;
    bool invalid_locale = false;
    bool invalid_config = false;
    esp_err_t first_err = ESP_OK;

    if (request_get_string_param(req, "locale", value, sizeof(value))) {
        if (!settings_locale_supported(value)) {
            invalid_locale = true;
            settings_mark_invalid(&first_err, &invalid_config);
        } else {
            esp_err_t e = phx_settings_set_str(PHX_SETTINGS_GROUP_USER, "locale", value);
            if (e != ESP_OK && first_err == ESP_OK) first_err = e;
            if (e == ESP_OK) {
                written++;
                display_send_locale(value);
            }
        }
    }
    if (request_get_string_param(req, "timezone", value, sizeof(value))) {
        esp_err_t e = phx_settings_set_str(PHX_SETTINGS_GROUP_USER, "timezone", value);
        if (e != ESP_OK && first_err == ESP_OK) first_err = e;
        if (e == ESP_OK) written++;
    }
    if (request_get_string_param(req, "dateFormat", value, sizeof(value))) {
        const char *const allowed[] = {"yyyy-MM-dd", "dd.MM.yyyy", "dd/MM/yyyy", "MM/dd/yyyy"};
        if (!settings_value_allowed(value, allowed, sizeof(allowed) / sizeof(allowed[0]))) {
            settings_mark_invalid(&first_err, &invalid_config);
        } else {
            esp_err_t e = phx_settings_set_str(PHX_SETTINGS_GROUP_USER, "dateFormat", value);
            if (e != ESP_OK && first_err == ESP_OK) first_err = e;
            if (e == ESP_OK) written++;
        }
    }
    if (request_get_string_param(req, "timeFormat", value, sizeof(value))) {
        const char *const allowed[] = {"24h", "12h"};
        if (!settings_value_allowed(value, allowed, sizeof(allowed) / sizeof(allowed[0]))) {
            settings_mark_invalid(&first_err, &invalid_config);
        } else {
            esp_err_t e = phx_settings_set_str(PHX_SETTINGS_GROUP_USER, "timeFormat", value);
            if (e != ESP_OK && first_err == ESP_OK) first_err = e;
            if (e == ESP_OK) written++;
        }
    }
    if (request_get_string_param(req, "numberFormat", value, sizeof(value))) {
        const char *const allowed[] = {"dot", "comma"};
        if (!settings_value_allowed(value, allowed, sizeof(allowed) / sizeof(allowed[0]))) {
            settings_mark_invalid(&first_err, &invalid_config);
        } else {
            esp_err_t e = phx_settings_set_str(PHX_SETTINGS_GROUP_USER, "numberFormat", value);
            if (e != ESP_OK && first_err == ESP_OK) first_err = e;
            if (e == ESP_OK) written++;
        }
    }
    if (request_get_string_param(req, "units", value, sizeof(value))) {
        const char *const allowed[] = {"metric", "si"};
        if (!settings_value_allowed(value, allowed, sizeof(allowed) / sizeof(allowed[0]))) {
            settings_mark_invalid(&first_err, &invalid_config);
        } else {
            esp_err_t e = phx_settings_set_str(PHX_SETTINGS_GROUP_USER, "units", value);
            if (e != ESP_OK && first_err == ESP_OK) first_err = e;
            if (e == ESP_OK) written++;
        }
    }
    if (request_get_string_param(req, "employeeName", value, sizeof(value)) ||
        request_get_string_param(req, "operatorName", value, sizeof(value))) {
        if (!settings_text_allowed(value, PHX_EMPLOYEE_NAME_MAX_LEN)) {
            settings_mark_invalid(&first_err, &invalid_config);
        } else {
            esp_err_t e = phx_settings_set_str(PHX_SETTINGS_GROUP_USER, "employeeName", value);
            if (e != ESP_OK && first_err == ESP_OK) first_err = e;
            if (e == ESP_OK) written++;
        }
    }
    if (request_get_string_param(req, "qcDate", value, sizeof(value))) {
        esp_err_t e = phx_settings_set_str(PHX_SETTINGS_GROUP_QC, "qcDate", value);
        if (e != ESP_OK && first_err == ESP_OK) first_err = e;
        if (e == ESP_OK) written++;
    }
    if (request_get_bool_param(req, "wifiEnabled", &bool_value)) {
        esp_err_t e = phx_settings_set_u8(PHX_SETTINGS_GROUP_USER, "wifiEnabled",
                                          bool_value ? 1u : 0u);
        if (e != ESP_OK && first_err == ESP_OK) first_err = e;
        if (e == ESP_OK) written++;
    }
    if (request_get_bool_param(req, "soundEnabled", &bool_value)) {
        esp_err_t e = phx_settings_set_u8(PHX_SETTINGS_GROUP_USER, "soundEnabled",
                                          bool_value ? 1u : 0u);
        if (e != ESP_OK && first_err == ESP_OK) first_err = e;
        if (e == ESP_OK) written++;
    }
    uint32_t u32_value = 0;
    if (request_get_u32_param(req, "displayBrightness", &u32_value)) {
        if (u32_value > 100u) {
            settings_mark_invalid(&first_err, &invalid_config);
        } else {
            esp_err_t e = phx_settings_set_u8(PHX_SETTINGS_GROUP_USER,
                                              "displayBrightness", (uint8_t)u32_value);
            if (e != ESP_OK && first_err == ESP_OK) first_err = e;
            if (e == ESP_OK) written++;
        }
    }

    bool accepted = written > 0 && first_err == ESP_OK;
    snprintf(buf, cap,
             "{\"accepted\":%s,\"persisted\":%s,\"written\":%u,"
             "\"invalidLocale\":%s,\"invalidConfig\":%s,\"lastError\":%d}",
             accepted ? "true" : "false",
             first_err == ESP_OK && written > 0 ? "true" : "false",
             written,
             invalid_locale ? "true" : "false",
             invalid_config ? "true" : "false",
             written > 0 ? (int)first_err : (int)ESP_ERR_INVALID_ARG);
}

static void make_run_context_result(char *buf, size_t cap) {
    phx_run_context_to_json(&s_run_ctx, buf, cap);
}

static bool append_json(char *buf, size_t cap, size_t *pos, const char *fmt, ...) {
    if (!buf || !pos || *pos >= cap) return false;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(&buf[*pos], cap - *pos, fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= cap - *pos) {
        if (cap > 0) buf[cap - 1] = 0;
        return false;
    }
    *pos += (size_t)n;
    return true;
}

static void display_send_result_detail(const phx_result_record_t *rec) {
    if (!rec) return;

    char assay[PHX_RESULTS_ASSAY_LEN * 2 + 2];
    char unit[PHX_RESULTS_UNIT_LEN * 2 + 2];
    char qc[PHX_RESULTS_QC_LEN * 2 + 2];
    char status[PHX_RESULTS_STATUS_LEN * 2 + 2];
    char severity[PHX_RESULTS_STATUS_LEN * 2 + 2];
    char label[PHX_RESULTS_LABEL_LEN * 2 + 2];
    char range[PHX_RESULTS_RANGE_LEN * 2 + 2];
    json_escape_value(rec->assay_code, assay, sizeof(assay));
    json_escape_value(rec->unit, unit, sizeof(unit));
    json_escape_value(rec->qc_verdict, qc, sizeof(qc));
    json_escape_value(rec->interpretation_status, status, sizeof(status));
    json_escape_value(rec->interpretation_severity, severity, sizeof(severity));
    json_escape_value(rec->interpretation_label, label, sizeof(label));
    json_escape_value(rec->reference_range, range, sizeof(range));

    char line[512];
    int n = snprintf(line, sizeof(line),
                     "{\"op\":\"" PHX_DISPLAY_OP_RESULT_DETAIL "\","
                     "\"recordId\":%u,\"assay\":\"%s\",\"value\":%.3f,"
                     "\"unit\":\"%s\",\"qc\":\"%s\",\"status\":\"%s\","
                     "\"severity\":\"%s\",\"label\":\"%s\","
                     "\"referenceRange\":\"%s\",\"reportable\":%s}",
                     (unsigned)rec->record_id,
                     assay,
                     (double)rec->value,
                     unit,
                     qc,
                     status,
                     severity,
                     label,
                     range,
                     rec->reportable ? "true" : "false");
    if (n > 0 && n < (int)sizeof(line)) {
        display_send_line(line);
    }
}

static void display_send_results_list_page(uint16_t page) {
    phx_result_record_t records[4];
    uint16_t total_pages = 1;
    uint16_t written = phx_results_page(page,
                                        (uint16_t)(sizeof(records) / sizeof(records[0])),
                                        records,
                                        (uint16_t)(sizeof(records) / sizeof(records[0])),
                                        &total_pages);
    char line[896];
    size_t pos = 0;
    bool ok = append_json(line, sizeof(line), &pos,
                          "{\"op\":\"" PHX_DISPLAY_OP_RESULTS_LIST "\","
                          "\"count\":%u,\"page\":%u,\"totalPages\":%u",
                          (unsigned)phx_results_count(),
                          (unsigned)page,
                          (unsigned)total_pages);

    for (uint16_t i = 0; ok && i < written; ++i) {
        char assay[PHX_RESULTS_ASSAY_LEN * 2 + 2];
        char unit[PHX_RESULTS_UNIT_LEN * 2 + 2];
        char qc[PHX_RESULTS_QC_LEN * 2 + 2];
        char severity[PHX_RESULTS_STATUS_LEN * 2 + 2];
        char label[PHX_RESULTS_LABEL_LEN * 2 + 2];
        json_escape_value(records[i].assay_code, assay, sizeof(assay));
        json_escape_value(records[i].unit, unit, sizeof(unit));
        json_escape_value(records[i].qc_verdict, qc, sizeof(qc));
        json_escape_value(records[i].interpretation_severity, severity, sizeof(severity));
        json_escape_value(records[i].interpretation_label, label, sizeof(label));
        ok = append_json(line, sizeof(line), &pos,
                         ",\"r%uId\":%u,\"r%uAssay\":\"%s\","
                         "\"r%uValue\":%.3f,\"r%uUnit\":\"%s\","
                         "\"r%uQc\":\"%s\",\"r%uSeverity\":\"%s\","
                         "\"r%uLabel\":\"%s\",\"r%uReportable\":%s",
                         (unsigned)i,
                         (unsigned)records[i].record_id,
                         (unsigned)i,
                         assay,
                         (unsigned)i,
                         (double)records[i].value,
                         (unsigned)i,
                         unit,
                         (unsigned)i,
                         qc,
                         (unsigned)i,
                         severity,
                         (unsigned)i,
                         label,
                         (unsigned)i,
                         records[i].reportable ? "true" : "false");
    }

    ok = ok && append_json(line, sizeof(line), &pos, "}");
    if (ok) {
        display_send_line(line);
    }
}

static void display_send_settings_snapshot(void) {
    char locale[32] = PHX_DEFAULT_LOCALE;
    char timezone[48] = "UTC";
    char date_format[32] = "yyyy-MM-dd";
    char time_format[16] = "24h";
    char number_format[16] = "dot";
    char units[16] = "metric";
    char employee_name[PHX_EMPLOYEE_NAME_MAX_LEN + 1] = {0};
    char qc_date[32] = {0};
    size_t len = 0;
    uint8_t wifi_enabled = 0;
    uint8_t sound_enabled = 1;
    uint8_t display_brightness = 80;

    phx_settings_get_str(PHX_SETTINGS_GROUP_USER, "locale", locale, sizeof(locale), &len);
    phx_settings_get_str(PHX_SETTINGS_GROUP_USER, "timezone", timezone, sizeof(timezone), &len);
    phx_settings_get_str(PHX_SETTINGS_GROUP_USER, "dateFormat",
                         date_format, sizeof(date_format), &len);
    phx_settings_get_str(PHX_SETTINGS_GROUP_USER, "timeFormat",
                         time_format, sizeof(time_format), &len);
    phx_settings_get_str(PHX_SETTINGS_GROUP_USER, "numberFormat",
                         number_format, sizeof(number_format), &len);
    phx_settings_get_str(PHX_SETTINGS_GROUP_USER, "units", units, sizeof(units), &len);
    phx_settings_get_str(PHX_SETTINGS_GROUP_USER, "employeeName",
                         employee_name, sizeof(employee_name), &len);
    phx_settings_get_str(PHX_SETTINGS_GROUP_QC, "qcDate", qc_date, sizeof(qc_date), &len);
    phx_settings_get_u8(PHX_SETTINGS_GROUP_USER, "wifiEnabled", &wifi_enabled);
    phx_settings_get_u8(PHX_SETTINGS_GROUP_USER, "soundEnabled", &sound_enabled);
    phx_settings_get_u8(PHX_SETTINGS_GROUP_USER, "displayBrightness", &display_brightness);
    if (display_brightness > 100) display_brightness = 100;

    char locale_json[64];
    char timezone_json[96];
    char date_json[64];
    char time_json[32];
    char number_json[32];
    char units_json[32];
    char employee_json[(PHX_EMPLOYEE_NAME_MAX_LEN + 1) * 2];
    char qc_json[64];
    json_escape_value(locale, locale_json, sizeof(locale_json));
    json_escape_value(timezone, timezone_json, sizeof(timezone_json));
    json_escape_value(date_format, date_json, sizeof(date_json));
    json_escape_value(time_format, time_json, sizeof(time_json));
    json_escape_value(number_format, number_json, sizeof(number_json));
    json_escape_value(units, units_json, sizeof(units_json));
    json_escape_value(employee_name, employee_json, sizeof(employee_json));
    json_escape_value(qc_date, qc_json, sizeof(qc_json));

    char line[768];
    int n = snprintf(line, sizeof(line),
                     "{\"op\":\"" PHX_DISPLAY_OP_SETTINGS_SNAPSHOT "\","
                     "\"locale\":\"%s\",\"timezone\":\"%s\","
                     "\"dateFormat\":\"%s\",\"timeFormat\":\"%s\","
                     "\"numberFormat\":\"%s\",\"units\":\"%s\","
                     "\"employeeName\":\"%s\",\"qcDate\":\"%s\","
                     "\"wifiEnabled\":%s,\"soundEnabled\":%s,"
                     "\"displayBrightness\":%u}",
                     locale_json,
                     timezone_json,
                     date_json,
                     time_json,
                     number_json,
                     units_json,
                     employee_json,
                     qc_json,
                     wifi_enabled ? "true" : "false",
                     sound_enabled ? "true" : "false",
                     (unsigned)display_brightness);
    if (n > 0 && n < (int)sizeof(line)) {
        display_send_line(line);
    }
}

static void make_results_list_result(const phx_request_t *req, char *buf, size_t cap) {
    uint32_t page_u32 = 0;
    uint32_t page_size_u32 = 10;
    request_get_u32_param(req, "page", &page_u32);
    request_get_u32_param(req, "pageSize", &page_size_u32);
    if (page_size_u32 == 0) page_size_u32 = 10;
    if (page_size_u32 > 12) page_size_u32 = 12;

    phx_result_record_t records[12];
    uint16_t total_pages = 1;
    uint16_t written = phx_results_page((uint16_t)page_u32,
                                        (uint16_t)page_size_u32,
                                        records,
                                        (uint16_t)(sizeof(records) / sizeof(records[0])),
                                        &total_pages);
    size_t pos = 0;
    if (!append_json(buf, cap, &pos,
                     "{\"count\":%u,\"page\":%u,\"pageSize\":%u,"
                     "\"totalPages\":%u,\"persistence\":\"%s\",\"records\":[",
                     (unsigned)phx_results_count(),
                     (unsigned)page_u32,
                     (unsigned)page_size_u32,
                     (unsigned)total_pages,
                     phx_results_persistence_enabled() ? "nvs" : "ram")) {
        return;
    }

    for (uint16_t i = 0; i < written; ++i) {
        char rec_json[320];
        phx_results_export_json(&records[i], rec_json, sizeof(rec_json));
        if (!append_json(buf, cap, &pos, "%s%s", i ? "," : "", rec_json)) {
            return;
        }
    }
    append_json(buf, cap, &pos, "]}");
}

static bool make_results_get_result(const phx_request_t *req, char *buf, size_t cap) {
    uint32_t record_id = 0;
    if (!request_get_u32_param(req, "recordId", &record_id)) {
        return false;
    }
    phx_result_record_t rec;
    if (!phx_results_get_by_id(record_id, &rec)) {
        return false;
    }
    return phx_results_export_json(&rec, buf, cap) > 0;
}

static bool make_results_delete_result(const phx_request_t *req, char *buf, size_t cap) {
    uint32_t record_id = 0;
    if (!request_get_u32_param(req, "recordId", &record_id)) {
        return false;
    }
    bool deleted = phx_results_delete_by_id(record_id);
    snprintf(buf, cap, "{\"deleted\":%s,\"recordId\":%u,\"count\":%u}",
             deleted ? "true" : "false",
             (unsigned)record_id,
             (unsigned)phx_results_count());
    return deleted;
}

static bool make_run_context_set_result(const phx_request_t *req, char *buf, size_t cap,
                                        const char **error_code,
                                        char *error_message,
                                        size_t error_message_cap) {
    char patient_number[PHX_PATIENT_NUMBER_MAX] = {0};
    char sex[8] = {0};
    uint32_t age = 0;

    if (!request_get_string_param(req, "patientNumber", patient_number, sizeof(patient_number)) &&
        !request_get_string_param(req, "patient_number", patient_number, sizeof(patient_number))) {
        if (error_code) *error_code = PHX_ERR_INVALID_PARAM;
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "missing patientNumber");
        }
        return false;
    }

    request_get_string_param(req, "sex", sex, sizeof(sex));
    bool age_set = request_get_u32_param(req, "age", &age) ||
                   request_get_u32_param(req, "ageYears", &age);
    if (age > UINT16_MAX) age_set = false;

    if (!phx_run_context_set(&s_run_ctx, patient_number, phx_sex_from_str(sex),
                             (uint16_t)age, age_set)) {
        if (error_code) *error_code = PHX_ERR_INVALID_PARAM;
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap,
                     "invalid pseudonymous patient number");
        }
        return false;
    }

    char ctx_json[128];
    phx_run_context_to_json(&s_run_ctx, ctx_json, sizeof(ctx_json));
    snprintf(buf, cap, "{\"accepted\":true,\"runContext\":%s}", ctx_json);
    return true;
}

static void make_timer_status_result(char *buf, size_t cap) {
    uint32_t now = (uint32_t)uptime_ms();
    snprintf(buf, cap,
             "{\"enabled\":%s,\"state\":\"%s\",\"durationMs\":%u,"
             "\"elapsedMs\":%u,\"remainingMs\":%u,\"fired\":%s}",
             s_incubation_timer.enabled ? "true" : "false",
             phx_timer_state_str(phx_timer_state(&s_incubation_timer)),
             (unsigned)s_incubation_timer.duration_ms,
             (unsigned)phx_timer_elapsed_ms(&s_incubation_timer, now),
             (unsigned)phx_timer_remaining_ms(&s_incubation_timer, now),
             s_incubation_timer.fired_latched ? "true" : "false");
}

static void make_timer_configure_result(const phx_request_t *req, char *buf, size_t cap) {
    bool enabled = false;
    uint32_t seconds = 0;

    if (request_get_bool_param(req, "enabled", &enabled)) {
        phx_timer_set_enabled(&s_incubation_timer, enabled);
    }
    if (request_get_u32_param(req, "incubationSeconds", &seconds) ||
        request_get_u32_param(req, "seconds", &seconds)) {
        phx_timer_configure(&s_incubation_timer, seconds);
    }

    char status[160];
    make_timer_status_result(status, sizeof(status));
    snprintf(buf, cap, "{\"accepted\":true,\"timer\":%s}", status);
}

static bool make_timer_start_result(const phx_request_t *req, char *buf, size_t cap,
                                    const char **error_code,
                                    char *error_message,
                                    size_t error_message_cap) {
    uint32_t seconds = 0;
    if (request_get_u32_param(req, "incubationSeconds", &seconds) ||
        request_get_u32_param(req, "seconds", &seconds)) {
        phx_timer_configure(&s_incubation_timer, seconds);
    }

    if (!phx_timer_start(&s_incubation_timer, (uint32_t)uptime_ms())) {
        if (error_code) *error_code = PHX_ERR_INVALID_PARAM;
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap,
                     "timer disabled or incubationSeconds missing");
        }
        return false;
    }

    char status[160];
    make_timer_status_result(status, sizeof(status));
    snprintf(buf, cap, "{\"accepted\":true,\"timer\":%s}", status);
    return true;
}

static void make_wifi_status_result(char *buf, size_t cap) {
    phx_wifi_status_t st = phx_wifi_get_status();
    char ssid_json[PHX_WIFI_SSID_MAX_LEN * 2 + 2];
    char ip_json[sizeof(st.ip_address) * 2 + 2];
    char ssid_field[PHX_WIFI_SSID_MAX_LEN * 2 + 4];
    char ip_field[sizeof(st.ip_address) * 2 + 4];
    json_escape_value(st.ssid, ssid_json, sizeof(ssid_json));
    json_escape_value(st.ip_address, ip_json, sizeof(ip_json));
    if (st.ssid[0]) snprintf(ssid_field, sizeof(ssid_field), "\"%s\"", ssid_json);
    else snprintf(ssid_field, sizeof(ssid_field), "null");
    if (st.ip_address[0]) snprintf(ip_field, sizeof(ip_field), "\"%s\"", ip_json);
    else snprintf(ip_field, sizeof(ip_field), "null");
    snprintf(buf, cap,
             "{\"enabled\":true,\"state\":\"%s\",\"connected\":%s,"
             "\"ssid\":%s,\"ip\":%s,\"rssi\":%d,\"channel\":%u,"
             "\"haveCredentials\":%s,\"lastError\":%d}",
             phx_wifi_state_str(st.state),
             st.state == PHX_WIFI_STATE_CONNECTED ? "true" : "false",
             ssid_field,
             ip_field,
             (int)st.rssi,
             (unsigned)st.channel,
             st.have_credentials ? "true" : "false",
             (int)st.last_error);
}

static void make_wifi_action_result(esp_err_t err, char *buf, size_t cap) {
    snprintf(buf, cap, "{\"accepted\":%s,\"error\":%d}", err == ESP_OK ? "true" : "false", (int)err);
}

static void make_logs_result(char *buf, size_t cap) {
    uint32_t head = phx_audit_head_seq();
    uint32_t count = phx_audit_count();
    uint32_t take = count > 6 ? 6 : count;
    uint32_t first = head >= take ? head - take : 0;
    size_t pos = 0;
    int n = snprintf(buf + pos, cap - pos,
                     "{\"head\":%u,\"count\":%u,\"events\":[",
                     (unsigned)head,
                     (unsigned)count);
    if (n < 0 || (size_t)n >= cap - pos) {
        if (cap) buf[0] = 0;
        return;
    }
    pos += (size_t)n;

    for (uint32_t seq = first; seq < head && pos + 2 < cap; ++seq) {
        phx_audit_event_t ev;
        if (phx_audit_read(seq, &ev) != ESP_OK) continue;
        char detail[PHX_AUDIT_DETAIL_LEN * 2];
        json_escape_value(ev.detail, detail, sizeof(detail));
        n = snprintf(buf + pos, cap - pos,
                     "%s{\"seq\":%u,\"kind\":\"%s\",\"severity\":\"%s\","
                     "\"code\":%u,\"uptimeMs\":%u,\"detail\":\"%s\"}",
                     seq == first ? "" : ",",
                     (unsigned)ev.seq,
                     phx_audit_kind_str(ev.kind),
                     phx_audit_severity_str(ev.severity),
                     (unsigned)ev.code,
                     (unsigned)ev.uptime_ms,
                     detail);
        if (n < 0 || (size_t)n >= cap - pos) break;
        pos += (size_t)n;
    }
    snprintf(buf + pos, cap - pos, "],\"complete\":true}");
}

static bool make_cartridge_store_result(const phx_request_t *req,
                                        char *buf,
                                        size_t cap,
                                        const char **error_code,
                                        char *error_message,
                                        size_t error_message_cap) {
    if (error_code) *error_code = PHX_ERR_INVALID_PARAM;
    if (error_message && error_message_cap) {
        snprintf(error_message, error_message_cap, "missing binaryMetadata");
    }

    size_t byte_count = 0;
    const char *source = "unknown";
    if (!request_get_binary_metadata_param(req,
                                           s_binary_metadata_buffer,
                                           sizeof(s_binary_metadata_buffer),
                                           &byte_count,
                                           &source)) {
        return false;
    }
    if (byte_count == 0) {
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "empty cartridge metadata");
        }
        return false;
    }

    size_t metadata_len = 0;
    phx_cart_status_t status = phx_cart_metadata_total_length_from_header(
        s_binary_metadata_buffer, byte_count, &metadata_len);
    if (status != PHX_CART_OK) {
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "metadata header %s",
                     phx_cart_status_str(status));
        }
        return false;
    }

    phx_cart_metadata_t meta;
    status = phx_cart_metadata_decode(s_binary_metadata_buffer, metadata_len, &meta);
    if (status != PHX_CART_OK) {
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "metadata decode %s",
                     phx_cart_status_str(status));
        }
        return false;
    }

    esp_err_t e = phx_nfc_write_cartridge_metadata(s_binary_metadata_buffer, metadata_len);
    if (e != ESP_OK) {
        if (error_code) {
            *error_code = (e == ESP_ERR_NOT_SUPPORTED) ? PHX_ERR_NOT_SUPPORTED : PHX_ERR_IO_ERROR;
        }
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "metadata storage write failed");
        }
        return false;
    }

    phx_audit_append(PHX_AUDIT_USER_DEFINED, PHX_AUDIT_SEVERITY_INFO,
                     (uint32_t)metadata_len, "cartridge metadata stored");

    char metadata_json[768];
    make_cart_metadata_summary_json(&meta, metadata_json, sizeof(metadata_json));
    snprintf(buf, cap,
             "{\"stored\":true,\"source\":\"%s\",\"bytesReceived\":%u,"
             "\"bytesStored\":%u,\"decodeStatus\":\"OK\",\"metadata\":%s}",
             source,
             (unsigned)byte_count,
             (unsigned)metadata_len,
             metadata_json);
    return true;
}

static bool make_cartridge_clear_result(char *buf,
                                        size_t cap,
                                        const char **error_code,
                                        char *error_message,
                                        size_t error_message_cap) {
    esp_err_t e = phx_nfc_clear_cartridge_metadata();
    if (e != ESP_OK) {
        if (error_code) {
            *error_code = (e == ESP_ERR_NOT_SUPPORTED) ? PHX_ERR_NOT_SUPPORTED : PHX_ERR_IO_ERROR;
        }
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "cartridge metadata clear failed");
        }
        return false;
    }
    phx_cart_mount_eject();
    phx_audit_append(PHX_AUDIT_USER_DEFINED, PHX_AUDIT_SEVERITY_INFO,
                     0, "cartridge metadata cleared");
    snprintf(buf, cap, "{\"cleared\":true,\"frontend\":\"%s\"}",
             phx_nfc_frontend_str(phx_nfc_active_frontend()));
    return true;
}

static void envelope_put_handler_result(const char *req_id, int n,
                                        const char *result) {
    if (n < 0) {
        envelope_put_error(req_id, PHX_ERR_IO_ERROR, "handler failed");
        return;
    }
    envelope_put_response(req_id, result ? result : "{}");
}

static bool ota_component_from_string(const char *value, phx_ota_component_t *out) {
    if (!value || !out) return false;
    if (strcmp(value, "reader") == 0) {
        *out = PHX_OTA_COMP_READER;
        return true;
    }
    if (strcmp(value, "display") == 0) {
        *out = PHX_OTA_COMP_DISPLAY;
        return true;
    }
    if (strcmp(value, "bootloader") == 0) {
        *out = PHX_OTA_COMP_BOOTLOADER;
        return true;
    }
    if (strcmp(value, "partition_table") == 0 || strcmp(value, "partitionTable") == 0) {
        *out = PHX_OTA_COMP_PARTITION_TABLE;
        return true;
    }
    return false;
}

static bool get_string_param_alias(const phx_request_t *req,
                                   const char *a, const char *b,
                                   char *dst, size_t dst_cap) {
    if (request_get_string_param(req, a, dst, dst_cap)) return true;
    return b && request_get_string_param(req, b, dst, dst_cap);
}

static bool get_u32_param_alias(const phx_request_t *req,
                                const char *a, const char *b,
                                uint32_t *out) {
    if (request_get_u32_param(req, a, out)) return true;
    return b && request_get_u32_param(req, b, out);
}

static bool get_i64_param_alias(const phx_request_t *req,
                                const char *a, const char *b,
                                int64_t *out) {
    if (request_get_i64_param(req, a, out)) return true;
    return b && request_get_i64_param(req, b, out);
}

static bool json_appendf(char *buf, size_t cap, size_t *pos, const char *fmt, ...) {
    if (!buf || cap == 0u || !pos || *pos >= cap) return false;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf + *pos, cap - *pos, fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= cap - *pos) {
        buf[cap - 1u] = '\0';
        return false;
    }
    *pos += (size_t)n;
    return true;
}

static const char *metadata_store_error_str(esp_err_t e) {
    if (e == ESP_OK) return "ok";
    if (e == ESP_ERR_NOT_FOUND) return "not_found";
#ifdef ESP_ERR_NVS_NOT_FOUND
    if (e == ESP_ERR_NVS_NOT_FOUND) return "not_found";
#endif
    if (e == ESP_ERR_NOT_SUPPORTED) return "not_supported";
    if (e == ESP_ERR_INVALID_ARG) return "invalid_arg";
    if (e == ESP_ERR_INVALID_SIZE) return "invalid_size";
    if (e == ESP_ERR_INVALID_VERSION) return "invalid_version";
    if (e == ESP_ERR_INVALID_CRC) return "invalid_crc";
    if (e == ESP_ERR_NO_MEM) return "no_mem";
    return "io_error";
}

static const char *metadata_store_error_code(esp_err_t e) {
    if (e == ESP_ERR_NOT_SUPPORTED) return PHX_ERR_NOT_SUPPORTED;
    if (e == ESP_ERR_INVALID_ARG || e == ESP_ERR_INVALID_SIZE ||
        e == ESP_ERR_INVALID_VERSION || e == ESP_ERR_INVALID_CRC) {
        return PHX_ERR_INVALID_PARAM;
    }
    return PHX_ERR_IO_ERROR;
}

static const char *metadata_status_error_code(phx_meta_status_t st) {
    switch (st) {
        case PHX_META_ERR_FULL:
            return PHX_ERR_IO_ERROR;
        case PHX_META_ERR_BUFFER_TOO_SMALL:
            return PHX_ERR_IO_ERROR;
        default:
            return PHX_ERR_INVALID_PARAM;
    }
}

static bool metadata_symbology_from_text(const char *text,
                                         phx_identity_symbology_t *out) {
    if (!out) return false;
    if (!text || !text[0] || strcmp(text, "datamatrix") == 0 ||
        strcmp(text, "data_matrix") == 0 || strcmp(text, "dm") == 0) {
        *out = PHX_ID_SYM_DATAMATRIX;
        return true;
    }
    if (strcmp(text, "code128") == 0 || strcmp(text, "code_128") == 0) {
        *out = PHX_ID_SYM_CODE128;
        return true;
    }
    if (strcmp(text, "qr") == 0 || strcmp(text, "qrcode") == 0) {
        *out = PHX_ID_SYM_QR;
        return true;
    }
    if (strcmp(text, "unknown") == 0) {
        *out = PHX_ID_SYM_UNKNOWN;
        return true;
    }
    return false;
}

static bool make_barcode_scan_result(const phx_request_t *req,
                                     char *buf,
                                     size_t cap,
                                     const char **error_code,
                                     char *error_message,
                                     size_t error_message_cap) {
    if (error_code) *error_code = PHX_ERR_INVALID_PARAM;
    char payload[PHX_ID_RAW_MAX + 1u] = {0};
    if (!get_string_param_alias(req, "payload", "scanPayload",
                                payload, sizeof(payload)) &&
        !request_get_string_param(req, "identityPayload", payload, sizeof(payload))) {
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "missing payload");
        }
        return false;
    }

    char sym_text[24] = {0};
    request_get_string_param(req, "symbology", sym_text, sizeof(sym_text));
    phx_identity_symbology_t sym = PHX_ID_SYM_DATAMATRIX;
    if (!metadata_symbology_from_text(sym_text, &sym)) {
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "unsupported symbology");
        }
        return false;
    }

    char purpose_text[32] = "cartridge";
    request_get_string_param(req, "purpose", purpose_text, sizeof(purpose_text));
    phx_barcode_purpose_t purpose = PHX_BARCODE_PURPOSE_CARTRIDGE;
    if (!phx_barcode_purpose_from_str(purpose_text, &purpose)) {
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "unsupported barcode purpose");
        }
        return false;
    }

    uint32_t confidence = 100u;
    uint32_t minimum = 60u;
    get_u32_param_alias(req, "confidencePct", "confidence", &confidence);
    get_u32_param_alias(req, "minConfidencePct", "minConfidence", &minimum);
    if (confidence > 100u || minimum > 100u) {
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "confidence out of range");
        }
        return false;
    }

    char source[PHX_BARCODE_SOURCE_MAX + 1u] = "host_envelope";
    request_get_string_param(req, "source", source, sizeof(source));
    bool mirrored = false;
    bool inverted = false;
    request_get_bool_param(req, "mirrored", &mirrored);
    request_get_bool_param(req, "inverted", &inverted);

    uint32_t image_w = 0u, image_h = 0u, x = 0u, y = 0u, w = 0u, h = 0u;
    get_u32_param_alias(req, "imageWidth", "width", &image_w);
    get_u32_param_alias(req, "imageHeight", "height", &image_h);
    request_get_u32_param(req, "bboxX", &x);
    request_get_u32_param(req, "bboxY", &y);
    request_get_u32_param(req, "bboxW", &w);
    request_get_u32_param(req, "bboxH", &h);
    if (image_w > UINT16_MAX || image_h > UINT16_MAX ||
        x > UINT16_MAX || y > UINT16_MAX || w > UINT16_MAX || h > UINT16_MAX) {
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "image/bbox value out of range");
        }
        return false;
    }

    phx_barcode_scan_input_t input = {
        .payload = payload,
        .symbology = sym,
        .confidence_pct = (uint8_t)confidence,
        .min_confidence_pct = (uint8_t)minimum,
        .purpose = purpose,
        .source = source,
        .mirrored = mirrored,
        .inverted = inverted,
        .image_width = (uint16_t)image_w,
        .image_height = (uint16_t)image_h,
        .bbox_x = (uint16_t)x,
        .bbox_y = (uint16_t)y,
        .bbox_w = (uint16_t)w,
        .bbox_h = (uint16_t)h,
    };

    phx_barcode_scan_result_t result = phx_barcode_scan_evaluate(&input);
    int n = phx_barcode_scan_to_json(&result, buf, cap);
    if (n < 0) {
        if (error_code) *error_code = PHX_ERR_IO_ERROR;
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "barcode json failed");
        }
        return false;
    }
    return true;
}

/* C-152: multi-candidate decode bridge. With no pixel-decoder backend
 * registered on this build, an accepted result requires a host-provided
 * (already-decoded) candidate; otherwise the decode is `not_available`. */
static bool make_barcode_decode_result(const phx_request_t *req,
                                       char *buf,
                                       size_t cap,
                                       const char **error_code,
                                       char *error_message,
                                       size_t error_message_cap) {
    if (error_code) *error_code = PHX_ERR_INVALID_PARAM;

    char purpose_text[32] = "cartridge";
    request_get_string_param(req, "purpose", purpose_text, sizeof(purpose_text));
    phx_barcode_purpose_t purpose = PHX_BARCODE_PURPOSE_CARTRIDGE;
    if (!phx_barcode_purpose_from_str(purpose_text, &purpose)) {
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "unsupported barcode purpose");
        }
        return false;
    }

    uint32_t minimum = 0u;   /* 0 -> evaluator default (60) */
    get_u32_param_alias(req, "minConfidencePct", "minConfidence", &minimum);
    if (minimum > 100u) {
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "minConfidencePct out of range");
        }
        return false;
    }

    phx_decode_request_t dreq;
    memset(&dreq, 0, sizeof(dreq));
    dreq.purpose = purpose;
    dreq.min_confidence_pct = (uint8_t)minimum;

    /* Optional single host-decoded candidate (display app / external scanner). */
    phx_decode_candidate_t host_cand;
    memset(&host_cand, 0, sizeof(host_cand));
    char payload[PHX_DECODE_PAYLOAD_MAX + 1u] = {0};
    bool have_payload =
        get_string_param_alias(req, "payload", "scanPayload", payload, sizeof(payload)) ||
        request_get_string_param(req, "identityPayload", payload, sizeof(payload));
    if (have_payload) {
        char sym_text[24] = {0};
        request_get_string_param(req, "symbology", sym_text, sizeof(sym_text));
        phx_identity_symbology_t sym = PHX_ID_SYM_DATAMATRIX;
        if (!metadata_symbology_from_text(sym_text, &sym)) {
            if (error_message && error_message_cap) {
                snprintf(error_message, error_message_cap, "unsupported symbology");
            }
            return false;
        }
        uint32_t confidence = 100u;
        get_u32_param_alias(req, "confidencePct", "confidence", &confidence);
        if (confidence > 100u) {
            if (error_message && error_message_cap) {
                snprintf(error_message, error_message_cap, "confidence out of range");
            }
            return false;
        }
        uint32_t x = 0u, y = 0u, w = 0u, h = 0u;
        request_get_u32_param(req, "bboxX", &x);
        request_get_u32_param(req, "bboxY", &y);
        request_get_u32_param(req, "bboxW", &w);
        request_get_u32_param(req, "bboxH", &h);
        if (x > UINT16_MAX || y > UINT16_MAX || w > UINT16_MAX || h > UINT16_MAX) {
            if (error_message && error_message_cap) {
                snprintf(error_message, error_message_cap, "bbox value out of range");
            }
            return false;
        }
        char source[PHX_DECODE_SOURCE_MAX + 1u] = "host_envelope";
        request_get_string_param(req, "source", source, sizeof(source));
        request_get_bool_param(req, "mirrored", &host_cand.mirrored);
        request_get_bool_param(req, "inverted", &host_cand.inverted);
        snprintf(host_cand.payload, sizeof(host_cand.payload), "%s", payload);
        snprintf(host_cand.source, sizeof(host_cand.source), "%s", source);
        host_cand.symbology = sym;
        host_cand.confidence_pct = (uint8_t)confidence;
        host_cand.bbox_x = (uint16_t)x;
        host_cand.bbox_y = (uint16_t)y;
        host_cand.bbox_w = (uint16_t)w;
        host_cand.bbox_h = (uint16_t)h;
        dreq.host_candidates = &host_cand;
        dreq.host_candidate_count = 1;
    }

    phx_decode_result_t decoded = phx_barcode_decode_run(&dreq);
    int n = phx_barcode_decode_to_json(&decoded, buf, (int)cap);
    if (n < 0) {
        if (error_code) *error_code = PHX_ERR_IO_ERROR;
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "barcode decode json failed");
        }
        return false;
    }
    return true;
}

static bool metadata_identity_from_request(const phx_request_t *req,
                                           phx_identity_t *identity,
                                           char *error_message,
                                           size_t error_message_cap) {
    char payload[PHX_ID_RAW_MAX + 1u] = {0};
    if (!get_string_param_alias(req, "identityPayload", "payload",
                                payload, sizeof(payload))) {
        char lot[PHX_ID_LOT_MAX + 1u] = {0};
        char ref[PHX_ID_REF_MAX + 1u] = {0};
        char gtin[PHX_ID_GTIN_MAX + 1u] = {0};
        request_get_string_param(req, "gtin", gtin, sizeof(gtin));
        if (!get_string_param_alias(req, "lot", "metadataLot", lot, sizeof(lot)) ||
            !get_string_param_alias(req, "ref", "metadataRef", ref, sizeof(ref))) {
            if (error_message && error_message_cap) {
                snprintf(error_message, error_message_cap,
                         "missing identityPayload or lot/ref");
            }
            return false;
        }
        snprintf(payload, sizeof(payload), "role=cartridge;gtin=%s;lot=%s;ref=%s",
                 gtin, lot, ref);
    }

    char sym_text[24] = {0};
    request_get_string_param(req, "symbology", sym_text, sizeof(sym_text));
    phx_identity_symbology_t sym = PHX_ID_SYM_DATAMATRIX;
    if (!metadata_symbology_from_text(sym_text, &sym)) {
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "unsupported symbology");
        }
        return false;
    }

    phx_identity_status_t id_status = phx_identity_parse(sym, payload, identity);
    if (id_status != PHX_ID_OK) {
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "identity %s",
                     phx_identity_status_str(id_status));
        }
        return false;
    }
    return true;
}

static bool metadata_test_name_from_request(const phx_request_t *req,
                                            char *test_name,
                                            size_t cap,
                                            char *error_message,
                                            size_t error_message_cap) {
    if (get_string_param_alias(req, "testName", "test", test_name, cap) &&
        test_name[0]) {
        return true;
    }
    if (error_message && error_message_cap) {
        snprintf(error_message, error_message_cap, "missing testName");
    }
    return false;
}

static bool metadata_from_request(const phx_request_t *req,
                                  const phx_identity_t *identity,
                                  phx_cart_metadata_t *meta,
                                  char *error_message,
                                  size_t error_message_cap) {
    size_t byte_count = 0u;
    const char *source = NULL;
    phx_cart_metadata_init(meta);
    if (request_get_binary_metadata_param(req,
                                          s_binary_metadata_buffer,
                                          sizeof(s_binary_metadata_buffer),
                                          &byte_count,
                                          &source)) {
        size_t metadata_len = 0u;
        phx_cart_status_t status = phx_cart_metadata_total_length_from_header(
            s_binary_metadata_buffer, byte_count, &metadata_len);
        if (status == PHX_CART_OK) {
            status = phx_cart_metadata_decode(s_binary_metadata_buffer,
                                              metadata_len,
                                              meta);
        }
        if (status != PHX_CART_OK) {
            if (error_message && error_message_cap) {
                snprintf(error_message, error_message_cap, "metadata %s",
                         phx_cart_status_str(status));
            }
            return false;
        }
        (void)source;
        return true;
    }

    char lot[PHX_CART_LOT_LEN] = {0};
    char ref[PHX_CART_REF_LEN] = {0};
    char name[PHX_CART_NAME_LEN] = {0};
    get_string_param_alias(req, "metadataLot", "lot", lot, sizeof(lot));
    get_string_param_alias(req, "metadataRef", "ref", ref, sizeof(ref));
    get_string_param_alias(req, "metadataName", "testName", name, sizeof(name));
    if (!lot[0] && identity) {
        size_t id_lot_len = strlen(identity->lot);
        if (id_lot_len >= sizeof(lot)) {
            if (error_message && error_message_cap) {
                snprintf(error_message, error_message_cap, "metadataLot too long");
            }
            return false;
        }
        memcpy(lot, identity->lot, id_lot_len + 1u);
    }
    if (!ref[0] && identity) {
        size_t id_ref_len = strlen(identity->ref);
        if (id_ref_len >= sizeof(ref)) {
            if (error_message && error_message_cap) {
                snprintf(error_message, error_message_cap, "metadataRef too long");
            }
            return false;
        }
        memcpy(ref, identity->ref, id_ref_len + 1u);
    }
    if (!lot[0] || !ref[0]) {
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "missing metadataLot/ref");
        }
        return false;
    }

    memcpy(meta->lot, lot, strlen(lot) + 1u);
    memcpy(meta->ref_number, ref, strlen(ref) + 1u);
    if (name[0]) {
        memcpy(meta->name, name, strlen(name) + 1u);
    } else {
        memcpy(meta->name, "imported", sizeof("imported"));
    }

    uint32_t value = 0u;
    if (get_u32_param_alias(req, "metadataId", "metadata_id", &value)) {
        meta->metadata_id = value;
    }
    if (get_u32_param_alias(req, "expirationYear", "expiration_year", &value)) {
        if (value >= 2000u && value <= 2255u) value -= 2000u;
        if (value > 255u) {
            if (error_message && error_message_cap) {
                snprintf(error_message, error_message_cap, "invalid expirationYear");
            }
            return false;
        }
        meta->expiration_year = (uint8_t)value;
    }
    if (get_u32_param_alias(req, "expirationMonth", "expiration_month", &value)) {
        if (value > 12u) {
            if (error_message && error_message_cap) {
                snprintf(error_message, error_message_cap, "invalid expirationMonth");
            }
            return false;
        }
        meta->expiration_month = (uint8_t)value;
    }
    return true;
}

static void metadata_date_from_request(const phx_request_t *req,
                                       uint16_t *year,
                                       uint8_t *month,
                                       uint8_t *day) {
    uint32_t value = 0u;
    if (year) *year = 0u;
    if (month) *month = 0u;
    if (day) *day = 0u;
    if (get_u32_param_alias(req, "currentYear", "year", &value) && year && value <= 9999u) {
        *year = (uint16_t)value;
    }
    if (get_u32_param_alias(req, "currentMonth", "month", &value) && month && value <= 12u) {
        *month = (uint8_t)value;
    }
    if (get_u32_param_alias(req, "currentDay", "day", &value) && day && value <= 31u) {
        *day = (uint8_t)value;
    }
}

static bool onboarding_expect_from_request(const phx_request_t *req,
                                           phx_identity_cartridge_expect_t *out,
                                           char *error_message,
                                           size_t error_message_cap) {
    if (!out) return false;
    char value[32] = "patient";
    request_get_string_param(req, "expected", value, sizeof(value));
    if (strcmp(value, "patient") == 0) {
        *out = PHX_ID_EXPECT_PATIENT;
        return true;
    }
    if (strcmp(value, "qc_any") == 0 || strcmp(value, "qc") == 0) {
        *out = PHX_ID_EXPECT_QC_ANY;
        return true;
    }
    if (strcmp(value, "qc_colorimetric") == 0 || strcmp(value, "qc-c") == 0 ||
        strcmp(value, "qcc") == 0) {
        *out = PHX_ID_EXPECT_QC_COLORIMETRIC;
        return true;
    }
    if (strcmp(value, "qc_fluorescent") == 0 || strcmp(value, "qc-f") == 0 ||
        strcmp(value, "qcf") == 0) {
        *out = PHX_ID_EXPECT_QC_FLUORESCENT;
        return true;
    }
    if (error_message && error_message_cap) {
        snprintf(error_message, error_message_cap, "unsupported expected cartridge type");
    }
    return false;
}

static bool make_cartridge_preflight_result(const phx_request_t *req,
                                            char *buf,
                                            size_t cap,
                                            const char **error_code,
                                            char *error_message,
                                            size_t error_message_cap) {
    if (error_code) *error_code = PHX_ERR_INVALID_PARAM;
    phx_identity_t identity;
    char test_name[PHX_META_TEST_MAX + 1u] = {0};
    phx_identity_cartridge_expect_t expected = PHX_ID_EXPECT_PATIENT;
    if (!metadata_identity_from_request(req, &identity, error_message, error_message_cap) ||
        !metadata_test_name_from_request(req, test_name, sizeof(test_name),
                                         error_message, error_message_cap) ||
        !onboarding_expect_from_request(req, &expected,
                                        error_message, error_message_cap)) {
        return false;
    }

    uint16_t year = 0u;
    uint8_t month = 0u;
    uint8_t day = 0u;
    metadata_date_from_request(req, &year, &month, &day);

    phx_onboard_input_t input = {
        .cache = &s_metadata_cache,
        .identity = &identity,
        .test_name = test_name,
        .expected = expected,
        .current_year = year,
        .current_month = month,
        .current_day = day,
    };
    phx_onboard_result_t result = phx_cartridge_onboarding_evaluate(&input);
    int n = phx_cartridge_onboarding_to_json(&result, buf, cap);
    if (n < 0) {
        if (error_code) *error_code = PHX_ERR_IO_ERROR;
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "preflight json failed");
        }
        return false;
    }
    return true;
}

static uint8_t metadata_cache_used_count(const phx_meta_cache_t *cache) {
    uint8_t count = 0u;
    if (!cache) return 0u;
    for (uint8_t i = 0u; i < PHX_META_CACHE_MAX; ++i) {
        if (cache->records[i].used) count++;
    }
    return count;
}

static int make_metadata_cache_status_result(char *buf, size_t cap) {
    if (!buf || cap == 0u) return -1;
    size_t pos = 0u;
    bool present = phx_metadata_cache_store_present();
    if (!json_appendf(buf, cap, &pos,
                      "{\"loaded\":%s,\"present\":%s,\"loadStatus\":\"%s\","
                      "\"slotsUsed\":%u,\"maxSlots\":%u,\"blobBytes\":%u,"
                      "\"patientData\":false,\"records\":[",
                      s_metadata_cache_loaded ? "true" : "false",
                      present ? "true" : "false",
                      metadata_store_error_str(s_metadata_cache_load_err),
                      (unsigned)metadata_cache_used_count(&s_metadata_cache),
                      (unsigned)PHX_META_CACHE_MAX,
                      (unsigned)PHX_META_STORE_BLOB_BYTES)) {
        return -1;
    }

    bool first = true;
    for (uint8_t i = 0u; i < PHX_META_CACHE_MAX; ++i) {
        const phx_meta_record_t *rec = &s_metadata_cache.records[i];
        if (!rec->used) continue;
        char test[PHX_META_TEST_MAX * 2u + 2u];
        char gtin[PHX_ID_GTIN_MAX * 2u + 2u];
        char lot[PHX_ID_LOT_MAX * 2u + 2u];
        char ref[PHX_ID_REF_MAX * 2u + 2u];
        json_escape_value(rec->key.test, test, sizeof(test));
        json_escape_value(rec->key.gtin, gtin, sizeof(gtin));
        json_escape_value(rec->key.lot, lot, sizeof(lot));
        json_escape_value(rec->key.ref, ref, sizeof(ref));
        if (!json_appendf(buf, cap, &pos,
                          "%s{\"slot\":%u,\"test\":\"%s\",\"gtin\":\"%s\","
                          "\"lot\":\"%s\",\"ref\":\"%s\",\"metadataId\":%u,"
                          "\"supported\":%s,\"expirationYear\":%u,"
                          "\"expirationMonth\":%u,\"importedAtCounter\":%u}",
                          first ? "" : ",",
                          (unsigned)i,
                          test,
                          gtin,
                          lot,
                          ref,
                          (unsigned)rec->metadata_id,
                          rec->supported ? "true" : "false",
                          rec->expiration_year ? (unsigned)(2000u + rec->expiration_year) : 0u,
                          (unsigned)rec->expiration_month,
                          (unsigned)rec->imported_at_counter)) {
            return -1;
        }
        first = false;
    }
    if (!json_appendf(buf, cap, &pos, "]}")) return -1;
    return (int)pos;
}

static bool make_metadata_cache_lookup_result(const phx_request_t *req,
                                              char *buf,
                                              size_t cap,
                                              const char **error_code,
                                              char *error_message,
                                              size_t error_message_cap) {
    if (error_code) *error_code = PHX_ERR_INVALID_PARAM;
    phx_identity_t identity;
    char test_name[PHX_META_TEST_MAX + 1u] = {0};
    if (!metadata_identity_from_request(req, &identity, error_message, error_message_cap) ||
        !metadata_test_name_from_request(req, test_name, sizeof(test_name),
                                         error_message, error_message_cap)) {
        return false;
    }

    uint16_t year = 0u;
    uint8_t month = 0u;
    uint8_t day = 0u;
    metadata_date_from_request(req, &year, &month, &day);
    phx_meta_decision_t decision =
        phx_meta_cache_lookup(&s_metadata_cache, &identity, test_name, year, month, day);

    char decision_json[512];
    size_t written = 0u;
    phx_meta_status_t st =
        phx_meta_decision_to_json(&decision, decision_json, sizeof(decision_json), &written);
    if (st != PHX_META_OK) {
        if (error_code) *error_code = metadata_status_error_code(st);
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "decision json %s",
                     phx_meta_status_str(st));
        }
        return false;
    }

    snprintf(buf, cap,
             "{\"cacheLoaded\":%s,\"loadStatus\":\"%s\",\"decision\":%s}",
             s_metadata_cache_loaded ? "true" : "false",
             metadata_store_error_str(s_metadata_cache_load_err),
             decision_json);
    return true;
}

static bool make_metadata_cache_import_result(const phx_request_t *req,
                                              char *buf,
                                              size_t cap,
                                              const char **error_code,
                                              char *error_message,
                                              size_t error_message_cap) {
    if (error_code) *error_code = PHX_ERR_INVALID_PARAM;
    phx_identity_t identity;
    char test_name[PHX_META_TEST_MAX + 1u] = {0};
    phx_cart_metadata_t meta;
    if (!metadata_identity_from_request(req, &identity, error_message, error_message_cap) ||
        !metadata_test_name_from_request(req, test_name, sizeof(test_name),
                                         error_message, error_message_cap) ||
        !metadata_from_request(req, &identity, &meta, error_message, error_message_cap)) {
        return false;
    }

    bool supported = true;
    request_get_bool_param(req, "supported", &supported);
    uint32_t imported_at = (uint32_t)(uptime_ms() / 1000);
    get_u32_param_alias(req, "importedAtCounter", "imported_at_counter", &imported_at);

    phx_meta_cache_t updated = s_metadata_cache;
    phx_meta_status_t st = phx_meta_cache_import(&updated,
                                                 &identity,
                                                 &meta,
                                                 test_name,
                                                 supported,
                                                 imported_at);
    if (st != PHX_META_OK) {
        if (error_code) *error_code = metadata_status_error_code(st);
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "metadata import %s",
                     phx_meta_status_str(st));
        }
        return false;
    }

    esp_err_t e = phx_metadata_cache_store_save(&updated);
    if (e != ESP_OK) {
        if (error_code) *error_code = metadata_store_error_code(e);
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "metadata cache save %s",
                     metadata_store_error_str(e));
        }
        return false;
    }

    s_metadata_cache = updated;
    s_metadata_cache_loaded = true;
    s_metadata_cache_load_err = ESP_OK;
    phx_audit_append(PHX_AUDIT_USER_DEFINED, PHX_AUDIT_SEVERITY_INFO,
                     meta.metadata_id, "metadata cache import");

    uint16_t year = 0u;
    uint8_t month = 0u;
    uint8_t day = 0u;
    metadata_date_from_request(req, &year, &month, &day);
    phx_meta_decision_t decision =
        phx_meta_cache_lookup(&s_metadata_cache, &identity, test_name, year, month, day);
    char decision_json[512];
    size_t written = 0u;
    st = phx_meta_decision_to_json(&decision, decision_json, sizeof(decision_json), &written);
    if (st != PHX_META_OK) {
        if (error_code) *error_code = metadata_status_error_code(st);
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "decision json %s",
                     phx_meta_status_str(st));
        }
        return false;
    }

    snprintf(buf, cap,
             "{\"imported\":true,\"persisted\":true,\"status\":\"ok\","
             "\"slotsUsed\":%u,\"decision\":%s}",
             (unsigned)metadata_cache_used_count(&s_metadata_cache),
             decision_json);
    return true;
}

static bool make_metadata_cache_clear_result(char *buf,
                                             size_t cap,
                                             const char **error_code,
                                             char *error_message,
                                             size_t error_message_cap) {
    esp_err_t e = phx_metadata_cache_store_erase();
    if (e != ESP_OK) {
        if (error_code) *error_code = metadata_store_error_code(e);
        if (error_message && error_message_cap) {
            snprintf(error_message, error_message_cap, "metadata cache clear %s",
                     metadata_store_error_str(e));
        }
        return false;
    }
    phx_meta_cache_init(&s_metadata_cache);
    s_metadata_cache_loaded = false;
    s_metadata_cache_load_err = ESP_ERR_NOT_FOUND;
    phx_audit_append(PHX_AUDIT_USER_DEFINED, PHX_AUDIT_SEVERITY_INFO,
                     0, "metadata cache cleared");
    snprintf(buf, cap,
             "{\"cleared\":true,\"present\":false,\"slotsUsed\":0,"
             "\"patientData\":false}");
    return true;
}

static bool ota_manifest_fill_image_from_request(const phx_request_t *req,
                                                 const char *prefix,
                                                 phx_ota_component_t component,
                                                 phx_ota_image_meta_t *img) {
    char key[48];
    uint32_t value = 0;

    snprintf(key, sizeof(key), "%sSize", prefix);
    if (!request_get_u32_param(req, key, &value)) {
        return true;
    }
    if (!img || value == 0) return false;
    memset(img, 0, sizeof(*img));
    img->component = component;
    img->image_size = value;
    img->present = true;

    snprintf(key, sizeof(key), "%sSha256", prefix);
    if (!request_get_hex_param(req, key, img->sha256, sizeof(img->sha256))) {
        snprintf(key, sizeof(key), "%sSHA256", prefix);
        if (!request_get_hex_param(req, key, img->sha256, sizeof(img->sha256))) {
            return false;
        }
    }

    snprintf(key, sizeof(key), "%sFlashOffset", prefix);
    request_get_u32_param(req, key, &img->flash_offset);
    snprintf(key, sizeof(key), "%sSecureVersion", prefix);
    request_get_u32_param(req, key, &img->secure_version);
    snprintf(key, sizeof(key), "%sCompression", prefix);
    if (request_get_u32_param(req, key, &value)) img->compression = (uint8_t)value;
    snprintf(key, sizeof(key), "%sRollback", prefix);
    if (request_get_u32_param(req, key, &value)) img->rollback_policy = (uint8_t)value;
    return true;
}

static bool ota_manifest_from_request(const phx_request_t *req,
                                      phx_ota_manifest_t *manifest) {
    if (!req || !manifest) return false;
    memset(manifest, 0, sizeof(*manifest));

    uint32_t format_version = 1;
    get_u32_param_alias(req, "formatVersion", "format_version", &format_version);
    if (format_version > UINT16_MAX) return false;
    manifest->format_version = (uint16_t)format_version;

    if (!get_string_param_alias(req, "product", NULL,
                                manifest->product, sizeof(manifest->product))) {
        strncpy(manifest->product, PHX_READER_DEVICE_ID, sizeof(manifest->product) - 1);
    }
    if (!get_string_param_alias(req, "version", NULL,
                                manifest->version, sizeof(manifest->version))) {
        return false;
    }
    get_string_param_alias(req, "minVersion", "min_version",
                           manifest->min_version, sizeof(manifest->min_version));
    get_u32_param_alias(req, "hardwareMask", "hardware_mask", &manifest->hardware_mask);
    get_i64_param_alias(req, "createdAt", "created_at", &manifest->created_at_unix);

    if (!ota_manifest_fill_image_from_request(req, "reader", PHX_OTA_COMP_READER,
                                              &manifest->images[PHX_OTA_COMP_READER])) {
        return false;
    }
    if (!ota_manifest_fill_image_from_request(req, "display", PHX_OTA_COMP_DISPLAY,
                                              &manifest->images[PHX_OTA_COMP_DISPLAY])) {
        return false;
    }
    if (!ota_manifest_fill_image_from_request(req, "bootloader", PHX_OTA_COMP_BOOTLOADER,
                                              &manifest->images[PHX_OTA_COMP_BOOTLOADER])) {
        return false;
    }
    if (!ota_manifest_fill_image_from_request(req, "partitionTable",
                                              PHX_OTA_COMP_PARTITION_TABLE,
                                              &manifest->images[PHX_OTA_COMP_PARTITION_TABLE])) {
        return false;
    }

    for (int i = 0; i < PHX_OTA_COMP_COUNT; ++i) {
        if (manifest->images[i].present) return true;
    }
    return false;
}

static void make_firmware_status_result(char *buf, size_t cap) {
    phx_boot_status_t boot = phx_boot_status();
    phx_ota_t *ota = phx_boot_ota();
    if (!ota) {
        snprintf(buf, cap,
                 "{\"enabled\":false,\"status\":\"FAIL\",\"phase\":\"unavailable\","
                 "\"progress\":0.0,\"current\":\"%s\",\"lastError\":\"NO_BACKEND\","
                 "\"otaBackendInstalled\":%s}",
                 PHX_PROTO_VERSION,
                 boot.ota_backend_installed ? "true" : "false");
        return;
    }

    phx_ota_state_t state = phx_ota_state(ota);
    phx_ota_status_value_t status = phx_ota_status(ota);
    phx_ota_err_t err = phx_ota_last_error(ota);
    snprintf(buf, cap,
             "{\"enabled\":true,\"status\":\"%s\",\"phase\":\"%s\","
             "\"progress\":%.3f,\"current\":\"%s\",\"lastError\":\"%s\","
             "\"otaBackendInstalled\":%s}",
             phx_ota_status_str(status),
             phx_ota_state_str(state),
             (double)phx_ota_progress_fraction(ota),
             PHX_PROTO_VERSION,
             phx_ota_err_str(err),
             boot.ota_backend_installed ? "true" : "false");
}

static const char *ota_err_to_envelope_code(phx_ota_err_t err) {
    switch (err) {
        case PHX_OTA_OK:
            return NULL;
        case PHX_OTA_ERR_NULL:
        case PHX_OTA_ERR_INVALID_STATE:
        case PHX_OTA_ERR_WRONG_PRODUCT:
        case PHX_OTA_ERR_WRONG_HARDWARE:
        case PHX_OTA_ERR_DOWNGRADE_REFUSED:
        case PHX_OTA_ERR_SIGNATURE_INVALID:
        case PHX_OTA_ERR_SHA256_MISMATCH:
        case PHX_OTA_ERR_BAD_OFFSET:
        case PHX_OTA_ERR_TOO_LARGE:
        case PHX_OTA_ERR_UNKNOWN_COMPONENT:
            return PHX_ERR_UPDATE_INVALID;
        case PHX_OTA_ERR_TIMEOUT:
            return PHX_ERR_TIMEOUT;
        case PHX_OTA_ERR_BATTERY_LOW:
            return PHX_ERR_BUSY;
        case PHX_OTA_ERR_NO_BACKEND:
        case PHX_OTA_ERR_WRITE_FAILED:
        case PHX_OTA_ERR_DISPLAY_FAILED:
        default:
            return PHX_ERR_UPDATE_FAILED;
    }
}

static bool firmware_signature_param(const phx_request_t *req,
                                     uint8_t signature[PHX_FW_SIGNATURE_LEN],
                                     bool *present_out) {
    char hex[PHX_FW_SIGNATURE_LEN * 2 + 1];
    if (present_out) *present_out = false;
    if (!get_string_param_alias(req, "signature", "signatureHex", hex, sizeof(hex))) {
        return true;
    }
    if (present_out) *present_out = true;
    return decode_hex_fixed(hex, signature, PHX_FW_SIGNATURE_LEN);
}

static void firmware_upload_status_response(const phx_request_t *req,
                                            const char *action,
                                            phx_ota_t *ota,
                                            uint32_t bytes) {
    char result[448];
    snprintf(result, sizeof(result),
             "{\"accepted\":true,\"action\":\"%s\",\"bytes\":%u,"
             "\"status\":\"%s\",\"phase\":\"%s\",\"progress\":%.3f}",
             action,
             (unsigned)bytes,
             phx_ota_status_str(phx_ota_status(ota)),
             phx_ota_state_str(phx_ota_state(ota)),
             (double)phx_ota_progress_fraction(ota));
    envelope_put_response(req->req_id, result);
}

static void handle_firmware_upload_request(const phx_request_t *req) {
    phx_ota_t *ota = phx_boot_ota();
    if (!ota) {
        envelope_put_error(req->req_id, PHX_ERR_UPDATE_FAILED, "OTA backend unavailable");
        return;
    }

    char action[16];
    if (!request_get_string_param(req, "action", action, sizeof(action))) {
        envelope_put_error(req->req_id, PHX_ERR_INVALID_PARAM,
                           "firmware upload action required");
        return;
    }

    if (strcmp(action, "begin") == 0) {
        phx_ota_manifest_t manifest;
        if (!ota_manifest_from_request(req, &manifest)) {
            envelope_put_error(req->req_id, PHX_ERR_INVALID_PARAM,
                               "invalid firmware manifest fields");
            return;
        }

        phx_ota_err_t err = phx_ota_check_started(ota);
        if (err == PHX_OTA_OK) err = phx_ota_mark_available(ota, &manifest);
        if (err != PHX_OTA_OK) {
            envelope_put_error(req->req_id, ota_err_to_envelope_code(err), phx_ota_err_str(err));
            return;
        }

        uint8_t signature[PHX_FW_SIGNATURE_LEN];
        bool have_signature = false;
        if (!firmware_signature_param(req, signature, &have_signature)) {
            envelope_put_error(req->req_id, PHX_ERR_INVALID_PARAM,
                               "invalid firmware signature hex");
            return;
        }
        if (have_signature) {
            err = phx_ota_verify_manifest_signature(ota, &manifest,
                                                    signature, sizeof(signature));
            if (err != PHX_OTA_OK) {
                envelope_put_error(req->req_id, ota_err_to_envelope_code(err),
                                   phx_ota_err_str(err));
                return;
            }
        }

        err = phx_ota_begin_upload(ota, req->req_id, &manifest);
        if (err != PHX_OTA_OK) {
            envelope_put_error(req->req_id, ota_err_to_envelope_code(err), phx_ota_err_str(err));
            return;
        }
        firmware_upload_status_response(req, "begin", ota, 0);
        return;
    }

    if (strcmp(action, "chunk") == 0) {
        char component_name[24];
        phx_ota_component_t component;
        uint32_t offset = 0;
        char b64[PHX_FW_UPLOAD_B64_MAX + 1];
        uint8_t bytes[PHX_FW_UPLOAD_CHUNK_MAX];
        size_t byte_count = 0;

        if (!request_get_string_param(req, "component", component_name, sizeof(component_name)) ||
            !ota_component_from_string(component_name, &component) ||
            !request_get_u32_param(req, "offset", &offset) ||
            !get_string_param_alias(req, "data", "dataB64", b64, sizeof(b64)) ||
            !decode_base64(b64, bytes, sizeof(bytes), &byte_count) ||
            byte_count == 0) {
            envelope_put_error(req->req_id, PHX_ERR_INVALID_PARAM,
                               "invalid firmware chunk fields");
            return;
        }

        phx_ota_err_t err =
            phx_ota_feed_chunk(ota, component, offset, bytes, (uint32_t)byte_count);
        if (err != PHX_OTA_OK) {
            envelope_put_error(req->req_id, ota_err_to_envelope_code(err), phx_ota_err_str(err));
            return;
        }
        firmware_upload_status_response(req, "chunk", ota, (uint32_t)byte_count);
        return;
    }

    if (strcmp(action, "finish") == 0) {
        uint8_t signature[PHX_FW_SIGNATURE_LEN];
        bool have_signature = false;
        if (!firmware_signature_param(req, signature, &have_signature)) {
            envelope_put_error(req->req_id, PHX_ERR_INVALID_PARAM,
                               "invalid firmware signature hex");
            return;
        }
        phx_ota_err_t err = phx_ota_finish_upload(
            ota,
            have_signature ? signature : NULL,
            have_signature ? (uint32_t)sizeof(signature) : 0u);
        if (err != PHX_OTA_OK) {
            envelope_put_error(req->req_id, ota_err_to_envelope_code(err), phx_ota_err_str(err));
            return;
        }
        firmware_upload_status_response(req, "finish", ota, 0);
        return;
    }

    if (strcmp(action, "abort") == 0) {
        phx_ota_abort(ota, PHX_OTA_ERR_INVALID_STATE);
        firmware_upload_status_response(req, "abort", ota, 0);
        return;
    }

    envelope_put_error(req->req_id, PHX_ERR_INVALID_PARAM,
                       "unknown firmware upload action");
}

static void handle_firmware_apply_request(const phx_request_t *req) {
    phx_ota_t *ota = phx_boot_ota();
    if (!ota) {
        envelope_put_error(req->req_id, PHX_ERR_UPDATE_FAILED, "OTA backend unavailable");
        return;
    }

    char mode_value[16] = "delayed";
    if (!request_get_string_param(req, "mode", mode_value, sizeof(mode_value))) {
        request_get_string_param(req, "installMode", mode_value, sizeof(mode_value));
    }
    if (strcmp(mode_value, "delayed") != 0 && strcmp(mode_value, "now") != 0) {
        envelope_put_error(req->req_id, PHX_ERR_INVALID_PARAM,
                           "firmware apply mode must be now or delayed");
        return;
    }

    phx_ota_apply_mode_t mode = strcmp(mode_value, "now") == 0
                                    ? PHX_OTA_APPLY_NOW
                                    : PHX_OTA_APPLY_DELAYED;
    phx_ota_err_t err = phx_ota_apply(ota, mode);
    if (err != PHX_OTA_OK) {
        envelope_put_error(req->req_id, ota_err_to_envelope_code(err), phx_ota_err_str(err));
        return;
    }

    char result[384];
    snprintf(result, sizeof(result),
             "{\"accepted\":true,\"mode\":\"%s\",\"status\":\"%s\","
             "\"phase\":\"%s\",\"progress\":%.3f}",
             mode_value,
             phx_ota_status_str(phx_ota_status(ota)),
             phx_ota_state_str(phx_ota_state(ota)),
             (double)phx_ota_progress_fraction(ota));
    envelope_put_response(req->req_id, result);
}

static void handle_host_envelope(const char *line) {
    phx_request_t req;
    phx_env_status_t parsed = phx_envelope_parse_request(line, strlen(line), &req);
    if (parsed != PHX_ENV_OK) {
        envelope_put_error("", PHX_ERR_INVALID_PARAM, "invalid envelope request");
        return;
    }

    char result[4096];
    if (strcmp(req.method, "phx_device_hello") == 0 ||
        strcmp(req.method, "phx_device_status") == 0 ||
        strcmp(req.method, PHX_M_DEVICE_SELECT) == 0) {
        make_status_result(result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_BATTERY_READ) == 0) {
        make_battery_result(result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, "phx_system_selftest") == 0) {
        phx_audit_append(PHX_AUDIT_SELFTEST, PHX_AUDIT_SEVERITY_INFO, 0,
                         "envelope selftest");
        make_selftest_result(result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_SYSTEM_HEALTH_READ) == 0) {
        make_system_health_result(result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_CALIBRATION_READ) == 0) {
        make_calibration_result(result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_CALIBRATION_RUN) == 0) {
        if (calibration_busy || measurement_busy) {
            envelope_put_error(req.req_id, PHX_ERR_BUSY, "device busy");
            return;
        }
        xTaskCreate(calibration_task, "calibration", 4096, NULL, 5, NULL);
        envelope_put_response(req.req_id, "{\"accepted\":true,\"state\":\"calibrating\"}");
    } else if (strcmp(req.method, PHX_M_FACTORY_TEST_START) == 0) {
        int n = phx_cmd_factory_test_start(result, sizeof(result));
        envelope_put_handler_result(req.req_id, n, result);
    } else if (strcmp(req.method, PHX_M_FACTORY_TEST_STATUS) == 0) {
        int n = phx_cmd_factory_test_status(result, sizeof(result));
        envelope_put_handler_result(req.req_id, n, result);
    } else if (strcmp(req.method, PHX_M_FACTORY_TEST_ABORT) == 0) {
        int n = phx_cmd_factory_test_abort(result, sizeof(result));
        envelope_put_handler_result(req.req_id, n, result);
    } else if (strcmp(req.method, PHX_M_IMAGE_CAPTURE) == 0) {
        display_set_state(PHX_DISPLAY_STATE_CAPTURING);
        snprintf(result, sizeof(result),
                 "{\"image\":{\"width\":1600,\"height\":1200,"
                 "\"format\":\"stub_grayscale_or_rgb\",\"calibrated\":%s},"
                 "\"cameraPrimary\":\"%s\",\"cameraAlternate\":\"%s\"}",
                 calibration.valid ? "true" : "false",
                 PHX_CAMERA_PRIMARY,
                 PHX_CAMERA_ALTERNATE);
        envelope_put_response(req.req_id, result);
        display_set_state(PHX_DISPLAY_STATE_IDLE);
    } else if (strcmp(req.method, PHX_M_MEASUREMENT_RUN) == 0) {
        if (measurement_busy || calibration_busy) {
            envelope_put_error(req.req_id, PHX_ERR_BUSY, "device busy");
            return;
        }
        xTaskCreate(run_measurement_task, "measurement", 6144, NULL, 5, NULL);
        envelope_put_response(req.req_id, "{\"accepted\":true,\"state\":\"measuring\"}");
    } else if (strcmp(req.method, PHX_M_CARTRIDGE_NFC_READ) == 0) {
        make_nfc_result(result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_CARTRIDGE_NFC_WRITE) == 0 ||
               strcmp(req.method, PHX_M_CARTRIDGE_STORE_BINARY) == 0) {
        const char *error_code = PHX_ERR_INVALID_PARAM;
        char error_message[96];
        if (!make_cartridge_store_result(&req, result, sizeof(result),
                                         &error_code,
                                         error_message,
                                         sizeof(error_message))) {
            envelope_put_error(req.req_id, error_code, error_message);
            return;
        }
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_CARTRIDGE_CLEAR_STORAGE) == 0) {
        const char *error_code = PHX_ERR_IO_ERROR;
        char error_message[96] = "cartridge metadata clear failed";
        if (!make_cartridge_clear_result(result, sizeof(result),
                                         &error_code,
                                         error_message,
                                         sizeof(error_message))) {
            envelope_put_error(req.req_id, error_code, error_message);
            return;
        }
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_CARTRIDGE_STATUS) == 0) {
        int n = phx_cmd_cartridge_status(result, sizeof(result));
        envelope_put_handler_result(req.req_id, n, result);
    } else if (strcmp(req.method, PHX_M_CARTRIDGE_PREFLIGHT) == 0) {
        const char *error_code = PHX_ERR_INVALID_PARAM;
        char error_message[96] = "cartridge preflight failed";
        if (!make_cartridge_preflight_result(&req, result, sizeof(result),
                                             &error_code,
                                             error_message,
                                             sizeof(error_message))) {
            envelope_put_error(req.req_id, error_code, error_message);
            return;
        }
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_BARCODE_SCAN_PARSE) == 0) {
        const char *error_code = PHX_ERR_INVALID_PARAM;
        char error_message[96] = "barcode scan parse failed";
        if (!make_barcode_scan_result(&req, result, sizeof(result),
                                      &error_code,
                                      error_message,
                                      sizeof(error_message))) {
            envelope_put_error(req.req_id, error_code, error_message);
            return;
        }
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_BARCODE_DECODE) == 0) {
        const char *error_code = PHX_ERR_INVALID_PARAM;
        char error_message[96] = "barcode decode failed";
        if (!make_barcode_decode_result(&req, result, sizeof(result),
                                        &error_code,
                                        error_message,
                                        sizeof(error_message))) {
            envelope_put_error(req.req_id, error_code, error_message);
            return;
        }
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_METADATA_CACHE_STATUS) == 0) {
        int n = make_metadata_cache_status_result(result, sizeof(result));
        envelope_put_handler_result(req.req_id, n, result);
    } else if (strcmp(req.method, PHX_M_METADATA_CACHE_LOOKUP) == 0) {
        const char *error_code = PHX_ERR_INVALID_PARAM;
        char error_message[96] = "metadata cache lookup failed";
        if (!make_metadata_cache_lookup_result(&req, result, sizeof(result),
                                               &error_code,
                                               error_message,
                                               sizeof(error_message))) {
            envelope_put_error(req.req_id, error_code, error_message);
            return;
        }
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_METADATA_CACHE_IMPORT) == 0) {
        const char *error_code = PHX_ERR_INVALID_PARAM;
        char error_message[96] = "metadata cache import failed";
        if (!make_metadata_cache_import_result(&req, result, sizeof(result),
                                               &error_code,
                                               error_message,
                                               sizeof(error_message))) {
            envelope_put_error(req.req_id, error_code, error_message);
            return;
        }
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_METADATA_CACHE_CLEAR) == 0) {
        const char *error_code = PHX_ERR_IO_ERROR;
        char error_message[96] = "metadata cache clear failed";
        if (!make_metadata_cache_clear_result(result, sizeof(result),
                                             &error_code,
                                             error_message,
                                             sizeof(error_message))) {
            envelope_put_error(req.req_id, error_code, error_message);
            return;
        }
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_THERMAL_STATUS) == 0) {
        /* Heated cartridge-channel telemetry (C-149). No patient data. */
        int n = phx_thermal_runtime_to_json(&s_thermal_runtime, result, sizeof(result));
        envelope_put_handler_result(req.req_id, n, result);
    } else if (strcmp(req.method, PHX_M_THERMAL_ENABLE) == 0) {
        /* Optional targetC; clamped inside the runtime to (0, chamber_max]. */
        char target_buf[24];
        if (request_copy_scalar_param(&req, "targetC", target_buf, sizeof(target_buf))) {
            char *endp = NULL;
            float target_c = strtof(target_buf, &endp);
            if (!endp || *endp != '\0' || !(target_c > 0.0f)) {
                envelope_put_error(req.req_id, PHX_ERR_INVALID_PARAM,
                                   "targetC must be a positive number");
                return;
            }
            phx_thermal_runtime_set_target(&s_thermal_runtime, target_c);
        }
        /* Fail-closed: heating can never turn on without a real heater backend. */
        if (!phx_thermal_runtime_enable(&s_thermal_runtime)) {
            envelope_put_error(req.req_id, PHX_ERR_NOT_SUPPORTED,
                               "heated channel unavailable: no heater backend");
            return;
        }
        int n = phx_thermal_runtime_to_json(&s_thermal_runtime, result, sizeof(result));
        envelope_put_handler_result(req.req_id, n, result);
    } else if (strcmp(req.method, PHX_M_THERMAL_DISABLE) == 0) {
        phx_thermal_runtime_disable(&s_thermal_runtime);
        int n = phx_thermal_runtime_to_json(&s_thermal_runtime, result, sizeof(result));
        envelope_put_handler_result(req.req_id, n, result);
    } else if (strcmp(req.method, PHX_M_THERMAL_CLEAR_FAULT) == 0) {
        phx_thermal_runtime_clear_fault(&s_thermal_runtime);
        int n = phx_thermal_runtime_to_json(&s_thermal_runtime, result, sizeof(result));
        envelope_put_handler_result(req.req_id, n, result);
    } else if (strcmp(req.method, PHX_M_LED_INDICATION) == 0) {
        display_set_state(PHX_DISPLAY_STATE_LED_TEST);
        envelope_put_response(req.req_id, "{\"accepted\":true,\"state\":\"led_test\"}");
        display_set_state(PHX_DISPLAY_STATE_IDLE);
    } else if (strcmp(req.method, PHX_M_FIRMWARE_UPLOAD) == 0) {
        handle_firmware_upload_request(&req);
    } else if (strcmp(req.method, PHX_M_FIRMWARE_APPLY) == 0) {
        handle_firmware_apply_request(&req);
    } else if (strcmp(req.method, PHX_M_FIRMWARE_STATUS) == 0) {
        make_firmware_status_result(result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_FIRMWARE_AVAILABLE_VERSION) == 0) {
        envelope_put_response(req.req_id,
                              "{\"available\":false,\"current\":\"" PHX_PROTO_VERSION "\","
                              "\"target\":null,\"source\":\"local_stub\"}");
    } else if (strcmp(req.method, PHX_M_FIRMWARE_RELEASE_NOTES) == 0) {
        envelope_put_response(req.req_id,
                              "{\"releaseNotes\":[],\"source\":\"phoenix_build_metadata_stub\"}");
    } else if (strcmp(req.method, PHX_M_FIRMWARE_LAST_UPDATE_TIME) == 0) {
        envelope_put_response(req.req_id, "{\"lastUpdateTime\":null,\"source\":\"not_persisted_yet\"}");
    } else if (strcmp(req.method, PHX_M_ASSAY_LIST) == 0) {
        int n = phx_cmd_assay_list(result, sizeof(result));
        envelope_put_handler_result(req.req_id, n, result);
    } else if (strcmp(req.method, PHX_M_ASSAY_GET) == 0) {
        char code[32] = {0};
        if (!request_get_string_param(&req, "code", code, sizeof(code))) {
            envelope_put_error(req.req_id, PHX_ERR_INVALID_PARAM, "missing assay code");
            return;
        }
        int n = phx_cmd_assay_get(code, result, sizeof(result));
        envelope_put_handler_result(req.req_id, n, result);
    } else if (strcmp(req.method, PHX_M_SETTINGS_READ) == 0 ||
               strcmp(req.method, PHX_M_SETTINGS_READ_QC) == 0) {
        make_settings_result(result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_SETTINGS_WRITE) == 0) {
        make_settings_write_result(&req, result, sizeof(result));
        phx_audit_append(PHX_AUDIT_SETTING_CHANGED, PHX_AUDIT_SEVERITY_INFO, 0,
                         "settings write");
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_RUN_CONTEXT_READ) == 0) {
        make_run_context_result(result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_RUN_CONTEXT_SET) == 0) {
        const char *error_code = PHX_ERR_INVALID_PARAM;
        char error_message[96] = "run context rejected";
        if (!make_run_context_set_result(&req, result, sizeof(result),
                                         &error_code, error_message,
                                         sizeof(error_message))) {
            envelope_put_error(req.req_id, error_code, error_message);
            return;
        }
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_RUN_CONTEXT_CLEAR) == 0) {
        phx_run_context_clear(&s_run_ctx);
        envelope_put_response(req.req_id, "{\"accepted\":true,\"runContext\":{\"present\":false}}");
    } else if (strcmp(req.method, PHX_M_INCUBATION_TIMER_STATUS) == 0) {
        make_timer_status_result(result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_INCUBATION_TIMER_CONFIGURE) == 0) {
        make_timer_configure_result(&req, result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_INCUBATION_TIMER_START) == 0) {
        const char *error_code = PHX_ERR_INVALID_PARAM;
        char error_message[96] = "timer start rejected";
        if (!make_timer_start_result(&req, result, sizeof(result),
                                     &error_code, error_message,
                                     sizeof(error_message))) {
            envelope_put_error(req.req_id, error_code, error_message);
            return;
        }
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_INCUBATION_TIMER_STOP) == 0) {
        phx_timer_stop(&s_incubation_timer);
        make_timer_status_result(result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_RESULTS_LIST) == 0) {
        make_results_list_result(&req, result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_RESULTS_GET) == 0) {
        if (!make_results_get_result(&req, result, sizeof(result))) {
            envelope_put_error(req.req_id, PHX_ERR_INVALID_PARAM,
                               "missing or unknown recordId");
            return;
        }
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_RESULTS_DELETE) == 0) {
        if (!make_results_delete_result(&req, result, sizeof(result))) {
            envelope_put_error(req.req_id, PHX_ERR_INVALID_PARAM,
                               "missing or unknown recordId");
            return;
        }
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_RESULTS_CLEAR) == 0) {
        phx_results_delete_all();
        envelope_put_response(req.req_id, "{\"cleared\":true,\"count\":0}");
    } else if (strcmp(req.method, PHX_M_RTC_WRITE) == 0) {
        int64_t unix_seconds = 0;
        if (!get_i64_param_alias(&req, "unix_seconds", "unixSeconds", &unix_seconds)) {
            envelope_put_error(req.req_id, PHX_ERR_INVALID_PARAM, "missing unix_seconds");
            return;
        }
        int n = phx_cmd_rtc_set(unix_seconds, result, sizeof(result));
        envelope_put_handler_result(req.req_id, n, result);
    } else if (strcmp(req.method, PHX_M_RTC_READ) == 0) {
        int n = phx_cmd_rtc_get(result, sizeof(result));
        envelope_put_handler_result(req.req_id, n, result);
    } else if (strcmp(req.method, PHX_M_WIFI_STATUS) == 0) {
        make_wifi_status_result(result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_WIFI_SCAN_ENABLE) == 0) {
        bool enabled = true;
        request_get_bool_param(&req, "enabled", &enabled);
        esp_err_t e = enabled ? phx_wifi_scan_start() : phx_wifi_scan_stop();
        make_wifi_action_result(e, result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_WIFI_CREDENTIALS_SET) == 0) {
        char ssid[PHX_WIFI_SSID_MAX_LEN + 1] = {0};
        char pass[PHX_WIFI_PASS_MAX_LEN + 1] = {0};
        bool have_ssid = request_get_string_param(&req, "ssid", ssid, sizeof(ssid));
        request_get_string_param(&req, "password", pass, sizeof(pass));
        esp_err_t e = have_ssid ? phx_wifi_credentials_set(ssid, pass[0] ? pass : NULL)
                                : ESP_ERR_INVALID_ARG;
        if (e == ESP_OK) {
            phx_audit_append(PHX_AUDIT_SETTING_CHANGED, PHX_AUDIT_SEVERITY_INFO, 0,
                             "wifi credentials set");
        }
        make_wifi_action_result(e, result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_WIFI_CONNECT) == 0) {
        esp_err_t e = phx_wifi_connect();
        make_wifi_action_result(e, result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_WIFI_DISCONNECT) == 0) {
        esp_err_t e = phx_wifi_disconnect();
        make_wifi_action_result(e, result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_WIFI_CREDENTIALS_CLEAR) == 0) {
        esp_err_t e = phx_wifi_credentials_clear();
        if (e == ESP_OK) {
            phx_audit_append(PHX_AUDIT_SETTING_CHANGED, PHX_AUDIT_SEVERITY_INFO, 0,
                             "wifi credentials cleared");
        }
        make_wifi_action_result(e, result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_LOGS_DOWNLOAD) == 0) {
        make_logs_result(result, sizeof(result));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_SYSTEM_FACTORY_RESET) == 0) {
        envelope_put_response(req.req_id, "{\"accepted\":false,\"reason\":\"not_enabled_in_stub\"}");
    } else if (strcmp(req.method, "phx_run_context_set") == 0) {
        /* Transient, pseudonymous run labelling — RAM only, never to NVS. */
        char num[PHX_PATIENT_NUMBER_MAX] = {0};
        char sexs[8] = {0};
        uint32_t age = 0;
        bool have_num = request_get_string_param(&req, "patientNumber", num, sizeof(num));
        request_get_string_param(&req, "sex", sexs, sizeof(sexs));
        bool have_age = request_get_u32_param(&req, "age", &age);
        bool ok = have_num && phx_run_context_set(&s_run_ctx, num,
                        phx_sex_from_str(sexs),
                        (uint16_t)(age > 150 ? 150 : age), have_age);
        if (!ok) {
            envelope_put_error(req.req_id, PHX_ERR_INVALID_PARAM,
                               "invalid or missing patientNumber");
            return;
        }
        int n = phx_run_context_to_json(&s_run_ctx, result, sizeof(result));
        envelope_put_handler_result(req.req_id, n, result);
    } else if (strcmp(req.method, "phx_run_context_clear") == 0) {
        phx_run_context_clear(&s_run_ctx);
        envelope_put_response(req.req_id, "{\"present\":false}");
    } else if (strcmp(req.method, "phx_timer_config") == 0) {
        uint32_t secs = 0;
        if (!request_get_u32_param(&req, "incubationSeconds", &secs)) {
            envelope_put_error(req.req_id, PHX_ERR_INVALID_PARAM, "missing incubationSeconds");
            return;
        }
        phx_timer_configure(&s_incubation_timer, secs);
        snprintf(result, sizeof(result),
                 "{\"configured\":true,\"incubationSeconds\":%u}", (unsigned)secs);
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, "phx_timer_start") == 0) {
        uint32_t now = (uint32_t)uptime_ms();
        bool started = phx_timer_start(&s_incubation_timer, now);
        snprintf(result, sizeof(result),
                 "{\"started\":%s,\"state\":\"%s\",\"remainingMs\":%u}",
                 started ? "true" : "false",
                 phx_timer_state_str(phx_timer_state(&s_incubation_timer)),
                 (unsigned)phx_timer_remaining_ms(&s_incubation_timer, now));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, "phx_timer_stop") == 0) {
        phx_timer_stop(&s_incubation_timer);
        envelope_put_response(req.req_id, "{\"stopped\":true}");
    } else if (strcmp(req.method, "phx_timer_set_enabled") == 0) {
        bool enabled = true;
        request_get_bool_param(&req, "enabled", &enabled);
        phx_timer_set_enabled(&s_incubation_timer, enabled);
        snprintf(result, sizeof(result), "{\"enabled\":%s,\"state\":\"%s\"}",
                 enabled ? "true" : "false",
                 phx_timer_state_str(phx_timer_state(&s_incubation_timer)));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, "phx_timer_status") == 0) {
        uint32_t now = (uint32_t)uptime_ms();
        snprintf(result, sizeof(result),
                 "{\"state\":\"%s\",\"enabled\":%s,\"remainingMs\":%u,\"elapsedMs\":%u}",
                 phx_timer_state_str(phx_timer_state(&s_incubation_timer)),
                 s_incubation_timer.enabled ? "true" : "false",
                 (unsigned)phx_timer_remaining_ms(&s_incubation_timer, now),
                 (unsigned)phx_timer_elapsed_ms(&s_incubation_timer, now));
        envelope_put_response(req.req_id, result);
    } else if (strcmp(req.method, PHX_M_DEVICE_UNSELECT) == 0 ||
               strcmp(req.method, PHX_M_PROGRESS_SUBSCRIBE) == 0 ||
               strcmp(req.method, PHX_M_PROGRESS_UNSUBSCRIBE) == 0) {
        envelope_put_response(req.req_id, "{\"accepted\":true}");
    } else {
        envelope_put_error(req.req_id, PHX_ERR_NOT_SUPPORTED, "method not supported yet");
    }
}

static void handle_host_command(char *line) {
    phx_power_notify_activity((uint32_t)uptime_ms());
    line[strcspn(line, "\r\n")] = 0;

    if (line[0] == '{') {
        handle_host_envelope(line);
        return;
    }

    if (strcmp(line, PHX_CMD_HELLO) == 0) {
        json_event(PHX_EVT_BOOT, "phoenix_reader clean-room firmware " PHX_PROTO_VERSION);
    } else if (strcmp(line, PHX_CMD_HELP) == 0) {
        puts("{\"commands\":[\"HELLO\",\"HELP\",\"STATUS\",\"SELFTEST\",\"HEALTH\",\"BATTERY\",\"CALIBRATE\",\"CAPTURE\",\"MEASURE\",\"NFC_READ\",\"LED_TEST\",\"PING_DISPLAY\",\"DISPLAY_IDLE\",\"DISPLAY_BUSY\",\"DISPLAY_UI_STATUS\",\"DISPLAY_UI_SETTINGS\",\"DISPLAY_UI_CALIBRATE\",\"DISPLAY_UI_MEASURE\",\"DISPLAY_UI_RESULTS\",\"DISPLAY_UI_TIMER_STATUS\",\"DISPLAY_UI_TIMER_START\",\"DISPLAY_UI_TIMER_STOP\"]}");
    } else if (strcmp(line, PHX_CMD_STATUS) == 0) {
        print_status_json();
    } else if (strcmp(line, PHX_CMD_SELFTEST) == 0) {
        phx_audit_append(PHX_AUDIT_SELFTEST, PHX_AUDIT_SEVERITY_INFO, 0,
                         "ascii selftest");
        display_set_state(PHX_DISPLAY_STATE_BUSY);
        char fields[3072];
        make_selftest_fields(fields, sizeof(fields));
        printf("{\"device\":\"reader\",\"event\":\"%s\",%s,\"uptime_ms\":%lld}\n",
               PHX_EVT_SELFTEST,
               fields,
               (long long)uptime_ms());
        fflush(stdout);
        display_set_state(PHX_DISPLAY_STATE_IDLE);
    } else if (strcmp(line, PHX_CMD_HEALTH) == 0) {
        char health[2048];
        make_system_health_result(health, sizeof(health));
        printf("{\"device\":\"reader\",\"event\":\"HEALTH\",\"result\":%s,"
               "\"uptime_ms\":%lld}\n",
               health,
               (long long)uptime_ms());
        fflush(stdout);
    } else if (strcmp(line, PHX_CMD_BATTERY) == 0) {
        printf("{\"device\":\"reader\",\"event\":\"%s\",\"charger\":\"%s\",\"percent\":74,"
               "\"voltage_mv\":3820,\"charging\":false,\"ntc_present\":true,\"stub\":true,"
               "\"uptime_ms\":%lld}\n",
               PHX_EVT_BATTERY,
               PHX_CHARGER_CANDIDATE,
               (long long)uptime_ms());
        fflush(stdout);
    } else if (strcmp(line, PHX_CMD_CALIBRATE) == 0) {
        if (calibration_busy || measurement_busy) {
            json_event(PHX_EVT_ERROR, "device busy");
            return;
        }
        xTaskCreate(calibration_task, "calibration", 4096, NULL, 5, NULL);
    } else if (strcmp(line, PHX_CMD_CAPTURE) == 0) {
        display_set_state(PHX_DISPLAY_STATE_CAPTURING);
        printf("{\"device\":\"reader\",\"event\":\"%s\",\"camera_primary\":\"%s\","
               "\"camera_alternate\":\"%s\",\"image\":{\"width\":1600,\"height\":1200,"
               "\"format\":\"stub_grayscale_or_rgb\",\"calibrated\":%s},",
               PHX_EVT_CAPTURE_DONE,
               PHX_CAMERA_PRIMARY,
               PHX_CAMERA_ALTERNATE,
               calibration.valid ? "true" : "false");
        print_calibration_json();
        printf(",\"uptime_ms\":%lld}\n", (long long)uptime_ms());
        fflush(stdout);
        display_set_state(PHX_DISPLAY_STATE_IDLE);
    } else if (strcmp(line, PHX_CMD_MEASURE) == 0) {
        if (measurement_busy || calibration_busy) {
            json_event(PHX_EVT_ERROR, "device busy");
            return;
        }
        xTaskCreate(run_measurement_task, "measurement", 6144, NULL, 5, NULL);
    } else if (strcmp(line, PHX_CMD_NFC_READ) == 0) {
        size_t codec_len = 0;
        uint16_t codec_crc = 0;
        const char *codec_status = "NOT_RUN";
        bool codec_ok = cartridge_codec_selftest(&codec_len, &codec_crc, &codec_status);
        printf("{\"device\":\"reader\",\"event\":\"%s\",\"present\":false,\"transport\":\"uart_or_i2c_optional\","
               "\"metadata_source\":\"usb_json_until_nfc_hardware_validated\","
               "\"metadata_codec\":{\"ready\":true,\"binary_version\":%u,"
               "\"selftest\":%s,\"encoded_bytes\":%u,\"crc16_xmodem\":\"0x%04X\","
               "\"status\":\"%s\"},\"uptime_ms\":%lld}\n",
               PHX_EVT_NFC_READ,
               PHX_CART_BINARY_VERSION,
               codec_ok ? "true" : "false",
               (unsigned)codec_len,
               codec_crc,
               codec_status,
               (long long)uptime_ms());
        fflush(stdout);
    } else if (strcmp(line, PHX_CMD_LED_TEST) == 0) {
        display_set_state(PHX_DISPLAY_STATE_LED_TEST);
        json_event(PHX_EVT_LED_TEST, "status_ring_white_then_measurement_channels_stub");
        display_set_state(PHX_DISPLAY_STATE_IDLE);
    } else if (strcmp(line, PHX_CMD_PING_DISPLAY) == 0) {
        display_send_line("{\"op\":\"ping\",\"value\":\"reader\"}");
        json_event("DISPLAY_TX", "ping");
    } else if (strcmp(line, PHX_CMD_DISPLAY_IDLE) == 0) {
        display_set_state(PHX_DISPLAY_STATE_IDLE);
        json_event("DISPLAY_TX", "idle");
    } else if (strcmp(line, PHX_CMD_DISPLAY_BUSY) == 0) {
        display_set_state(PHX_DISPLAY_STATE_BUSY);
        json_event("DISPLAY_TX", "busy");
    } else if (strcmp(line, PHX_CMD_DISPLAY_UI_STATUS) == 0) {
        handle_display_ui_action("{\"op\":\"" PHX_DISPLAY_OP_UI_ACTION "\",\"action\":\"" PHX_UI_ACTION_STATUS "\"}");
    } else if (strcmp(line, PHX_CMD_DISPLAY_UI_SETTINGS) == 0) {
        handle_display_ui_action("{\"op\":\"" PHX_DISPLAY_OP_UI_ACTION "\",\"action\":\"" PHX_UI_ACTION_SETTINGS "\"}");
    } else if (strcmp(line, PHX_CMD_DISPLAY_UI_CALIBRATE) == 0) {
        handle_display_ui_action("{\"op\":\"" PHX_DISPLAY_OP_UI_ACTION "\",\"action\":\"" PHX_UI_ACTION_CALIBRATE "\"}");
    } else if (strcmp(line, PHX_CMD_DISPLAY_UI_MEASURE) == 0) {
        handle_display_ui_action("{\"op\":\"" PHX_DISPLAY_OP_UI_ACTION "\",\"action\":\"" PHX_UI_ACTION_MEASURE "\"}");
    } else if (strcmp(line, PHX_CMD_DISPLAY_UI_RESULTS) == 0) {
        handle_display_ui_action("{\"op\":\"" PHX_DISPLAY_OP_UI_ACTION "\",\"action\":\"" PHX_UI_ACTION_RESULTS "\"}");
    } else if (strcmp(line, PHX_CMD_DISPLAY_UI_TIMER_STATUS) == 0) {
        handle_display_ui_action("{\"op\":\"" PHX_DISPLAY_OP_UI_ACTION "\",\"action\":\"" PHX_UI_ACTION_TIMER_STATUS "\"}");
    } else if (strcmp(line, PHX_CMD_DISPLAY_UI_TIMER_START) == 0) {
        handle_display_ui_action("{\"op\":\"" PHX_DISPLAY_OP_UI_ACTION "\",\"action\":\"" PHX_UI_ACTION_TIMER_START "\",\"incubationSeconds\":900}");
    } else if (strcmp(line, PHX_CMD_DISPLAY_UI_TIMER_STOP) == 0) {
        handle_display_ui_action("{\"op\":\"" PHX_DISPLAY_OP_UI_ACTION "\",\"action\":\"" PHX_UI_ACTION_TIMER_STOP "\"}");
    } else if (line[0] != 0) {
        json_event(PHX_EVT_ERROR, "unknown command");
    }
}

static void host_console_task(void *arg) {
    (void)arg;
    static char line[PHX_HOST_LINE_MAX];

    json_event(PHX_EVT_BOOT, "ready");
    while (true) {
        if (fgets(line, sizeof(line), stdin) != NULL) {
            handle_host_command(line);
        } else {
            vTaskDelay(pdMS_TO_TICKS(25));
        }
    }
}

static bool json_has_action(const char *line, const char *action) {
    char needle[48];
    snprintf(needle, sizeof(needle), "\"action\":\"%s\"", action);
    return line && strstr(line, needle) != NULL;
}

static void handle_display_ui_action(const char *line) {
    phx_power_notify_activity((uint32_t)uptime_ms());

    if (json_has_action(line, PHX_UI_ACTION_STATUS)) {
        print_status_json();
        display_send_ui_ack(PHX_UI_ACTION_STATUS, true, "status_emitted");
        return;
    }

    if (json_has_action(line, PHX_UI_ACTION_SETTINGS)) {
        char result[1024];
        make_settings_result(result, sizeof(result));
        printf("{\"device\":\"reader\",\"event\":\"DISPLAY_UI_SETTINGS\","
               "\"result\":%s,\"uptime_ms\":%lld}\n",
               result,
               (long long)uptime_ms());
        fflush(stdout);
        display_send_settings_snapshot();
        display_send_ui_ack(PHX_UI_ACTION_SETTINGS, true, "settings_emitted");
        return;
    }

    if (json_has_action(line, PHX_UI_ACTION_TIMER_STATUS)) {
        char result[192];
        make_timer_status_result(result, sizeof(result));
        printf("{\"device\":\"reader\",\"event\":\"DISPLAY_UI_TIMER\","
               "\"result\":%s,\"uptime_ms\":%lld}\n",
               result,
               (long long)uptime_ms());
        fflush(stdout);
        display_send_timer_status();
        display_send_ui_ack(PHX_UI_ACTION_TIMER_STATUS, true, "timer_status_emitted");
        return;
    }

    if (json_has_action(line, PHX_UI_ACTION_RESULTS)) {
        display_send_results_list_page(0);
        printf("{\"device\":\"reader\",\"event\":\"DISPLAY_UI_RESULTS\","
               "\"count\":%u,\"uptime_ms\":%lld}\n",
               (unsigned)phx_results_count(),
               (long long)uptime_ms());
        fflush(stdout);
        display_send_ui_ack(PHX_UI_ACTION_RESULTS, true, "results_emitted");
        return;
    }

    if (json_has_action(line, PHX_UI_ACTION_TIMER_START)) {
        phx_request_t dreq = {
            .params_ptr = line,
            .params_len = strlen(line),
            .has_params = true,
        };
        char result[192];
        const char *error_code = PHX_ERR_INVALID_PARAM;
        char error_message[96] = "timer start rejected";
        bool ok = make_timer_start_result(&dreq, result, sizeof(result),
                                          &error_code, error_message,
                                          sizeof(error_message));
        if (ok) {
            printf("{\"device\":\"reader\",\"event\":\"DISPLAY_UI_TIMER\","
                   "\"result\":%s,\"uptime_ms\":%lld}\n",
                   result,
                   (long long)uptime_ms());
            fflush(stdout);
            display_send_timer_status();
            display_send_ui_ack(PHX_UI_ACTION_TIMER_START, true, "timer_started");
        } else {
            (void)error_code;
            display_send_ui_ack(PHX_UI_ACTION_TIMER_START, false, error_message);
            json_event(PHX_EVT_ERROR, "display timer start rejected");
        }
        return;
    }

    if (json_has_action(line, PHX_UI_ACTION_TIMER_STOP)) {
        phx_timer_stop(&s_incubation_timer);
        display_send_timer_status();
        display_send_ui_ack(PHX_UI_ACTION_TIMER_STOP, true, "timer_stopped");
        return;
    }

    if (json_has_action(line, PHX_UI_ACTION_RUN_CONTEXT_SET)) {
        phx_request_t dreq = {
            .params_ptr = line,
            .params_len = strlen(line),
            .has_params = true,
        };
        char result[192];
        const char *error_code = PHX_ERR_INVALID_PARAM;
        char error_message[96] = "run context rejected";
        bool ok = make_run_context_set_result(&dreq, result, sizeof(result),
                                              &error_code, error_message,
                                              sizeof(error_message));
        if (ok) {
            printf("{\"device\":\"reader\",\"event\":\"DISPLAY_UI_RUN_CONTEXT\","
                   "\"result\":{\"accepted\":true},\"uptime_ms\":%lld}\n",
                   (long long)uptime_ms());
            fflush(stdout);
            display_send_ui_ack(PHX_UI_ACTION_RUN_CONTEXT_SET, true, "run_context_set");
        } else {
            (void)error_code;
            display_send_ui_ack(PHX_UI_ACTION_RUN_CONTEXT_SET, false, error_message);
            json_event(PHX_EVT_ERROR, "display run context rejected");
        }
        return;
    }

    if (json_has_action(line, PHX_UI_ACTION_RUN_CONTEXT_CLEAR)) {
        phx_run_context_clear(&s_run_ctx);
        display_send_ui_ack(PHX_UI_ACTION_RUN_CONTEXT_CLEAR, true, "run_context_cleared");
        return;
    }

    if (json_has_action(line, PHX_UI_ACTION_CALIBRATE)) {
        if (calibration_busy || measurement_busy) {
            display_send_ui_ack(PHX_UI_ACTION_CALIBRATE, false, "busy");
            json_event(PHX_EVT_ERROR, "display requested calibrate while busy");
            return;
        }
        xTaskCreate(calibration_task, "calibration", 4096, NULL, 5, NULL);
        display_send_ui_ack(PHX_UI_ACTION_CALIBRATE, true, "calibration_started");
        return;
    }

    if (json_has_action(line, PHX_UI_ACTION_MEASURE)) {
        if (measurement_busy || calibration_busy) {
            display_send_ui_ack(PHX_UI_ACTION_MEASURE, false, "busy");
            json_event(PHX_EVT_ERROR, "display requested measure while busy");
            return;
        }
        xTaskCreate(run_measurement_task, "measurement", 6144, NULL, 5, NULL);
        display_send_ui_ack(PHX_UI_ACTION_MEASURE, true, "measurement_started");
        return;
    }

    display_send_ui_ack("unknown", false, "unsupported_action");
    json_event("DISPLAY_UI_UNKNOWN", line ? line : "");
}

static void handle_display_line(char *line) {
    line[strcspn(line, "\r\n")] = 0;
    if (line[0] == 0) {
        return;
    }
    s_display_last_rx_ms = uptime_ms();
    if (strstr(line, "\"op\":\"pong\"") != NULL) {
        json_event("DISPLAY_RX", "pong");
        return;
    }
    if (strstr(line, "\"op\":\"status\"") != NULL ||
        strstr(line, "\"op\":\"ota_status\"") != NULL ||
        strstr(line, "\"op\":\"phx_firmware_reboot\"") != NULL) {
        json_event("DISPLAY_RX", line);
        return;
    }
    if (strstr(line, "\"op\":\"" PHX_DISPLAY_OP_UI_ACTION "\"") != NULL) {
        handle_display_ui_action(line);
        return;
    }
    json_event("DISPLAY_RX_UNKNOWN", line);
}

static void display_uart_rx_task(void *arg) {
    (void)arg;
    uint8_t byte;
    char line[192];
    size_t pos = 0;

    while (true) {
        int n = uart_read_bytes(PHX_READER_DISPLAY_UART, &byte, 1, pdMS_TO_TICKS(100));
        if (n <= 0) {
            continue;
        }
        if (byte == '\n' || pos >= sizeof(line) - 1u) {
            line[pos] = 0;
            handle_display_line(line);
            pos = 0;
        } else if (byte != '\r') {
            line[pos++] = (char)byte;
        }
    }
}

/* Install a default NFC mock backend so SELFTEST and NFC_READ can
 * succeed before the real frontend is wired. Replace this with the
 * PN5180 / ST25R3916 backend once A-03 is decided. */
static uint8_t s_nfc_mock_buffer[PHX_NFC_MAX_PAYLOAD_BYTES];

void app_main(void) {
    ESP_ERROR_CHECK(nvs_flash_init());
    esp_err_t boot_init_err = phx_boot_init(NULL);
    phx_boot_status_t boot_status = phx_boot_status();
    phx_calibration_reset(&calibration);
    phx_meta_cache_init(&s_metadata_cache);
    s_metadata_cache_load_err = phx_metadata_cache_store_load(&s_metadata_cache);
    s_metadata_cache_loaded = s_metadata_cache_load_err == ESP_OK;
    if (!s_metadata_cache_loaded) {
        phx_meta_cache_init(&s_metadata_cache);
    }
    esp_err_t cal_load_err = phx_calibration_store_load(&calibration);
    configure_status_led();
    configure_display_uart();

    led_engine = phx_led_engine_create(PHX_READER_STATUS_RING_PIXELS, led_dummy_backend, NULL);
    phx_power_init(NULL, power_apply_backend, NULL);
    phx_run_context_clear(&s_run_ctx);
    phx_timer_init(&s_incubation_timer, true);   /* enabled; operator may switch off */
    phx_results_init();                          /* RAM-only by default */
    phx_thermal_runtime_init(&s_thermal_runtime);/* heater OFF; no backend = disabled */
    phx_power_notify_activity((uint32_t)uptime_ms());
    phx_nfc_install_mock_backend(s_nfc_mock_buffer, sizeof(s_nfc_mock_buffer));
    phx_nfc_init();
    phx_cart_mount_init(1000);

    ESP_LOGI(TAG, "Phoenix Reader starting, protocol %s", PHX_PROTO_VERSION);
    if (boot_init_err != ESP_OK) {
        ESP_LOGW(TAG, "Boot aggregator init returned %d", (int)boot_init_err);
    }
    if (!boot_status.wifi_initialized) {
        ESP_LOGW(TAG, "WiFi manager not initialized by boot aggregator");
    }
    if (cal_load_err == ESP_OK) {
        ESP_LOGI(TAG, "Loaded calibration from NVS");
    } else {
        ESP_LOGI(TAG, "No stored calibration yet (%d)", (int)cal_load_err);
    }
    if (s_metadata_cache_loaded) {
        ESP_LOGI(TAG, "Loaded metadata cache from NVS (%u slot(s))",
                 (unsigned)metadata_cache_used_count(&s_metadata_cache));
    } else {
        ESP_LOGI(TAG, "No stored metadata cache yet (%s)",
                 metadata_store_error_str(s_metadata_cache_load_err));
    }
    display_set_state(PHX_DISPLAY_STATE_BOOT);

    xTaskCreate(heartbeat_task, "heartbeat", 2048, NULL, 1, NULL);
    xTaskCreate(boot_tick_task, "boot_tick", 3072, NULL, 1, NULL);
    xTaskCreate(led_tick_task, "led_tick", 2048, NULL, 2, NULL);
    xTaskCreate(display_uart_rx_task, "display_rx", 4096, NULL, 3, NULL);
    xTaskCreate(host_console_task, "host_console", 6144, NULL, 4, NULL);
}
