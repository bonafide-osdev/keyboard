//              ---- keyboard.h ----
// this source code (making up part of the keyboard driver)
// is copyright 2007, 2026 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

// PS/2 keyboards and mice. They're on one controller, which has one place to read what comes from either, so this driver
// does both

#ifndef keyboard_h
#define keyboard_h

#include "sys/types.h"

// ---- ps2.c: the controller ----
// Find out what there is, and send what comes from it to the functions in main.c, for ever. false: it can't
bool ps2_run(void);
// Send a byte to the keyboard. (Only from in keys_code)
void ps2_write_keyboard(u8 data);

// ---- keys.c: codes from the keyboard ----
struct key_event {
	u8 key; // USB's number for it (con/keys.h)
	u8 state; // CONSOLE_KEY_PRESSED, ...
	u8 value; // its char, or a CONSOLE_KEY_*
	u8 scancode;
	u32 keymasks; // CONSOLE_KP_*
};

// The keyboard's just been found
void keys_start(void);
// It sent this. true: that was the end of something happening to a key
bool keys_code(u8 code, struct key_event *event);

// ---- mouse.c: packets from the mouse ----
struct mouse_event {
	u32 buttons;
	s32 x, y, wheel; // (as in console_pointer)
};

// The mouse has been told to start, and it says that it's this sort (its id: how much it sends each time)
#define MOUSE_PLAIN 0
#define MOUSE_WHEEL 3
#define MOUSE_BUTTONS 4 // (5 of them, and a wheel)
void mouse_start(u8 id);
// It sent this, at this time (in 100ths of a second). true: that was the end of a packet
bool mouse_byte(u8 data, u64 time, struct mouse_event *event);

// ---- main.c ----
void send_key(const struct key_event *event);
void send_mouse(const struct mouse_event *event);
// There's a mouse
void mouse_found(void);

#endif
