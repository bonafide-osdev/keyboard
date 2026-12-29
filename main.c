//              ---- main.c ----
// this source code (making up part of the keyboard driver)
// is copyright 2006-2007 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "sys/os.h"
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
static volatile u32 engine_id = 0; // its id for us (0: it doesn't want our keys yet)

#define THREAD_STACK 0x4000

static u32 keymasks(const struct keyb_status *s){
	return ((s->lshift || s->rshift) ? CONSOLE_KP_SHIFT : 0)
		| ((s->lctrl || s->rctrl) ? CONSOLE_KP_CTRL : 0)
		| ((s->lalt || s->ralt) ? CONSOLE_KP_ALT : 0)
		| ((s->lsuper || s->rsuper) ? CONSOLE_KP_SUPER : 0)
		| (s->numlocked ? CONSOLE_KP_NUM_LOCK : 0)
		| (s->capslocked ? CONSOLE_KP_CAPS_LOCK : 0);
}

// Keys have a thread, as the main one waits for messages
static void send_keys(void *unused){
	(void)unused;
	struct input_char ic;
	while(input_get_key(&ic)){
		if(engine_id == 0){
			continue; // (there's nobody to tell)
		}
		console_keypress ck = {
			.header = { CONSOLE_KEYPRESS, sizeof(ck) - sizeof(console_packet) },
			.id = engine_id,
			.keymasks = keymasks(&ic.status),
			.scancode = ic.scancode,
			.value = ic.val,
		};
		if(!ipc_reply(engine_cap, &ck, sizeof(ck), NULL, 0)){
			printf("KeyBoard: couldn't talk to the console\n");
		}
	}
	printf("KeyBoard: can't wait for keys\n"); // (NPM's wait_irq doesn't work yet)
}

static void handle_message(cap_id from, const union packet *p, size_t size){
	if(from.id == devmgr_get_cap().id && size == sizeof(p->engine) && p->header.type == DEVMGR_DRIVER_ENGINE_CONNECT){
		// tell it that we're a keyboard
		engine_cap = p->engine.cap;
		console_ident ci = {
			.header = { CONSOLE_IDENT_INPUT, sizeof(ci) - sizeof(console_packet) },
			.drivid = 1,
		};
		if(!ipc_reply(engine_cap, &ci, sizeof(ci), NULL, 0)){
			printf("KeyBoard: couldn't talk to the console\n");
		}
	}else if(from.id == engine_cap.id && size == sizeof(p->ident) && p->header.type == CONSOLE_IDENT_INPUT){
		engine_id = p->ident.conid;
		printf("KeyBoard: the console's id for us is %u\n", (unsigned)p->ident.conid);
	}else{
		printf("KeyBoard: didnt understand 0x%x\n", (unsigned)p->header.type);
	}
}

int main(void){
	if(!devmgr_driv_init("KeyBoard", "TEXT", "UI")){
		printf("KeyBoard: FAILED TO INIT DevMgr\n");
		return 1;
	}
	if(devmgr_dev_add_nonPnP(1) == 0){
		printf("KeyBoard: FAILURE telling devmgr about it\n");
	}
	if(create_thread(send_keys, NULL, THREAD_STACK).id == 0){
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
