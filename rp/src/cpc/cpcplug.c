/**
 * File: cpcplug.c
 * Description: Expansion ROMs (see cpcplug.h).
 * License: GPL v3
 *
 * A ROM starts with its type (0 foreground, 1 background, 2 the rest of a
 * foreground one), mark, version and modification, then the address of its
 * name table and a jump for each name. The last character of a name has bit
 * 7 set, a 0 ends the table. The first name is the ROM's own, the others
 * are its commands.
 */

#include "cpcplug.h"

#include <stdio.h>
#include <string.h>

#include "cpckeymap.h"

#define ROM_START 0xC000u

// ROM-GEN's ROMs unpack a game and, if it starts as a BASIC program, jump
// into the BASIC ROM where it runs a program. Which address that is they
// tell from the firmware's byte at &0006, and for a 664 (&7B) they have
// &DD65, where it is &DE65:
//   LD DE,&DD65 : CP &7B : RET Z
static const uint8_t wrongEntry[] = {0x11, 0x65, 0xDD, 0xFE, 0x7B, 0xC8};

bool cpcplug_prepare(uint8_t *rom) {
  unsigned table = rom[4] | ((unsigned)rom[5] << 8);
  if (rom[0] > 2 || table < ROM_START) return false;
  // Where the last byte is the sum of the others, these ROMs check it.
  uint8_t sum = 0;
  for (unsigned i = 0; i < CPCPLUG_ROM_SIZE - 1; i++) sum += rom[i];
  if (sum != rom[CPCPLUG_ROM_SIZE - 1]) return true;
  for (unsigned i = 0; i < CPCPLUG_ROM_SIZE - sizeof(wrongEntry); i++) {
    if (memcmp(rom + i, wrongEntry, sizeof(wrongEntry)) == 0) {
      rom[i + 2] = 0xDE;
      rom[CPCPLUG_ROM_SIZE - 1]++;
      break;
    }
  }
  return true;
}

bool cpcplug_command(const uint8_t *const roms[], int count, char *line,
                     size_t size) {
  int commands = 0;
  for (int r = 0; r < count; r++) {
    const uint8_t *rom = roms[r];
    unsigned at = (rom[4] | ((unsigned)rom[5] << 8)) - ROM_START;
    for (int n = 0; at < CPCPLUG_ROM_SIZE && rom[at] != 0; n++) {
      char name[17];  // the firmware takes up to 16 characters
      unsigned len = 0;
      bool typable = true;
      bool last = false;
      while (!last && at < CPCPLUG_ROM_SIZE) {
        char c = (char)(rom[at] & 0x7F);
        last = (rom[at++] & 0x80) != 0;
        uint8_t matrix[CPCKEYMAP_LINES];
        if (c == ' ' || !cpckeymap_char(c, matrix)) typable = false;
        if (len < sizeof(name) - 1) name[len++] = c;
      }
      name[len] = '\0';
      if (n == 0 || !last || !typable) continue;
      commands++;
      snprintf(line, size, "|%s\r", name);
    }
  }
  return commands == 1;
}
