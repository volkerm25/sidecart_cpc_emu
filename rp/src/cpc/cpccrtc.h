/**
 * File: cpccrtc.h
 * Description: A line-based CRTC 6845 (type 0) and the Gate Array's
 * raster side for the Caprice32 core, in place of frank-cpc's crtc.cpp.
 * License: GPL v3
 *
 * Caprice32's CRTC steps every CPC microsecond and renders every pixel;
 * on the RP2040 that took 23.7 ms of a 19.968 ms frame. This one adds up
 * the Z80's microseconds and acts twice a scanline: at the end of HSYNC
 * (the Gate Array's interrupt counter and mode change) and at the end of
 * the line (the CRTC's counters, VSYNC, the frame). It renders nothing: it
 * records, for each line of a window of the picture, where the line's
 * bytes are in the CPC's RAM, the mode and the palette, and the host turns
 * that into pixels. Effects within a line (a mode or colour change halfway
 * along, splits made with R0) are lost.
 *
 * Builds for the RP2040 and, unchanged, for the PC (tools/host).
 */

#ifndef CPCCRTC_H
#define CPCCRTC_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The window of the picture that is recorded: CPCVIDEO_LINES lines, as many
// as the ST shows with its bottom border open, from line
// CPCVIDEO_FIRST_LINE after the start of VSYNC. With the firmware's CRTC
// settings the screen is the first 200 of them. A program that displays
// lines above that moves the window up, and one that displays more than
// CPCVIDEO_LINES loses some at the bottom and the top. What it displays
// outside the lines below (about what a monitor shows) does not count.
#define CPCVIDEO_FIRST_LINE 72
#define CPCVIDEO_LINES 248
#define CPCVIDEO_TOP_LINE 32
#define CPCVIDEO_BOTTOM_LINE 311

// Palettes a frame can record; colour changes past the last one overwrite
// it.
#define CPCVIDEO_PALETTES 32

// One recorded line.
typedef struct {
  uint16_t addr;  // CRTC address (MA, 14 bits) of the line's first byte pair
  uint8_t ra;     // raster address (0..31; bits 0-2 address the RAM)
  uint8_t mode;   // screen mode 0..3
  uint8_t width;  // characters displayed (R1), 0 for a border line
  uint8_t pal;    // index into CpcVideoFrame.palettes
  uint8_t hsync;  // R2: where HSYNC starts, which places the line on screen
} CpcVideoLine;

// The character position of HSYNC with the firmware's settings: with it,
// character 0 is at the left edge of the usual 40-character picture.
#define CPCVIDEO_STANDARD_HSYNC 46

typedef struct {
  CpcVideoLine lines[CPCVIDEO_LINES];
  // Hardware colour numbers (0..31) of pens 0..15 and the border (16).
  uint8_t palettes[CPCVIDEO_PALETTES][17];
  uint32_t frames;  // frames completed so far
} CpcVideoFrame;

// Core 1 calls these as it records, if set: lineHook with the window line
// (0..CPCVIDEO_LINES-1) just recorded, at the start of that line, and
// frameHook when a frame is complete.
typedef void (*CpcVideoLineHook)(int line);
typedef void (*CpcVideoFrameHook)(void);
void cpcvideo_setHooks(CpcVideoLineHook lineHook, CpcVideoFrameHook frameHook);

// The frame being recorded. Lines not reached this frame keep the
// previous frame's contents.
const CpcVideoFrame *cpcvideo_frame(void);

// The raster's state (the CRTC's counters and the place in the picture)
// through io, which writes or reads size bytes at data; false if it failed.
// Between two frames. After reading, call cpcvideo_stateLoaded.
bool cpcvideo_state(bool (*io)(void *data, unsigned size));
void cpcvideo_stateLoaded(void);

// RAM address of byte i (0..2*width-1) of a recorded line.
static inline uint16_t cpcvideo_byteAddr(const CpcVideoLine *line, int i) {
  uint16_t ma = (uint16_t)(line->addr + (i >> 1));
  return (uint16_t)(((ma & 0x3000) << 2) | ((line->ra & 7) << 11) |
                    ((ma & 0x03FF) << 1) | (i & 1));
}

#ifdef __cplusplus
}
#endif

#endif  // CPCCRTC_H
