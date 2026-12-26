/**
 * File: cpccorestubs.cpp
 * Description: Stands in for two files of the core that a CPC 664 on the ST
 * does not need, to save the 7 KB of RAM their tables take: psg.cpp (only
 * the AY's registers are used; the ST's YM2149 makes the sound) and asic.cpp
 * (the CPC Plus's custom chip).
 * License: GPL v3
 *
 * It does not include asic.h, whose declaration of asic is 4 KB large.
 */

#include "cap32.h"

extern t_PSG PSG;

// ---------------------------------------------------------------------------
// psg.cpp: the registers, with the bits the chip has
// ---------------------------------------------------------------------------

void SetAYRegister(int num, byte value) {
  static const byte bits[14] = {0xFF, 0x0F, 0xFF, 0x0F, 0xFF, 0x0F, 0x1F,
                                0x3F, 0x1F, 0x1F, 0x1F, 0xFF, 0xFF, 0x0F};
  if (num < 0 || num > 13) return;
  PSG.RegisterAY.Index[num] = value & bits[num];
  // Writing the shape starts the envelope again, also with the same value.
  if (num == 13) PSG.FirstPeriod = true;
}

void InitAY() {}
void ResetAYChipEmulation() {}
void Synthesizer_Stereo16() {}  // z80.cpp calls it if CPC.snd_enabled

// ---------------------------------------------------------------------------
// asic.cpp: the core calls these, and reads asic, only if CPC.model > 2
// ---------------------------------------------------------------------------

byte asic;
byte *pbRegisterPage = nullptr;

void asic_reset() {}
void asic_poke_lock_sequence(byte) {}
bool asic_register_page_write(word, byte) { return true; }
void asic_ga_palette_write(int, byte) {}
