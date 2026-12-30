//              ---- keys.c ----
// this source code (making up part of the keyboard driver)
// is copyright 2007, 2026 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

// Codes from a PS/2 keyboard, and which keys they are

#include "string.h"
#include "con/keys.h"
#include "console/console.h"

#include "keyboard.h"

#define F(n) (KEY_F1 + (n) - 1)
#define LETTER(l) (KEY_A + (l) - 'a')
#define DIGIT(n) (KEY_1 + (n) - 1) // (0's after 9, so it's 10)
#define PAD(n) (KEYPAD_1 + (n) - 1) // (the same)

static const u8 keys[] = {
	0, KEY_ESCAPE, DIGIT(1), DIGIT(2), DIGIT(3), DIGIT(4), DIGIT(5), DIGIT(6),
	DIGIT(7), DIGIT(8), DIGIT(9), DIGIT(10), KEY_MINUS, KEY_EQUALS, KEY_BACKSPACE, KEY_TAB,
	LETTER('q'), LETTER('w'), LETTER('e'), LETTER('r'), LETTER('t'), LETTER('y'), LETTER('u'), LETTER('i'),
	LETTER('o'), LETTER('p'), KEY_LEFT_BRACKET, KEY_RIGHT_BRACKET, KEY_ENTER, KEY_LEFT_CTRL, LETTER('a'), LETTER('s'),
	LETTER('d'), LETTER('f'), LETTER('g'), LETTER('h'), LETTER('j'), LETTER('k'), LETTER('l'), KEY_SEMICOLON,
	KEY_QUOTE, KEY_BACKQUOTE, KEY_LEFT_SHIFT, KEY_BACKSLASH, LETTER('z'), LETTER('x'), LETTER('c'), LETTER('v'),
	LETTER('b'), LETTER('n'), LETTER('m'), KEY_COMMA, KEY_DOT, KEY_SLASH, KEY_RIGHT_SHIFT, KEYPAD_STAR,
	KEY_LEFT_ALT, KEY_SPACE, KEY_CAPS_LOCK, F(1), F(2), F(3), F(4), F(5),
	F(6), F(7), F(8), F(9), F(10), KEY_NUM_LOCK, KEY_SCROLL_LOCK, PAD(7),
	PAD(8), PAD(9), KEYPAD_MINUS, PAD(4), PAD(5), PAD(6), KEYPAD_PLUS, PAD(1),
	PAD(2), PAD(3), PAD(10), KEYPAD_DOT, KEY_PRINT_SCREEN, 0, KEY_OTHER_BACKSLASH, F(11), // (it's that with alt)
	F(12),
};
_Static_assert(sizeof(keys) == 0x59, "F12's code is the last");

// Keys that most keyboards didn't have at first send this and then their code. They have the
// codes of the keys that did the same: the number pad's, mostly
#define EXTENDED 0xE0
#define EXTENDED_PAUSE 0xE1 // (pause: there are two codes after this one)
static const struct {
	u8 code, key;
} extended_keys[] = { // (some keyboards send shifts like this too, which aren't real ones)
	{ 0x1C, KEYPAD_ENTER }, { 0x1D, KEY_RIGHT_CTRL }, { 0x20, KEY_MUTE }, { 0x2E, KEY_VOLUME_DOWN }, { 0x30, KEY_VOLUME_UP },
	{ 0x35, KEYPAD_SLASH }, { 0x37, KEY_PRINT_SCREEN }, { 0x38, KEY_RIGHT_ALT }, { 0x46, KEY_PAUSE }, // (it's that with ctrl)
	{ 0x47, KEY_HOME }, { 0x48, KEY_UP }, { 0x49, KEY_PAGE_UP }, { 0x4B, KEY_LEFT }, { 0x4D, KEY_RIGHT }, { 0x4F, KEY_END },
	{ 0x50, KEY_DOWN }, { 0x51, KEY_PAGE_DOWN }, { 0x52, KEY_INSERT }, { 0x53, KEY_DELETE }, { 0x5B, KEY_LEFT_SUPER },
	{ 0x5C, KEY_RIGHT_SUPER }, { 0x5D, KEY_MENU },
};

