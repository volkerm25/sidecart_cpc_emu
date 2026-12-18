/**
 * File: cpcinput.h
 * Description: The ST's key and joystick state, sent through the command
 * channel by the viewer (userfw.s), and the viewer's quit counter and boot
 * number in the cartridge window.
 * License: GPL v3
 *
 * The ST sends CPCINPUT_CMD whenever its state changes, with 16 bytes of
 * payload (d3..d6): one bit per ST scancode, scancode s in byte s / 8, bit
 * s % 8 (byte 0 is the most significant byte of d3). Scancodes $73-$7F do
 * not exist on the ST keyboard; the joysticks use them:
 *
 *   byte 15  joystick 1 (the joystick port) as the IKBD reports it:
 *            bit 0 up, 1 down, 2 left, 3 right, 7 fire
 *   byte 0   bit 0 (scancode 0, no key): a mouse button is down. In TOS's
 *            mouse mode, which the ST keeps, the joystick port's fire
 *            button arrives as a mouse button, so this is fire too.
 *   byte 14  bits 3-6 joystick 0 (the mouse port), bit 7 its fire button
 *            (bits 0-2 are the keypad's 0 . Enter); not used
 *
 * Keys and joystick go to the CPC's keyboard matrix (cpckeymap.h has the
 * layout). F10 makes the viewer return to the desktop.
 */

#ifndef CPCINPUT_H
#define CPCINPUT_H

// ST -> RP: key and joystick state, 16 bytes. Mirrored in userfw.s.
#define CPCINPUT_CMD 0x6401

#ifdef __cplusplus
extern "C" {
#endif

// Core 0: register the command handler and publish the quit counter. Call
// after chandler_init().
void cpcinput_init(void);

// Core 0, at boot, once the cartridge image is in the window: put a new
// boot number into the window (CPCWINDOW_BOOT_ID_OFFSET).
void cpcinput_publishBootId(void);

#ifdef __cplusplus
}
#endif

#endif  // CPCINPUT_H
