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

static struct { // what status the keyboard is in
	bool shifted;
	bool ctrled;
	bool alted;
	bool capslocked;
} status;

// Converts a scan code to a key's char. 0 if it doesn't have one, or it was let go
static unsigned char input_convert(u8 key){
	bool pressed = key < 0x80; // (the highest bit says that it was released)
	switch(key & 0x7F){
		case LEFT_SHIFT:
		case RIGHT_SHIFT:
			status.shifted = pressed;
			return 0;
		case CTRL:
			status.ctrled = pressed;
			return 0;
		case ALT:
			status.alted = pressed;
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
	return (status.capslocked != status.shifted) ? u_map[key] : l_map[key];
}

#define KEYB_DATA 0x60
#define KEYB_STATUS 0x64
#define KEYB_FULL 1 // (there's something to read)

unsigned char input_get_key(void){
	while(1){
		while(!(inportb(KEYB_STATUS) & KEYB_FULL)){
			if(!wait_irq(1)){ // wait for a keypress
				return 0;
			}
		}
		unsigned char key = input_convert(inportb(KEYB_DATA));
		if(key != 0){ // key was a real one
			return key;
		}
	}
}
