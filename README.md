# Cyberdeck firmware for ESP32-S3 handhelds

A retro terminal UI for two ESP32-S3 boards with a 320×240 screen:

- **LCDWiki 2.8" ESP32-S3 display (ES3C28P)**: touchscreen, microSD, BOOT key. This is the default build, and it runs on real hardware.
  You can add LoRa with an Ai-Thinker Ra-01 module ([wiring](#add-lora-to-the-28-board-ra-01), not tested on hardware yet).
- **LILYGO T-Deck / T-Deck Plus**: keyboard, trackball, LoRa radio. This build compiles but hasn't been tested on a T-Deck yet.

It has a cyan-on-navy pixel style with a glowing phosphor look and CRT scanlines, an animated night skyline on the home screen,
and eight apps:

| Menu | What it does |
|------|--------------|
| **SYSTEM** | Chip, CPU, flash, live PSRAM/heap use, uptime, battery voltage, MAC, radio/SD/input status |
| **SCAN** | Wi-Fi scanner with a radar sweep, signal bars, channel and lock icon, sorted by strength |
| **COMMS** | Text chat over LoRa with other decks running this firmware on the same frequency. The 2.8" board needs a Ra-01 module |
| **NOTES** | Write and keep notes in the deck's internal memory, no SD card needed. They save by themselves |
| **DOODLE** | Draw with a finger in four colours and three pen sizes, with an eraser and undo. A gallery keeps up to 48 drawings, and they save by themselves |
| **RUNNER** | A side-scrolling platform game with one level. Run across the rooftops, grab chips, stomp bots and reach the antenna. Your best score and fastest finish are kept |
| **TOOLS** | Brightness, scanlines and glow, saved across reboots |
| **FILES** | Browse the microSD card (folders and file sizes) |

An unread-message dot blinks next to COMMS when something arrives while you are on another screen.

| 2.8" touch board | T-Deck |
|---|---|
| ![ES3C28P screens](docs/screens-es3c28p.png) | ![T-Deck screens](docs/screens.png) |

## Controls

**Touch board (ES3C28P)**
- In NOTES, tap **+ NEW NOTE** or open a note and tap its text to bring up the **on-screen keyboard**. Tapping the text also moves
  the cursor, and the arrow keys fine-tune it. **HIDE** closes the keyboard and shows the **DELETE** button.
  In COMMS, tap the message box to type
- **Tap** a menu item or row to open it. **Drag** lists up and down to scroll. The home menu scrolls too: TOOLS and FILES are below RUNNER
- In DOODLE, tap **+ NEW** and draw. The strip at the bottom has the colours, **SIZE**, **ERASE**, **UNDO** (up to 10 steps) and **CLEAR**,
  and **`<`** goes back to the gallery. There, **DELETE** removes the highlighted drawing, which is the one you opened last
- In RUNNER, hold the arrows to run and **JUMP** to jump, with both thumbs. A longer press jumps higher. Hit the amber blocks from below:
  they hold chips, and some hold a shield that takes one hit for you. **`<`** pauses, and a second tap leaves. You have 3 lives and 150 seconds for each
- **Tap the `<` title** at the top, or **swipe right**, to go back. A short press on **BOOT** also goes back
- The first boot asks you to tap four crosshairs to line the touch panel up with the screen.
  To redo it later, **hold BOOT for 2 seconds**

**T-Deck**
- Trackball **up/down** moves. **Click** (or **Enter**) selects
- Trackball **left** (or **Backspace**) goes back
- In COMMS, type on the keyboard and press **Enter** to send
- In DOODLE, the trackball moves the pen and a click puts it down or lifts it. Keys: **1**–**4** colours, **S** size, **E** eraser, **U** undo,
  **C** clear, **Backspace** back. In the gallery, **D** deletes the selected drawing
- In RUNNER, **A** and **D** or the trackball start running, and the opposite key or **S** stops. **Space** jumps. A trackball click jumps too, and
  a short one makes a small hop. **Backspace** pauses, and a second press leaves
- In NOTES, press **D** to delete the selected note. Inside a note, just type. The trackball moves the cursor up, down and right, and
  left saves and goes back

## Add LoRa to the 2.8" board (Ra-01)

The board's three 4-pin sockets (1.25 mm pitch) have everything an Ai-Thinker **Ra-01** (SX1278) needs. The pins come from
LCDWiki's schematic. **This wiring hasn't been tested on hardware yet.**

| Ra-01 pin | Socket | Socket pin | GPIO |
|---|---|---|---|
| 3.3V | I2C | 1 | |
| GND | I2C | 2 | |
| NSS | Expand | 1 | 2 |
| MOSI | Expand | 2 | 3 |
| SCK | Expand | 3 | 14 |
| MISO | Expand | 4 | 21 |
| RESET | UART | 3 (TX) | 43 |
| DIO0 | UART | 4 (RX) | 44 |

- **Don't use pin 1 of the UART socket.** It carries 5 V, and the Ra-01 takes 3.7 V at most. Check the 3.3 V pin with a multimeter first.
- **Fit an antenna before powering up.** Transmitting without one can damage the radio.
- Leave DIO1 to DIO5 unconnected, and keep the wires short.
- The firmware looks for the module at every boot. If it answers, COMMS lights up and shows incoming messages. Tap the message box
  to type, or tap **PING** to send a test message.
- The Ra-01 works at 410–525 MHz only, so it can't talk to a 915 or 868 MHz T-Deck. The default is 433.3 MHz (`RA01_FREQ_MHZ`).
  Check what is legal where you are.
- The prebuilt images in `dist/` don't have Ra-01 support, NOTES, DOODLE, RUNNER or the on-screen keyboard yet, so [build it yourself](#build-it-yourself).

## Flash a prebuilt image (no software install)

1. Plug the board into a computer with USB-C.
2. In Chrome or Edge, open https://espressif.github.io/esptool-js/ and click **Connect**.
   If it won't connect, put the board in download mode:
   - 2.8" board: hold **BOOT**, tap **RESET**, release BOOT.
   - T-Deck: hold the trackball down, press reset, release the trackball.
3. Set the flash address to **0x0** and choose the image for your board:
   - `dist/cyberdeck-es3c28p-0x0.bin` for the 2.8" touch board
   - `dist/cyberdeck-tdeck-0x0.bin` for the T-Deck (uses **915 MHz** LoRa, US. For Europe (868) or Asia (433), build it yourself after changing `config.h`)
4. Click **Program**, then press reset when it finishes.

## Build it yourself

With [arduino-cli](https://arduino.github.io/arduino-cli/) installed (macOS: `brew install arduino-cli`):

```
make setup                                   # once: ESP32 core 3.3.12 + RadioLib 7.8.1
make build                                   # 2.8" touch board (BOARD=es3c28p is the default)
make build BOARD=tdeck                       # T-Deck
make flash PORT=/dev/cu.usbmodem1101         # add BOARD=tdeck for a T-Deck; /dev/ttyACM0 on Linux, COM5 on Windows
make monitor PORT=/dev/cu.usbmodem1101       # serial log at 115200
make preview                                 # render every screen for both boards to build/preview/*.png, no hardware needed
```

With the Arduino IDE 2: install **esp32 by Espressif** (3.x) and **RadioLib**. Pick the board
with `DECK_BOARD` in `Cyberdeck/config.h`, then open `Cyberdeck/Cyberdeck.ino` and set:
Board **ESP32S3 Dev Module**, USB CDC On Boot **Enabled**, Flash Size **16MB**, PSRAM **OPI PSRAM**,
Partition Scheme **16M Flash (3MB APP/9.9MB FATFS)**.

### Settings in `Cyberdeck/config.h`

- `DECK_BOARD`: `2` = 2.8" ES3C28P (default), `1` = T-Deck. `make build BOARD=...` overrides it
- `DECK_TITLE`: the name on the home screen
- `DECK_CALLSIGN`: your chat name. The default is DECK- plus the last 4 hex digits of the MAC
- `LORA_FREQ_MHZ`: **915.0 in the US** and 868.0 in Europe. It must match the band your T-Deck's radio was sold for.
  Every deck that should chat needs the same frequency, bandwidth, spreading factor, coding rate and sync word.
- `RA01_FREQ_MHZ`: the frequency for a Ra-01 on the 2.8" board (410–525). `ES3C28P_RA01 0` turns Ra-01 support off and frees its pins
- `DOODLE_BALL_STEP`: how many pixels the pen moves per trackball tick on the T-Deck

Pins for each board are in `Cyberdeck/boards.h`.

## Developing with Claude Code

`CLAUDE.md` has the architecture, rules, hardware notes and backlog. `HANDOFF.md` has a prompt to paste when you start.

## Credits

The T-Deck pin map, display init sequence and backlight driver come from LilyGO's T-Deck examples (MIT).
The ES3C28P pin map and ILI9341V init sequence come from LCDWiki's ES3C28P/ES3N28P documentation.
The 5×7 font is from Adafruit GFX (BSD).
