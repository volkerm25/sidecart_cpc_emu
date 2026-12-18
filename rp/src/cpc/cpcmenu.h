/**
 * File: cpcmenu.h
 * Description: The file menu over the CPC picture on the ST: F10 opens it,
 * the CPC pauses, and a DSK or EDSK disc image from the SD card folder
 * CPC_FOLDER goes into drive A.
 * License: GPL v3
 *
 * Keys: cursor up/down choose, left/right turn pages, RETURN puts the disc
 * in, resets the CPC and starts the disc (RUN" with the program its
 * directory suggests, or |CPM), SPACE puts it in without a reset (the next
 * disc of a game), E empties the drive, R resets the CPC, Q returns the ST
 * to the desktop, F10 or Esc closes the menu.
 */

#ifndef CPCMENU_H
#define CPCMENU_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Core 0: handle the queued key presses (F10 opens the menu). Call from
// the main loop.
void cpcmenu_poll(void);

// Whether the menu is open.
bool cpcmenu_isOpen(void);

#ifdef __cplusplus
}
#endif

#endif  // CPCMENU_H
