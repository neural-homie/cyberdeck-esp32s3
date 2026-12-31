# Cyberdeck firmware: ESP32-S3 handhelds (LCDWiki 2.8" ES3C28P, LILYGO T-Deck)

A retro terminal "cyberdeck" UI for two ESP32-S3 boards, picked at build time:

- **ES3C28P** (default): LCDWiki "2.8inch ESP32-S3 Display", ILI9341V 320×240 IPS, FT6336G capacitive touch,
  microSD over 4-bit SDIO, BOOT key, RGB LED, ES8311 audio codec. **No keyboard, no trackball.** LoRa only with an
  add-on Ai-Thinker Ra-01 module (SX1278, 433 MHz band), which the firmware looks for at boot.
- **T-Deck**: LILYGO T-Deck / T-Deck Plus, ST7789 320×240, BlackBerry-style I2C keyboard, trackball, SX1262 LoRa, microSD on SPI.

The UI is cyan-on-navy, styled after `docs/reference-ui.jpg`. It has a glowing phosphor look, CRT scanlines, an animated
pixel skyline on the home screen, and eight apps: SYSTEM, SCAN, COMMS, NOTES, DOODLE, RUNNER, TOOLS, FILES.

## Status (read this first)

- **ES3C28P runs on real hardware** (first bring-up 2026-11-23). Verified over serial on the device:
  - The panel reads back ID `00 93 41`, power mode `0x9C` and MADCTL `0x68`.
  - The I2C bus shows 0x18 (ES8311) and 0x38 (touch). The FT6336G chip ID is `0x64`.
  - Touch calibration fitted with a 6.2 px worst error, and menu, back-title and list taps then hit first time.
  - Wi-Fi scan found 9 networks. The battery ADC reads 4.10 V.
- **Not yet verified on the ES3C28P:**
  - SD card: no card was inserted at bring-up, and `0x107` is a timeout.
  - BOOT key, both short press and the 2 s hold.
  - The user hasn't explicitly confirmed screen orientation or colours, though they navigated the UI by touch without problems.
  - Whether a battery was attached when it read 4.10 V. On USB power the TP4054 output can read like that.
- **Ra-01 add-on radio (ES3C28P): compiles, never run with a module.** The pins come from LCDWiki's schematic. With no module
  answering, the board boots normally and reports `begin() = -2` (checked over serial 2026-12-30). Still unverified: the wiring,
  detection of a real module, receive, and PING.
  The images in `dist/` predate it.
- **On-screen keyboard and NOTES (added 2026-12-30): running on the ES3C28P.** Layout, hit areas, word wrap
  and editing were tested on the desktop. On the device (over serial), the first-use mount took 73 ms, keys and DEL arrive, and a note saves. The user
  confirmed that the keys they tap match the letters they get. Still unverified: reloading a note after a reset, held-key repeat, and
  two-finger reports from the FT6336G (`newFingers()`).
- **DOODLE (added 2026-12-30): running on the ES3C28P.** Over serial, with the user drawing: strokes, the four colours, SIZE, UNDO, saving, the
  gallery and reopening a drawing work. A pen update at the end of a stroke took ~7 ms to draw and 0.2-0.4 ms to push. A save took 43-72 ms (~1 KB).
  The gallery takes ~20 ms per drawing to open, so about 1 s when full (48). The rest was only tested on the desktop, against a simulated
  panel, touch chip and file system. Still unverified on the board: ERASE, CLEAR, DELETE, scrolling the gallery and the home menu, a palm
  or second finger on the glass, and drawings after a reset.
- **RUNNER (added 2026-12-30): running on the ES3C28P at 23 fps** (116 frames in 5.05 s: ~7 ms to draw, 32-35 ms to push the play area). Over serial,
  with the user playing: starting a run, jumping, chips, a stomp and losing a life work. The rest was only tested on the desktop, where a bot
  finished the level through a simulated touch pad. Still unverified on the board: **two-finger touch**, which running jumps depend on, how the
  jumps feel, finishing the level, and whether the best score survives a reset.
