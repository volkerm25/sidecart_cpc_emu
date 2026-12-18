/**
 * File: cpckeymap.c
 * Description: The ST's keys on the CPC's keyboard matrix (see
 * cpckeymap.h).
 * License: GPL v3
 */

#include "cpckeymap.h"

#include <stdbool.h>
#include <string.h>

// A CPC key: its line and bit in the matrix, as line * 8 + bit + 1 (0 is
// no key), and in bit 7 whether the CPC's SHIFT goes with it.
#define K(line, bit) ((line) * 8 + (bit) + 1)
#define SHIFTED 0x80
#define N(key) (key)
#define S(key) ((key) | SHIFTED)

#define CPC_UP K(0, 0)
#define CPC_RIGHT K(0, 1)
#define CPC_DOWN K(0, 2)
#define CPC_F9 K(0, 3)
#define CPC_F6 K(0, 4)
#define CPC_F3 K(0, 5)
#define CPC_ENTER K(0, 6)
#define CPC_FDOT K(0, 7)
#define CPC_LEFT K(1, 0)
#define CPC_COPY K(1, 1)
#define CPC_F7 K(1, 2)
#define CPC_F8 K(1, 3)
#define CPC_F5 K(1, 4)
#define CPC_F1 K(1, 5)
#define CPC_F2 K(1, 6)
#define CPC_F0 K(1, 7)
#define CPC_CLR K(2, 0)
#define CPC_LBRACKET K(2, 1)
#define CPC_RETURN K(2, 2)
#define CPC_RBRACKET K(2, 3)
#define CPC_F4 K(2, 4)
#define CPC_SHIFT K(2, 5)
#define CPC_BACKSLASH K(2, 6)
#define CPC_CONTROL K(2, 7)
#define CPC_CARET K(3, 0)
#define CPC_MINUS K(3, 1)
#define CPC_AT K(3, 2)
#define CPC_P K(3, 3)
#define CPC_SEMICOLON K(3, 4)
#define CPC_COLON K(3, 5)
#define CPC_SLASH K(3, 6)
#define CPC_DOT K(3, 7)
#define CPC_0 K(4, 0)
#define CPC_9 K(4, 1)
#define CPC_O K(4, 2)
#define CPC_I K(4, 3)
#define CPC_L K(4, 4)
#define CPC_K K(4, 5)
#define CPC_M K(4, 6)
#define CPC_COMMA K(4, 7)
#define CPC_8 K(5, 0)
#define CPC_7 K(5, 1)
#define CPC_U K(5, 2)
#define CPC_Y K(5, 3)
#define CPC_H K(5, 4)
#define CPC_J K(5, 5)
#define CPC_N K(5, 6)
#define CPC_SPACE K(5, 7)
#define CPC_6 K(6, 0)
#define CPC_5 K(6, 1)
#define CPC_R K(6, 2)
#define CPC_T K(6, 3)
#define CPC_G K(6, 4)
#define CPC_F K(6, 5)
#define CPC_B K(6, 6)
#define CPC_V K(6, 7)
#define CPC_4 K(7, 0)
#define CPC_3 K(7, 1)
#define CPC_E K(7, 2)
#define CPC_W K(7, 3)
#define CPC_S K(7, 4)
#define CPC_D K(7, 5)
#define CPC_C K(7, 6)
#define CPC_X K(7, 7)
#define CPC_1 K(8, 0)
#define CPC_2 K(8, 1)
#define CPC_ESC K(8, 2)
#define CPC_Q K(8, 3)
#define CPC_TAB K(8, 4)
#define CPC_A K(8, 5)
#define CPC_CAPS K(8, 6)
#define CPC_Z K(8, 7)
#define CPC_DEL K(9, 7)

// Line 9: joystick 0.
#define JOY_LINE 9
// The fire button games read: bit 4, wired to pin 6 of the CPC's joystick
// port, where a one-button joystick has its fire. Bit 5 (pin 7) is the
// second button, which few games read.
#define JOY_FIRE1 0x10

