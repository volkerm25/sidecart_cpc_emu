/**
 * File: cpcroms.c
 * Description: The CPC's ROMs from the SD card, kept in flash (see
 * cpcroms.h).
 * License: GPL v3
 *
 * Flash layout (CPCROMS_FLASH, 52 KB): the OS (lower ROM) at 0, BASIC at
 * 16 KB, AMSDOS at 32 KB, then a descriptor sector. The descriptor is
 * written last, so ROMs whose write did not finish are never used.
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
extern uint8_t __cpcplug_flash_start[];

#define ROM_SIZE 0x4000u
#define OS_OFFSET 0x0000u
#define BASIC_OFFSET 0x4000u
#define AMSDOS_OFFSET 0x8000u
#define ROMS_SIZE (3 * ROM_SIZE)
#define AREA_SIZE (ROMS_SIZE + FLASH_SECTOR_SIZE)
#define DESCRIPTOR_MAGIC 0x31524350u  // "PCR1"

typedef struct {
  uint32_t magic;
  uint32_t hasAmsdos;  // 1 if AMSDOS is at AMSDOS_OFFSET
} Descriptor;

#define DESCRIPTOR ((const Descriptor *)(__cpcroms_flash_start + ROMS_SIZE))

static const char *const systemNames[] = {"cpc664.rom", "664.rom"};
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

static void writeFlash(const uint8_t *roms, const Descriptor *descriptor) {
  uint32_t offset = (uint32_t)(uintptr_t)__cpcroms_flash_start - XIP_BASE;
  uint8_t page[FLASH_PAGE_SIZE];
  memset(page, 0xFF, sizeof(page));
  memcpy(page, descriptor, sizeof(*descriptor));
  uint32_t irq = save_and_disable_interrupts();
  flash_range_erase(offset, AREA_SIZE);
  flash_range_program(offset, roms, ROMS_SIZE);
  flash_range_program(offset + ROMS_SIZE, page, sizeof(page));
  restore_interrupts(irq);
}

static void provide(CpcMachineRoms *roms, const Descriptor *descriptor) {
  const uint8_t *base = __cpcroms_flash_start;
  roms->os = base + OS_OFFSET;
#if defined(CPC_ROMS_IN_RAM) && (CPC_ROMS_IN_RAM != 0)
  memcpy(osInRam, base + OS_OFFSET, ROM_SIZE);
  roms->os = osInRam;
#endif
  roms->basic = base + BASIC_OFFSET;
  roms->amsdos = descriptor->hasAmsdos ? base + AMSDOS_OFFSET : NULL;
  snprintf(statusText, sizeof(statusText), "664%s",
           roms->amsdos != NULL ? ", AMSDOS" : "");
}

bool cpcroms_load(uint8_t *scratch, size_t scratchSize, CpcMachineRoms *roms) {
  if (scratchSize < ROMS_SIZE) {
    snprintf(statusText, sizeof(statusText), "no buffer");
    return false;
  }
  memset(scratch, 0xFF, ROMS_SIZE);
  Descriptor descriptor = {DESCRIPTOR_MAGIC, 0};
  FIL file;
  const char *name = NULL;
  uint32_t size = 0;
  if (!openFirst(systemNames, NAMES(systemNames), &file, &name, &size)) {
    // None on the card: the copy in flash, if there is one.
    if (!descriptorValid()) {
      snprintf(statusText, sizeof(statusText), "no cpc664.rom in /cpc/roms");
      return false;
    }
    provide(roms, DESCRIPTOR);
    return true;
  }
  bool ok = size == 2 * ROM_SIZE && readAll(&file, scratch, 2 * ROM_SIZE);
  f_close(&file);
  if (!ok) {
    snprintf(statusText, sizeof(statusText), "bad %.24s", name);
    return false;
  }
  if (openFirst(amsdosNames, NAMES(amsdosNames), &file, &name, &size)) {
    ok = size == ROM_SIZE && readAll(&file, scratch + AMSDOS_OFFSET, ROM_SIZE);
    f_close(&file);
    if (!ok) {
      snprintf(statusText, sizeof(statusText), "bad %.24s", name);
      return false;
    }
    descriptor.hasAmsdos = 1;
  }
  if (!descriptorValid() ||
      memcmp(DESCRIPTOR, &descriptor, sizeof(descriptor)) != 0 ||
      memcmp(__cpcroms_flash_start, scratch, ROMS_SIZE) != 0) {
    writeFlash(scratch, &descriptor);
    if (!descriptorValid() ||
        memcmp(__cpcroms_flash_start, scratch, ROMS_SIZE) != 0) {
      snprintf(statusText, sizeof(statusText), "flash write failed");
      return false;
    }
  }
  provide(roms, DESCRIPTOR);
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