- **One unexplained crash (2026-12-30):** `Interrupt wdt timeout on CPU0`, about 8 s after a reset over USB. The core dump had both cores in
  the FreeRTOS tick, waiting for SYSTIMER (`systimer_ll_is_counter_value_valid`), with every project task asleep in `delay()`. It didn't come
  back in six more resets. If it does, dump the `coredump` partition (0xFF0000, 64 KB) and keep the matching `.elf`.
- **Space Needle skyline on the home screen (added 2026-12-30): running on the ES3C28P.** Over serial: clean boot, home screen draw ~7.5 ms and push ~83 ms.
  The user confirmed that the pink looks right on the panel.
- **T-Deck: compiles but has never run on a T-Deck.** Its pin map, display init, backlight driver, trackball and keyboard code
  come from LilyGO's examples (github.com/Xinyuan-LilyGO/T-Deck). Use the T-Deck checklist below for the first flash.
- Both builds compile with arduino-cli, esp32 core **3.3.12** and RadioLib **7.8.1**. Each is ~35% of the 3 MB app partition and 20% of RAM,
  with zero warnings from project files.
- **Measured frame time on the ES3C28P:** draw ~7 ms, push ~92 ms (home screen with glow). `composeRow` + 40 MHz SPI dominate,
  so the home animation runs at ~10 fps.

## Commands

```
make preview                          # render every screen for both boards to build/preview/*.png (2x) + contact sheets. No hardware needed.
make setup                            # one-time: install esp32 core + RadioLib into arduino-cli
make build [BOARD=es3c28p|tdeck]      # compile into build/fw-<board> (default es3c28p)
make build-all                        # compile both
make flash PORT=<port> [BOARD=...]    # upload (arduino-cli board list shows the port; macOS: /dev/cu.usbmodem1101)
make monitor PORT=<port>              # serial at 115200 (bring-up log: [boot] [tft] [i2c] [touch] [cal] [sd] [in] [stat])
make dist [BOARD=...]                 # build + write dist/cyberdeck-<board>-0x0.bin (single image for the esptool-js web flasher)
```

`BOARD` sets `-DDECK_BOARD` via `compiler.cpp.extra_flags`. The Arduino IDE uses the default in `config.h` instead.
FQBN (both boards): `esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB`.
The Arduino IDE equivalent is ESP32S3 Dev Module, USB CDC On Boot Enabled, 16MB flash, OPI PSRAM, 16M Flash 3MB APP/9.9MB FATFS.

**After any UI change, run `make preview` and look at the affected PNGs before calling it done. After any change, run
`make build-all`, so the board you aren't using doesn't break.**

Preview outputs are `<scene>.png` plus `all.png` for the T-Deck look, and `es3c28p_<scene>.png` plus `all_es3c28p.png` for the
touch board (touch hints, "<" back, footer buttons, on-screen keyboard, COMMS greyed out). The `es3c28p_ra01_*` scenes show that board with its Ra-01 answering.

## Layout

```
Cyberdeck/            Arduino sketch (folder name must match Cyberdeck.ino)
  Cyberdeck.ino       ALL hardware: display drivers, backlight, battery, Wi-Fi scan, LoRa, SD, trackball, keyboard,
                      touch task + calibration, notes and doodle storage, navigation/input (handle()), boot sequence, setup()/loop()
  boards.h            per-board pins and HAS_* feature flags (the only place board differences are spelled out)
  ui.h / ui.cpp       UiState (everything a screen needs) + one draw function per screen + skyline art + on-screen keyboard + uiHitTest()
  notes.h / notes.cpp note text: word wrap, cursor movement and editing on UiState
  doodle.h / .cpp     doodle canvas: pen, eraser, undo, thumbnails, file format, changed-area tracking
  runner.h / .cpp     the RUNNER game: rules, tuning and the level (LEVEL, text blocks of 20 columns)
  runner_art.cpp      draws RUNNER: sprites, city, status line, pad, panels, and runnerHit() for its touch areas
  gfx.h / gfx.cpp     Canvas (software renderer into a 320x240 RGB565 framebuffer), palette, 5x7 text,
                      composeRow() post-process (glow + scanlines + byte swap for the panel)
  font5x7.h           Adafruit GFX glcdfont, ASCII 32-126 (BSD)
  config.h            user settings: board, title, callsign, LoRa params, display defaults, trackball step
tools/preview/        desktop renderer: same ui.cpp/gfx.cpp + sample data in SCENES[], rendered once per board PROFILES[]
tools/trim_bin.py     trims the 16 MB merged image for web flashing
dist/                 prebuilt cyberdeck-<board>-0x0.bin images
docs/reference-ui.jpg the look we're matching
backup/               (git-ignored) original firmware dumps; see backup/RESTORE.txt
```

