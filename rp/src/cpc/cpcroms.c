/**
 * File: cpcroms.c
 * Description: The CPC's ROMs from the SD card, kept in flash (see
 * cpcroms.h).
 * License: GPL v3
 *
 * Flash layout: OS (lower ROM) and BASIC of the 664, AMSDOS, then a
 * descriptor sector in CPCROMS_FLASH (52 KB); OS and BASIC of the 6128 in
 * CPCROMS_6128_FLASH (32 KB). The descriptor is erased before anything else
 * is written and written last, so ROMs whose write did not finish are never
 * used.
 */

#include "cpcroms.h"

#include <stdio.h>
#include <string.h>

#include "cpcplug.h"
#include "ff.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"

extern uint8_t __cpcroms_flash_start[];
extern uint8_t __cpcroms_6128_flash_start[];
extern uint8_t __cpcplug_flash_start[];

#define ROM_SIZE 0x4000u
#define SYSTEM_SIZE (2 * ROM_SIZE)  // OS and BASIC
#define SYSTEM_664 0u
#define SYSTEM_6128 1u
#define SYSTEMS 2u
#define AMSDOS_FLASH (__cpcroms_flash_start + SYSTEM_SIZE)
#define DESCRIPTOR_FLASH (AMSDOS_FLASH + ROM_SIZE)
#define DESCRIPTOR_MAGIC 0x32524350u  // "PCR2"

typedef struct {
  uint32_t magic;
  uint32_t hasSystem[SYSTEMS];  // 1 if it is in the flash
  uint32_t hasAmsdos;           // 1 if AMSDOS is
} Descriptor;

#define DESCRIPTOR ((const Descriptor *)DESCRIPTOR_FLASH)

static const uint8_t *const systemFlash[SYSTEMS] = {__cpcroms_flash_start,
                                                    __cpcroms_6128_flash_start};

#define SYSTEM_NAMES 2
static const char *const systemNames[SYSTEMS][SYSTEM_NAMES] = {
    {"cpc664.rom", "664.rom"}, {"cpc6128.rom", "6128.rom"}};
static const char *const amsdosNames[] = {"amsdos.rom", "amsdos_0.5.rom"};
#define NAMES(list) (sizeof(list) / sizeof(list[0]))

// Not initialised, to keep it out of .data; cpcroms_load sets it.
static char statusText[29];

#if defined(CPC_ROMS_IN_RAM) && (CPC_ROMS_IN_RAM != 0)
// The lower ROM (the firmware the CPC runs most of the time) in RAM.
static uint8_t osInRam[ROM_SIZE];
#endif

static bool descriptorValid(void) {
  return DESCRIPTOR->magic == DESCRIPTOR_MAGIC;
}

// Open the first of names that exists in CPCROMS_FOLDER. Its size in *size.
static bool openFirst(const char *const *names, size_t count, FIL *file,
                      const char **found, uint32_t *size) {
  for (size_t i = 0; i < count; i++) {
    char path[64];
    snprintf(path, sizeof(path), "%s/%s", CPCROMS_FOLDER, names[i]);
    if (f_open(file, path, FA_READ) == FR_OK) {
      *found = names[i];
      *size = (uint32_t)f_size(file);
      return true;
    }
  }
  return false;
}

static bool readAll(FIL *file, uint8_t *dest, uint32_t size) {
  UINT got = 0;
  return f_read(file, dest, size, &got) == FR_OK && got == size;
}

// Write size bytes of data (whole pages) to flash, erasing whole sectors.
static void writeFlash(const uint8_t *flash, const uint8_t *data,
                       uint32_t size) {
  uint32_t offset = (uint32_t)(uintptr_t)flash - XIP_BASE;
  uint32_t erase = (size + FLASH_SECTOR_SIZE - 1) & ~(FLASH_SECTOR_SIZE - 1);
  uint32_t irq = save_and_disable_interrupts();
  flash_range_erase(offset, erase);
  flash_range_program(offset, data, size);
  restore_interrupts(irq);
}

static bool writeDescriptor(const Descriptor *descriptor) {
  uint8_t page[FLASH_PAGE_SIZE];
  memset(page, 0xFF, sizeof(page));
  memcpy(page, descriptor, sizeof(*descriptor));
  writeFlash(DESCRIPTOR_FLASH, page, sizeof(page));
  return memcmp(DESCRIPTOR, descriptor, sizeof(*descriptor)) == 0;
}

typedef enum { ROM_MISSING, ROM_READY, ROM_FAILED } RomResult;

// Bring the first of names that is on the card to flash, through scratch, if
// it is not there yet. Says in statusText why it failed.
static RomResult bringRom(const char *const *names, size_t count,
                          const uint8_t *flash, uint32_t romSize,
                          uint8_t *scratch) {
  FIL file;
  const char *name = NULL;
  uint32_t size = 0;
  if (!openFirst(names, count, &file, &name, &size)) return ROM_MISSING;
  bool ok = size == romSize && readAll(&file, scratch, romSize);
  f_close(&file);
  if (!ok) {
    snprintf(statusText, sizeof(statusText), "bad %.24s", name);
    return ROM_FAILED;
  }
  if (memcmp(flash, scratch, romSize) == 0) return ROM_READY;
  if (descriptorValid()) {
    static const Descriptor none = {0};
    (void)writeDescriptor(&none);
  }
  writeFlash(flash, scratch, romSize);
  if (memcmp(flash, scratch, romSize) == 0) return ROM_READY;
  snprintf(statusText, sizeof(statusText), "flash write failed");
  return ROM_FAILED;
}