#define ST_CTRL 0x1D
#define ST_LSHIFT 0x2A
#define ST_RSHIFT 0x36
#define ST_SCANCODES 0x73  // $73-$7F carry the joysticks

typedef struct {
  uint8_t plain;    // without the ST's SHIFT
  uint8_t shifted;  // with it
} KeyMap;

// The same CPC key, with the ST's SHIFT passed on.
#define KEYS(key) {N(key), S(key)}
#define KEY(plain, shifted) {plain, shifted}

// ST scancode -> CPC key. German ST keyboard.
static const KeyMap stToCpc[ST_SCANCODES] = {
    [0x01] = KEYS(CPC_ESC),
    [0x02] = KEYS(CPC_1),                             // 1 !
    [0x03] = KEYS(CPC_2),                             // 2 "
    [0x04] = KEYS(CPC_3),                             // 3, section sign: #
    [0x05] = KEYS(CPC_4),                             // 4 $
    [0x06] = KEYS(CPC_5),                             // 5 %
    [0x07] = KEYS(CPC_6),                             // 6 &
    [0x08] = KEY(N(CPC_7), N(CPC_SLASH)),             // 7 /
    [0x09] = KEYS(CPC_8),                             // 8 (
    [0x0A] = KEYS(CPC_9),                             // 9 )
    [0x0B] = KEY(N(CPC_0), S(CPC_MINUS)),             // 0 =
    [0x0C] = KEY(S(CPC_SLASH), S(CPC_SLASH)),         // sharp s: ?
    [0x0D] = KEY(S(CPC_7), S(CPC_BACKSLASH)),         // accents: ' `
    [0x0E] = KEYS(CPC_DEL),                           // Backspace
    [0x0F] = KEYS(CPC_TAB),
    [0x10] = KEYS(CPC_Q), [0x11] = KEYS(CPC_W), [0x12] = KEYS(CPC_E),
    [0x13] = KEYS(CPC_R), [0x14] = KEYS(CPC_T), [0x15] = KEYS(CPC_Z),
    [0x16] = KEYS(CPC_U), [0x17] = KEYS(CPC_I), [0x18] = KEYS(CPC_O),
    [0x19] = KEYS(CPC_P),
    [0x1A] = KEY(N(CPC_AT), N(CPC_BACKSLASH)),        // U umlaut: @ \ .
    [0x1B] = KEY(S(CPC_SEMICOLON), S(CPC_COLON)),     // + *
    [0x1C] = KEYS(CPC_RETURN),
    [0x1E] = KEYS(CPC_A), [0x1F] = KEYS(CPC_S), [0x20] = KEYS(CPC_D),
    [0x21] = KEYS(CPC_F), [0x22] = KEYS(CPC_G), [0x23] = KEYS(CPC_H),
    [0x24] = KEYS(CPC_J), [0x25] = KEYS(CPC_K), [0x26] = KEYS(CPC_L),
    [0x27] = KEYS(CPC_LBRACKET),                      // O umlaut: [ {
    [0x28] = KEYS(CPC_RBRACKET),                      // A umlaut: ] }
    [0x29] = KEY(S(CPC_3), S(CPC_7)),                 // # '
    [0x2B] = KEY(N(CPC_CARET), S(CPC_AT)),            // ~ key: ^ |
    [0x2C] = KEYS(CPC_Y), [0x2D] = KEYS(CPC_X), [0x2E] = KEYS(CPC_C),
    [0x2F] = KEYS(CPC_V), [0x30] = KEYS(CPC_B), [0x31] = KEYS(CPC_N),
    [0x32] = KEYS(CPC_M),
    [0x33] = KEY(N(CPC_COMMA), N(CPC_SEMICOLON)),     // , ;
    [0x34] = KEY(N(CPC_DOT), N(CPC_COLON)),           // . :
    [0x35] = KEY(N(CPC_MINUS), S(CPC_0)),             // - _
    [0x38] = KEYS(CPC_COPY),                          // Alternate
    [0x39] = KEYS(CPC_SPACE),
    [0x3A] = KEYS(CPC_CAPS),
    [0x47] = KEYS(CPC_CLR),                           // Clr/Home
    [0x48] = KEYS(CPC_UP),
    [0x4A] = KEY(N(CPC_MINUS), N(CPC_MINUS)),         // keypad -
    [0x4B] = KEYS(CPC_LEFT),
    [0x4D] = KEYS(CPC_RIGHT),
    [0x4E] = KEY(S(CPC_SEMICOLON), S(CPC_SEMICOLON)), // keypad +
    [0x50] = KEYS(CPC_DOWN),
    [0x52] = KEYS(CPC_COPY),                          // Insert
    [0x53] = KEYS(CPC_CLR),                           // Delete
    [0x60] = KEY(S(CPC_COMMA), S(CPC_DOT)),           // < >
    [0x61] = KEYS(CPC_ESC),                           // Undo
    [0x62] = KEYS(CPC_COPY),                          // Help
    [0x63] = KEY(S(CPC_8), S(CPC_8)),                 // keypad (
    [0x64] = KEY(S(CPC_9), S(CPC_9)),                 // keypad )
    [0x65] = KEY(N(CPC_SLASH), N(CPC_SLASH)),         // keypad /
    [0x66] = KEY(S(CPC_COLON), S(CPC_COLON)),         // keypad *
    [0x67] = KEYS(CPC_F7), [0x68] = KEYS(CPC_F8), [0x69] = KEYS(CPC_F9),
    [0x6A] = KEYS(CPC_F4), [0x6B] = KEYS(CPC_F5), [0x6C] = KEYS(CPC_F6),
    [0x6D] = KEYS(CPC_F1), [0x6E] = KEYS(CPC_F2), [0x6F] = KEYS(CPC_F3),
    [0x70] = KEYS(CPC_F0), [0x71] = KEYS(CPC_FDOT),
    [0x72] = KEYS(CPC_ENTER),
};

