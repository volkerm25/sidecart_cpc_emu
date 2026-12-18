/**
 * File: cpckeymap.h
 * Description: Maps the ST's key and joystick state (the layout in
 * cpcinput.h) onto the CPC's keyboard matrix.
 * License: GPL v3
 *
 * Keys map by the character printed on a German ST keyboard, not by
 * position, and several at once (games hold keys together):
 *
 *   letters, digits, symbols   as printed; ST SHIFT+7 is the CPC's '/'
 *                              (no SHIFT), ST '+' the CPC's SHIFT+';'.
 *                              The CPC's SHIFT follows the key pressed
 *                              last, and the ST's SHIFT keys when no key
 *                              is held.
 *   U/O/A umlaut               @ [ ] (SHIFT: \ { })
 *   ~ key                      ^ (SHIFT: |)
 *   Esc, Undo                  ESC
 *   Tab, CapsLock, Return, Control, cursor keys   the CPC's keys
 *   Backspace                  DEL
 *   Delete, Clr/Home           CLR
 *   Insert, Alternate, Help    COPY
 *   keypad 0-9 . Enter         f0-f9, f. (the small dot), ENTER: the
 *                              CPC's keypad, laid out the same
 *   keypad - + * / ( )         the characters
 *   joystick, mouse buttons    CPC joystick 0 (fire: the first button,
 *                              bit 4 of line 9; JOY(0) gives 16)
 *
 * With CTRL held a key gives its unshifted CPC key, and SHIFT is the
 * ST's. Reset the CPC as on the real one: CTRL+SHIFT+ESC.
 *
 * Builds for the RP2040 and, unchanged, for the PC (tools/host).
 */

#ifndef CPCKEYMAP_H
#define CPCKEYMAP_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Lines of the CPC's keyboard matrix (line 9: joystick 0 and DEL).
#define CPCKEYMAP_LINES 10

// Map the ST's state, 16 bytes with one bit per scancode, onto the CPC's
// matrix: one byte per line, a bit cleared for a key that is down (as the
// CPC reads it). Keeps the key pressed last between calls.
//
// The CPC's firmware takes a new key with SHIFT as it was a scan earlier.
// When a new key needs the CPC's SHIFT released while the ST's is held
// (ST SHIFT+, for the CPC's ';'), the first matrix releases SHIFT and holds
// the key back, and the call returns true: call again with the same state
// once the CPC has scanned the keyboard (CPCKEYMAP_HOLD_MS later) for the
// matrix with the key.
#define CPCKEYMAP_HOLD_MS 40
bool cpckeymap_apply(const uint8_t stKeys[16],
                     uint8_t matrix[CPCKEYMAP_LINES]);

// Type c as on the CPC's own keyboard: matrix with its key (and SHIFT)
// down. ASCII letters (either case), digits, space, the CPC's symbols and
// '\r' (RETURN). False for a character the keyboard lacks.
bool cpckeymap_char(char c, uint8_t matrix[CPCKEYMAP_LINES]);

#ifdef __cplusplus
}
#endif

#endif  // CPCKEYMAP_H