## Architecture rules

1. **`ui.*`, `gfx.*`, `notes.*`, `doodle.*` and `runner*` must stay hardware-free.** Use only the standard C/C++ library, with no `Arduino.h`, `String`, `millis()`,
   `Serial`, or `DECK_BOARD`/`HAS_*` macros. That is what lets `tools/preview` compile on a desktop. Board differences reach the UI
   only through `UiState` fields (`touchUi`, `hasRadio`, `radioAddon`, `radioName`, `boardName`, `bootTotal`), and the .ino sets them from `HAS_*` in `setup()`.
   `initRadio()` clears `hasRadio` when a `RADIO_OPTIONAL` module doesn't answer.
2. **Board code switches on feature flags, not board names.** Use `HAS_TOUCH`, `HAS_LORA`, `HAS_KEYBOARD`, `HAS_TRACKBALL`,
   `SD_OVER_SPI`, `TFT_IS_ILI9341`, `BACKLIGHT_PWM`, `RADIO_IS_SX1278` and `RADIO_OPTIONAL`. To add a board, add a block to `boards.h`, a `BOARD_ID_*` line in the
   Makefile, and a profile in `tools/preview`.
   Don't name a macro after something in the core's `variants/esp32s3/pins_arduino.h`. `PIN_RGB_LED` was one, and it silently
   enabled LED code on the T-Deck.
3. **Rendering pipeline:** `drawScreen(canvas, S)` draws the whole frame into `fb` (in PSRAM), and then `pushFrame()` runs
   `composeRow()` per row and streams it over SPI. Every frame is a full redraw, with no TFT_eSPI or LVGL.
   **The doodle canvas is the one exception:** a full push takes ~92 ms, so a stroke calls `render(&area)`, which draws the whole frame but pushes
   only the changed rectangle (`DoodleArea`, which includes the 2 px glow around the ink).
   **RUNNER** pushes in parts too: the play area every frame, the status line and the pad only when they change. `uiGlow()` turns the glow off there,
   which takes `composeRow()`'s fast path. The user chose that over ~10 fps with glow.
4. **Frame pacing** happens in `loop()`: it redraws when `dirty` is set or when the per-screen interval passes (home 90 ms, scan radar 50 ms,
   comms and note editor 250 ms, touch calibration 150 ms, doodle canvas never, RUNNER as fast as it can in `pollRunner()`, everything else 1 s). Set `dirty = true` after state changes.
   Logging must never wait: `setup()` sets the USB serial timeout to 0 with a 4 KB buffer, because the default blocks up to 2 s per
   `LOG` once a monitor has been opened and closed. `worst=` in the `[stat]` line is the longest `loop()` pass since boot (102 ms = one frame;
   110 ms while typing and saving a note with the log buffer full).
5. **Animation** reads `S.ms` (millis at draw time), and randomness comes from `hash32()` seeded by position/index, so frames are deterministic
   and the preview can pin a moment with `s.ms`.
