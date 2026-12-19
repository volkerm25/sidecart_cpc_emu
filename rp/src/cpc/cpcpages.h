/**
 * File: cpcpages.h
 * Description: Where the pages of the CPC's second 64 KB are kept that are
 * not in RAM: a file on the SD card (on the PC an array).
 * License: GPL v3
 *
 * Core 1 asks for a transfer and waits; core 0, which owns the card, does it
 * in cpcpages_poll, as with the disc's tracks (cpcdisk.h).
 */

#ifndef CPCPAGES_H
#define CPCPAGES_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CPCPAGES_COUNT 4
#define CPCPAGES_BYTES 16384u

// Write page (0..3) from data to the file, or read it from there. False if
// the card fails.
typedef bool (*CpcPageMove)(int page, void *data, bool write);

// Core 0, or core 1 on the PC: do it at once.
bool cpcpages_move(int page, void *data, bool write);

// Core 1: have core 0 do it, and wait.
bool cpcpages_request(int page, void *data, bool write);

// Core 0: serve core 1's request, if there is one. Call it wherever
// cpcdisk_poll is called.
void cpcpages_poll(void);

#ifdef __cplusplus
}
#endif

#endif  // CPCPAGES_H
