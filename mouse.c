//              ---- mouse.c ----
// this source code (making up part of the keyboard driver)
// is copyright 2026 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

// Packets from a PS/2 mouse

#include "console/console.h"

#include "keyboard.h"

// The first byte
#define BUTTONS 0x07
#define ALWAYS 0x08 // (so this can tell if it's lost its place)
#define X_NEGATIVE 0x10
#define Y_NEGATIVE 0x20
#define TOO_FAR 0xC0 // (in either direction)

#define PACKET_TIME 20 // all of one comes in less than this (in 100ths of a second)

static u8 sort, packet[4];
static unsigned count; // how much of one there is
static u64 last; // when the last byte came

void mouse_start(u8 id){
	sort = id;
	count = 0;
}

bool mouse_byte(u8 data, u64 time, struct mouse_event *event){
	if(count > 0 && time - last > PACKET_TIME){
		count = 0; // (some of that one was lost)
	}
	last = time;
	if(count == 0 && !(data & ALWAYS)){
		return false;
	}
	packet[count++] = data;
	if(count < ((sort == MOUSE_PLAIN) ? 3u : 4u)){
		return false;
	}
	count = 0;
	*event = (struct mouse_event){ .buttons = packet[0] & BUTTONS };
	if(!(packet[0] & TOO_FAR)){
		event->x = packet[1] - ((packet[0] & X_NEGATIVE) ? 0x100 : 0);
		event->y = -(packet[2] - ((packet[0] & Y_NEGATIVE) ? 0x100 : 0)); // (it says how far up)
	}
	int turned = 0; // (towards the user)
	if(sort == MOUSE_WHEEL){
		turned = (s8)packet[3];
	}else if(sort == MOUSE_BUTTONS){
		turned = (packet[3] & 0x0F) - ((packet[3] & 0x08) ? 0x10 : 0);
		event->buttons |= (packet[3] & 0x30) >> 1; // (the fourth and fifth)
	}
	event->wheel = -turned * CONSOLE_WHEEL_NOTCH;
	return true;
}
