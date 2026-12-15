// Copyright 2026 Ross Harmes
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"

// The name display.c shows for a layer. A keymap names its own layers by
// defining this; without it the display shows "Layer 0" and so on.
const char *am34_layer_name(uint8_t layer);

// display.c's work in the main loop (am34.c calls it).
void am34_display_task(void);