6. **Input** goes through one function: `handle(Ev, key)` with EV_UP/DOWN/LEFT/RIGHT/CLICK/KEY. Enter maps to CLICK, and Backspace or
   trackball-left maps to back. On COMMS, printable keys go to the text box.
   - **Touch** is read by `inputTask` pinned to **core 0**. A frame takes ~100 ms on the loop core, so polling there drops quick taps.
     The task turns raw points into gestures (TE_TAP, TE_STEP for vertical drags, TE_BACK for a right swipe, TE_BUTTON/TE_CAL for the
     BOOT key) and queues them. `pollTouch()` in `loop()` maps taps through `uiHitTest()` and then calls `handle()`.
   - **On-screen keyboard:** `S.kbOpen` shows it on screens listed in `uiKeyboardUp()` (NOTE, COMMS), covering everything from `KB_TOP` down.
     `kbKeys()` is the one key table, shared by drawing and hit-testing. A touch that starts on the keyboard sends TE_KEY on touch-down
     (plus TE_REPEAT while held, for DEL and the arrows) and never a tap, drag or swipe. `onKey()` turns it into `handle(EV_KEY, c)`, so
     screens see the same characters as from a real keyboard. There is no shift key: the font is all caps, and letters are stored in lowercase.
   - **Drawing:** a touch that starts on the doodle canvas sends TE_PEN for every move and TE_PENUP at the end, and never a tap, drag or swipe.
     `pollTouch()` draws these directly, without `handle()`. The tool strip's cells type characters (`DOODLE_CELLS`: `1`-`4`, `s`, `e`, `u`, `c`,
     and backspace for back), so taps and the T-Deck's keyboard share `doodleKey()`. On the T-Deck the trackball moves a cursor, and a click
     puts the pen down or up.
   - **RUNNER:** a touch that starts there is a set of held keys. `inputTask` publishes them as `RunKey` bits in `padHeld` (down now) and `padPressed`
     (went down, kept until read, so a tap shorter than a frame counts). `uiHitTest()` says which key a point is, and the whole height above each pad button
     belongs to it. Only `<` sends an event (TE_BACK). The T-Deck's keyboard doesn't report releases, so there a direction key starts the run and
     the opposite one stops it (`runnerDeckKey()`).
   - **Dragging** moves the selection in most lists. The home menu and the doodle gallery scroll the view instead (`scrollRows()`).
   - **`S.confirm`** is the "press again to do it" state for DELETE and ERASE. `handle()` clears it on any other input.
   - **`uiHitTest()` lives in ui.cpp** next to the layout it mirrors. If you move a row or button in a draw function, update its
     hit band there too. `footerButton()` is shared by drawing and hit-testing.
   - **Touch mapping** is an affine fit (`tcal[6]`) from the 4-point calibration screen, stored in Preferences key `tcal`.
     It runs on first boot when none is stored, or whenever BOOT is held for 2 s. The `TOUCH_SWAP_XY/FLIP_*` values in `boards.h` are
     only the fallback before calibration.
7. **Arduino auto-prototypes:** types used in function signatures in the .ino (like `Ev`, `TouchEv`) must be declared near the top
   of the file, before the first function. Calls to functions defined further down need a forward declaration
   (see `handle`, `openScreen`).
