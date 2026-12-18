/**
 * File: cpcmenu.c
 * Description: The file menu over the CPC picture (see cpcmenu.h).
 * License: GPL v3
 *
 * The list shows the files in CPC_FOLDER that end in .dsk, sorted by name
 * (case ignored), a page at a time. The names are read when the menu
 * opens, into one heap block that is freed when it closes.
 */

#include "cpcmenu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "cpcautotype.h"
#include "cpcdisk.h"
#include "cpchost.h"
#include "cpcinput.h"
#include "cpcroms.h"
#include "cpcscreen.h"
#include "ff.h"

#define ROWS 25
#define COLS 40
#define LIST_FIRST_ROW 3
#define LIST_ROWS 18

#define SC_ESC 0x01
#define SC_E 0x12
#define SC_R 0x13
#define SC_Q 0x10
#define SC_RETURN 0x1C
#define SC_SPACE 0x39
#define SC_F10 0x44
#define SC_UP 0x48
#define SC_LEFT 0x4B
#define SC_RIGHT 0x4D
#define SC_DOWN 0x50
#define SC_ENTER 0x72

static bool menuOpen;
static int fileCount;  // matching files in the folder
static int pageStart;  // index of the first file on the page
static int selected;   // index of the chosen file
// The sorted names: fileCount pointers into one heap block (NULL while the
// menu is closed).
static char **names;
static char message[COLS + 1];

static bool isDisc(const char *name) {
  size_t n = strlen(name);
  return n >= 4 && strcasecmp(name + n - 4, ".dsk") == 0;
}

static void freeNames(void) {
  free(names);  // the pointers and the names are one block
  names = NULL;
  fileCount = 0;
}

static int compareNames(const void *a, const void *b) {
  return strcasecmp(*(char *const *)a, *(char *const *)b);
}

// One pass over the folder: count the matching files and the bytes of their
// names, or (into != NULL) copy up to count of them there.
static void scanFolder(int *count, size_t *bytes, char **into) {
  DIR dir;
  FILINFO info;
  int found = 0;
  size_t used = 0;
  char *text = into ? (char *)(into + *count) : NULL;
  if (f_opendir(&dir, CPC_FOLDER) == FR_OK) {
    while (f_readdir(&dir, &info) == FR_OK && info.fname[0] != '\0') {
      if ((info.fattrib & (AM_DIR | AM_HID | AM_SYS)) || !isDisc(info.fname)) {
        continue;
      }
      size_t len = strlen(info.fname) + 1;
      if (into != NULL) {
        if (found >= *count || used + len > *bytes) break;  // card changed
        into[found] = text + used;
        memcpy(text + used, info.fname, len);
      }
      found++;
      used += len;
    }
    f_closedir(&dir);
  }
  *count = found;
  *bytes = used;
}

// Read and sort the names. False when they do not fit in the heap.
static bool loadNames(void) {
  freeNames();
  int count = 0;
  size_t bytes = 0;
  scanFolder(&count, &bytes, NULL);
  if (count == 0) return true;
  char **block = malloc((size_t)count * sizeof(char *) + bytes);
  if (block == NULL) return false;
  scanFolder(&count, &bytes, block);
  qsort(block, (size_t)count, sizeof(char *), compareNames);
  names = block;
  fileCount = count;
  return true;
}

