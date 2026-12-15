// Copyright 2026 Ross Harmes
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include_next <mcuconf.h>

// The trackpads are on the RP2040's second SPI bus; see config.h.
#undef RP_SPI_USE_SPI1
#define RP_SPI_USE_SPI1 TRUE
