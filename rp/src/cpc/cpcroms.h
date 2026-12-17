/**
 * File: cpcroms.h
 * Description: The CPC's ROMs, copied from the SD card into a reserved
 * flash area (CPCROMS_FLASH in memmap_rp.ld). Amstrad's ROMs are not part
 * of this firmware.
 * License: GPL v3
 *
 * The files go into CPCROMS_FOLDER:
 *   cpc664.rom (32 KB: the OS, then BASIC 1.1)   required
 *   amsdos.rom (16 KB, the disc ROM)             optional
 * At every start they are compared with the copy in flash and written only
 * if they differ. Once in flash the CPC runs without them on the card.
 */

#ifndef CPCROMS_H
#define CPCROMS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "cpcmachine.h"

#define CPC_FOLDER "/cpc"
#define CPCROMS_FOLDER CPC_FOLDER "/roms"

#ifdef __cplusplus
extern "C" {
#endif

// Core 0, before the core starts: bring the ROMs from the SD card to flash
// if they differ. scratch (at least 48 KB) is RAM nobody else uses
// meanwhile. True if usable ROMs are in flash afterwards; then roms says
// what to map.
bool cpcroms_load(uint8_t *scratch, size_t scratchSize, CpcMachineRoms *roms);

// What cpcroms_load found, for the setup menu: "664, AMSDOS", or why there
// are no ROMs (at most 28 characters).
const char *cpcroms_status(void);

#ifdef __cplusplus
}
#endif

#endif  // CPCROMS_H
