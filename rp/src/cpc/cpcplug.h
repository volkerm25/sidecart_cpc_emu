/**
 * File: cpcplug.h
 * Description: What there is to know about an expansion ROM for the CPC
 * before it is plugged in: whether it is one, and how its program starts.
 * License: GPL v3
 *
 * Builds for the RP2040 and, unchanged, for the PC (tools/host).
 */

#ifndef CPCPLUG_H
#define CPCPLUG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CPCPLUG_ROM_SIZE 16384u
// An AMSDOS file header, which many ROM files have in front.
#define CPCPLUG_HEADER_SIZE 128u

// Whether these 16 KB can be an expansion ROM. If so, repair a known fault
// of the ROMs that ROM-GEN makes of games, which keeps them from running on
// a 664 (see cpcplug.c).
bool cpcplug_prepare(uint8_t *rom);

// The line that starts the program in count expansion ROMs, |NAME and
// RETURN, if together they have exactly one command that can be typed.
bool cpcplug_command(const uint8_t *const roms[], int count, char *line,
                     size_t size);

#ifdef __cplusplus
}
#endif

#endif  // CPCPLUG_H