static void render(void) {
  static char text[ROWS][COLS + 1];
  const char *rows[ROWS];
  memset(text, 0, sizeof(text));
  const char *disc = cpcdisk_name();
  snprintf(text[0], COLS + 1, "Amstrad CPC 664 - discs in " CPC_FOLDER);
  snprintf(text[1], COLS + 1, "Drive A: %.31s", disc ? disc : "empty");
  if (fileCount == 0) {
    snprintf(text[LIST_FIRST_ROW], COLS + 1,
             " No .dsk files in " CPC_FOLDER);
  }
  for (int i = 0; i < LIST_ROWS && pageStart + i < fileCount; i++) {
    snprintf(text[LIST_FIRST_ROW + i], COLS + 1, " %.38s",
             names[pageStart + i]);
  }
  if (fileCount > LIST_ROWS) {
    snprintf(text[21], COLS + 1, " Page %d/%d  (cursor left/right)",
             pageStart / LIST_ROWS + 1,
             (fileCount + LIST_ROWS - 1) / LIST_ROWS);
  }
  snprintf(text[22], COLS + 1, "%s", message);
  snprintf(text[23], COLS + 1, "RETURN run  SPACE insert  F10/Esc back");
  snprintf(text[24], COLS + 1, "E eject  R reset  Q quit to the desktop");
  for (int i = 0; i < ROWS; i++) rows[i] = text[i];
  int invertRow =
      (fileCount > 0) ? LIST_FIRST_ROW + (selected - pageStart) : -1;
  cpcscreen_showText(cpchost_font(), rows, ROWS, invertRow);
}

static void openMenu(void) {
  cpchost_setPaused(true);
  cpcinput_setMenuMode(true);
  menuOpen = true;
  message[0] = '\0';
  if (!loadNames()) {
    snprintf(message, sizeof(message), "Too many files to list.");
  }
  if (selected >= fileCount) selected = 0;
  pageStart = selected - selected % LIST_ROWS;
  render();
}

static void closeMenu(void) {
  menuOpen = false;
  freeNames();
  cpcinput_setMenuMode(false);
  cpchost_setPaused(false);
}

static void choose(int index) {
  if (fileCount == 0) return;
  if (index < 0) index = 0;
  if (index >= fileCount) index = fileCount - 1;
  selected = index;
  pageStart = selected - selected % LIST_ROWS;
}

// Put the chosen disc into drive A; with run, reset the CPC and start it.
static void insertSelected(bool run) {
  if (fileCount == 0) return;
  char path[sizeof(CPC_FOLDER) + FF_MAX_LFN + 1];
  snprintf(path, sizeof(path), CPC_FOLDER "/%s", names[selected]);
  const char *error = cpcdisk_insert(path);
  if (error != NULL) {
    snprintf(message, sizeof(message), "%.40s", error);
    return;
  }
  if (run) {
    char line[CPCAUTOTYPE_MAX + 1];
    if (!cpcdisk_autorun(line, sizeof(line))) line[0] = '\0';
    cpchost_reset(line);
  }
  closeMenu();
}

static void handleKey(uint8_t scancode) {
  if (!menuOpen) {
    if (scancode != SC_F10) return;
    if (cpchost_font() == NULL) {
      cpcinput_requestQuit();  // no CPC to show a menu over
    } else {
      openMenu();
    }
    return;
  }
  message[0] = '\0';
  switch (scancode) {
    case SC_UP:
      choose(selected - 1);
      break;
    case SC_DOWN:
      choose(selected + 1);
      break;
    case SC_LEFT:
      choose(selected - LIST_ROWS);
      break;
    case SC_RIGHT:
      choose(selected + LIST_ROWS);
      break;
    case SC_RETURN:
    case SC_ENTER:
      insertSelected(true);
      if (!menuOpen) return;
      break;
    case SC_SPACE:
      insertSelected(false);
      if (!menuOpen) return;
      break;
    case SC_E:
      cpcdisk_eject();
      snprintf(message, sizeof(message), "Drive A is empty.");
      break;
    case SC_R:
      cpchost_reset(NULL);
      closeMenu();
      return;
    case SC_Q:
      cpcinput_requestQuit();
      closeMenu();
      return;
    case SC_F10:
    case SC_ESC:
      closeMenu();
      return;
    default:
      return;
  }
  render();
}

void cpcmenu_poll(void) {
  uint8_t scancode;
  while (cpcinput_nextKey(&scancode)) handleKey(scancode);
}

bool cpcmenu_isOpen(void) { return menuOpen; }
