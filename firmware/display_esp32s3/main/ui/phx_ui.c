/*
 * Phoenix UI render module — clean-room minimal renderer.
 *
 * Each state has a distinctive background color and a small animated
 * ring of bars near the screen center, so it's obvious during bring-up
 * which state the firmware thinks it is in.
 */

#include "phx_ui.h"

/* No math.h needed: Codex replaced the per-frame cosf/sinf calls with a
 * precomputed position table. Bring-up panels don't need sub-pixel
 * accuracy on the spinner. */
#include <stdio.h>
#include <string.h>

uint16_t phx_ui_rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

void phx_ui_fill_rect(uint16_t *fb, uint16_t x, uint16_t y,
                      uint16_t w, uint16_t h, uint16_t color) {
    if (!fb) return;
    if (x >= PHX_UI_FB_WIDTH || y >= PHX_UI_FB_HEIGHT) return;
    if (x + w > PHX_UI_FB_WIDTH)  w = PHX_UI_FB_WIDTH  - x;
    if (y + h > PHX_UI_FB_HEIGHT) h = PHX_UI_FB_HEIGHT - y;
    for (uint16_t row = 0; row < h; ++row) {
        uint16_t *line = &fb[(size_t)(y + row) * PHX_UI_FB_WIDTH + x];
        for (uint16_t col = 0; col < w; ++col) line[col] = color;
    }
}

void phx_ui_clear(uint16_t *fb, uint16_t color) {
    if (!fb) return;
    /* Fast clear for known color value. */
    for (size_t i = 0; i < PHX_UI_FB_PIXELS; ++i) fb[i] = color;
}

phx_ui_state_t phx_ui_state_from_str(const char *s) {
    if (!s) return PHX_UI_IDLE;
    if (strcmp(s, PHX_DISPLAY_STATE_BOOT)        == 0) return PHX_UI_BOOT;
    if (strcmp(s, PHX_DISPLAY_STATE_IDLE)        == 0) return PHX_UI_IDLE;
    if (strcmp(s, PHX_DISPLAY_STATE_BUSY)        == 0) return PHX_UI_BUSY;
    if (strcmp(s, PHX_DISPLAY_STATE_CALIBRATING) == 0) return PHX_UI_CALIBRATING;
    if (strcmp(s, PHX_DISPLAY_STATE_CAPTURING)   == 0) return PHX_UI_CAPTURING;
    if (strcmp(s, PHX_DISPLAY_STATE_MEASURING)   == 0) return PHX_UI_MEASURING;
    if (strcmp(s, PHX_DISPLAY_STATE_DONE)        == 0) return PHX_UI_DONE;
    if (strcmp(s, PHX_DISPLAY_STATE_ERROR)       == 0) return PHX_UI_ERROR;
    if (strcmp(s, PHX_DISPLAY_STATE_LED_TEST)    == 0) return PHX_UI_LED_TEST;
    return PHX_UI_IDLE;
}

const char *phx_ui_state_str(phx_ui_state_t s) {
    switch (s) {
        case PHX_UI_BOOT:        return "boot";
        case PHX_UI_IDLE:        return "idle";
        case PHX_UI_BUSY:        return "busy";
        case PHX_UI_CALIBRATING: return "calibrating";
        case PHX_UI_CAPTURING:   return "capturing";
        case PHX_UI_MEASURING:   return "measuring";
        case PHX_UI_DONE:        return "done";
        case PHX_UI_ERROR:       return "error";
        case PHX_UI_LED_TEST:    return "led_test";
        default:                 return "unknown";
    }
}

typedef struct {
    uint8_t bg_r, bg_g, bg_b;
    uint8_t fg_r, fg_g, fg_b;
    bool    animated;
} phx_ui_palette_t;

