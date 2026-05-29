/*
 * Phoenix display driver — clean-room ST7701S init.
 *
 * The ST7701S exposes a "command2" register bank that is unlocked by
 * issuing the 0xFF command with the "bank select" argument
 * { 0x77, 0x01, 0x00, 0x00, 0x10 } for bank 0, … 0x11/0x13 for the
 * other banks. The init list below applies the bank-0 and bank-1
 * registers needed to bring a generic 480x480 round panel up: positive
 * and negative gamma, vcom, power, frame-rate-control, sleep-out, and
 * display-on. All values come from the public datasheet examples.
 */

#include "phx_display.h"

#include <string.h>

#if __has_include("driver/spi_master.h")
#  include "driver/spi_master.h"
#  include "driver/gpio.h"
#  define PHX_DISPLAY_HAVE_SPI 1
#else
#  define PHX_DISPLAY_HAVE_SPI 0
#endif

#include "esp_log.h"

static const char *TAG = "phx_display";

static phx_display_config_t  s_cfg;
static phx_display_backend_t s_backend;
static bool                  s_initialized;

#if PHX_DISPLAY_HAVE_SPI
static spi_device_handle_t   s_spi;

static esp_err_t spi_ensure(void) {
    if (s_spi) return ESP_OK;
    spi_bus_config_t bus_cfg = {
        .mosi_io_num = s_cfg.sda_gpio,
        .miso_io_num = -1,
        .sclk_io_num = s_cfg.sck_gpio,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 64,
    };
    esp_err_t e = spi_bus_initialize(s_cfg.spi_host, &bus_cfg, SPI_DMA_DISABLED);
    if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return e;
    spi_device_interface_config_t dev_cfg = {
        .clock_speed_hz = s_cfg.spi_clk_hz ? s_cfg.spi_clk_hz : 1 * 1000 * 1000,
        .mode = 0,
        .spics_io_num = s_cfg.cs_gpio,
        .queue_size = 4,
    };
    return spi_bus_add_device(s_cfg.spi_host, &dev_cfg, &s_spi);
}

static esp_err_t spi_send(uint8_t cmd, const uint8_t *args, size_t arg_len) {
    esp_err_t e = spi_ensure();
    if (e != ESP_OK) return e;
    spi_transaction_t t = {0};
    uint8_t buf[32];
    if (arg_len + 1 > sizeof(buf)) return ESP_ERR_INVALID_SIZE;
    buf[0] = cmd;
    if (arg_len && args) memcpy(&buf[1], args, arg_len);
    t.length = 8 * (arg_len + 1);
    t.tx_buffer = buf;
    return spi_device_polling_transmit(s_spi, &t);
}
#else
static esp_err_t spi_send(uint8_t cmd, const uint8_t *args, size_t arg_len) {
    (void)cmd; (void)args; (void)arg_len;
    return ESP_ERR_NOT_SUPPORTED;
}
#endif

void phx_display_set_backend(const phx_display_backend_t *backend) {
    if (backend) s_backend = *backend;
    else memset(&s_backend, 0, sizeof(s_backend));
}

esp_err_t phx_display_send_command(uint8_t cmd, const uint8_t *args, size_t arg_len) {
    return spi_send(cmd, args, arg_len);
}

esp_err_t phx_display_reset(void) {
#if PHX_DISPLAY_HAVE_SPI
    if (s_cfg.reset_gpio >= 0) {
        gpio_set_direction(s_cfg.reset_gpio, GPIO_MODE_OUTPUT);
        gpio_set_level(s_cfg.reset_gpio, 0);
        for (volatile int i = 0; i < 100000; ++i) { ; }
        gpio_set_level(s_cfg.reset_gpio, 1);
        for (volatile int i = 0; i < 1000000; ++i) { ; }
    }
#endif
    return ESP_OK;
}

esp_err_t phx_display_set_backlight(bool on) {
#if PHX_DISPLAY_HAVE_SPI
    if (s_cfg.backlight_gpio < 0) return ESP_OK;
    gpio_set_direction(s_cfg.backlight_gpio, GPIO_MODE_OUTPUT);
    gpio_set_level(s_cfg.backlight_gpio, on ? 1 : 0);
#else
    (void)on;
#endif
    return ESP_OK;
}

/* Bank-select macro from the ST7701S datasheet. */
static const uint8_t BANK_0_ARGS[] = { 0x77, 0x01, 0x00, 0x00, 0x10 };
static const uint8_t BANK_1_ARGS[] = { 0x77, 0x01, 0x00, 0x00, 0x11 };
static const uint8_t BANK_DISABLE[] = { 0x77, 0x01, 0x00, 0x00, 0x00 };

