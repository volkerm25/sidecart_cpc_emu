/**
 * File: refglue.cpp
 * Description: For cpctest_ref only: hands the lines that Caprice32's own
 * CRTC (frank-cpc's crtc.cpp) renders to cpctest, as the reference for the
 * firmware's line-based CRTC (rp/src/cpc/cpccrtc.cpp).
 * License: GPL v3
 */

#include "cpccrtc.h"
#include <cstdint>

#include "cap32.h"
#include "crtc.h"

extern t_CPC CPC;
extern int crtc_active_display_offset;

dword dwXScale = 1;

static byte scanlineBuf[CPC_SCR_WIDTH] __attribute__((aligned(4)));
static void (*lineHook)(int, const uint8_t *) = nullptr;

// 200 lines from crtc_fb_y_start (Caprice32's picture without most of its
// border).
void scanline_complete(int scrln) {
  int line = scrln - crtc_fb_y_start;
  if ((unsigned)line >= 200 || lineHook == nullptr) return;
  lineHook(line, scanlineBuf + crtc_active_display_offset);
}

// After cpcmachine_init: one line buffer, reused for every line.
void refglue_init(void (*hook)(int, const uint8_t *)) {
  lineHook = hook;
  CPC.scr_bps = CPC_SCR_WIDTH;
  CPC.scr_line_offs = 0;
  CPC.scr_base = scanlineBuf;
  CPC.scr_pos = scanlineBuf;
  CPC.dwYScale = 1;
  crtc_fb_y_start = 21;
}

// cpctest_ref does not save states (CPCTEST_STATE is for cpctest).
bool cpcvideo_state(bool (*)(void *, unsigned)) { return false; }
void cpcvideo_stateLoaded(void) {}
