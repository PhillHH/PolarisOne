#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "phx_board_config.h"
#include "phoenix_protocol.h"
#include "phx_ui.h"
#include "phx_touch.h"
#include "phx_touch_router.h"
#include "phx_circular_menu.h"
#include "phx_a11y.h"
#include "phx_i18n.h"
#include "phx_run_workflow.h"
#include "phx_results_view.h"
#include "phx_settings_view.h"
#include "phx_display.h"
#include "ota/phx_display_ota.h"
#include "esp_heap_caps.h"

static const char *TAG = "phoenix_display";
#define PHX_DISPLAY_READER_LINE_MAX 1024u
static char current_state[32] = "boot";
static phx_ui_state_t current_ui_state = PHX_UI_BOOT;
static phx_cmenu_t s_menu;
static phx_a11y_t s_a11y;
static phx_run_workflow_t s_workflow;
static phx_results_view_t s_results;
static phx_settings_view_t s_settings_view;

static int64_t uptime_ms(void) {
    return esp_timer_get_time() / 1000;
}

static void json_event(const char *event, const char *detail) {
    printf("{\"device\":\"display\",\"event\":\"%s\",\"state\":\"%s\",\"detail\":\"%s\",\"uptime_ms\":%lld}\n",
           event,
           current_state,
           detail ? detail : "",
           (long long)uptime_ms());
    fflush(stdout);
}

static void set_state(const char *state) {
    current_ui_state = phx_ui_state_from_str(state);
    strlcpy(current_state, phx_ui_state_str(current_ui_state), sizeof(current_state));
    phx_touch_router_apply_state_regions(current_ui_state);
    phx_a11y_on_focus(&s_a11y, current_state);
    json_event("STATE", current_state);
}

static const char *menu_label_for_id(uint8_t id) {
    switch (id) {
        case 1: return phx_i18n_get(PHX_STR_MENU_START);
        case 2: return phx_i18n_get(PHX_STR_MENU_CALIBRATE);
        case 3: return phx_i18n_get(PHX_STR_MENU_STATUS);
        case 4: return phx_i18n_get(PHX_STR_MENU_SETTINGS);
        case 5: return "Timer";
        case 6: return "Results";
        default: return "Menu";
    }
}

static const char *menu_action_for_id(uint8_t id) {
    switch (id) {
        case 1: return PHX_UI_ACTION_MEASURE;
        case 2: return PHX_UI_ACTION_CALIBRATE;
        case 3: return PHX_UI_ACTION_STATUS;
        case 4: return PHX_UI_ACTION_SETTINGS;
        case 5: return PHX_UI_ACTION_TIMER_STATUS;
        case 6: return PHX_UI_ACTION_RESULTS;
        default: return "";
    }
}

static void send_reader_ui_action(uint8_t item_id) {
    char out[96];
    if (item_id == 5) {
        if (phx_run_workflow_build_timer_status(out, sizeof(out))) {
            uart_write_bytes(PHX_DISPLAY_READER_UART, out, strlen(out));
        }
        return;
    }

    const char *action = menu_action_for_id(item_id);
    if (!action || action[0] == 0) {
        return;
    }
    int n = snprintf(out, sizeof(out),
                     "{\"op\":\"" PHX_DISPLAY_OP_UI_ACTION "\",\"action\":\"%s\"}\n",
                     action);
    if (n > 0 && n < (int)sizeof(out)) {
        uart_write_bytes(PHX_DISPLAY_READER_UART, out, strlen(out));
    }
}

static void menu_action(uint8_t item_id, void *user) {
    (void)user;
    const char *label = menu_label_for_id(item_id);
    if (item_id != 6) {
        phx_results_view_clear(&s_results);
    }
    if (item_id != 4) {
        phx_settings_view_clear(&s_settings_view);
    }
    send_reader_ui_action(item_id);
    json_event("UI_ACTION", label);
    phx_a11y_confirm(&s_a11y, label);
}

static void a11y_haptic_log(phx_haptic_pattern_t pattern, void *user) {
    (void)user;
    json_event("A11Y_HAPTIC", phx_haptic_pattern_str(pattern));
}

