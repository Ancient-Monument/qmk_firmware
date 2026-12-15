# AM34

A handwired test build of the [AM37](../am37/readme.md) layout: 34 keys, Gateron KS-33 low-profile switches and a Keebio Elite-Pi, made to try two Cirque trackpads and a small display before changing any PCB. Its parts, wiring and build guide are in [Ancient-Monument/keyboards](https://github.com/Ancient-Monument/keyboards/tree/main/am34).

This firmware covers the key matrix and the two trackpads. The display has no firmware yet.

* The trackpads are two Cirque TM040040s on the RP2040's second SPI bus (`C7`, `F1`, `B4`), selected by `C6` (right pad) and `D4` (left pad). `am34.c` is a custom pointing-device driver that reads both with QMK's Cirque code in absolute mode. The right pad moves the cursor and the left pad scrolls, with finger down the pad scrolling up. A tap is a left click on the right pad and a right click on the left pad. `config.h` sets the speed, scroll distance, tap timing and each pad's rotation. To print what each pad answers to QMK's console, build with `-e AM34_PAD_DIAGNOSTICS=yes` and run `qmk console`.

* The matrix is the AM37's, 4 rows by 10 columns, COL2ROW, on new pins. Rows are on `F4 F5 F6 F7`, with rows 1 and 2 as the board was wired rather than as the build guide planned them (Ancient-Monument/keyboards#51), and columns on `B1 B3 B2 B6 B5 E6 D0 D1 D2 D3`, as Elite-C pin names; `rules.mk` converts them for the Elite-Pi.
* The keymap is the AM37's without its underglow, since the AM34 has no LEDs. The AM34 does not have the AM37's three centre thumb keys, so the keycodes on them cannot be reached: Mic Toggle, Screen Lock and Zoom End on the base layer, Cam Toggle on the symbol layer, and Reset (`QK_BOOT`) on the arrows and symbol layers. Bootmagic takes Reset's place: hold Q while plugging the AM34 in to start the Elite-Pi's bootloader.

* **Keyboard Maintainer**: Ross Harmes
* **Hardware Availability**: handwired; see the build guide linked above.

Build it with:

    qmk compile -kb handwired/am34 -km default

That writes `handwired_am34_default.uf2`. Hold Q while plugging the AM34 in, or double-tap the Elite-Pi's reset button, to start its bootloader, and copy the file to the `RPI-RP2` drive it shows.