static uint8_t previousKeys[16];
static uint8_t lastKey;  // scancode of the mapped key pressed last, 0 none
static bool cpcShiftSent;  // the CPC's SHIFT in the last matrix

static bool keyDown(const uint8_t *keys, unsigned scancode) {
  return (keys[scancode >> 3] & (1u << (scancode & 7u))) != 0;
}

static void press(uint8_t *matrix, uint8_t key) {
  key &= (uint8_t)~SHIFTED;
  if (key == 0) return;
  key--;
  matrix[key >> 3] &= (uint8_t)~(1u << (key & 7u));
}

bool cpckeymap_apply(const uint8_t stKeys[16],
                     uint8_t matrix[CPCKEYMAP_LINES]) {
  bool stShift = keyDown(stKeys, ST_LSHIFT) || keyDown(stKeys, ST_RSHIFT);
  bool ctrl = keyDown(stKeys, ST_CTRL);
  memset(matrix, 0xFF, CPCKEYMAP_LINES);

  if (lastKey != 0 && !keyDown(stKeys, lastKey)) lastKey = 0;
  bool lastKeyNew = false;
  for (unsigned scancode = 1; scancode < ST_SCANCODES; scancode++) {
    const KeyMap *map = &stToCpc[scancode];
    if (map->plain == 0 || !keyDown(stKeys, scancode)) continue;
    if (!keyDown(previousKeys, scancode)) {
      lastKey = (uint8_t)scancode;
      lastKeyNew = true;
    }
  }

  // The CPC's SHIFT: what the key pressed last asks for, else the ST's.
  bool cpcShift = stShift;
  if (lastKey != 0 && !ctrl) {
    cpcShift = (stShift ? stToCpc[lastKey].shifted
                        : stToCpc[lastKey].plain) & SHIFTED;
  }
  // A new key that releases the CPC's SHIFT waits a scan (see the header).
  bool holdBack = lastKeyNew && cpcShiftSent && !cpcShift;
  for (unsigned scancode = 1; scancode < ST_SCANCODES; scancode++) {
    const KeyMap *map = &stToCpc[scancode];
    if (map->plain == 0 || !keyDown(stKeys, scancode)) continue;
    if (holdBack && scancode == lastKey) continue;
    press(matrix, (stShift && !ctrl) ? map->shifted : map->plain);
  }
  if (cpcShift) press(matrix, CPC_SHIFT);
  if (ctrl) press(matrix, CPC_CONTROL);
  cpcShiftSent = cpcShift;

  // The joystick port: the IKBD's bits 0-3 (up, down, left, right) are the
  // matrix's; fire also comes as a mouse button (scancode bit 0).
  uint8_t joy = stKeys[15];
  uint8_t joyBits = joy & 0x0Fu;
  if ((joy & 0x80u) || (stKeys[0] & 0x01u)) joyBits |= JOY_FIRE1;
  matrix[JOY_LINE] &= (uint8_t)~joyBits;

  // A key held back is not new at the next call: it goes in then.
  memcpy(previousKeys, stKeys, sizeof(previousKeys));
  return holdBack;
}

