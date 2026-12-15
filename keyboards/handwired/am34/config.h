// Copyright 2026 Ross Harmes
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// The two Cirque TM040040 trackpads share the RP2040's second SPI bus. QMK's
// default bus would use three of the matrix columns' pins. Pin names are the
// Elite-C's; rules.mk converts them for the Elite-Pi.
#define SPI_DRIVER SPID1
#define SPI_SCK_PIN C7
#define SPI_MOSI_PIN F1
#define SPI_MISO_PIN B4

// Each pad has its own select pin. am34.c is the driver that reads both.
#define AM34_RIGHT_PAD_CS_PIN C6 // moves the cursor
#define AM34_LEFT_PAD_CS_PIN D4  // scrolls

// How far each pad's motion is turned, clockwise on screen, to match the way it
// is mounted: 0, 90, 180 or 270.
#define AM34_RIGHT_PAD_ROTATION 0
#define AM34_LEFT_PAD_ROTATION 0

// Counts across each pad: a larger number moves the cursor faster, or scrolls
// further. QMK's Cirque default is 1024.
#define AM34_CURSOR_SCALE 1536
#define AM34_SCROLL_SCALE 1024

// Left pad: counts per scroll step. A larger number scrolls less far.
#define AM34_SCROLL_DIVISOR 64

// A touch shorter than this, in ms, that moves no further than AM34_TAP_TRAVEL
// in the pad's own units, is a tap: a left click on the right pad, a right
// click on the left pad. The pad's x runs over about 1800 units, so 100 is
// estimated at about 2 mm.
#define AM34_TAP_TERM 200
#define AM34_TAP_TRAVEL 100

// The Pinnacle produces data every 10 ms.
#define POINTING_DEVICE_TASK_THROTTLE_MS 10

// The display (display.c): an ST7789 on the same SPI bus, with pins of its own.
#define AM34_DISPLAY_CS_PIN D5
#define AM34_DISPLAY_DC_PIN B7
#define AM34_DISPLAY_RST_PIN F0
#define AM34_DISPLAY_BL_PIN D7 // backlight

// It lies on its side, so it is turned a quarter turn into landscape. Which
// way round is a guess: if the text is upside down, use QP_ROTATION_270.
#define AM34_DISPLAY_ROTATION QP_ROTATION_90

// SPI clock: 125 MHz divided by this. 8 is about 15.6 MHz, kept low for the
// hand wiring; the ST7789 takes up to about 62 MHz. Mode 0, as the pads'
// clock idles low too.
#define AM34_DISPLAY_SPI_DIVISOR 8
#define AM34_DISPLAY_SPI_MODE 0

// Keep the display on: Quantum Painter otherwise turns it off after 30 s
// without a key press.
#define QUANTUM_PAINTER_DISPLAY_TIMEOUT 0
