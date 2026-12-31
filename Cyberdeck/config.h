// ---------------------------------------------------------------------------
//  Cyberdeck firmware settings. Change these, then re-flash.
// ---------------------------------------------------------------------------
#pragma once

// Hardware target: 1 = LILYGO T-Deck, 2 = LCDWiki 2.8" ES3C28P (see boards.h).
// `make build BOARD=tdeck|es3c28p` overrides this; the Arduino IDE uses the value here.
#ifndef DECK_BOARD
#define DECK_BOARD        2
#endif

// Title shown on the home screen (keep it to ~16 characters).
#define DECK_TITLE        "NEOTROPOLIS"

// Name sent with your LoRa messages. Leave empty ("") to use DECK-xxxx from the chip ID.
#define DECK_CALLSIGN     ""

// LoRa radio. Use the band your T-Deck was sold for and that is legal where you are:
//   915.0 = North America / Australia, 868.0 = Europe, 433.0 = Asia (check local rules).
// Every deck that should talk to each other needs the same five values.
#define LORA_FREQ_MHZ     915.0
#define LORA_BW_KHZ       125.0
#define LORA_SF           9
#define LORA_CR           7
#define LORA_SYNC_WORD    0x2B      // private network word, keeps you off Meshtastic/LoRaWAN traffic
#define LORA_TX_DBM       14        // 2..22 (Ra-01: 2..17). 14 dBm is plenty for a festival grounds

// Ai-Thinker Ra-01 (SX1278) wired to the 2.8" ES3C28P; the wiring is in boards.h and README.md.
// Looked for at every boot, so 1 is fine without the module. 0 leaves its six GPIOs alone for other uses.
// The Ra-01 covers 410-525 MHz only, so it can't talk to a 915/868 MHz deck. 433.3 sits inside
// the European 433.05-434.79 band; check what is legal where you are.
#define ES3C28P_RA01      1
#define RA01_FREQ_MHZ     433.3

// Display
#define DEFAULT_BRIGHTNESS 12       // 1..16
#define DEFAULT_SCANLINES  true     // CRT-style dark lines on every other row
#define DEFAULT_GLOW       true     // soft halo around text and lines

// Trackball: ticks needed per menu step. Raise if it feels jumpy.
#define TRACKBALL_STEP     3
// DOODLE on the T-Deck: pixels the pen moves per trackball tick.
#define DOODLE_BALL_STEP   3
