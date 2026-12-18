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
#include "pico/time.h"
#include "tprotocol.h"

// Key presses waiting for the menu; one slot stays free.
#define KEY_QUEUE_SIZE 16
#define ST_SCANCODES 0x73  // $73-$7F carry the joysticks

static uint16_t quitCount;
static uint8_t previousKeys[16];
static uint8_t keyQueue[KEY_QUEUE_SIZE];
static unsigned keyQueueHead;
static unsigned keyQueueTail;
static bool menuMode;
// A key cpckeymap held back: the state to map again at holdUntil.
static bool holding;
static uint8_t heldKeys[16];
static absolute_time_t holdUntil;

static void mapKeys(const uint8_t *keys) {
  uint8_t matrix[CPCKEYMAP_LINES];
  holding = cpckeymap_apply(keys, matrix);
  if (holding) {
    for (unsigned i = 0; i < 16; i++) heldKeys[i] = keys[i];
    holdUntil = make_timeout_time_ms(CPCKEYMAP_HOLD_MS);
  }
  cpcmachine_setKeys(matrix);
}

static bool keyDown(const uint8_t *keys, unsigned scancode) {
  return (keys[scancode / 8] >> (scancode % 8)) & 1u;
}

void cpcinput_requestQuit(void) {
  quitCount++;
  CPCWINDOW_WORDS(CPCWINDOW_QUIT_OFFSET)[0] = quitCount;
}

static void queueKeyPresses(const uint8_t *keys) {
  for (unsigned scancode = 1; scancode < ST_SCANCODES; scancode++) {
    if (!keyDown(keys, scancode) || keyDown(previousKeys, scancode)) continue;
    unsigned next = (keyQueueHead + 1u) % KEY_QUEUE_SIZE;
    if (next == keyQueueTail) break;  // full: drop
    keyQueue[keyQueueHead] = (uint8_t)scancode;
    keyQueueHead = next;
  }
}

bool cpcinput_nextKey(uint8_t *scancode) {
  if (keyQueueTail == keyQueueHead) return false;
  *scancode = keyQueue[keyQueueTail];
  keyQueueTail = (keyQueueTail + 1u) % KEY_QUEUE_SIZE;
  return true;
}

void cpcinput_setMenuMode(bool on) {
  menuMode = on;
  uint8_t matrix[CPCKEYMAP_LINES];
  if (on) {
    for (unsigned i = 0; i < CPCKEYMAP_LINES; i++) matrix[i] = 0xFF;
  } else {
    // Keys still held from the menu (RETURN) reach the CPC only once
    // pressed again.
    uint8_t none[16] = {0};
    (void)cpckeymap_apply(none, matrix);
  }
  holding = false;
  cpcmachine_setKeys(matrix);
}

void cpcinput_poll(void) {
  if (holding && !menuMode &&
      absolute_time_diff_us(get_absolute_time(), holdUntil) <= 0) {
    mapKeys(heldKeys);
  }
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
  queueKeyPresses(keys);
  if (!menuMode) mapKeys(keys);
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