// The CPC's symbols, as on its keyboard.
typedef struct {
  char c;
  uint8_t key;
} CharKey;

static const CharKey symbols[] = {
    {' ', N(CPC_SPACE)},     {'\r', N(CPC_RETURN)},  {'!', S(CPC_1)},
    {'"', S(CPC_2)},         {'#', S(CPC_3)},        {'$', S(CPC_4)},
    {'%', S(CPC_5)},         {'&', S(CPC_6)},        {'\'', S(CPC_7)},
    {'(', S(CPC_8)},         {')', S(CPC_9)},        {'_', S(CPC_0)},
    {'-', N(CPC_MINUS)},     {'=', S(CPC_MINUS)},    {'^', N(CPC_CARET)},
    {'@', N(CPC_AT)},        {'|', S(CPC_AT)},       {'[', N(CPC_LBRACKET)},
    {'{', S(CPC_LBRACKET)},  {']', N(CPC_RBRACKET)}, {'}', S(CPC_RBRACKET)},
    {';', N(CPC_SEMICOLON)}, {'+', S(CPC_SEMICOLON)}, {':', N(CPC_COLON)},
    {'*', S(CPC_COLON)},     {',', N(CPC_COMMA)},    {'<', S(CPC_COMMA)},
    {'.', N(CPC_DOT)},       {'>', S(CPC_DOT)},      {'/', N(CPC_SLASH)},
    {'?', S(CPC_SLASH)},     {'\\', N(CPC_BACKSLASH)}, {'`', S(CPC_BACKSLASH)},
};

static const uint8_t letters[26] = {
    CPC_A, CPC_B, CPC_C, CPC_D, CPC_E, CPC_F, CPC_G, CPC_H, CPC_I,
    CPC_J, CPC_K, CPC_L, CPC_M, CPC_N, CPC_O, CPC_P, CPC_Q, CPC_R,
    CPC_S, CPC_T, CPC_U, CPC_V, CPC_W, CPC_X, CPC_Y, CPC_Z};

static const uint8_t digits[10] = {CPC_0, CPC_1, CPC_2, CPC_3, CPC_4,
                                   CPC_5, CPC_6, CPC_7, CPC_8, CPC_9};

bool cpckeymap_char(char c, uint8_t matrix[CPCKEYMAP_LINES]) {
  uint8_t key = 0;
  if (c >= 'a' && c <= 'z') {
    key = letters[c - 'a'];
  } else if (c >= 'A' && c <= 'Z') {
    key = letters[c - 'A'];
  } else if (c >= '0' && c <= '9') {
    key = digits[c - '0'];
  } else {
    for (unsigned i = 0; i < sizeof(symbols) / sizeof(symbols[0]); i++) {
      if (symbols[i].c == c) key = symbols[i].key;
    }
  }
  memset(matrix, 0xFF, CPCKEYMAP_LINES);
  if (key == 0) return false;
  press(matrix, key);
  if (key & SHIFTED) press(matrix, CPC_SHIFT);
  return true;
}