static void a11y_announce_log(const char *text, void *user) {
    (void)user;
    json_event("A11Y_ANNOUNCE", text ? text : "");
}

static void menu_announce_focus(void) {
    const phx_cmenu_item_t *focused = phx_cmenu_focused(&s_menu);
    if (focused && focused->label) {
        phx_a11y_on_focus(&s_a11y, focused->label);
    }
}

static void menu_refresh_labels(void) {
    for (uint8_t i = 0; i < s_menu.count; ++i) {
        s_menu.items[i].label = menu_label_for_id(s_menu.items[i].id);
    }
}

static void ui_touch_event(uint16_t region_id,
                           phx_touch_evt_kind_t evt,
                           uint16_t x,
                           uint16_t y,
                           void *user) {
    (void)region_id;
    (void)user;

    switch (evt) {
        case PHX_TOUCH_EVT_SWIPE_LEFT:
        case PHX_TOUCH_EVT_SWIPE_UP:
            phx_cmenu_focus_next(&s_menu);
            menu_announce_focus();
            break;
        case PHX_TOUCH_EVT_SWIPE_RIGHT:
        case PHX_TOUCH_EVT_SWIPE_DOWN:
            phx_cmenu_focus_prev(&s_menu);
            menu_announce_focus();
            break;
        case PHX_TOUCH_EVT_TAP: {
            int idx = phx_cmenu_hit_test(&s_menu, (int16_t)x, (int16_t)y, 44);
            if (idx >= 0 && phx_cmenu_focus_set(&s_menu, (uint8_t)idx)) {
                menu_announce_focus();
                if (!phx_cmenu_activate_index(&s_menu, (uint8_t)idx)) {
                    phx_a11y_warn(&s_a11y, phx_i18n_get(PHX_STR_UNAVAILABLE));
                }
            } else if (!phx_cmenu_activate(&s_menu)) {
                phx_a11y_warn(&s_a11y, phx_i18n_get(PHX_STR_NO_ACTION));
            }
            break;
        }
        case PHX_TOUCH_EVT_LONG_PRESS:
            if (!phx_cmenu_activate(&s_menu)) {
                phx_a11y_warn(&s_a11y, phx_i18n_get(PHX_STR_NO_ACTION));
            }
            break;
        default:
            break;
    }
}

static void ui_interaction_init(void) {
    phx_a11y_init(&s_a11y, a11y_haptic_log, a11y_announce_log, NULL);

    phx_cmenu_init(&s_menu, 240, 240, 170);
    phx_cmenu_item_t start = {
        .id = 1, .label = phx_i18n_get(PHX_STR_MENU_START), .icon = -1, .enabled = true,
        .on_select = menu_action, .user = NULL,
    };
    phx_cmenu_item_t calibrate = {
        .id = 2, .label = phx_i18n_get(PHX_STR_MENU_CALIBRATE), .icon = -1, .enabled = true,
        .on_select = menu_action, .user = NULL,
    };
    phx_cmenu_item_t status = {
        .id = 3, .label = phx_i18n_get(PHX_STR_MENU_STATUS), .icon = -1, .enabled = true,
        .on_select = menu_action, .user = NULL,
    };
    phx_cmenu_item_t settings = {
        .id = 4, .label = phx_i18n_get(PHX_STR_MENU_SETTINGS), .icon = -1, .enabled = true,
        .on_select = menu_action, .user = NULL,
    };
    phx_cmenu_item_t timer = {
        .id = 5, .label = "Timer", .icon = -1, .enabled = true,
        .on_select = menu_action, .user = NULL,
    };
    phx_cmenu_item_t results = {
        .id = 6, .label = "Results", .icon = -1, .enabled = true,
        .on_select = menu_action, .user = NULL,
    };
    phx_cmenu_add(&s_menu, &start);
    phx_cmenu_add(&s_menu, &calibrate);
    phx_cmenu_add(&s_menu, &status);
    phx_cmenu_add(&s_menu, &settings);
    phx_cmenu_add(&s_menu, &timer);
    phx_cmenu_add(&s_menu, &results);

    phx_touch_router_init(800, 70);
    phx_touch_router_set_callback(ui_touch_event, NULL);
    phx_touch_router_apply_state_regions(current_ui_state);
    menu_announce_focus();
}