static phx_ui_palette_t palette_for(phx_ui_state_t s) {
    phx_ui_palette_t p = {0, 0, 0, 200, 200, 200, false};
    switch (s) {
        case PHX_UI_BOOT:        p = (phx_ui_palette_t){  8,  8, 24,  80,  80, 200, true};  break;
        case PHX_UI_IDLE:        p = (phx_ui_palette_t){  4,  4, 16,  40,  60, 110, false}; break;
        case PHX_UI_BUSY:        p = (phx_ui_palette_t){  6, 16, 32,  60, 140, 240, true};  break;
        case PHX_UI_CALIBRATING: p = (phx_ui_palette_t){ 12, 12,  6, 220, 200,  60, true};  break;
        case PHX_UI_CAPTURING:   p = (phx_ui_palette_t){  6, 18,  6,  60, 220, 120, true};  break;
        case PHX_UI_MEASURING:   p = (phx_ui_palette_t){  6, 24, 10,  80, 240, 160, true};  break;
        case PHX_UI_DONE:        p = (phx_ui_palette_t){  4, 18,  4,  60, 220,  80, false}; break;
        case PHX_UI_ERROR:       p = (phx_ui_palette_t){ 24,  4,  4, 240,  60,  60, true};  break;
        case PHX_UI_LED_TEST:    p = (phx_ui_palette_t){255,255,255, 255, 255, 255, false}; break;
        default:                                                                              break;
    }
    return p;
}

void phx_ui_render(phx_ui_state_t state, uint16_t *fb, uint32_t tick_ms) {
    if (!fb) return;
    phx_ui_palette_t pal = palette_for(state);
    uint16_t bg = phx_ui_rgb565(pal.bg_r, pal.bg_g, pal.bg_b);
    uint16_t fg = phx_ui_rgb565(pal.fg_r, pal.fg_g, pal.fg_b);
    phx_ui_clear(fb, bg);

    /* Central state name as a simple block (no font yet — bring-up). */
    phx_ui_fill_rect(fb, 60, 220, 360, 40, fg);

    /* Rotating segment around the center for animated states.
     * Render as 12 colored boxes around a circle; the active box gets
     * the foreground color, the rest get a slightly brighter background. */
    if (pal.animated) {
        const uint16_t segments = 12u;
        uint16_t active = (uint16_t)((tick_ms / 80u) % segments);
        static const uint16_t pos[12][2] = {
            {232,  32}, {332,  59}, {405, 132}, {432, 232},
            {405, 332}, {332, 405}, {232, 432}, {132, 405},
            { 59, 332}, { 32, 232}, { 59, 132}, {132,  59},
        };
        uint16_t dim = phx_ui_rgb565((uint8_t)(pal.bg_r + 20),
                                     (uint8_t)(pal.bg_g + 20),
                                     (uint8_t)(pal.bg_b + 20));
        for (uint16_t i = 0; i < segments; ++i) {
            phx_ui_fill_rect(fb, pos[i][0], pos[i][1], 16, 16,
                             i == active ? fg : dim);
        }
    }
}

void phx_ui_render_circular_menu(const phx_cmenu_t *menu, uint16_t *fb) {
    if (!menu || !fb || menu->count == 0) {
        return;
    }

    uint16_t rail = phx_ui_rgb565(36, 42, 54);
    uint16_t enabled = phx_ui_rgb565(74, 170, 220);
    uint16_t focus = phx_ui_rgb565(245, 210, 84);
    uint16_t disabled = phx_ui_rgb565(70, 70, 78);
    uint16_t center = phx_ui_rgb565(18, 22, 30);

    phx_ui_fill_rect(fb, (uint16_t)(menu->cx - 18), (uint16_t)(menu->cy - 18),
                     36, 36, center);

    for (uint8_t i = 0; i < menu->count; ++i) {
        phx_cmenu_point_t p = phx_cmenu_item_position(menu, i);
        bool is_focus = (i == menu->focus);
        uint16_t size = is_focus ? 36u : 24u;
        uint16_t color = menu->items[i].enabled ? (is_focus ? focus : enabled) : disabled;

        uint16_t x = (p.x > (int16_t)(size / 2u)) ? (uint16_t)(p.x - (int16_t)(size / 2u)) : 0;
        uint16_t y = (p.y > (int16_t)(size / 2u)) ? (uint16_t)(p.y - (int16_t)(size / 2u)) : 0;
        phx_ui_fill_rect(fb, x, y, size, size, rail);
        if (size > 8u) {
            phx_ui_fill_rect(fb, (uint16_t)(x + 4u), (uint16_t)(y + 4u),
                             (uint16_t)(size - 8u), (uint16_t)(size - 8u), color);
        }
    }
}

