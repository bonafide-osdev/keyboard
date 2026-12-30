//              ---- main.c ----
// this source code (making up part of the keyboard driver)
// is copyright 2006-2007, 2026 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

#include "sys/os.h"
#include "pthread.h"
#include "stdio.h"
#include "devmgr/devmgr.h"
#include "console/console.h"
#include "extra/threads.h"

#include "keyboard.h"

// Any of the packets that devmgr or the console sends
union packet {
	devmgr_packet header; // (the console's is the same)
	devmgr_driver_engine_connect engine;
	console_ident ident;
};

static cap_id engine_cap = { 0 }; // the console's
// Its ids for the keyboard and the mouse (0: it doesn't want what they do yet)
static volatile u32 keyboard_id = 0, mouse_id = 0;
static bool has_mouse = false;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER; // for engine_cap and has_mouse

#define THREAD_STACK 0x4000

static void send(void *packet, size_t size){
	if(!ipc_reply(engine_cap, packet, size, NULL, 0)){
		printf("KeyBoard: couldn't talk to the console\n");
	}
}

void send_key(const struct key_event *event){
	console_keypress ck = {
		.header = { CONSOLE_KEYPRESS, sizeof(ck) - sizeof(console_packet) },
		.id = keyboard_id,
		.keymasks = event->keymasks,
		.scancode = event->scancode,
		.value = event->value,
		.key = event->key,
		.state = event->state,
	};
	if(ck.id != 0){ // (or there's nobody to tell)
		send(&ck, sizeof(ck));
	}
}

void send_mouse(const struct mouse_event *event){
	console_pointer cp = {
		.header = { CONSOLE_POINTER, sizeof(cp) - sizeof(console_packet) },
		.id = mouse_id,
		.buttons = event->buttons,
		.x = event->x,
		.y = event->y,
		.wheel = event->wheel,
	};
	if(cp.id != 0){
		send(&cp, sizeof(cp));
	}
}

// Tell the console what we have: type says which
static void tell_console(u32 type){
	console_ident ci = {
		.header = { type, sizeof(ci) - sizeof(console_packet) },
		.drivid = 1,
	};
	send(&ci, sizeof(ci));
}

void mouse_found(void){
	pthread_mutex_lock(&lock);
	has_mouse = true;
	if(engine_cap.id != 0){
		tell_console(CONSOLE_IDENT_POINTER);
	}
	pthread_mutex_unlock(&lock);
}

static void engine_connected(cap_id cap){
	pthread_mutex_lock(&lock);
	engine_cap = cap;
	tell_console(CONSOLE_IDENT_INPUT);
	if(has_mouse){ // (or it's told once there's one)
		tell_console(CONSOLE_IDENT_POINTER);
	}
	pthread_mutex_unlock(&lock);
}

static void handle_message(cap_id from, const union packet *p, size_t size){
	const u32 type = p->header.type;
	if(from.id == devmgr_get_cap().id && size == sizeof(p->engine) && type == DEVMGR_DRIVER_ENGINE_CONNECT){
		engine_connected(p->engine.cap);
	}else if(from.id == engine_cap.id && size == sizeof(p->ident) && type == CONSOLE_IDENT_INPUT){
		keyboard_id = p->ident.conid;
		printf("KeyBoard: the console's id for us is %u\n", (unsigned)p->ident.conid);
	}else if(from.id == engine_cap.id && size == sizeof(p->ident) && type == CONSOLE_IDENT_POINTER){
		mouse_id = p->ident.conid;
	}else{
		printf("KeyBoard: didnt understand 0x%x\n", (unsigned)type);
	}
}

// Keys have a thread, as the main one waits for messages
static void follow(void *unused){
	(void)unused;
	ps2_run();
	printf("KeyBoard: can't wait for keys\n");
}

int main(void){
	if(!devmgr_driv_init("KeyBoard", "TEXT", "UI")){
		printf("KeyBoard: FAILED TO INIT DevMgr\n");
		return 1;
	}
	if(devmgr_dev_add_nonPnP(1) == 0){
		printf("KeyBoard: FAILURE telling devmgr about it\n");
	}
	if(create_thread(follow, NULL, THREAD_STACK).id == 0){
		printf("KeyBoard: can't make a thread\n");
	}
	while(1){ // (loader and devmgr have caps for it, so it can't end)
		union packet p;
		cap_id from = { CAP_ALL };
		size_t size = ipc_recv(&from, &p, sizeof(p), NULL, 0, true);
		if(size >= sizeof(p.header)){
			handle_message(from, &p, size);
		}
	}
}