8. **Notes storage:** one `<id>.txt` per note in LittleFS, on the `ffat`-labelled 9.9 MB partition (LittleFS because it survives power loss
   mid-write; don't mount FFat there). It is mounted when NOTES is first opened. It formats itself only while the Preferences flag `notes` is
   unset. After that a mount failure shows an error with an ERASE button instead of wiping. The open note saves 2 s after the last edit and
   when the screen closes (`openScreen()` calls `saveNote()`). A blank note is deleted.
   **Doodles** share this partition, as `/doodles/<id>.rle` (format in `doodle.h`, 447 bytes when empty, 64 KB at worst). ERASE wipes both. They save
   4 s after the last stroke and when the canvas closes. The canvas, 10 undo steps and all thumbnails take ~960 KB of PSRAM, allocated when
   DOODLE is first opened. The gallery reads every file each time it opens.
9. **RUNNER's rules** run in fixed steps (`RUN_HZ`) on whole numbers, so the same keys always give the same run and the desktop can test the level.
   `pollRunner()` turns elapsed time into steps. Chips stay collected after a lost life; bots come back but pay only once. Draw code animates from
   `Runner.clock`, not `S.ms`, so a pause freezes it. After changing `LEVEL` or the tuning, check that every gap can still be jumped:
   at the current tuning a full jump rises 67 px (4 rows), and the tightest running jump leaves a 283 ms window.
10. Keep `ui.h` list-size constants (`SCAN_ROWS`, `FILE_ROWS`, `NOTE_*`, `DOODLE_*`, `THUMB_*`, `MENU_ROWS`, `CHAT_COLS`, `MAX_*`, `CAL_POINTS`) as the single source of truth shared by
   the UI and the .ino.

### Adding a screen

1. Add it to `enum Screen` in `ui.h`, plus any state fields in `UiState`. Menu screens go between `SCR_SYSTEM` and `SCR_FILES` in menu
   order. Off-menu screens (like `SCR_NOTE`, `SCR_DOODLE` and `SCR_TOUCHCAL`) go after `SCR_FILES`.
2. Write `drawX()` in `ui.cpp` using `header()`, content from y=54, and `footer(g, s, hint, touchHint)`, then add it to `drawScreen()`.
   Add its touch targets to `uiHitTest()`.
3. Wire it up in `Cyberdeck.ino`: `openScreen()` (enter/exit side effects), `handle()` (input), `onTap()` (what HIT_ITEM does),
   and `loop()` (frame interval, if animated). To put it on the home menu, extend `MENU_LABELS`/`MENU_COUNT`. Home uses
   `SCR_SYSTEM + menuSel`, so menu order must match the enum order. The menu shows `MENU_ROWS` items and scrolls.
4. Add one or more scenes to `SCENES[]` in `tools/preview/preview.cpp`, then run `make preview` and look at both boards' versions.

## UI style guide

- Two screens have no frame and header: the doodle canvas (320×200 of drawing area over a 40 px tool strip) and RUNNER (16 px status line,
  320×176 play area, 48 px pad).
- Screen is 320×240 landscape. The outer frame is `roundRect(4,4,312,232,r=9)`.
- Sub-screens use `header()`, which draws a breadcrumb `TITLE /` at y=13 (scale 1), the name at y=24 (scale 2), a 2-px rule at y=43,
  the battery at top right, and an info string at right y=30. Content starts at y=54, and the footer hint is at y=220.
- **Touch mode** (`s.touchUi`) changes three things:
  - The header gets a `<` before the name, and the whole band above y=46 is the back button.
  - Footers show the `touchHint` text.
  - `footerButton()` can put one boxed button at the right end of the footer (RESCAN on SCAN, RETRY on FILES with no card, PING or SEND on COMMS, DELETE on a note or on the highlighted doodle).
  Keep touch hints short so they don't run into the button.
- Text uses a 5×7 bitmap font scaled 1/2/3, with an advance of 6 px × scale. **`Canvas::text()` uppercases everything** on purpose:
  lowercase in the 5×7 font has no room for descenders and looked broken.
- Selection is a `C_HILITE` filled bar with `C_INK` text. Unavailable items (COMMS without a radio) use `C_DIM`.
- **Glow rule:** in `composeRow()`, any pixel whose 6-bit green channel is ≥32 glows (except `C_INK`). Of the palette, these glow:
  BRIGHT, MID, WIN_ON, HILITE, WARN, NEON. These don't: SOFT, DIM, FAINT, BUILDING, WIN_OFF, ALERT, INK.
  Use `C_SOFT` for secondary text so it stays crisp and doesn't bloom. A new colour's glow follows from its green value.
- **Scanlines:** odd rows are darkened ~20%, but only where the source pixel's 6-bit green is <20 (backgrounds), so text stays sharp.
- Use `C_WARN` (amber) for warnings and low battery (≤15%). `C_ALERT` (red) is used sparingly (beacon, unread dot).
- **The home skyline is a cyberpunk neon Seattle**, with the Space Needle (`spaceNeedle()` in `ui.cpp`) at its centre. `C_NEON` (pink) belongs to that
  skyline only. **Don't make anything else Seattle-themed** (screens, text, RUNNER's city, boot, icons) unless the user explicitly asks for it.

## Hardware facts

### ES3C28P (from the LCDWiki ES3C28P/ES3N28P user manual schematic; verified items marked ✓)

