//              ---- input.c ----
// this source code (making up part of the keyboard driver)
// is copyright 2007 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "sys/os.h"
#include "extra/io.h"

#include "keyboard.h"

#define LEFT_SHIFT	0x2a
#define RIGHT_SHIFT	0x36
#define CTRL		0x1d
#define ALT		0x38
#define CAPS_LOCK	0x3a

#define KEY_F1		0x80
#define KEY_F2		(KEY_F1 + 1)
#define KEY_F3		(KEY_F2 + 1)
#define KEY_F4		(KEY_F3 + 1)
#define KEY_F5		(KEY_F4 + 1)
#define KEY_F6		(KEY_F5 + 1)
#define KEY_F7		(KEY_F6 + 1)
#define KEY_F8		(KEY_F7 + 1)
#define KEY_F9		(KEY_F8 + 1)
#define KEY_F10		(KEY_F9 + 1)
#define KEY_F11		(KEY_F10 + 1)
#define KEY_F12		(KEY_F11 + 1)

static const unsigned char l_map[] = { // Shifted with Caps Lock:On or Caps Lock:Off
	0, 0x1B,
	'1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
	'\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']',
	'\n', 0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'',
	'`', '#', '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/',
	0, 0, 0, ' ', 0,
	KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8, KEY_F9, KEY_F10,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, '\\', KEY_F11, KEY_F12
};
static const unsigned char u_map[] = { // Shifted or Caps Lock:On
	0, 0x1B,
	'!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', '\b',
	'\t', 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}',
	'\n', 0, 'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"',
	'~', '|', '~', 'Z', 'X', 'C', 'V', 'B', 'N', 'M', '<', '>', '?',
	0, 0, 0, ' ', 0,
	KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8, KEY_F9, KEY_F10,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, '\\', KEY_F11, KEY_F12
};
_Static_assert(sizeof(l_map) == sizeof(u_map), "the maps are of the same keys");

static struct keyb_status status;

// Keys that most keyboards didn't have at first send this and then their code
#define EXTENDED 0xE0
#define EXTENDED_PAUSE 0xE1 // (pause: there are two codes after this one)
// These are only after EXTENDED (and so are the right ctrl and alt)
#define SUPER_LEFT 0x5B
#define SUPER_RIGHT 0x5C
#define DEL 0x53
#define KEYPAD_ENTER 0x1C
#define KEYPAD_SLASH 0x35

static int extended = 0; // how many more codes are after one of those

static u8 convert_extended(u8 key, bool pressed){
	switch(key){
		case CTRL:
			status.rctrl = pressed;
			return 0;
		case ALT:
			status.ralt = pressed;
			return 0;
		case SUPER_LEFT:
			status.lsuper = pressed;
			return 0;
		case SUPER_RIGHT:
			status.rsuper = pressed;
			return 0;
		case DEL:
			return pressed ? 127 : 0;
		case KEYPAD_ENTER:
			return pressed ? '\n' : 0;
		case KEYPAD_SLASH:
			return pressed ? '/' : 0;
	}
	return 0; // (arrows and so on don't have a char)
}

// Converts a scan code to a key's char. 0 if it doesn't have one, or it was let go
static u8 input_convert(u8 scancode){
	bool pressed = scancode < 0x80; // (the highest bit says that it was released)
	u8 key = scancode & 0x7F;
	if(scancode == EXTENDED || scancode == EXTENDED_PAUSE){
		extended = (scancode == EXTENDED) ? 1 : 2;
		return 0;
	}
	if(extended > 0){
		static bool pause = false;
		pause = pause || extended == 2;
		extended--;
		if(pause){
			pause = (extended > 0);
			return 0;
		}
		return convert_extended(key, pressed);
	}
	switch(key){
		case LEFT_SHIFT:
			status.lshift = pressed;
			return 0;
		case RIGHT_SHIFT:
			status.rshift = pressed;
			return 0;
		case CTRL:
			status.lctrl = pressed;
			return 0;
		case ALT:
			status.lalt = pressed;
			return 0;
		case CAPS_LOCK:
			if(pressed){
				status.capslocked = !status.capslocked; // (its light should change too)
			}
			return 0;
	}
	if(!pressed || key >= sizeof(l_map)){
		return 0;
	}
	return (status.capslocked != (status.lshift || status.rshift)) ? u_map[key] : l_map[key];
}

#define KEYB_DATA 0x60
#define KEYB_STATUS 0x64
#define KEYB_FULL 1 // (there's something to read)

bool input_get_key(struct input_char *ic){
	while(1){
		while(!(inportb(KEYB_STATUS) & KEYB_FULL)){
			if(!wait_irq(1)){ // wait for a keypress
				return false;
			}
		}
		ic->scancode = inportb(KEYB_DATA);
		ic->val = input_convert(ic->scancode);
		if(ic->val != 0){ // key was a real one
			ic->status = status;
			return true;
		}
	}
}