void phx_ui_render_timer_overlay(uint16_t *fb,
                                 uint32_t remaining_ms,
                                 uint32_t duration_ms,
                                 bool fired) {
    if (!fb || duration_ms == 0) {
        return;
    }

    const uint16_t x = 76;
    const uint16_t y = 432;
    const uint16_t w = 328;
    const uint16_t h = 18;
    uint16_t rail = phx_ui_rgb565(28, 32, 40);
    uint16_t fill = fired ? phx_ui_rgb565(72, 220, 112)
                          : phx_ui_rgb565(240, 190, 62);
    uint16_t edge = fired ? phx_ui_rgb565(150, 255, 170)
                          : phx_ui_rgb565(255, 230, 132);

    uint32_t elapsed = duration_ms > remaining_ms ? duration_ms - remaining_ms : 0;
    uint16_t fill_w = (uint16_t)(((uint64_t)elapsed * w) / duration_ms);
    if (fired) fill_w = w;

    phx_ui_fill_rect(fb, x, y, w, h, rail);
    if (fill_w > 0) {
        phx_ui_fill_rect(fb, x, y, fill_w, h, fill);
    }
    phx_ui_fill_rect(fb, x, y, w, 2, edge);
}

static const uint8_t glyph_digits[10][7] = {
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E},
    {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F},
    {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E},
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02},
    {0x1F, 0x10, 0x10, 0x1E, 0x01, 0x01, 0x1E},
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E},
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E},
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C},
};

static const uint8_t glyph_letters[26][7] = {
    {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
    {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E},
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E},
    {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E},
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F},
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10},
    {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0E},
    {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
    {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},
    {0x07, 0x02, 0x02, 0x02, 0x12, 0x12, 0x0C},
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11},
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11},
    {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11},
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},
    {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},
    {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D},
    {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11},
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E},
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},
    {0x11, 0x11, 0x11, 0x11, 0x0A, 0x0A, 0x04},
    {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11},
    {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11},
    {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04},
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F},
};

static const uint8_t glyph_blank[7]    = {0, 0, 0, 0, 0, 0, 0};
static const uint8_t glyph_dot[7]      = {0, 0, 0, 0, 0, 0x0C, 0x0C};
static const uint8_t glyph_dash[7]     = {0, 0, 0, 0x1F, 0, 0, 0};
static const uint8_t glyph_colon[7]    = {0, 0x0C, 0x0C, 0, 0x0C, 0x0C, 0};
static const uint8_t glyph_slash[7]    = {0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10};
static const uint8_t glyph_percent[7]  = {0x19, 0x1A, 0x02, 0x04, 0x08, 0x0B, 0x13};
static const uint8_t glyph_equal[7]    = {0, 0, 0x1F, 0, 0x1F, 0, 0};
static const uint8_t glyph_question[7] = {0x0E, 0x11, 0x01, 0x02, 0x04, 0, 0x04};

static const uint8_t *glyph_for(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c >= '0' && c <= '9') return glyph_digits[c - '0'];
    if (c >= 'A' && c <= 'Z') return glyph_letters[c - 'A'];
    switch (c) {
        case ' ': return glyph_blank;
        case '.': return glyph_dot;
        case '-': return glyph_dash;
        case '_': return glyph_dash;
        case ':': return glyph_colon;
        case '/': return glyph_slash;
        case '%': return glyph_percent;
        case '=': return glyph_equal;
        default:  return glyph_question;
    }
}

static bool text_eq(const char *a, const char *b) {
    if (!a || !b) return false;
    while (*a && *b) {
        char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a - 'A' + 'a') : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b - 'A' + 'a') : *b;
        if (ca != cb) return false;
        ++a;
        ++b;
    }
    return *a == 0 && *b == 0;
}

static void draw_char(uint16_t *fb, uint16_t x, uint16_t y,
                      char c, uint8_t scale, uint16_t color) {
    const uint8_t *glyph = glyph_for(c);
    for (uint8_t row = 0; row < 7; ++row) {
        for (uint8_t col = 0; col < 5; ++col) {
            if ((glyph[row] & (uint8_t)(1u << (4u - col))) != 0) {
                phx_ui_fill_rect(fb,
                                  (uint16_t)(x + col * scale),
                                  (uint16_t)(y + row * scale),
                                  scale, scale, color);
            }
        }
    }
}

