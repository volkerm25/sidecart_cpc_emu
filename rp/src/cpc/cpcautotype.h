/**
 * File: cpcautotype.h
 * Description: Types a line on the CPC's keyboard after a reset (the
 * RUN" that starts a disc), one key per few frames.
 * License: GPL v3
 *
 * Builds for the RP2040 and, unchanged, for the PC (tools/host).
 */

#ifndef CPCAUTOTYPE_H
#define CPCAUTOTYPE_H

#include <stdbool.h>
#include <stdint.h>

#include "cpckeymap.h"

#ifdef __cplusplus
extern "C" {
#endif

// The longest line typed.
#define CPCAUTOTYPE_MAX 24

// Type text (as cpckeymap_char takes it; "" for nothing), starting once the
// CPC has had time to start up after its reset. The core that calls
// cpcautotype_frame, between frames.
void cpcautotype_start(const char *text);

// Before each frame: true when the typing sets the keyboard, then matrix
// is what the CPC is to read in this frame.
bool cpcautotype_frame(uint8_t matrix[CPCKEYMAP_LINES]);

#ifdef __cplusplus
}
#endif

#endif  // CPCAUTOTYPE_H
