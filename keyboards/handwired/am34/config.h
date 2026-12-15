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

// Left pad: pad counts per scroll step. A larger number scrolls more slowly.
#define AM34_SCROLL_DIVISOR 16

// A tap on the right pad clicks the left mouse button.
#define CIRQUE_PINNACLE_TAP_ENABLE

// The Pinnacle produces data every 10 ms.
#define POINTING_DEVICE_TASK_THROTTLE_MS 10