static int extended; // how many more codes are after one of those
static bool pausing; // (after EXTENDED_PAUSE)
static u8 held[256 / 8]; // which keys are (a bit for each)
static bool caps_locked, num_locked;

// The lights. The keyboard says ACK to each of the two bytes, among its codes
#define SET_LIGHTS 0xED
#define LIGHT_NUM 2
#define LIGHT_CAPS 4
#define ACK 0xFA
#define RESEND 0xFE // (it didn't understand)

static enum { lights_done, lights_asked, lights_sent } lights;
static bool lights_changed; // (while it was still doing the last ones)

static void set_lights(void){
	if(lights != lights_done){
		lights_changed = true;
		return;
	}
	lights_changed = false;
	lights = lights_asked;
	ps2_write_keyboard(SET_LIGHTS);
}

static void lights_answer(u8 code){
	if(code == ACK && lights == lights_asked){
		lights = lights_sent;
		ps2_write_keyboard((num_locked ? LIGHT_NUM : 0) | (caps_locked ? LIGHT_CAPS : 0));
		return;
	}
	lights = lights_done; // (or it can't)
	if(lights_changed){
		set_lights();
	}
}

void keys_start(void){
	extended = 0;
	pausing = caps_locked = num_locked = lights_changed = false;
	memset(held, 0, sizeof(held));
	lights = lights_done;
	set_lights(); // (the BIOS could have left one on)
}

static bool is_held(u8 key){
	return (held[key / 8] & (1 << (key % 8))) != 0;
}

static u32 keymasks(void){
	u32 masks = (caps_locked ? CONSOLE_KP_CAPS_LOCK : 0) | (num_locked ? CONSOLE_KP_NUM_LOCK : 0);
	for(u8 key = KEY_LEFT_CTRL; key <= KEY_RIGHT_SUPER; key++){
		masks |= is_held(key) ? con_key_mask(key) : 0;
	}
	return masks;
}

// (the highest bit says that it was let go)
static u8 find_key(u8 code){
	const u8 which = code & 0x7F;
	if(extended == 0){
		return (which < sizeof(keys)) ? keys[which] : 0;
	}
	if(--extended > 0 || pausing){
		const bool done = (extended == 0);
		pausing = !done;
		return done ? KEY_PAUSE : 0;
	}
	for(size_t i = 0; i < sizeof(extended_keys) / sizeof(extended_keys[0]); i++){
		if(extended_keys[i].code == which){
			return extended_keys[i].key;
		}
	}
	return 0;
}

bool keys_code(u8 code, struct key_event *event){
	if(code == ACK || code == RESEND){
		lights_answer(code);
		return false;
	}
	if(code == EXTENDED || code == EXTENDED_PAUSE){
		extended = (code == EXTENDED) ? 1 : 2;
		pausing = (code == EXTENDED_PAUSE);
		return false;
	}
	const u8 key = find_key(code);
	const bool pressed = code < 0x80, before = is_held(key);
	if(key == 0 || (!pressed && !before)){ // (it could have been pressed before we started)
		return false;
	}
	held[key / 8] ^= (pressed != before) ? 1 << (key % 8) : 0;
	if(pressed && !before && (key == KEY_CAPS_LOCK || key == KEY_NUM_LOCK)){
		bool *locked = (key == KEY_CAPS_LOCK) ? &caps_locked : &num_locked;
		*locked = !*locked;
		set_lights();
	}
	event->key = key;
	event->state = !pressed ? CONSOLE_KEY_RELEASED : before ? CONSOLE_KEY_AGAIN : CONSOLE_KEY_PRESSED;
	event->scancode = code;
	event->keymasks = keymasks();
	event->value = pressed ? con_key_value(key, event->keymasks) : 0;
	return true;
}