static void draw_text(uint16_t *fb, uint16_t x, uint16_t y, const char *text,
                      uint8_t scale, uint16_t color, uint16_t max_w) {
    if (!fb || !text || scale == 0) return;
    uint16_t cursor = x;
    uint16_t limit = (uint16_t)(x + max_w);
    uint16_t step = (uint16_t)(6u * scale);
    for (size_t i = 0; text[i]; ++i) {
        if (cursor + (uint16_t)(5u * scale) > limit) break;
        draw_char(fb, cursor, y, text[i], scale, color);
        cursor = (uint16_t)(cursor + step);
    }
}

static uint16_t result_severity_color(const phx_results_view_record_t *rec) {
    if (!rec || !rec->reportable || text_eq(rec->severity, "alert")) {
        return phx_ui_rgb565(206, 58, 58);
    }
    if (text_eq(rec->severity, "warn")) {
        return phx_ui_rgb565(184, 103, 20);
    }
    if (text_eq(rec->severity, "ok")) {
        return phx_ui_rgb565(58, 166, 85);
    }
    return phx_ui_rgb565(80, 140, 220);
}

static void render_result_detail(const phx_results_view_record_t *rec, uint16_t *fb) {
    uint16_t bg = phx_ui_rgb565(8, 11, 14);
    uint16_t panel = phx_ui_rgb565(20, 26, 32);
    uint16_t text = phx_ui_rgb565(238, 244, 240);
    uint16_t muted = phx_ui_rgb565(142, 154, 158);
    uint16_t accent = result_severity_color(rec);
    char line[64];

    phx_ui_clear(fb, bg);
    phx_ui_fill_rect(fb, 0, 0, 480, 88, accent);
    phx_ui_fill_rect(fb, 0, 88, 480, 2, phx_ui_rgb565(255, 255, 255));
    draw_text(fb, 28, 28, "RESULT", 3, text, 340);

    snprintf(line, sizeof(line), "#%u", (unsigned)rec->record_id);
    draw_text(fb, 356, 36, line, 2, text, 96);

    phx_ui_fill_rect(fb, 22, 114, 436, 292, panel);
    phx_ui_fill_rect(fb, 22, 114, 10, 292, accent);
    draw_text(fb, 52, 138, rec->assay, 3, text, 360);

    if (rec->unit[0]) {
        snprintf(line, sizeof(line), "%.2f %s", (double)rec->value, rec->unit);
    } else {
        snprintf(line, sizeof(line), "%.2f", (double)rec->value);
    }
    draw_text(fb, 52, 190, line, 4, text, 380);

    draw_text(fb, 52, 264, rec->label[0] ? rec->label : rec->status, 3, accent, 360);

    if (rec->reference_range[0]) {
        draw_text(fb, 52, 324, "REF", 2, muted, 80);
        draw_text(fb, 126, 324, rec->reference_range, 2, text, 300);
    }

    snprintf(line, sizeof(line), "QC %s", rec->qc[0] ? rec->qc : "--");
    draw_text(fb, 52, 362, line, 2, muted, 180);
    draw_text(fb, 254, 362, rec->reportable ? "REPORT OK" : "NOT REPORTABLE",
              2, rec->reportable ? text : accent, 190);
}