static void emit_ota_status_event(const char *event) {
    phx_display_ota_status_t st = phx_display_ota_status();
    printf("{\"device\":\"display\",\"event\":\"%s\",\"ota\":{\"state\":\"%s\","
           "\"expected\":%u,\"received\":%u,\"error\":%d},\"uptime_ms\":%lld}\n",
           event,
           phx_display_ota_state_str(st.state),
           (unsigned)st.expected_bytes,
           (unsigned)st.received_bytes,
           (int)st.last_error,
           (long long)uptime_ms());
    fflush(stdout);
}

static bool json_get_short_string(const char *line, const char *key,
                                  char *dst, size_t dst_cap) {
    if (!line || !key || !dst || dst_cap == 0) return false;
    char pattern[32];
    int n = snprintf(pattern, sizeof(pattern), "\"%s\":\"", key);
    if (n <= 0 || n >= (int)sizeof(pattern)) return false;

    const char *p = strstr(line, pattern);
    if (!p) return false;
    p += (size_t)n;

    size_t o = 0;
    while (*p && *p != '"' && o + 1 < dst_cap) {
        dst[o++] = *p++;
    }
    dst[o] = 0;
    return o > 0 && *p == '"';
}

static void configure_reader_uart(void) {
    const uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    ESP_ERROR_CHECK(uart_driver_install(PHX_DISPLAY_READER_UART,
                                        PHX_DISPLAY_UART_BUF_SIZE,
                                        PHX_DISPLAY_UART_BUF_SIZE, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(PHX_DISPLAY_READER_UART, &uart_config));
    ESP_ERROR_CHECK(uart_set_pin(PHX_DISPLAY_READER_UART,
                                 PHX_DISPLAY_READER_UART_TX_GPIO,
                                 PHX_DISPLAY_READER_UART_RX_GPIO,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
}

static void configure_status_led(void) {
    gpio_config_t io_conf = {
        .pin_bit_mask = 1ULL << PHX_DISPLAY_STATUS_LED_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io_conf));
}

static void render_stub_task(void *arg) {
    (void)arg;
    while (true) {
        bool active = strcmp(current_state, "idle") != 0 && strcmp(current_state, "done") != 0;
        gpio_set_level(PHX_DISPLAY_STATUS_LED_GPIO, active ? 1 : 0);
        vTaskDelay(pdMS_TO_TICKS(active ? 120 : 800));
        gpio_set_level(PHX_DISPLAY_STATUS_LED_GPIO, 0);
        vTaskDelay(pdMS_TO_TICKS(active ? 120 : 800));
    }
}

static void handle_reader_line(char *line) {
    line[strcspn(line, "\r\n")] = 0;

    if (strstr(line, "\"op\":\"ping\"") != NULL) {
        uart_write_bytes(PHX_DISPLAY_READER_UART, "{\"op\":\"pong\",\"value\":\"display\"}\n", 34);
        json_event("PING", "pong sent");
        return;
    }

    if (strstr(line, "\"op\":\"status\"") != NULL) {
        phx_display_ota_status_t ost = phx_display_ota_status();
        char out[224];
        int n = snprintf(out, sizeof(out),
                         "{\"op\":\"status\",\"state\":\"%s\",\"ota\":{\"state\":\"%s\","
                         "\"expected\":%u,\"received\":%u,\"error\":%d},"
                         "\"uptime_ms\":%lld}\n",
                         current_state,
                         phx_display_ota_state_str(ost.state),
                         (unsigned)ost.expected_bytes,
                         (unsigned)ost.received_bytes,
                         (int)ost.last_error,
                         (long long)uptime_ms());
        if (n > 0 && n < (int)sizeof(out)) {
            uart_write_bytes(PHX_DISPLAY_READER_UART, out, strlen(out));
        }
        json_event("STATUS", "status sent");
        return;
    }

    if (strstr(line, "\"op\":\"ota_status\"") != NULL) {
        phx_display_ota_status_t ost = phx_display_ota_status();
        char out[192];
        int n = snprintf(out, sizeof(out),
                         "{\"op\":\"ota_status\",\"state\":\"%s\","
                         "\"expected\":%u,\"received\":%u,\"error\":%d}\n",
                         phx_display_ota_state_str(ost.state),
                         (unsigned)ost.expected_bytes,
                         (unsigned)ost.received_bytes,
                         (int)ost.last_error);
        if (n > 0 && n < (int)sizeof(out)) {
            uart_write_bytes(PHX_DISPLAY_READER_UART, out, strlen(out));
        }
        emit_ota_status_event("OTA_STATUS");
        return;
    }

    if (strstr(line, "\"op\":\"phx_firmware_reboot\"") != NULL) {
        esp_err_t e = phx_display_ota_apply();
        if (e != ESP_OK) {
            emit_ota_status_event("OTA_APPLY_FAILED");
            const char *out = "{\"op\":\"phx_firmware_reboot\",\"accepted\":false}\n";
            uart_write_bytes(PHX_DISPLAY_READER_UART, out, strlen(out));
        }
        return;
    }

    if (strstr(line, "\"op\":\"" PHX_DISPLAY_OP_UI_ACK "\"") != NULL) {
        phx_run_workflow_apply_reader_line(&s_workflow, line);
        json_event("UI_ACK", line);
        return;
    }

    if (phx_run_workflow_apply_reader_line(&s_workflow, line)) {
        if (s_workflow.timer_fired) {
            phx_a11y_confirm(&s_a11y, "Timer");
        }
        json_event("RUN_WORKFLOW", line);
        return;
    }

    if (phx_results_view_apply_reader_line(&s_results, line)) {
        phx_settings_view_clear(&s_settings_view);
        const char *mode = phx_results_view_mode_str(s_results.mode);
        phx_a11y_on_focus(&s_a11y,
                          s_results.mode == PHX_RESULTS_VIEW_DETAIL ? "Result" : "Results");
        json_event("RESULT_VIEW", mode);
        return;
    }

    if (phx_settings_view_apply_reader_line(&s_settings_view, line)) {
        phx_results_view_clear(&s_results);
        phx_a11y_on_focus(&s_a11y, "Settings");
        json_event("SETTINGS_VIEW", s_settings_view.locale);
        return;
    }

    if (strstr(line, "\"op\":\"set_locale\"") != NULL) {
        char locale[12];
        if (json_get_short_string(line, "locale", locale, sizeof(locale))) {
            phx_locale_t l = phx_i18n_locale_from_code(locale);
            phx_i18n_set_locale(l);
            menu_refresh_labels();
            menu_announce_focus();
            json_event("LOCALE", phx_i18n_locale_str(l));
        } else {
            json_event("LOCALE", "invalid");
        }
        return;
    }

    if (strstr(line, "\"op\":\"set_state\"") != NULL) {
        if (strstr(line, "\"" PHX_DISPLAY_STATE_BOOT "\"") != NULL) {
            set_state(PHX_DISPLAY_STATE_BOOT);
        } else if (strstr(line, "\"" PHX_DISPLAY_STATE_IDLE "\"") != NULL) {
            set_state(PHX_DISPLAY_STATE_IDLE);
        } else if (strstr(line, "\"" PHX_DISPLAY_STATE_BUSY "\"") != NULL) {
            set_state(PHX_DISPLAY_STATE_BUSY);
        } else if (strstr(line, "\"" PHX_DISPLAY_STATE_CALIBRATING "\"") != NULL) {
            set_state(PHX_DISPLAY_STATE_CALIBRATING);
        } else if (strstr(line, "\"" PHX_DISPLAY_STATE_CAPTURING "\"") != NULL) {
            set_state(PHX_DISPLAY_STATE_CAPTURING);
        } else if (strstr(line, "\"" PHX_DISPLAY_STATE_MEASURING "\"") != NULL) {
            set_state(PHX_DISPLAY_STATE_MEASURING);
        } else if (strstr(line, "\"" PHX_DISPLAY_STATE_DONE "\"") != NULL) {
            set_state(PHX_DISPLAY_STATE_DONE);
        } else if (strstr(line, "\"" PHX_DISPLAY_STATE_ERROR "\"") != NULL) {
            set_state(PHX_DISPLAY_STATE_ERROR);
        } else if (strstr(line, "\"" PHX_DISPLAY_STATE_LED_TEST "\"") != NULL) {
            set_state(PHX_DISPLAY_STATE_LED_TEST);
        } else {
            set_state("unknown");
        }
        return;
    }

    json_event("RX_UNKNOWN", line);
}

static void reader_line_feed_byte(uint8_t byte, char *line, size_t *pos) {
    if (byte == '\n' || *pos >= PHX_DISPLAY_READER_LINE_MAX - 1u) {
        line[*pos] = 0;
        handle_reader_line(line);
        *pos = 0;
    } else if (byte != '\r') {
        line[(*pos)++] = (char)byte;
    }
}

static void reader_uart_task(void *arg) {
    (void)arg;
    uint8_t byte;
    char line[PHX_DISPLAY_READER_LINE_MAX];
    size_t pos = 0;
    bool ota_stream = false;
    uint8_t magic_buf[4];
    uint8_t magic_pos = 0;
    const uint8_t magic[4] = {
        (uint8_t)PHX_DISPLAY_OTA_MAGIC[0],
        (uint8_t)PHX_DISPLAY_OTA_MAGIC[1],
        (uint8_t)PHX_DISPLAY_OTA_MAGIC[2],
        (uint8_t)PHX_DISPLAY_OTA_MAGIC[3],
    };

    while (true) {
        int n = uart_read_bytes(PHX_DISPLAY_READER_UART, &byte, 1, pdMS_TO_TICKS(100));
        if (n <= 0) {
            continue;
        }

        if (ota_stream) {
            esp_err_t e = phx_display_ota_feed(&byte, 1);
            phx_display_ota_status_t st = phx_display_ota_status();
            if (e != ESP_OK || st.state == PHX_DISPLAY_OTA_ERROR) {
                emit_ota_status_event("OTA_ERROR");
                ota_stream = false;
                magic_pos = 0;
                pos = 0;
            } else if (st.state == PHX_DISPLAY_OTA_READY) {
                emit_ota_status_event("OTA_READY");
                ota_stream = false;
                magic_pos = 0;
                pos = 0;
            }
            continue;
        }

        if (byte == magic[magic_pos]) {
            magic_buf[magic_pos++] = byte;
            if (magic_pos == sizeof(magic_buf)) {
                ota_stream = true;
                pos = 0;
                esp_err_t e = phx_display_ota_feed(magic_buf, sizeof(magic_buf));
                if (e != ESP_OK) {
                    emit_ota_status_event("OTA_ERROR");
                    ota_stream = false;
                } else {
                    emit_ota_status_event("OTA_START");
                }
                magic_pos = 0;
            }
            continue;
        }

        if (magic_pos > 0) {
            for (uint8_t i = 0; i < magic_pos; ++i) {
                reader_line_feed_byte(magic_buf[i], line, &pos);
            }
            magic_pos = 0;
            if (byte == magic[0]) {
                magic_buf[magic_pos++] = byte;
                continue;
            }
        }

        reader_line_feed_byte(byte, line, &pos);
    }
}

/* ---------- UI render task ----------
 * The framebuffer is RGB565 480x480 = 460800 bytes. We try PSRAM first
 * and fall back to DRAM if PSRAM is not present (host tests). The
 * framebuffer is owned by this task. */
static uint16_t *s_framebuffer;

static void ui_render_task(void *arg) {
    (void)arg;
    uint32_t tick = 0;
    while (true) {
        if (s_framebuffer) {
            phx_ui_state_t ui_state = phx_ui_state_from_str(current_state);
            phx_ui_render(ui_state, s_framebuffer, tick);
            if (s_settings_view.visible) {
                phx_ui_render_settings_view(&s_settings_view, s_framebuffer);
            } else if (phx_results_view_visible(&s_results)) {
                phx_ui_render_results_view(&s_results, s_framebuffer);
            } else {
                phx_ui_render_circular_menu(&s_menu, s_framebuffer);
            }
            if (s_workflow.timer_visible) {
                phx_ui_render_timer_overlay(s_framebuffer,
                                            s_workflow.timer_remaining_ms,
                                            s_workflow.timer_duration_ms,
                                            s_workflow.timer_fired);
            }
            phx_display_present(s_framebuffer);
        }
        tick += 50;
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

static void touch_poll_task(void *arg) {
    (void)arg;
    phx_touch_config_t cfg = {
        .i2c_port = PHX_DISPLAY_TOUCH_I2C_PORT,
        .sda_gpio = PHX_DISPLAY_TOUCH_SDA_GPIO,
        .scl_gpio = PHX_DISPLAY_TOUCH_SCL_GPIO,
        .irq_gpio = PHX_DISPLAY_TOUCH_IRQ_GPIO,
        .reset_gpio = PHX_DISPLAY_TOUCH_RESET_GPIO,
        .freq_hz = PHX_DISPLAY_TOUCH_I2C_HZ,
        .panel_width = PHX_UI_FB_WIDTH,
        .panel_height = PHX_UI_FB_HEIGHT,
    };

    esp_err_t e = phx_touch_init(&cfg);
    if (e != ESP_OK) {
        ESP_LOGW(TAG, "Touch init returned %d; touch UI disabled for bring-up", (int)e);
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "Touch detected: %s", phx_touch_chip_str(phx_touch_active_chip()));

    phx_touch_point_t points[PHX_TOUCH_MAX_POINTS];
    while (true) {
        int n = phx_touch_poll(points, PHX_TOUCH_MAX_POINTS);
        if (n < 0) n = 0;
        phx_touch_router_feed(points, (uint8_t)n, (uint32_t)uptime_ms());
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

static void ui_init_framebuffer(void) {
    size_t bytes = (size_t)PHX_UI_FB_PIXELS * sizeof(uint16_t);
#ifdef MALLOC_CAP_SPIRAM
    s_framebuffer = (uint16_t *)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_framebuffer) {
        s_framebuffer = (uint16_t *)heap_caps_malloc(bytes, MALLOC_CAP_8BIT);
    }
#else
    s_framebuffer = (uint16_t *)malloc(bytes);
#endif
    if (s_framebuffer) {
        memset(s_framebuffer, 0, bytes);
    } else {
        ESP_LOGW(TAG, "Could not allocate %u-byte framebuffer; UI disabled", (unsigned)bytes);
    }
}

void app_main(void) {
    ESP_ERROR_CHECK(nvs_flash_init());
    configure_status_led();
    configure_reader_uart();
    ESP_ERROR_CHECK(phx_display_ota_init());
    phx_run_workflow_init(&s_workflow);
    phx_results_view_init(&s_results);
    phx_settings_view_init(&s_settings_view);
    ui_interaction_init();

    /* Display driver init. GPIOs are placeholders for the eventual
     * board; the user confirms the real pinout via A-01. */
    phx_display_config_t dcfg = {
        .spi_host = PHX_DISPLAY_SPI_HOST,
        .spi_clk_hz = PHX_DISPLAY_SPI_CLK_HZ,
        .cs_gpio = PHX_DISPLAY_SPI_CS_GPIO,
        .sck_gpio = PHX_DISPLAY_SPI_SCK_GPIO,
        .sda_gpio = PHX_DISPLAY_SPI_SDA_GPIO,
        .reset_gpio = PHX_DISPLAY_RESET_GPIO,
        .backlight_gpio = PHX_DISPLAY_BACKLIGHT_GPIO,
        .bus = PHX_DISPLAY_BUS_RGB18,
    };
    esp_err_t e = phx_display_init(&dcfg);
    if (e != ESP_OK) {
        ESP_LOGW(TAG, "ST7701S init returned %d; continuing for bring-up", e);
    }
    ui_init_framebuffer();

    ESP_LOGI(TAG, "Phoenix Display starting, protocol %s", PHX_PROTO_VERSION);
    json_event(PHX_EVT_BOOT, "ready");

    xTaskCreate(render_stub_task, "render_stub", 2048, NULL, 1, NULL);
    xTaskCreate(ui_render_task,   "ui_render",   4096, NULL, 2, NULL);
    xTaskCreate(touch_poll_task,  "touch_poll",  4096, NULL, 3, NULL);
    xTaskCreate(reader_uart_task, "reader_uart", 4096, NULL, 4, NULL);
}
