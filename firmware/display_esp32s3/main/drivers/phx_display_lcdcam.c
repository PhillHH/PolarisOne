/*
 * Phoenix LCD_CAM RGB pump — clean-room ESP32-S3.
 */

#include "phx_display_lcdcam.h"

#include <string.h>

#if __has_include("esp_lcd_panel_rgb.h")
#  include "esp_lcd_panel_rgb.h"
#  include "esp_lcd_panel_ops.h"
#  define PHX_DISP_LCDCAM_HAVE_IDF 1
#else
#  define PHX_DISP_LCDCAM_HAVE_IDF 0
#endif

#include "esp_log.h"

static const char *TAG = "phx_disp_lcdcam";

static phx_display_lcdcam_config_t s_cfg;
#if PHX_DISP_LCDCAM_HAVE_IDF
static esp_lcd_panel_handle_t s_panel;
#endif
static bool s_initialized;

esp_err_t phx_display_lcdcam_init(const phx_display_lcdcam_config_t *cfg) {
    if (!cfg) return ESP_ERR_INVALID_ARG;
    s_cfg = *cfg;

#if PHX_DISP_LCDCAM_HAVE_IDF
    esp_lcd_rgb_panel_config_t pc = {0};
    pc.clk_src = LCD_CLK_SRC_DEFAULT;
    pc.timings.pclk_hz = cfg->pclk_hz ? cfg->pclk_hz : 30000000;
    pc.timings.h_res = PHX_DISPLAY_WIDTH;
    pc.timings.v_res = PHX_DISPLAY_HEIGHT;
    pc.timings.hsync_pulse_width = cfg->hsync_pulse_width;
    pc.timings.hsync_back_porch  = cfg->hsync_back_porch;
    pc.timings.hsync_front_porch = cfg->hsync_front_porch;
    pc.timings.vsync_pulse_width = cfg->vsync_pulse_width;
    pc.timings.vsync_back_porch  = cfg->vsync_back_porch;
    pc.timings.vsync_front_porch = cfg->vsync_front_porch;
    pc.timings.flags.hsync_idle_low = cfg->hsync_idle_low;
    pc.timings.flags.vsync_idle_low = cfg->vsync_idle_low;
    pc.timings.flags.pclk_active_neg = cfg->pclk_active_neg;
    pc.data_width = 16; /* RGB565 packed; ST7701S accepts 565 via COLMOD */
    pc.bits_per_pixel = 16;
    pc.num_fbs = 1;
    pc.bounce_buffer_size_px = PHX_DISPLAY_WIDTH * 16;
    pc.hsync_gpio_num = cfg->hsync_gpio;
    pc.vsync_gpio_num = cfg->vsync_gpio;
    pc.de_gpio_num    = cfg->de_gpio;
    pc.pclk_gpio_num  = cfg->pclk_gpio;
    for (int i = 0; i < 16; ++i) pc.data_gpio_nums[i] = cfg->data_gpio[i];
    pc.disp_gpio_num = -1;

    esp_err_t e = esp_lcd_new_rgb_panel(&pc, &s_panel);
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "rgb panel new failed %d", (int)e);
        return e;
    }
    e = esp_lcd_panel_init(s_panel);
    if (e != ESP_OK) return e;
#endif
    s_initialized = true;
    ESP_LOGI(TAG, "LCD_CAM RGB pump ready %dx%d @ %uHz",
             PHX_DISPLAY_WIDTH, PHX_DISPLAY_HEIGHT,
             (unsigned)(cfg->pclk_hz ? cfg->pclk_hz : 30000000));
    return ESP_OK;
}

esp_err_t phx_display_lcdcam_deinit(void) {
#if PHX_DISP_LCDCAM_HAVE_IDF
    if (s_panel) {
        esp_lcd_panel_del(s_panel);
        s_panel = NULL;
    }
#endif
    s_initialized = false;
    return ESP_OK;
}

esp_err_t phx_display_lcdcam_pump(const uint16_t *fb,
                                  uint16_t width, uint16_t height, void *user) {
    (void)user;
    if (!fb) return ESP_ERR_INVALID_ARG;
#if PHX_DISP_LCDCAM_HAVE_IDF
    if (!s_initialized || !s_panel) return ESP_ERR_INVALID_STATE;
    return esp_lcd_panel_draw_bitmap(s_panel, 0, 0, width, height, fb);
#else
    (void)width; (void)height;
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_display_lcdcam_install_as_backend(void) {
    phx_display_backend_t b = {
        .pump = phx_display_lcdcam_pump,
        .user = NULL,
    };
    phx_display_set_backend(&b);
    return ESP_OK;
}