static void render_result_list(const phx_results_view_t *view, uint16_t *fb) {
    uint16_t bg = phx_ui_rgb565(7, 10, 13);
    uint16_t row = phx_ui_rgb565(19, 25, 31);
    uint16_t row_alt = phx_ui_rgb565(24, 30, 36);
    uint16_t text = phx_ui_rgb565(236, 241, 238);
    uint16_t muted = phx_ui_rgb565(136, 150, 156);
    char line[64];

    phx_ui_clear(fb, bg);
    phx_ui_fill_rect(fb, 0, 0, 480, 76, phx_ui_rgb565(28, 42, 52));
    draw_text(fb, 28, 26, "RESULTS", 3, text, 280);
    snprintf(line, sizeof(line), "%u", (unsigned)view->total_count);
    draw_text(fb, 396, 34, line, 2, text, 60);

    if (view->count == 0) {
        draw_text(fb, 82, 220, "NO RESULTS", 3, muted, 330);
        return;
    }

    for (uint8_t i = 0; i < view->count && i < PHX_RESULTS_VIEW_MAX_RECORDS; ++i) {
        const phx_results_view_record_t *rec = &view->records[i];
        uint16_t y = (uint16_t)(96u + i * 84u);
        uint16_t accent = result_severity_color(rec);
        phx_ui_fill_rect(fb, 22, y, 436, 66, (i % 2u) ? row_alt : row);
        phx_ui_fill_rect(fb, 22, y, 10, 66, accent);

        snprintf(line, sizeof(line), "#%u %s", (unsigned)rec->record_id, rec->assay);
        draw_text(fb, 48, (uint16_t)(y + 10u), line, 2, text, 250);

        if (rec->unit[0]) {
            snprintf(line, sizeof(line), "%.2f %s", (double)rec->value, rec->unit);
        } else {
            snprintf(line, sizeof(line), "%.2f", (double)rec->value);
        }
        draw_text(fb, 270, (uint16_t)(y + 10u), line, 2, text, 170);
        draw_text(fb, 48, (uint16_t)(y + 40u),
                  rec->label[0] ? rec->label : rec->severity, 2, accent, 210);
        draw_text(fb, 270, (uint16_t)(y + 40u),
                  rec->reportable ? "REPORT OK" : "BLOCKED", 2,
                  rec->reportable ? muted : accent, 170);
    }
}

void phx_ui_render_results_view(const phx_results_view_t *view, uint16_t *fb) {
    if (!view || !fb || view->mode == PHX_RESULTS_VIEW_NONE) {
        return;
    }
    if (view->mode == PHX_RESULTS_VIEW_DETAIL) {
        render_result_detail(&view->detail, fb);
    } else if (view->mode == PHX_RESULTS_VIEW_LIST) {
        render_result_list(view, fb);
    }
}

static void draw_setting_row(uint16_t *fb, uint16_t y,
                             const char *key, const char *value,
                             uint16_t accent) {
    uint16_t row = phx_ui_rgb565(19, 24, 29);
    uint16_t text = phx_ui_rgb565(236, 242, 238);
    uint16_t muted = phx_ui_rgb565(138, 151, 156);
    phx_ui_fill_rect(fb, 22, y, 436, 42, row);
    phx_ui_fill_rect(fb, 22, y, 6, 42, accent);
    draw_text(fb, 42, (uint16_t)(y + 10u), key, 2, muted, 160);
    draw_text(fb, 210, (uint16_t)(y + 10u), value && value[0] ? value : "--",
              2, text, 220);
}

void phx_ui_render_settings_view(const phx_settings_view_t *view, uint16_t *fb) {
    if (!view || !fb || !view->visible) {
        return;
    }

    uint16_t bg = phx_ui_rgb565(7, 10, 12);
    uint16_t text = phx_ui_rgb565(238, 244, 240);
    uint16_t accent = phx_ui_rgb565(50, 145, 164);
    uint16_t warn = phx_ui_rgb565(184, 103, 20);
    char line[48];

    phx_ui_clear(fb, bg);
    phx_ui_fill_rect(fb, 0, 0, 480, 76, phx_ui_rgb565(22, 50, 58));
    draw_text(fb, 28, 26, "SETTINGS", 3, text, 330);

    draw_setting_row(fb, 94, "LANG", view->locale, accent);
    draw_setting_row(fb, 144, "ZONE", view->timezone, accent);
    draw_setting_row(fb, 194, "DATE", view->date_format, accent);
    draw_setting_row(fb, 244, "TIME", view->time_format, accent);
    draw_setting_row(fb, 294, "UNITS", view->units, accent);
    draw_setting_row(fb, 344, "USER", view->employee_name, warn);

    snprintf(line, sizeof(line), "%u%%", (unsigned)view->display_brightness);
    draw_setting_row(fb, 394, "BRIGHT", line, accent);

    snprintf(line, sizeof(line), "WIFI %s", view->wifi_enabled ? "ON" : "OFF");
    draw_text(fb, 42, 446, line, 2, view->wifi_enabled ? text : warn, 170);
    snprintf(line, sizeof(line), "SOUND %s", view->sound_enabled ? "ON" : "OFF");
    draw_text(fb, 270, 446, line, 2, view->sound_enabled ? text : warn, 170);
}
