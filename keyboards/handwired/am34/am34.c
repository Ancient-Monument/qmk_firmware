// Copyright 2026 Ross Harmes
// SPDX-License-Identifier: GPL-2.0-or-later

// The AM34's two Cirque TM040040 trackpads, on one SPI bus with a select pin
// each. QMK's Cirque SPI driver takes a single select pin, and its two-pad mode
// is for split keyboards, so this is a custom pointing-device driver: it reuses
// QMK's Cirque code (cirque_pinnacle.c) for each pad's setup and readings, and
// supplies that code's register access with a select pin it can switch.
// The right pad moves the cursor and the left pad scrolls. A tap on the right
// pad is a left click, and on the left pad a right click.

#include "am34.h"
#include "spi_master.h"
#include "drivers/sensors/cirque_pinnacle.h"

// QMK's Cirque SPI settings, which cirque_pinnacle.h defines only for its own
// SPI driver.
#define PAD_SPI_LSBFIRST false
#define PAD_SPI_MODE 1
#define PAD_SPI_DIVISOR 64

// Cirque's Register Access Protocol, as in drivers/sensors/cirque_pinnacle_spi.c
#define WRITE_MASK 0x80
#define READ_MASK 0xA0
#define FILLER_BYTE 0xFC

typedef struct {
    pin_t    cs;
    uint16_t rotation;    // degrees clockwise on screen
    uint16_t scale;       // counts across the pad, for cirque_pinnacle_scale_data
    bool     ok;          // set up and answering
    bool     touching;    // the fields below describe the current touch
    uint16_t x, y;        // last position, scaled
    uint16_t raw_x, raw_y; // last position, in the pad's own units
    uint16_t touch_start; // timer_read() when the touch began
    uint16_t travel;      // distance moved since then, in the pad's own units
} pad_t;

enum { RIGHT_PAD, LEFT_PAD };

static pad_t pads[] = {
    [RIGHT_PAD] = {.cs = AM34_RIGHT_PAD_CS_PIN, .rotation = AM34_RIGHT_PAD_ROTATION, .scale = AM34_CURSOR_SCALE},
    [LEFT_PAD]  = {.cs = AM34_LEFT_PAD_CS_PIN, .rotation = AM34_LEFT_PAD_ROTATION, .scale = AM34_SCROLL_SCALE},
};

// The pad that RAP_ReadBytes and RAP_Write talk to.
static pin_t pad_cs = AM34_RIGHT_PAD_CS_PIN;

// Reads <count> Pinnacle registers starting at <address>.
void RAP_ReadBytes(uint8_t address, uint8_t *data, uint8_t count) {
    if (spi_start(pad_cs, PAD_SPI_LSBFIRST, PAD_SPI_MODE, PAD_SPI_DIVISOR)) {
        spi_write(READ_MASK | address);
        spi_write(FILLER_BYTE);
        spi_write(FILLER_BYTE);
        for (uint8_t i = 0; i < count; i++) {
            data[i] = spi_write(FILLER_BYTE);
        }
    } else {
        pd_dprintf("am34: spi_start failed on a read\n");
        pointing_device_set_status(POINTING_DEVICE_STATUS_FAILED);
    }
    spi_stop();
}

// Writes the single byte <data> to <address>.
void RAP_Write(uint8_t address, uint8_t data) {
    if (spi_start(pad_cs, PAD_SPI_LSBFIRST, PAD_SPI_MODE, PAD_SPI_DIVISOR)) {
        spi_write(WRITE_MASK | address);
        spi_write(data);
    } else {
        pd_dprintf("am34: spi_start failed on a write\n");
        pointing_device_set_status(POINTING_DEVICE_STATUS_FAILED);
    }
    spi_stop();
}

bool pointing_device_driver_init(void) {
    // Deselect both pads before anything is sent, so that only the selected
    // one ever drives the shared data line.
    for (uint8_t i = 0; i < ARRAY_SIZE(pads); i++) {
        gpio_set_pin_output(pads[i].cs);
        gpio_write_pin_high(pads[i].cs);
    }
    spi_init();

    bool any = false;
    for (uint8_t i = 0; i < ARRAY_SIZE(pads); i++) {
        pad_cs     = pads[i].cs;
        pads[i].ok = cirque_pinnacle_init();
        pd_dprintf("am34: %s pad %s\n", i == RIGHT_PAD ? "right" : "left", pads[i].ok ? "found" : "not found");
        any |= pads[i].ok;
    }
    // Carry on with one pad if the other is missing: QMK stops reading the
    // pointing device altogether when this returns false.
    return any;
}

// Turns (dx, dy) by the pad's rotation, clockwise on screen (y points down).
static void rotate(const pad_t *pad, int16_t *dx, int16_t *dy) {
    int16_t x = *dx, y = *dy;
    switch (pad->rotation) {
        case 90:
            *dx = -y;
            *dy = x;
            break;
        case 180:
            *dx = -x;
            *dy = -y;
            break;
        case 270:
            *dx = y;
            *dy = -x;
            break;
    }
}

static uint16_t distance(uint16_t a, uint16_t b) {
    return a > b ? a - b : b - a;
}