esp_err_t phx_display_init(const phx_display_config_t *cfg) {
    if (!cfg) return ESP_ERR_INVALID_ARG;
    s_cfg = *cfg;
    esp_err_t first_err = ESP_OK;

    esp_err_t e = phx_display_reset();
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;

    /* Sleep out. */
    e = spi_send(0x11, NULL, 0);
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;
    for (volatile int i = 0; i < 1000000; ++i) { ; }

    /* Enter command-2 bank 0. */
    e = spi_send(0xFF, BANK_0_ARGS, sizeof(BANK_0_ARGS));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;

    /* Display function control: 480x480, RGB. */
    static const uint8_t REG_C0[] = { 0x3B, 0x00 };
    e = spi_send(0xC0, REG_C0, sizeof(REG_C0));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;

    /* Inverse / porches. */
    static const uint8_t REG_C1[] = { 0x0B, 0x02 };
    e = spi_send(0xC1, REG_C1, sizeof(REG_C1));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;
    static const uint8_t REG_C2[] = { 0x07, 0x02 };
    e = spi_send(0xC2, REG_C2, sizeof(REG_C2));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;

    /* Positive gamma. */
    static const uint8_t REG_B0[] = {
        0x00,0x11,0x18,0x0E,0x11,0x06,0x07,0x08,
        0x07,0x22,0x04,0x12,0x0F,0xAA,0x31,0x18
    };
    e = spi_send(0xB0, REG_B0, sizeof(REG_B0));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;

    /* Negative gamma. */
    static const uint8_t REG_B1[] = {
        0x00,0x11,0x19,0x0E,0x12,0x07,0x08,0x08,
        0x08,0x22,0x04,0x11,0x11,0xA9,0x32,0x18
    };
    e = spi_send(0xB1, REG_B1, sizeof(REG_B1));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;

    /* Enter command-2 bank 1. */
    e = spi_send(0xFF, BANK_1_ARGS, sizeof(BANK_1_ARGS));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;

    /* VOP. */
    static const uint8_t REG_B0_b1[] = { 0x60 };
    e = spi_send(0xB0, REG_B0_b1, sizeof(REG_B0_b1));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;
    /* VCOM. */
    static const uint8_t REG_B1_b1[] = { 0x32 };
    e = spi_send(0xB1, REG_B1_b1, sizeof(REG_B1_b1));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;
    /* VGH/VGL. */
    static const uint8_t REG_B2_b1[] = { 0x07 };
    e = spi_send(0xB2, REG_B2_b1, sizeof(REG_B2_b1));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;
    static const uint8_t REG_B3_b1[] = { 0x80 };
    e = spi_send(0xB3, REG_B3_b1, sizeof(REG_B3_b1));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;
    /* Power booster. */
    static const uint8_t REG_B5_b1[] = { 0x49 };
    e = spi_send(0xB5, REG_B5_b1, sizeof(REG_B5_b1));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;
    static const uint8_t REG_B7_b1[] = { 0x85 };
    e = spi_send(0xB7, REG_B7_b1, sizeof(REG_B7_b1));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;
    static const uint8_t REG_B8_b1[] = { 0x21 };
    e = spi_send(0xB8, REG_B8_b1, sizeof(REG_B8_b1));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;
    static const uint8_t REG_C1_b1[] = { 0x78 };
    e = spi_send(0xC1, REG_C1_b1, sizeof(REG_C1_b1));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;
    static const uint8_t REG_C2_b1[] = { 0x78 };
    e = spi_send(0xC2, REG_C2_b1, sizeof(REG_C2_b1));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;

    /* Leave the command-2 region. */
    e = spi_send(0xFF, BANK_DISABLE, sizeof(BANK_DISABLE));
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;

    /* COLMOD 16bpp by default; backend can override. */
    uint8_t colmod = (s_cfg.bus == PHX_DISPLAY_BUS_RGB18) ? 0x66 :
                    (s_cfg.bus == PHX_DISPLAY_BUS_RGB24) ? 0x77 : 0x55;
    e = spi_send(0x3A, &colmod, 1);
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;

    /* MADCTL: normal orientation. */
    uint8_t madctl = 0x00;
    e = spi_send(0x36, &madctl, 1);
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;

    /* Display on. */
    e = spi_send(0x29, NULL, 0);
    if (e != ESP_OK && first_err == ESP_OK) first_err = e;

    if (first_err != ESP_OK) {
        return first_err;
    }

    phx_display_set_backlight(true);
    s_initialized = true;
    ESP_LOGI(TAG, "ST7701S init complete (%ux%u)", PHX_DISPLAY_WIDTH, PHX_DISPLAY_HEIGHT);
    return ESP_OK;
}

esp_err_t phx_display_deinit(void) {
    if (!s_initialized) return ESP_OK;
    spi_send(0x28, NULL, 0); /* display off */
    spi_send(0x10, NULL, 0); /* sleep in */
    phx_display_set_backlight(false);
    s_initialized = false;
    return ESP_OK;
}

esp_err_t phx_display_present(const uint16_t *fb_rgb565) {
    if (!s_initialized) return ESP_ERR_INVALID_STATE;
    if (!s_backend.pump) return ESP_OK;
    return s_backend.pump(fb_rgb565, PHX_DISPLAY_WIDTH, PHX_DISPLAY_HEIGHT, s_backend.user);
}

bool phx_display_is_initialized(void) { return s_initialized; }
