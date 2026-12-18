/**
 * File: cpcinput.c
 * Description: The ST's key and joystick state (see cpcinput.h).
 * License: GPL v3
 */

#include "cpcinput.h"

#include <stdbool.h>
#include <stdint.h>

#include "chandler.h"
#include "cpckeymap.h"
#include "cpcmachine.h"
#include "cpcwindow.h"
#include "pico/rand.h"
#include "tprotocol.h"

#define SCANCODE_F10 0x44

static uint16_t quitCount;
static uint8_t previousKeys[16];

static bool keyDown(const uint8_t *keys, unsigned scancode) {
  return (keys[scancode / 8] >> (scancode % 8)) & 1u;
}

static void requestQuit(void) {
  quitCount++;
  CPCWINDOW_WORDS(CPCWINDOW_QUIT_OFFSET)[0] = quitCount;
}

// From chandler_loop() in core 0's main loop.
static void commandCb(TransmissionProtocol *protocol, uint16_t *payloadPtr) {
  if (protocol->command_id != CPCINPUT_CMD) return;
  if (protocol->payload_size < 4 + 16) return;
  uint8_t keys[16];
  for (unsigned i = 0; i < 4; i++) {
    uint32_t value = TPROTO_GET_PAYLOAD_PARAM32(payloadPtr);
    payloadPtr += 2;
    keys[4 * i + 0] = (uint8_t)(value >> 24);
    keys[4 * i + 1] = (uint8_t)(value >> 16);
    keys[4 * i + 2] = (uint8_t)(value >> 8);
    keys[4 * i + 3] = (uint8_t)value;
  }
  uint8_t matrix[CPCKEYMAP_LINES];
  cpckeymap_apply(keys, matrix);
  cpcmachine_setKeys(matrix);
  if (keyDown(keys, SCANCODE_F10) && !keyDown(previousKeys, SCANCODE_F10)) {
    requestQuit();
  }
  for (unsigned i = 0; i < 16; i++) previousKeys[i] = keys[i];
}

void cpcinput_init(void) {
  CPCWINDOW_WORDS(CPCWINDOW_QUIT_OFFSET)[0] = quitCount;
  chandler_addCB(commandCb);
}

void cpcinput_publishBootId(void) {
  uint16_t id = (uint16_t)get_rand_32();
  if (id == 0) id = 1;
  CPCWINDOW_WORDS(CPCWINDOW_BOOT_ID_OFFSET)[0] = id;
}
