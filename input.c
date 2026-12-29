//              ---- input.c ----
// this source code (making up part of the keyboard driver)
// is copyright 2007 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// Codes from a PS/2 keyboard, and what they are on a US one

#include "ctype.h"
#include "sys/os.h"
#include "extra/io.h"
#include "console/console.h"

#include "keyboard.h"

#define LEFT_SHIFT	0x2a
#define RIGHT_SHIFT	0x36
#define CTRL		0x1d
#define ALT		0x38
#define CAPS_LOCK	0x3a
#define NUM_LOCK	0x45

#define F(n) (CONSOLE_KEY_F1 + (n) - 1)

// 0: it doesn't have a value, or it's somewhere else in here
static const u8 l_map[] = {
	0, 0x1B,
	'1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
	'\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']',
	'\n', 0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'',
	'`', 0, '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/',
	0, '*', 0, ' ', 0,
	F(1), F(2), F(3), F(4), F(5), F(6), F(7), F(8), F(9), F(10),
	0, 0, 0, 0, 0, '-', 0, 0, 0, '+', 0, 0,
	0, 0, 0, 0, 0, '\\', F(11), F(12)
};
static const u8 u_map[] = { // with shift
	0, 0x1B,
	'!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', '\b',
	'\t', 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}',
	'\n', 0, 'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"',
	'~', 0, '|', 'Z', 'X', 'C', 'V', 'B', 'N', 'M', '<', '>', '?',
	0, '*', 0, ' ', 0,
	F(1), F(2), F(3), F(4), F(5), F(6), F(7), F(8), F(9), F(10),
	0, 0, 0, 0, 0, '-', 0, 0, 0, '+', 0, 0,
	0, 0, 0, 0, 0, '|', F(11), F(12)
};
_Static_assert(sizeof(l_map) == 0x59 && sizeof(u_map) == 0x59, "F12's code is the last");

// The number pad. The first of these is 7's
#define KEYPAD 0x47
static const char keypad_digits[] = "789-456+1230.";
static const u8 keypad_keys[] = { // (without num lock)
	CONSOLE_KEY_HOME, CONSOLE_KEY_UP, CONSOLE_KEY_PAGE_UP, '-',
	CONSOLE_KEY_LEFT, 0, CONSOLE_KEY_RIGHT, '+',
	CONSOLE_KEY_END, CONSOLE_KEY_DOWN, CONSOLE_KEY_PAGE_DOWN,
	CONSOLE_KEY_INSERT, CONSOLE_KEY_DELETE
};

static struct keyb_status status;

#define KEYB_DATA 0x60
#define KEYB_STATUS 0x64
#define KEYB_FULL 1 // (there's something to read)
#define KEYB_BUSY 2 // (it hasn't read what was last written)

// The lights. The keyboard says ACK to each of the two bytes, among its codes
#define SET_LIGHTS 0xED
#define LIGHT_NUM 2
#define LIGHT_CAPS 4
#define ACK 0xFA
#define RESEND 0xFE // (it didn't understand)

static enum { lights_done, lights_asked, lights_sent } lights;
static bool lights_changed; // (while it was still doing the last ones)

static void keyb_write(u8 data){
	for(int tries = 0; (inportb(KEYB_STATUS) & KEYB_BUSY) && tries < 10000; tries++){}
	outportb(KEYB_DATA, data);
}

static void set_lights(void){
	if(lights != lights_done){
		lights_changed = true;
		return;
	}
	lights_changed = false;
	lights = lights_asked;
	keyb_write(SET_LIGHTS);
}

static void lights_answer(u8 code){
	if(code == ACK && lights == lights_asked){
		lights = lights_sent;
		keyb_write((status.numlocked ? LIGHT_NUM : 0) | (status.capslocked ? LIGHT_CAPS : 0));
		return;
	}
	lights = lights_done; // (or it can't)
	if(lights_changed){
		set_lights();
	}
}

// (a key that's held is pressed again and again)
static void lock_key(bool *locked, bool *held, bool pressed){
	if(pressed && !*held){
		*locked = !*locked;
		set_lights();
	}
	*held = pressed;
}

// Keys that most keyboards didn't have at first send this and then their code. They have the
// codes of the keys that did the same: the number pad's, mostly
#define EXTENDED 0xE0
#define EXTENDED_PAUSE 0xE1 // (pause: there are two codes after this one)
// These are only after EXTENDED (and so are the right ctrl and alt)
#define SUPER_LEFT 0x5B
#define SUPER_RIGHT 0x5C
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
		case KEYPAD_ENTER:
			return pressed ? '\n' : 0;
		case KEYPAD_SLASH:
			return pressed ? '/' : 0;
	}
	if(pressed && key >= KEYPAD && key < KEYPAD + sizeof(keypad_keys)){
		const u8 value = keypad_keys[key - KEYPAD];
		return (value >= CONSOLE_KEY_DELETE) ? value : 0;
	}
	return 0; // (the shifts that some of them send aren't real ones)
}

// Converts a scan code to a key's value. 0 if it doesn't have one, or it was let go
static u8 input_convert(u8 scancode){
	static bool caps_held = false, num_held = false;
	bool pressed = scancode < 0x80; // (the highest bit says that it was released)
	u8 key = scancode & 0x7F;
	if(scancode == ACK || scancode == RESEND){
		lights_answer(scancode);
		return 0;
	}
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
			lock_key(&status.capslocked, &caps_held, pressed);
			return 0;
		case NUM_LOCK:
			lock_key(&status.numlocked, &num_held, pressed);
			return 0;
	}
	if(!pressed || key >= sizeof(l_map)){
		return 0;
	}
	const bool shift = status.lshift || status.rshift;
	if(key >= KEYPAD && key < KEYPAD + sizeof(keypad_keys)){
		return (status.numlocked != shift) ? (u8)keypad_digits[key - KEYPAD] : keypad_keys[key - KEYPAD];
	}
	if(isalpha(l_map[key])){ // (caps lock is only for letters)
		return (status.capslocked != shift) ? u_map[key] : l_map[key];
	}
	return shift ? u_map[key] : l_map[key];
}

bool input_get_key(struct input_char *ic){
	static bool started = false;
	if(!started){
		started = true;
		set_lights(); // (the BIOS could have left one on)
	}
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
