/**
 * File: cpcsound.h
 * Description: The CPC's AY-3-8912 on the ST's YM2149: after every frame
 * the AY's registers, converted, go into the cartridge window
 * (CPCWINDOW_YM_OFFSET), from which the viewer writes them into the YM2149
 * at every VBL.
 * License: GPL v3
 *
 * The two chips are the same family; the AY in the CPC runs at 1 MHz, the
 * YM in the ST at 2 MHz, so tone, noise and envelope periods are doubled
 * (and held at the YM's limits: tone 4095, noise 31, envelope 65535).
 * Mixer, volumes and envelope shape carry over as they are.
 *
 * Window (16 bytes): YM registers 0..13, then a count of the CPC's writes
 * to register 13. Writing register 13 restarts the envelope, so the viewer
 * writes it only when the count has moved; it reads the count before the
 * register, and the RP writes the register before the count.
 *
 * Builds for the RP2040 and, unchanged, for the PC (tools/host).
 */

#ifndef CPCSOUND_H
#define CPCSOUND_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CPCSOUND_REGISTERS 14

// The YM2149 registers that sound as the AY registers ay do.
void cpcsound_convert(const uint8_t ay[CPCSOUND_REGISTERS],
                      uint8_t ym[CPCSOUND_REGISTERS]);

// Core 1, after each frame: publish the AY's state.
void cpcsound_frame(void);

// Core 0, while core 1 is paused: silence the YM2149 (the next frame
// publishes the AY's state again).
void cpcsound_silence(void);

#ifdef __cplusplus
}
#endif

#endif  // CPCSOUND_H
