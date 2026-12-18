/**
 * File: cpcsound.c
 * Description: The AY's registers for the ST's YM2149 (see cpcsound.h).
 * License: GPL v3
 */

#include "cpcsound.h"

#include <stdbool.h>

#include "cpcmachine.h"
#include "cpcwindow.h"

#define REG_MIXER 7
#define REG_AMPLITUDE_A 8
#define REG_ENVELOPE_SHAPE 13

static uint8_t ym[CPCSOUND_REGISTERS];  // as last published
static uint8_t envelopeWrites;

static uint32_t doubled(uint32_t period, uint32_t limit) {
  if (period == 0) period = 1;  // the chips treat 0 as 1
  period *= 2;
  return period > limit ? limit : period;
}

void cpcsound_convert(const uint8_t ay[CPCSOUND_REGISTERS],
                      uint8_t out[CPCSOUND_REGISTERS]) {
  for (int c = 0; c < 3; c++) {
    uint32_t tone = doubled(ay[2 * c] | ((ay[2 * c + 1] & 0x0Fu) << 8), 4095);
    out[2 * c] = (uint8_t)tone;
    out[2 * c + 1] = (uint8_t)(tone >> 8);
  }
  out[6] = (uint8_t)doubled(ay[6] & 0x1Fu, 31);
  out[REG_MIXER] = ay[REG_MIXER] & 0x3Fu;
  for (int c = 0; c < 3; c++) {
    out[REG_AMPLITUDE_A + c] = ay[REG_AMPLITUDE_A + c] & 0x1Fu;
  }
  uint32_t envelope = doubled(ay[11] | (ay[12] << 8), 65535);
  out[11] = (uint8_t)envelope;
  out[12] = (uint8_t)(envelope >> 8);
  out[REG_ENVELOPE_SHAPE] = ay[REG_ENVELOPE_SHAPE] & 0x0Fu;
}

// Window bytes: byte 2k is the high byte of word k, as the ST reads it.
static void publish(int firstWord, int words) {
  volatile uint16_t *window = CPCWINDOW_WORDS(CPCWINDOW_YM_OFFSET);
  for (int w = firstWord; w < firstWord + words; w++) {
    window[w] = (uint16_t)((ym[2 * w] << 8) | ym[2 * w + 1]);
  }
}

void cpcsound_frame(void) {
  uint8_t ay[CPCSOUND_REGISTERS];
  bool shapeWritten = cpcmachine_getAy(ay);
  cpcsound_convert(ay, ym);
  publish(0, CPCSOUND_REGISTERS / 2);
  if (shapeWritten) {
    envelopeWrites++;
    CPCWINDOW_WORDS(CPCWINDOW_YM_OFFSET)[CPCSOUND_REGISTERS / 2] =
        (uint16_t)(envelopeWrites << 8);
  }
}

void cpcsound_silence(void) {
  ym[REG_MIXER] = 0x3F;
  for (int c = 0; c < 3; c++) ym[REG_AMPLITUDE_A + c] = 0;
  publish(3, 3);  // registers 6..11
}
