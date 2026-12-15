// Copyright 2026 Ross Harmes
// SPDX-License-Identifier: GPL-2.0-or-later

// The AM34's two Cirque TM040040 trackpads, on one SPI bus with a select pin
// each. QMK's Cirque SPI driver takes a single select pin, and its two-pad mode
// is for split keyboards, so this is a custom pointing-device driver: it reuses
// QMK's Cirque code (cirque_pinnacle.c) for each pad's setup and readings, and
// supplies that code's register access with a select pin it can switch.
// The right pad moves the cursor, and a tap on it clicks. The left pad scrolls.

#include "quantum.h"
#include "spi_master.h"
#include "drivers/sensors/cirque_pinnacle.h"
#include "drivers/sensors/cirque_pinnacle_gestures.h"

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
    uint16_t rotation; // degrees clockwise on screen
    bool     ok;       // set up and answering
    bool     touching; // x and y hold the last position of a touch
    uint16_t x, y;
} pad_t;

enum { RIGHT_PAD, LEFT_PAD };

static pad_t pads[] = {
    [RIGHT_PAD] = {.cs = AM34_RIGHT_PAD_CS_PIN, .rotation = AM34_RIGHT_PAD_ROTATION},
    [LEFT_PAD]  = {.cs = AM34_LEFT_PAD_CS_PIN, .rotation = AM34_LEFT_PAD_ROTATION},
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

// Reads one pad. Returns false when it had no new data; otherwise fills in its
// reading and the movement since its last reading in the same touch.
static bool read_pad(pad_t *pad, pinnacle_data_t *data, int16_t *dx, int16_t *dy) {
    *dx = *dy = 0;
    pad_cs = pad->cs;
    *data  = cirque_pinnacle_read_data();
    if (!data->valid) {
        return false;
    }
    if (!data->touchDown) {
        pad->touching = false;
        return true;
    }
    uint16_t scale = cirque_pinnacle_get_scale();
    cirque_pinnacle_scale_data(data, scale, scale);
    if (pad->touching) {
        *dx = (int16_t)(data->xValue - pad->x);
        *dy = (int16_t)(data->yValue - pad->y);
        rotate(pad, dx, dy);
    }
    pad->x        = data->xValue;
    pad->y        = data->yValue;
    pad->touching = true;
    return true;
}

report_mouse_t pointing_device_driver_get_report(report_mouse_t mouse_report) {
    pinnacle_data_t data;
    int16_t         dx, dy;

    // Release the click a tap pressed on the previous report.
    mouse_report.buttons = pointing_device_handle_buttons(mouse_report.buttons, false, POINTING_DEVICE_BUTTON1);

    if (pads[RIGHT_PAD].ok && read_pad(&pads[RIGHT_PAD], &data, &dx, &dy)) {
        cirque_pinnacle_gestures(&mouse_report, data); // tap to click
        mouse_report.x = CONSTRAIN_HID_XY(dx);
        mouse_report.y = CONSTRAIN_HID_XY(dy);
    }

    static int16_t scroll_h, scroll_v; // pad counts not yet sent as a step
    if (pads[LEFT_PAD].ok && read_pad(&pads[LEFT_PAD], &data, &dx, &dy)) {
        if (!pads[LEFT_PAD].touching) {
            scroll_h = scroll_v = 0;
        }
        scroll_h += dx;
        scroll_v -= dy; // finger up the pad scrolls up
        mouse_report.h = CONSTRAIN_HID(scroll_h / AM34_SCROLL_DIVISOR);
        mouse_report.v = CONSTRAIN_HID(scroll_v / AM34_SCROLL_DIVISOR);
        scroll_h -= mouse_report.h * AM34_SCROLL_DIVISOR;
        scroll_v -= mouse_report.v * AM34_SCROLL_DIVISOR;
    }

    return mouse_report;
}

uint16_t pointing_device_driver_get_cpi(void) {
    return cirque_pinnacle_get_cpi();
}

void pointing_device_driver_set_cpi(uint16_t cpi) {
    cirque_pinnacle_set_cpi(cpi);
}