| Function | GPIO | Notes |
|---|---|---|
| LCD SPI SCK / MOSI / MISO | 12 / 11 / 13 | ✓ Read-back works. These are the S3's IO_MUX FSPI pins. The LCD is the only SPI device |
| LCD CS / DC | 10 / 46 | ✓ |
| LCD reset | — | Tied to the ESP32's EN, so `tftInit()` sends a software reset (0x01) first |
| Backlight | 45 | Active high through a MOSFET, LEDC PWM 20 kHz. GPIO45 is a strapping pin, which is fine after boot |
| Touch I2C SDA / SCL | 16 / 15 | ✓ 400 kHz. Shared with the ES8311 codec (0x18) and the 4-pin I2C socket |
| Touch INT / RST | 17 / 18 | FT6336G at **0x38** ✓. Needs ~300 ms after reset. Polled, INT unused |
| SD (SDIO 4-bit) CLK / CMD / D0 / D1 / D2 / D3 | 38 / 40 / 39 / 41 / 48 / 47 | Untested (no card at bring-up) |
| Battery ADC | 9 | ✓ 200k/200k divider, ×2 |
| BOOT key | 0 | Pull-up, low when pressed. Short = back, hold 2 s = touch calibration (untested) |
| RGB LED | 42 | WS2812-style. Turned off at boot, because it keeps its colour across resets |
| Audio | MCLK 4, BCLK 5, WS 7, DOUT 8, DIN 6; amp enable 1 (low = on) | Unused. The amp is left off |
| UART0 RX / TX | 44 / 43 | UART socket pins 4 / 3, through 100 Ω. Pin 2 = GND, **pin 1 = 5 V**. Used by the Ra-01 |
| Expand socket pins 1 / 2 / 3 / 4 | 2 / 3 / 14 / 21 | No power or ground on its pins. Used by the Ra-01 |
| I2C socket pins 1 / 2 / 3 / 4 | 3.3 V / GND / 15 / 16 | The only socket with 3.3 V |

**Ra-01 add-on (untested).** It has its own SPI bus (`HSPI`), since the LCD owns the default one. `ES3C28P_RA01 0` in `config.h` frees the pins.

| Ra-01 | Socket pin | GPIO |
|---|---|---|
| 3.3V / GND | I2C 1 / I2C 2 | never UART 1: it's 5 V, and the module's limit is 3.7 V |
| NSS / MOSI / SCK / MISO | Expand 1 / 2 / 3 / 4 | 2 / 3 / 14 / 21 |
| RESET | UART 3 | 43. The boot ROM's log toggles it, before RadioLib resets the module |
| DIO0 | UART 4 | 44. Signals packet received and transmit done |

With the Ra-01 fitted, all three sockets are in use and no GPIOs are left over.

The chip is an ESP32-S3R8 (8 MB octal PSRAM) with 16 MB quad flash. The ILI9341V init is LCDWiki's `ILI9341V_Init.txt`, with MADCTL `0x68`
(MX|MV|BGR) for landscape and inversion on.

### T-Deck (from LilyGO's utilities.h, unverified)

| Function | GPIO | Notes |
|---|---|---|
| Peripheral power | 10 | **Must be HIGH** before the keyboard, radio, and display work |
| I2C SDA / SCL | 18 / 8 | Keyboard ESP32-C3 at **0x55**. One read returns one char, and 0 means no key. Needs ~500 ms after power-on |
| SPI SCK / MOSI / MISO | 40 / 41 / 38 | **Shared** by TFT, SD, and LoRa. All CS lines are driven HIGH before `SPI.begin` |
| TFT CS / DC / backlight | 12 / 11 / 42 | ST7789, 40 MHz. Backlight is a 16-level pulse-count driver (`setBacklight`, 1..16) |
| SD CS | 39 | 4 MHz |
| LoRa CS / BUSY / RST / DIO1 | 9 / 13 / 17 / 45 | SX1262. RadioLib 7.8 handles the DIO2 RF switch itself |
| Trackball right / up / left / down | 2 / 3 / 1 / 15 | Each roll tick toggles the pin, and the ISR counts CHANGE edges |
| Trackball click | 0 | Same pin as BOOT. Hold it while pressing reset to enter download mode |
| Battery ADC | 4 | Read ×2 for the 1:2 divider |
| GPS RX / TX (Plus only) | 44 / 43 | Unused so far |
| I2S speaker | WS 5, BCK 7, DOUT 6 | Unused |
| ES7210 mic | MCLK 48, LRCK 21, SCK 47, DIN 14 | Unused |
| Touch interrupt | 16 | Touch panel unused (GT911 on I2C) |

