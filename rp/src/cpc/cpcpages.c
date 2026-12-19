/**
 * File: cpcpages.c
 * Description: The pages of the CPC's second 64 KB that are not in RAM (see
 * cpcpages.h).
 * License: GPL v3
 *
 * The file is opened for each transfer: kept open it would cost 600 bytes
 * of RAM, and a transfer of 16 KB takes much longer than finding it.
 */

#include "cpcpages.h"

#include <stdint.h>
#include <string.h>

#ifdef CPC_HOST_TEST

static uint8_t store[CPCPAGES_COUNT][CPCPAGES_BYTES];

bool cpcpages_move(int page, void *data, bool write) {
  if (write) {
    memcpy(store[page], data, CPCPAGES_BYTES);
  } else {
    memcpy(data, store[page], CPCPAGES_BYTES);
  }
  return true;
}

bool cpcpages_request(int page, void *data, bool write) {
  return cpcpages_move(page, data, write);
}

#else

#include "cpcroms.h"
#include "ff.h"
#include "hardware/sync.h"
#include "pico/platform.h"

#define PAGES_FILE CPC_FOLDER "/extra.ram"

// Core 1 -> core 0: 1 when core 1 asks, 2 when core 0 is done.
static volatile int requestState;
static int requestPage;
static void *requestData;
static bool requestWrite;
static bool requestOk;  // core 0's answer

bool cpcpages_move(int page, void *data, bool write) {
  FIL file;
  BYTE mode = write ? FA_WRITE | FA_OPEN_ALWAYS : FA_READ;
  if (f_open(&file, PAGES_FILE, mode) != FR_OK) return false;
  UINT done = 0;
  bool ok = f_lseek(&file, (FSIZE_t)page * CPCPAGES_BYTES) == FR_OK &&
            (write ? f_write(&file, data, CPCPAGES_BYTES, &done)
                   : f_read(&file, data, CPCPAGES_BYTES, &done)) == FR_OK &&
            done == CPCPAGES_BYTES;
  return f_close(&file) == FR_OK && ok;
}

bool cpcpages_request(int page, void *data, bool write) {
  requestPage = page;
  requestData = data;
  requestWrite = write;
  __dmb();
  requestState = 1;
  while (requestState != 2) tight_loop_contents();
  __dmb();
  requestState = 0;
  return requestOk;
}

void cpcpages_poll(void) {
  if (requestState != 1) return;
  __dmb();
  requestOk = cpcpages_move(requestPage, requestData, requestWrite);
  __dmb();
  requestState = 2;
}

#endif  // CPC_HOST_TEST
