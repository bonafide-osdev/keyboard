//              ---- keyboard.h ----
// this source code (making up part of the keyboard driver)
// is copyright 2007 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#ifndef keyboard_h
#define keyboard_h

#include "sys/types.h"

struct keyb_status { // what status the keyboard is in
	bool lshift;
	bool rshift;
	bool lctrl;
	bool rctrl;
	bool lalt;
	bool ralt;
	bool lsuper; // (the logo keys)
	bool rsuper;
	bool capslocked;
	bool numlocked;
};

struct input_char {
	u8 val; // its char, or a CONSOLE_KEY_*
	u8 scancode;
	struct keyb_status status; // when it was pressed
};

// Wait for a key that has a value to be pressed. false: it can't wait for one
bool input_get_key(struct input_char *ic);

#endif