The ESP32-S3 has BLE only, with no Bluetooth Classic.

## Flashing notes

- **Two different ESP32-S3 boards can show up as the same `/dev/cu.usbmodem1101`**, and `arduino-cli board list` can't tell them
  apart. Before flashing, run `esptool flash-id` and check the MAC against the board you mean to flash. Keep board MACs in
  local notes, not in this public repo.
- **Back up a device before its first flash:**
  ```
  ~/Library/Arduino15/packages/esp32/tools/esptool_py/5.3.1/esptool --port <port> --no-stub read-flash 0 0x400000 backup/<name>.bin
  ```
  On these boards the stub's `read-flash` dies on some sectors ("Serial data stream stopped"). `--no-stub` works at ~75 KB/s.
- esptool 5 skips regions whose contents already match and reports them as "verified". Fewer "Hash of data verified" lines than
  images is normal on a re-flash.
- The USB port is the S3's USB-Serial/JTAG, so esptool resets into download mode by itself. If it won't connect, hold BOOT, tap reset,
  then release BOOT.

## First-boot checklist

### ES3C28P

| Symptom | Likely fix |
|---|---|
| Upside down | `TFT_MADCTL` in `boards.h`: `0x68` → `0xA8`, then hold BOOT 2 s to recalibrate touch |
| Red/blue swapped | Clear the BGR bit in `TFT_MADCTL` (`0x68` → `0x60`) |
| Light background / inverted colours | Swap `0x21` for `0x20` in the ILI9341 `TFT_INIT` |
| Taps land in the wrong place | Hold BOOT 2 s and tap the four crosshairs. The `[cal]` log shows the fit and its worst error |
| `[touch] NOT FOUND` | ES3N28P (no-touch variant), or the touch FPC is loose. The BOOT key still works as back |
| `[sd] no card / mount failed` with `0x107` | No card or it isn't seated. Card must be FAT32. For a flaky card, try 1-bit mode (`SD_MMC.begin("/sdcard", true)`) |
| `[tft]` read-back values wrong | SPI wiring or pins in `boards.h` |
| RUNNER: jumping while running doesn't work | The FT6336G isn't reporting the second finger. Check `d[0] & 0x0F` in `touchRead()` with two fingers down |
| RUNNER is choppy | Check `draw=` and `push=` in the `[runner]` log. The bus alone takes ~23 ms for the play area at 40 MHz |
| `[notes] MOUNT FAILED`, NOTES and DOODLE show STORAGE ERROR | The LittleFS data is damaged. Restart first. ERASE on that screen formats it, and all notes and doodles are lost |
| Doodle lines lag or have straight cuts | Check `draw=` and `push=` in the `[doodle] stroke` log. A save (`[doodle] save`) pauses the pen while it writes |
| Keys land one row or column off | Hold BOOT 2 s to recalibrate. The `[in] KEY` log shows what each press typed |
| `[radio] SX1278 begin() = -2`, COMMS greyed out | The Ra-01 isn't answering: check 3.3 V, GND, NSS, SCK, MISO, MOSI, RESET |
| Radio online, but PING gives `SEND FAILED (-5)` and nothing is received | DIO0 isn't connected to GPIO44 |

### T-Deck (hardware is unverified)