// Reads one pad. Returns false when it had no new data. Otherwise gives the
// movement since its last reading in the same touch, and whether the touch
// just ended as a tap: shorter than AM34_TAP_TERM and moving no further than
// AM34_TAP_TRAVEL.
static bool read_pad(pad_t *pad, int16_t *dx, int16_t *dy, bool *tapped) {
    *dx = *dy = 0;
    *tapped   = false;
    pad_cs    = pad->cs;
    pinnacle_data_t data = cirque_pinnacle_read_data();
    if (!data.valid) {
        return false;
    }
    if (!data.touchDown) {
        *tapped       = pad->touching && timer_elapsed(pad->touch_start) < AM34_TAP_TERM && pad->travel <= AM34_TAP_TRAVEL;
        pad->touching = false;
        return true;
    }
    uint16_t raw_x = data.xValue, raw_y = data.yValue;
    cirque_pinnacle_scale_data(&data, pad->scale, pad->scale);
    if (pad->touching) {
        *dx = (int16_t)(data.xValue - pad->x);
        *dy = (int16_t)(data.yValue - pad->y);
        rotate(pad, dx, dy);
        uint32_t travel = (uint32_t)pad->travel + distance(raw_x, pad->raw_x) + distance(raw_y, pad->raw_y);
        pad->travel     = travel > UINT16_MAX ? UINT16_MAX : travel;
    } else {
        pad->touch_start = timer_read();
        pad->travel      = 0;
    }
    pad->x        = data.xValue;
    pad->y        = data.yValue;
    pad->raw_x    = raw_x;
    pad->raw_y    = raw_y;
    pad->touching = true;
    return true;
}

report_mouse_t pointing_device_driver_get_report(report_mouse_t mouse_report) {
    int16_t dx, dy;
    bool    tapped;

    // Release the click a tap pressed on the previous report.
    mouse_report.buttons = pointing_device_handle_buttons(mouse_report.buttons, false, POINTING_DEVICE_BUTTON1);
    mouse_report.buttons = pointing_device_handle_buttons(mouse_report.buttons, false, POINTING_DEVICE_BUTTON2);

    if (pads[RIGHT_PAD].ok && read_pad(&pads[RIGHT_PAD], &dx, &dy, &tapped)) {
        mouse_report.x = CONSTRAIN_HID_XY(dx);
        mouse_report.y = CONSTRAIN_HID_XY(dy);
        if (tapped) {
            mouse_report.buttons = pointing_device_handle_buttons(mouse_report.buttons, true, POINTING_DEVICE_BUTTON1);
        }
    }

    static int16_t scroll_h, scroll_v; // pad counts not yet sent as a step
    if (pads[LEFT_PAD].ok && read_pad(&pads[LEFT_PAD], &dx, &dy, &tapped)) {
        if (tapped) {
            mouse_report.buttons = pointing_device_handle_buttons(mouse_report.buttons, true, POINTING_DEVICE_BUTTON2);
        }
        if (!pads[LEFT_PAD].touching) {
            scroll_h = scroll_v = 0;
        }
        scroll_h += dx;
        scroll_v += dy; // finger down the pad sends wheel up (Ross, 2026-12-15)
        mouse_report.h = CONSTRAIN_HID(scroll_h / AM34_SCROLL_DIVISOR);
        mouse_report.v = CONSTRAIN_HID(scroll_v / AM34_SCROLL_DIVISOR);
        scroll_h -= mouse_report.h * AM34_SCROLL_DIVISOR;
        scroll_v -= mouse_report.v * AM34_SCROLL_DIVISOR;
    }

    return mouse_report;
}

#ifdef AM34_PAD_DIAGNOSTICS
// Every two seconds, prints to QMK's console what each pad answers. A Pinnacle
// gives chip ID 0x07 and version 0x9D. Build with
// `qmk compile -kb handwired/am34 -km default -e AM34_PAD_DIAGNOSTICS=yes`
// and read it with `qmk console`.
static void pad_diagnostics_task(void) {
    static uint32_t last;
    if (timer_elapsed32(last) < 2000) {
        return;
    }
    last = timer_read32();
    for (uint8_t i = 0; i < ARRAY_SIZE(pads); i++) {
        uint8_t id[2] = {0}, status = 0, feed = 0;
        pad_cs        = pads[i].cs;
        RAP_ReadBytes(HOSTREG__CHIPID, id, 2);
        RAP_ReadBytes(HOSTREG__STATUS1, &status, 1);
        RAP_ReadBytes(HOSTREG__FEEDCONFIG1, &feed, 1);
        uprintf("am34: %s pad: started %s, chip id 0x%02X, version 0x%02X, status1 0x%02X, feedconfig1 0x%02X\n", i == RIGHT_PAD ? "right" : "left", pads[i].ok ? "yes" : "no", id[0], id[1], status, feed);
    }
    uprintf("am34: pointing device status %d (3 is running)\n", pointing_device_get_status());
}
#endif

void housekeeping_task_kb(void) {
#ifdef AM34_PAD_DIAGNOSTICS
    pad_diagnostics_task();
#endif
    am34_display_task();
}

// The CPI is the cursor pad's.
uint16_t pointing_device_driver_get_cpi(void) {
    return CIRQUE_PINNACLE_PX_TO_INCH(pads[RIGHT_PAD].scale);
}

void pointing_device_driver_set_cpi(uint16_t cpi) {
    pads[RIGHT_PAD].scale = CIRQUE_PINNACLE_INCH_TO_PX(cpi);
}
