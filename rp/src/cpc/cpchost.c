/**
 * File: cpchost.c
 * Description: Runs the CPC on core 1 (see cpchost.h): paces the core to
 * the CPC's frame rate, measures how long frames take, and hands the
 * picture's lines to core 0 (cpcscreen), pauses and resets the CPC for
 * the file menu, types what the menu asks for after a reset, and hands
 * the AY's registers to the ST (cpcsound).
 * License: GPL v3
 */

#include "cpchost.h"

#include <stdio.h>
#include <string.h>

#include "cpcautotype.h"
#include "cpccrtc.h"
#include "cpcdisk.h"
#include "cpcmachine.h"
#include "cpcroms.h"
#include "cpcscreen.h"
#include "cpcsound.h"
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

// Core 0 -> core 1, taken between two frames.
static volatile bool pauseRequested = false;
static volatile bool pausedNow = false;  // core 1's answer
static volatile bool resetRequested = false;
static char resetType[CPCAUTOTYPE_MAX + 1];  // typed after the reset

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
    if (pauseRequested) {
      pausedNow = true;
      while (pauseRequested) tight_loop_contents();
      pausedNow = false;
      nextFrameUs = time_us_32();
    }
    if (resetRequested) {
      __dmb();
      cpcmachine_reset();
      cpcautotype_start(resetType);
      resetRequested = false;
    }
    uint8_t matrix[CPCKEYMAP_LINES];
    if (cpcautotype_frame(matrix)) cpcmachine_setKeys(matrix);
    uint32_t frameStartUs = time_us_32();
    cpcmachine_frame();
    cpcsound_frame();
    endFrame(frameStartUs, &nextFrameUs, &windowStartUs, &busyUs);
  }
}

bool cpchost_start(void) {
  // Core 1 is not running yet: the CPC's RAM is free to read the ROMs
  // through.
  if (!cpcroms_load(cpcmachine_ram(), 65536, &roms)) return false;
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
  pauseRequested = false;
  pausedNow = false;
  resetRequested = false;
}

void cpchost_setPaused(bool paused) {
  pauseRequested = paused;
  if (!paused || !hostRunning) return;
  // Core 1 stops between two frames. It may be waiting for a track
  // meanwhile, which this serves.
  absolute_time_t until = make_timeout_time_ms(200);
  while (!pausedNow && absolute_time_diff_us(get_absolute_time(), until) > 0) {
    cpcdisk_poll();
  }
  // Let the converter take the lines core 1 posted before it stopped.
  while (multicore_fifo_rvalid()) tight_loop_contents();
  if (pausedNow) cpcsound_silence();
}

void cpchost_reset(const char *type) {
  snprintf(resetType, sizeof(resetType), "%s", type != NULL ? type : "");
  __dmb();
  resetRequested = true;
}

const uint8_t *cpchost_font(void) {
  return roms.os != NULL ? roms.os + 0x3800 : NULL;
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
