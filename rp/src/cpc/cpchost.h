/**
 * File: cpchost.h
 * Description: Runs the CPC (cpcmachine) on core 1 of the RP2040 and
 * reports how fast it runs.
 * License: GPL v3
 */

#ifndef CPCHOST_H
#define CPCHOST_H

#include <stdbool.h>
#include <stdint.h>

#include "cpcmachine.h"

#ifdef __cplusplus
extern "C" {
#endif

// Speed figures, measured on core 1 over windows of CPCHOST_WINDOW_FRAMES
// emulated frames. The core is paced to the CPC's frame rate; "busy" is
// the time it spends emulating, the rest it waits for the next frame.
#define CPCHOST_WINDOW_FRAMES 100
// A PAL CPC frame: 312 lines of 64 us.
#define CPCHOST_FRAME_US 19968

typedef struct {
  bool running;           // core 1 has been started
  bool osInRam;           // lower ROM copied to RAM (CPC_ROMS_IN_RAM)
  uint32_t frames;        // frames emulated since the start
  uint32_t lastWindowUs;  // duration of the last complete window
  uint32_t busyWindowUs;  // time spent emulating in the last window
  uint32_t worstFrameUs;  // longest a single frame took to emulate so far
  uint32_t crtcWindowUs;  // of busyWindowUs, the time in the CRTC
  CpcMachineRegs regs;    // the Z80 now (read while core 1 runs)
  uint8_t mode;           // screen mode
} CpcHostStats;

// Bring the ROMs from the SD card (cpcroms), cold-start the CPC and start
// emulating it on core 1. Call once. False, with nothing started, when
// there are no usable ROMs (cpcroms_status says why).
bool cpchost_start(void);

// Hold core 1 in reset. Call before anything that writes the flash or
// leaves this app: core 1 executes from flash (XIP), which a flash write
// takes away, and a jump to Booster does not reset core 1.
void cpchost_stop(void);

// Core 0: stop the CPC between two frames (true) or let it go on (false).
// Returns once core 1 has stopped; meanwhile it serves the disc drive.
void cpchost_setPaused(bool paused);

// Core 0: reset the CPC before its next frame, then type type on its
// keyboard ("" or NULL: nothing; see cpcautotype.h).
void cpchost_reset(const char *type);

// The CPC's character set (2 KB, 8 bytes per character), or NULL before
// the ROMs are there.
const uint8_t *cpchost_font(void);

// A copy of the current speed figures.
void cpchost_getStats(CpcHostStats *stats);

#ifdef __cplusplus
}
#endif

#endif  // CPCHOST_H
