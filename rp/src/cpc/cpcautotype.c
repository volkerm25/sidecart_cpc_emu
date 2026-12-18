/**
 * File: cpcautotype.c
 * Description: Typing after a reset (see cpcautotype.h).
 * License: GPL v3
 *
 * The CPC's firmware scans the keyboard 50 times a second and takes a key
 * once it has seen it down; a key held two frames and released for two is
 * taken once, repeated letters included.
 */

#include "cpcautotype.h"

#include <stdio.h>
#include <string.h>

// Frames from the reset until BASIC waits for input (the 664 with AMSDOS
// takes about 1.2 s), with room to spare.
#define START_FRAMES 100
#define DOWN_FRAMES 2
#define UP_FRAMES 2

static char text[CPCAUTOTYPE_MAX + 1];
static unsigned position;  // next character
static unsigned frames;    // since the reset
static bool active;

void cpcautotype_start(const char *line) {
  snprintf(text, sizeof(text), "%s", line);
  position = 0;
  frames = 0;
  active = text[0] != '\0';
}

bool cpcautotype_frame(uint8_t matrix[CPCKEYMAP_LINES]) {
  if (!active) return false;
  unsigned frame = frames++;
  if (frame < START_FRAMES) return false;
  unsigned step = (frame - START_FRAMES) % (DOWN_FRAMES + UP_FRAMES);
  if (step < DOWN_FRAMES) {
    (void)cpckeymap_char(text[position], matrix);
    return true;
  }
  memset(matrix, 0xFF, CPCKEYMAP_LINES);
  if (step == DOWN_FRAMES + UP_FRAMES - 1) {
    position++;
    if (text[position] == '\0') active = false;
  }
  return true;
}
