// Copyright 2026 Ross Harmes
// SPDX-License-Identifier: GPL-2.0-or-later

// The AM34's display: a Waveshare 1.9" module, a 170 x 320 ST7789V2 panel on
// the trackpads' SPI bus with select, data/command and reset pins of its own.
// It lies on its side, so it is drawn in landscape, 320 x 170. For now it
// shows the name of the highest active layer.

#include "am34.h"
#include "qp.h"
#include "graphics/hack48.qff.h"

// The ST7789 addresses 240 x 320 pixels; this panel shows the middle 170 of
// the 240, so its first column is 35 pixels in. On its side, that offset is
// on the panel's y axis.
#define DISPLAY_WIDTH 170
#define DISPLAY_HEIGHT 320
#define DISPLAY_OFFSET 35

static painter_device_t      display;
static painter_font_handle_t font;
static bool                  display_ok;
#ifdef AM34_DISPLAY_DIAGNOSTICS
static bool display_made, font_loaded, display_started;
#endif

__attribute__((weak)) const char *am34_layer_name(uint8_t layer) {
    static char name[sizeof("Layer 255")];
    snprintf(name, sizeof(name), "Layer %u", layer);
    return name;
}

void keyboard_pre_init_kb(void) {
    // Deselect the display before the trackpads' setup uses the shared bus.
    // Until this pin is driven it is pulled low, and the display would take
    // the pads' traffic as its own.
    gpio_set_pin_output(AM34_DISPLAY_CS_PIN);
    gpio_write_pin_high(AM34_DISPLAY_CS_PIN);
    keyboard_pre_init_user();
}

void keyboard_post_init_kb(void) {
    // The backlight, full on.
    gpio_set_pin_output(AM34_DISPLAY_BL_PIN);
    gpio_write_pin_high(AM34_DISPLAY_BL_PIN);

    display = qp_st7789_make_spi_device(DISPLAY_WIDTH, DISPLAY_HEIGHT, AM34_DISPLAY_CS_PIN, AM34_DISPLAY_DC_PIN, AM34_DISPLAY_RST_PIN, AM34_DISPLAY_SPI_DIVISOR, AM34_DISPLAY_SPI_MODE);
    font    = qp_load_font_mem(font_hack48);
#ifdef AM34_DISPLAY_DIAGNOSTICS
    display_made    = display != NULL;
    font_loaded     = font != NULL;
    display_started = display && qp_init(display, AM34_DISPLAY_ROTATION);
    if (display_started) {
#else
    if (display && font && qp_init(display, AM34_DISPLAY_ROTATION)) {
#endif
        if (AM34_DISPLAY_ROTATION == QP_ROTATION_90 || AM34_DISPLAY_ROTATION == QP_ROTATION_270) {
            qp_set_viewport_offsets(display, 0, DISPLAY_OFFSET);
        } else {
            qp_set_viewport_offsets(display, DISPLAY_OFFSET, 0);
        }
        qp_power(display, true);
        display_ok = true;
    }
    keyboard_post_init_user();
}

// Redraws the layer's name when the highest active layer changes. Drawing
// happens here, in the main loop, not when the layer changes, so the keys
// that change layers are not held up by the display.
#ifdef AM34_DISPLAY_DIAGNOSTICS
// Every second, fills the whole screen with the next of red, green, blue and
// white, with no font and no offsets involved, and prints to QMK's console
// how the display's setup went. The panel sends nothing back, so the firmware
// cannot see whether it is drawing: only the screen shows that. Build with
// `qmk compile -kb handwired/am34 -km default -e AM34_DISPLAY_DIAGNOSTICS=yes`
// and read it with `qmk console`.
void am34_display_task(void) {
    static uint32_t last;
    static uint8_t  step;
    if (timer_elapsed32(last) < 1000) {
        return;
    }
    last = timer_read32();
    static const char *names[] = {"red", "green", "blue", "white"};
    uprintf("am34: display made %s, font loaded %s, started %s; filling %s\n", display_made ? "yes" : "no", font_loaded ? "yes" : "no", display_started ? "yes" : "no", names[step]);
    if (display_ok) {
        uint16_t w = qp_get_width(display), h = qp_get_height(display);
        switch (step) {
            case 0: qp_rect(display, 0, 0, w - 1, h - 1, HSV_RED, true); break;
            case 1: qp_rect(display, 0, 0, w - 1, h - 1, HSV_GREEN, true); break;
            case 2: qp_rect(display, 0, 0, w - 1, h - 1, HSV_BLUE, true); break;
            default: qp_rect(display, 0, 0, w - 1, h - 1, HSV_WHITE, true); break;
        }
        qp_flush(display);
    }
    step = (step + 1) % 4;
}
#else
void am34_display_task(void) {
    static bool    drawn;
    static uint8_t shown;
    if (!display_ok) {
        return;
    }
    uint8_t layer = get_highest_layer(layer_state | default_layer_state);
    if (drawn && layer == shown) {
        return;
    }
    drawn = true;
    shown = layer;

    uint16_t    w    = qp_get_width(display);
    uint16_t    h    = qp_get_height(display);
    const char *name = am34_layer_name(layer);
    int16_t     tw   = qp_textwidth(font, name);
    int16_t     x    = tw < w ? (w - tw) / 2 : 0;
    int16_t     y    = (h - font->line_height) / 2;
    qp_rect(display, 0, 0, w - 1, h - 1, HSV_BLACK, true);
    qp_drawtext_recolor(display, x, y, font, name, HSV_WHITE, HSV_BLACK);
    qp_flush(display);
}
#endif