static void showFound(const Descriptor *descriptor) {
  snprintf(statusText, sizeof(statusText), "%s%s%s%s",
           descriptor->hasSystem[SYSTEM_6128] ? "6128" : "",
           descriptor->hasSystem[SYSTEM_6128] &&
                   descriptor->hasSystem[SYSTEM_664]
               ? ", "
               : "",
           descriptor->hasSystem[SYSTEM_664] ? "664" : "",
           descriptor->hasAmsdos ? ", AMSDOS" : "");
}

bool cpcroms_get(bool is6128, CpcMachineRoms *roms) {
  unsigned system = is6128 ? SYSTEM_6128 : SYSTEM_664;
  if (!descriptorValid() || !DESCRIPTOR->hasSystem[system]) return false;
  roms->is6128 = is6128;
  roms->os = systemFlash[system];
  roms->basic = roms->os + ROM_SIZE;
#if defined(CPC_ROMS_IN_RAM) && (CPC_ROMS_IN_RAM != 0)
  memcpy(osInRam, roms->os, ROM_SIZE);
  roms->os = osInRam;
#endif
  roms->amsdos = DESCRIPTOR->hasAmsdos ? AMSDOS_FLASH : NULL;
  return true;
}

bool cpcroms_load(uint8_t *scratch) {
  Descriptor descriptor = {DESCRIPTOR_MAGIC, {0, 0}, 0};
  for (unsigned system = 0; system < SYSTEMS; system++) {
    RomResult result = bringRom(systemNames[system], SYSTEM_NAMES,
                                systemFlash[system], SYSTEM_SIZE, scratch);
    if (result == ROM_FAILED) return false;
    descriptor.hasSystem[system] = result == ROM_READY ? 1 : 0;
  }
  if (!descriptor.hasSystem[SYSTEM_664] && !descriptor.hasSystem[SYSTEM_6128]) {
    // None on the card: the copy in flash, if there is one.
    if (!descriptorValid()) {
      snprintf(statusText, sizeof(statusText), "no cpc6128.rom or cpc664.rom");
      return false;
    }
    showFound(DESCRIPTOR);
    return true;
  }
  RomResult amsdos = bringRom(amsdosNames, NAMES(amsdosNames), AMSDOS_FLASH,
                              ROM_SIZE, scratch);
  if (amsdos == ROM_FAILED) return false;
  descriptor.hasAmsdos = amsdos == ROM_READY ? 1 : 0;
  if (memcmp(DESCRIPTOR, &descriptor, sizeof(descriptor)) != 0 &&
      !writeDescriptor(&descriptor)) {
    snprintf(statusText, sizeof(statusText), "flash write failed");
    return false;
  }
  showFound(DESCRIPTOR);
  return true;
}

// The ROM in the file at path into rom. NULL or why not.
static const char *readPlugRom(const char *path, uint8_t *rom) {
  FIL file;
  if (f_open(&file, path, FA_READ) != FR_OK) return "Cannot open the file.";
  uint32_t size = (uint32_t)f_size(&file);
  bool ok = size == CPCPLUG_ROM_SIZE ||
            (size == CPCPLUG_HEADER_SIZE + CPCPLUG_ROM_SIZE &&
             f_lseek(&file, CPCPLUG_HEADER_SIZE) == FR_OK);
  bool read = ok && readAll(&file, rom, CPCPLUG_ROM_SIZE);
  f_close(&file);
  if (!ok) return "Not an expansion ROM of 16 KB.";
  if (!read) return "Cannot read the file.";
  return cpcplug_prepare(rom) ? NULL : "Not an expansion ROM.";
}

const char *cpcroms_plug(const char *name, uint8_t *scratch, bool *scratchUsed,
                         const uint8_t *roms[CPCMACHINE_PLUG_ROMS],
                         int *count) {
  *scratchUsed = false;
  *count = 0;
  char path[192];
  int len = snprintf(path, sizeof(path), CPC_FOLDER "/%s", name);
  if (len < 6 || len >= (int)sizeof(path)) return "The file's name is too long.";
  char *digit = path + len - 5;  // of NAME_1.rom
  bool set = digit[-1] == '_' && *digit >= '1' &&
             *digit <= '0' + CPCMACHINE_PLUG_ROMS;
  if (set) {
    *digit = '1';
    set = f_stat(path, NULL) == FR_OK;
    if (!set) *digit = name[strlen(name) - 5];  // the chosen one alone
  }
  int found = 0;
  do {
    if (found > 0) {
      *digit = (char)('1' + found);
      if (f_stat(path, NULL) != FR_OK) break;
    }
    *scratchUsed = true;
    const char *error = readPlugRom(path, scratch + found * CPCPLUG_ROM_SIZE);
    if (error != NULL) return error;
    found++;
  } while (set && found < CPCMACHINE_PLUG_ROMS);

  for (uint32_t at = 0; at < found * CPCPLUG_ROM_SIZE;
       at += FLASH_SECTOR_SIZE) {
    const uint8_t *flash = __cpcplug_flash_start + at;
    if (memcmp(flash, scratch + at, FLASH_SECTOR_SIZE) == 0) continue;
    uint32_t offset = (uint32_t)(uintptr_t)flash - XIP_BASE;
    uint32_t irq = save_and_disable_interrupts();
    flash_range_erase(offset, FLASH_SECTOR_SIZE);
    flash_range_program(offset, scratch + at, FLASH_SECTOR_SIZE);
    restore_interrupts(irq);
    if (memcmp(flash, scratch + at, FLASH_SECTOR_SIZE) != 0) {
      return "Cannot write the flash.";
    }
  }
  for (int i = 0; i < found; i++) {
    roms[i] = __cpcplug_flash_start + i * CPCPLUG_ROM_SIZE;
  }
  *count = found;
  return NULL;
}

const char *cpcroms_status(void) { return statusText; }
