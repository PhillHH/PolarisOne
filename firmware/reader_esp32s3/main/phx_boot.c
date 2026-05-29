/*
 * Phoenix boot aggregator — clean-room.
 */

#include "phx_boot.h"

#include <stdio.h>
#include <string.h>

#include "esp_log.h"

#include "phx_board_config.h"
#include "phx_audit_log.h"
#include "phx_ble_provision.h"
#include "phx_cartridge.h"
#include "phx_cloud.h"
#include "phx_led.h"
#include "phx_led_ws2812.h"
#include "phx_logs_export.h"
#include "phx_ota.h"
#include "phx_ota_backend_idf.h"
#include "phx_progress.h"
#include "phx_rtc.h"
#include "phx_wifi.h"

static const char *TAG = "phx_boot";

static phx_boot_config_t s_cfg;
static phx_boot_status_t s_status;
static phx_ota_t        *s_ota;

phx_boot_config_t phx_boot_default_config(void) {
    phx_boot_config_t c = {
        .start_wifi = true,
        .start_ble_provisioning_if_no_creds = true,
        .start_cartridge_polling = true,
        .start_ota_backend = true,
        .install_progress_emitter = true,
        .cartridge_poll_ms = 500,
    };
    return c;
}

static void progress_emit_stdout(const char *line, void *user) {
    (void)user;
    if (line) {
        fputs(line, stdout);
        fflush(stdout);
    }
}

esp_err_t phx_boot_init(const phx_boot_config_t *cfg) {
    s_cfg = cfg ? *cfg : phx_boot_default_config();
    memset(&s_status, 0, sizeof(s_status));

    /* 1. RTC. Loads its anchor from NVS on init. */
    if (phx_rtc_init() == ESP_OK) {
        s_status.rtc_loaded_from_nvs = true;
    }

    /* 2. Audit log + boot event. */
    if (phx_audit_init() == ESP_OK) {
        s_status.audit_initialized = true;
        phx_audit_append(PHX_AUDIT_BOOT, PHX_AUDIT_SEVERITY_INFO, 0, "phx_boot_init");
    }

    /* 3. Progress emitter — anyone calling phx_progress_update/finish now
     *    gets envelope lines printed on stdout. */
    if (s_cfg.install_progress_emitter) {
        phx_progress_set_emitter(progress_emit_stdout, NULL);
        phx_progress_set_min_interval_ms(200);
    }

    /* 4. Cartridge polling. */
    if (s_cfg.start_cartridge_polling) {
        if (phx_cart_mount_init(s_cfg.cartridge_poll_ms) == ESP_OK) {
            s_status.cartridge_polling = true;
        }
    }

    /* 5. WiFi. */
    if (s_cfg.start_wifi) {
        esp_err_t e = phx_wifi_init();
        if (e == ESP_OK) {
            s_status.wifi_initialized = true;
            if (phx_wifi_credentials_present()) {
                phx_wifi_connect();
            } else if (s_cfg.start_ble_provisioning_if_no_creds) {
                phx_ble_provision_config_t bcfg = {0};
                strncpy(bcfg.device_name, "phx-XXXX", sizeof(bcfg.device_name) - 1);
                phx_ble_provision_init(&bcfg);
                if (phx_ble_provision_start() == ESP_OK) {
                    s_status.ble_provisioning_active = true;
                }
            }
        }
    }

    /* 6. Cloud — only attempt once we know we have a stored broker. */
    {
        phx_cloud_config_t cc;
        if (phx_cloud_load_config(&cc) == ESP_OK && cc.broker_url[0]) {
            if (phx_cloud_init(&cc) == ESP_OK) {
                s_status.cloud_initialized = true;
                /* Defer connect until WiFi reports CONNECTED. */
            }
        }
    }

    /* 7. OTA backend + state machine. */
    if (s_cfg.start_ota_backend) {
        phx_ota_backend_idf_config_t ocfg = {
            .display_uart_num = PHX_READER_DISPLAY_UART,
            .require_signature = PHX_READER_OTA_REQUIRE_SIGNATURE,
            .signature_scheme = PHX_OTA_SIG_ECDSA_P256_SHA256_RAW,
            .signature_public_key_p256 = PHX_READER_OTA_PUBLIC_KEY_P256_BYTES,
        };
        phx_ota_backend_t back;
        if (phx_ota_backend_idf_install(&back, &ocfg) == ESP_OK) {
            s_ota = phx_ota_create(&back, "0.3.0", PHX_READER_DEVICE_ID, 0);
            if (s_ota) {
                s_status.ota_backend_installed = true;
            }
        }
    }

    ESP_LOGI(TAG, "phx_boot complete: rtc=%d audit=%d cart=%d wifi=%d ble=%d cloud=%d ota=%d",
             s_status.rtc_loaded_from_nvs,
             s_status.audit_initialized,
             s_status.cartridge_polling,
             s_status.wifi_initialized,
             s_status.ble_provisioning_active,
             s_status.cloud_initialized,
             s_status.ota_backend_installed);
    return ESP_OK;
}

void phx_boot_periodic_tick(uint32_t now_ms) {
    if (s_status.cartridge_polling) {
        phx_cart_mount_tick(now_ms);
    }
    if (s_ota) {
        phx_ota_tick(s_ota, now_ms);
    }
}

phx_boot_status_t phx_boot_status(void) { return s_status; }

phx_ota_t *phx_boot_ota(void) { return s_ota; }

esp_err_t phx_boot_install_led_ring(phx_led_engine_t *engine) {
    if (!engine) return ESP_ERR_INVALID_ARG;
#ifdef PHX_READER_STATUS_RING_DATA_GPIO
    if (PHX_READER_STATUS_RING_DATA_GPIO < 0) {
        return ESP_ERR_NOT_FOUND;
    }
    phx_led_ws2812_config_t cfg = {
        .gpio_num    = PHX_READER_STATUS_RING_DATA_GPIO,
        .pixel_count = PHX_READER_STATUS_RING_PIXELS,
        .order       = PHX_LED_ORDER_GRB,
    };
    esp_err_t e = phx_led_ws2812_init(&cfg);
    if (e != ESP_OK) {
        ESP_LOGW(TAG, "WS2812 init failed (%d); LED engine stays on previous backend",
                 (int)e);
        return e;
    }
    phx_led_engine_set_apply_fn(engine, phx_led_ws2812_apply, NULL);
    ESP_LOGI(TAG, "WS2812 RMT backend installed on GPIO %d, %u pixels",
             PHX_READER_STATUS_RING_DATA_GPIO,
             (unsigned)PHX_READER_STATUS_RING_PIXELS);
    return ESP_OK;
#else
    return ESP_ERR_NOT_FOUND;
#endif
}
