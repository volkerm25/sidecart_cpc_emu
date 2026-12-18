/**
 * File: cpchost.c
 * Description: Runs the CPC on core 1 (see cpchost.h): paces the core to
 * the CPC's frame rate, measures how long frames take, and hands the
 * picture's lines to core 0 (cpcscreen). No sound or input yet.
 * License: GPL v3
 */

#include "cpchost.h"

#include <string.h>

#include "cpccrtc.h"
#include "cpcmachine.h"
#include "cpcroms.h"
#include "cpcscreen.h"
#include "hardware/clocks.h"
#include "hardware/structs/systick.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"

static CpcMachineRoms roms;

// Written by core 1 only, read by core 0.
static volatile bool hostRunning = false;
static volatile uint32_t frameCount = 0;
static volatile uint32_t lastWindowUs = 0;
static volatile uint32_t busyWindowUs = 0;
static volatile uint32_t worstFrameUs = 0;
static volatile uint32_t crtcWindowUs = 0;

// Core 1's SysTick counts down from 2^24 - 1 at the system clock; the
// CRTC's share is summed in clock cycles over a window.
static uint32_t crtcCycles = 0;

// z80.cpp calls crtc_cycle(int) after every instruction; the link sends
// those calls here (--wrap in CMakeLists.txt) to time them.
void __real__Z10crtc_cyclei(int repeat);
void __not_in_flash_func(__wrap__Z10crtc_cyclei)(int repeat) {
  uint32_t start = systick_hw->cvr;
  __real__Z10crtc_cyclei(repeat);
  crtcCycles += (start - systick_hw->cvr) & 0xFFFFFFu;
}

// Measure the frame just emulated, then wait until its 19,968 us are up.
// A core that falls more than a frame behind starts afresh instead of
// racing to catch up.
static void endFrame(uint32_t frameStartUs, uint32_t *nextFrameUs,
                     uint32_t *windowStartUs, uint32_t *busyUs) {
  uint32_t now = time_us_32();
  uint32_t busy = now - frameStartUs;
  *busyUs += busy;
  uint32_t frames = frameCount + 1;
  frameCount = frames;
  // The first window includes the boot of the firmware; skip it.
  if (frames > CPCHOST_WINDOW_FRAMES && busy > worstFrameUs) {
    worstFrameUs = busy;
  }
  if ((frames % CPCHOST_WINDOW_FRAMES) == 0) {
    lastWindowUs = now - *windowStartUs;
    *windowStartUs = now;
    busyWindowUs = *busyUs;
    *busyUs = 0;
    crtcWindowUs = crtcCycles / (clock_get_hz(clk_sys) / 1000000u);
    crtcCycles = 0;
  }
  *nextFrameUs += CPCHOST_FRAME_US;
  if ((int32_t)(*nextFrameUs - now) < -(int32_t)CPCHOST_FRAME_US) {
    *nextFrameUs = now;
  }
  while ((int32_t)(*nextFrameUs - time_us_32()) > 0) {
    tight_loop_contents();
  }
}

static void core1Main(void) {
  systick_hw->rvr = 0xFFFFFFu;
  systick_hw->cvr = 0;
  systick_hw->csr = 0x5u;  // enabled, processor clock, no interrupt
  cpcmachine_init(&roms);
  uint32_t windowStartUs = time_us_32();
  uint32_t nextFrameUs = windowStartUs;
  uint32_t busyUs = 0;
  hostRunning = true;
  while (true) {
    uint32_t frameStartUs = time_us_32();
    cpcmachine_frame();
    endFrame(frameStartUs, &nextFrameUs, &windowStartUs, &busyUs);
  }
}

bool cpchost_start(void) {
  // Core 1 is not running yet: the CPC's RAM is free to read the ROMs
  // through.
  if (!cpcroms_load(cpcmachine_ram(), 65536, &roms)) return false;
  // No disc drives yet (cpcmachine.cpp): without AMSDOS nothing reaches the
  // FDC. The ROM stays in flash for later.
  roms.amsdos = NULL;
  cpcscreen_init();
  cpcvideo_setHooks(cpcscreen_postLine, cpcscreen_postFrameEnd);
  multicore_launch_core1(core1Main);
  cpcscreen_startConverter();
  return true;
}

void cpchost_stop(void) {
  cpcscreen_stopConverter();
  multicore_reset_core1();
  hostRunning = false;
}

void cpchost_getStats(CpcHostStats *stats) {
  stats->running = hostRunning;
#if defined(CPC_ROMS_IN_RAM) && (CPC_ROMS_IN_RAM != 0)
  stats->osInRam = true;
#else
  stats->osInRam = false;
#endif
  stats->frames = frameCount;
  stats->lastWindowUs = lastWindowUs;
  stats->busyWindowUs = busyWindowUs;
  stats->worstFrameUs = worstFrameUs;
  stats->crtcWindowUs = crtcWindowUs;
  cpcmachine_getRegs(&stats->regs);
  stats->mode = cpcmachine_screenMode();
}
