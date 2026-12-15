# The AM34 is an Elite-Pi on the Elite-C footprint: keep the Elite-C pin names
# in keyboard.json and build for the Elite-Pi.
CONVERT_TO = elite_pi

# The two Cirque trackpads: am34.c is a custom driver that reads both over SPI,
# reusing QMK's Cirque code in absolute mode (see config.h).
POINTING_DEVICE_ENABLE = yes
POINTING_DEVICE_DRIVER = custom
SPI_DRIVER_REQUIRED = yes
SRC += drivers/sensors/cirque_pinnacle.c
# cirque_pinnacle.c calls into the gestures file; am34.c does its own taps.
SRC += drivers/sensors/cirque_pinnacle_gestures.c

# The display, an ST7789: display.c, with its font in graphics/.
QUANTUM_PAINTER_ENABLE = yes
QUANTUM_PAINTER_DRIVERS += st7789_spi
SRC += display.c graphics/hack48.qff.c
# A build that prints what each trackpad answers to QMK's console (am34.c):
#   qmk compile -kb handwired/am34 -km default -e AM34_PAD_DIAGNOSTICS=yes
ifeq ($(strip $(AM34_PAD_DIAGNOSTICS)), yes)
    CONSOLE_ENABLE = yes
    OPT_DEFS += -DAM34_PAD_DIAGNOSTICS
endif
# A build that fills the display with solid colours and prints how its setup
# went to QMK's console (display.c):
#   qmk compile -kb handwired/am34 -km default -e AM34_DISPLAY_DIAGNOSTICS=yes
ifeq ($(strip $(AM34_DISPLAY_DIAGNOSTICS)), yes)
    CONSOLE_ENABLE = yes
    OPT_DEFS += -DAM34_DISPLAY_DIAGNOSTICS
endif