| Symptom | Likely fix |
|---|---|
| Black screen | Check that GPIO10 is HIGH early in `setup()`. Try `setBacklight(16)`. Confirm the init sequence in `TFT_INIT` |
| Colours inverted (light background) | In the ST7789 `TFT_INIT`, swap `0x21` (inversion on) for `0x20` |
| Red/blue swapped (orange where cyan should be) | `TFT_MADCTL` in `boards.h`: set the BGR bit, `0x60 → 0x68` |
| Upside-down or mirrored | `TFT_MADCTL` `0x60 → 0xA0` (180°). Other values: 0x00/0xC0 are portrait, so don't use them |
| Image shifted or garbage at the edges | The column/row window in `pushFrame()` |
| Trackball moves the wrong way | Swap pins in `boards.h`. Too twitchy or sluggish: change `TRACKBALL_STEP` in `config.h` |
| KB shows `--` | The keyboard C3 needs more time after power-on (raise the 600 ms wait in `setup()`), or its firmware isn't LilyGO's |
| Battery % is wrong | Divider factor in `readBattery()` or the voltage→% curve. The `[stat]` log prints the raw pin mV |
| RF shows `--` / "RADIO INIT FAILED (n)" | RadioLib error code n. -2 = chip not found (SPI/CS/power). Check the TCXO voltage (RadioLib default 1.6 V) |
| Two decks can't chat | Same `LORA_FREQ_MHZ`, BW, SF, CR, and `LORA_SYNC_WORD` on both. Radio hardware band must match (915 US / 868 EU) |

## LoRa chat protocol

A plaintext packet is `CALLSIGN|message`, up to 127 bytes, with no encryption, no ack, and no retries. Anyone on the same frequency/SF/BW/CR/sync word
can read it. The sync word 0x2B keeps it separate from Meshtastic/LoRaWAN, and it is **not** Meshtastic-compatible. Received lines
show sender RSSI. Chat history lives in RAM only (`MAX_CHAT` lines) and is lost on reboot. When no radio is found, COMMS is greyed out
and says why.

The SX1262 (T-Deck) and SX1278 (Ra-01) use the same packet format, but decks must also share a frequency. The Ra-01 covers only
410–525 MHz (`RA01_FREQ_MHZ`, default 433.3), so it can't talk to a 915 or 868 MHz T-Deck. On touch boards, tapping the
message box opens the on-screen keyboard. The footer button sends the text, or `PING` if the box is empty.

## Known gaps / backlog

- **Frame push is slow:** ~92 ms per frame, so ~10 fps on home. Options:
  - Overlap `composeRow` with SPI using DMA and two line buffers.
  - Keep the framebuffer or the 5-row glow window in internal RAM.
  - Try 80 MHz SPI on the ES3C28P's IO_MUX pins.
- ES3C28P: verify the SD card and the BOOT key (short press and 2 s hold). Confirm orientation and colours by eye.
- On-screen keyboard and NOTES: verify on the ES3C28P (list under Status).
- RUNNER: verify on the ES3C28P (list under Status). One level, no checkpoint and no sound.
- DOODLE: verify the rest on the ES3C28P (list under Status). Keep the thumbnails in RAM so the gallery opens fast when full. There is no export to SD or a computer, and no fill or shapes.
- T-Deck: a click shorter than one frame push (~100 ms on the home screen) can be missed, because `pollTrackball()` runs in `loop()`.
- Ra-01: wire one up and verify it (detection, receive, PING), then rebuild `dist/`.
- ES3C28P hardware not used yet: speaker (ES8311 + FM8002E amp), microphone, RGB LED (could signal events).
- T-Deck: never flashed. Do the bring-up first (checklist above).
- FILES lists folders only. Clicking a file does nothing (there's no text viewer yet).
- SCAN is passive and can't connect to Wi-Fi. There is no clock, so NTP after connecting would allow a header clock.
- COMMS: no persistence, encryption, delivery acks, or channel/callsign editing on device (callsign is set in `config.h`).
- NOTES: no copy to SD, no dates (there's no clock), at most 64 notes of 4000 characters.
- On-screen keyboard: no shift. Wi-Fi passwords will need one, plus a way to show case (the font draws all caps).
- No sleep or screen timeout, so the battery drains with the screen on.
- T-Deck hardware not used yet: GPS (Plus), speaker, mic, touchscreen. Keyboard backlight control.

## Conventions

- Settings the user is likely to change go in `config.h`. Runtime-adjustable ones are persisted with `Preferences`
  (namespace `deck`: `bright`, `scan`, `glow`, `tcal` for the touch calibration, `runbest` and `runfast`
  for RUNNER's best score and fastest finish in steps, and `notes` once the notes storage has been set up).
- Keep the all-caps terminal voice in UI strings.
- Before suggesting a new library, check it builds with esp32 core 3.x (many older libraries break on 3.x).
