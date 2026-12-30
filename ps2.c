//              ---- ps2.c ----
// this source code (making up part of the keyboard driver)
// is copyright 2007, 2026 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

// The PS/2 controller. The keyboard and the mouse have an interrupt each, but one place to read from

#include "pthread.h"
#include "stdio.h"
#include "sys/os.h"
#include "extra/io.h"
#include "extra/threads.h"

#include "keyboard.h"

#define DATA 0x60
#define STATUS 0x64 // (writing here is a command for the controller itself)
#define STATUS_FULL 0x01 // there's something to read
#define STATUS_BUSY 0x02 // it hasn't read what was last written
#define STATUS_MOUSE 0x20 // what there is to read is the mouse's
#define STATUS_NOTHING 0xFF // (there isn't a controller)

#define READ_CONFIG 0x20
#define WRITE_CONFIG 0x60
#define MOUSE_ON 0xA8
#define TO_MOUSE 0xD4 // the next byte is for the mouse
#define CONFIG_MOUSE_IRQ 0x02
#define CONFIG_MOUSE_OFF 0x20

#define KEYBOARD_IRQ 1
#define MOUSE_IRQ 12
#define THREAD_STACK 0x4000

// What a mouse can be told
#define MOUSE_DEFAULTS 0xF6
#define MOUSE_START 0xF4
#define MOUSE_RATE 0xF3 // (and then how many times a second)
#define MOUSE_ID 0xF2
#define MOUSE_ACK 0xFA
#define ANSWER_TIME 20 // how long it has to answer (in 100ths of a second)

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER; // for all of it

static u64 now(void){
	u64 time = 0;
	get_time(&time);
	return time;
}

static void wait_ready(void){
	for(int tries = 0; (inportb(STATUS) & STATUS_BUSY) && tries < 10000; tries++){}
}

static void command(u8 which){
	wait_ready();
	outportb(STATUS, which);
}

static void write_data(u8 data){
	wait_ready();
	outportb(DATA, data);
}

void ps2_write_keyboard(u8 data){
	write_data(data);
}

static void from_keyboard(u8 code){
	struct key_event event;
	if(keys_code(code, &event)){
		send_key(&event);
	}
}

static void from_mouse(u8 data){
	struct mouse_event event;
	if(mouse_byte(data, now(), &event)){
		send_mouse(&event);
	}
}

// ---- Finding the mouse ----
// The mouse's next byte. -1: there isn't one. (There could be keys before it)
static int mouse_answer(void){
	const u64 end = now() + ANSWER_TIME;
	do{
		u8 status;
		while((status = inportb(STATUS)) & STATUS_FULL){
			const u8 data = inportb(DATA);
			if(status & STATUS_MOUSE){
				return data;
			}
			from_keyboard(data);
		}
		thread_sleep(10);
	}while(now() < end);
	return -1;
}

static bool tell_mouse(u8 data){
	command(TO_MOUSE);
	write_data(data);
	return mouse_answer() == MOUSE_ACK;
}

static bool set_rate(u8 rate){
	return tell_mouse(MOUSE_RATE) && tell_mouse(rate);
}

// Being told these rates, one after another, is how a mouse knows that we know about wheels (or more buttons). Then its id
// changes, if it has them
static u8 ask_sort(u8 first, u8 second, u8 third){
	if(!set_rate(first) || !set_rate(second) || !set_rate(third) || !tell_mouse(MOUSE_ID)){
		return MOUSE_PLAIN;
	}
	const int id = mouse_answer();
	return (id == MOUSE_WHEEL || id == MOUSE_BUTTONS) ? id : MOUSE_PLAIN;
}

// The controller's settings. -1: it won't say
static int read_config(void){
	command(READ_CONFIG);
	const u64 end = now() + ANSWER_TIME;
	do{
		// (a key that was pressed just before this would be read as the settings. They're only used to change two
		// bits, so look twice)
		if(inportb(STATUS) & STATUS_FULL){
			return inportb(DATA);
		}
		thread_sleep(10);
	}while(now() < end);
	return -1;
}

static bool find_mouse(void){
	command(MOUSE_ON);
	int config = read_config();
	for(int tries = 0; tries < 5; tries++){
		const int again = read_config();
		if(again == config){
			break;
		}
		config = again;
	}
	if(config < 0){
		return false;
	}
	command(WRITE_CONFIG);
	write_data((config | CONFIG_MOUSE_IRQ) & ~CONFIG_MOUSE_OFF);
	if(!tell_mouse(MOUSE_DEFAULTS)){
		return false;
	}
	u8 sort = ask_sort(200, 100, 80);
	if(sort == MOUSE_WHEEL && ask_sort(200, 200, 80) == MOUSE_BUTTONS){
		sort = MOUSE_BUTTONS;
	}
	set_rate(100);
	mouse_start(sort);
	if(!tell_mouse(MOUSE_START)){
		return false;
	}
	printf("KeyBoard: there's a mouse too%s\n", (sort == MOUSE_PLAIN) ? "" : ", with a wheel");
	return true;
}

// ---- Everything after that ----
// Whichever interrupt it was, read all that there is
static void read_all(void){
	u8 status;
	pthread_mutex_lock(&lock);
	while((status = inportb(STATUS)) & STATUS_FULL){
		const u8 data = inportb(DATA);
		if(status & STATUS_MOUSE){
			from_mouse(data);
		}else{
			from_keyboard(data);
		}
	}
	pthread_mutex_unlock(&lock);
}

static bool follow(u8 irq){
	do{
		read_all();
	}while(wait_irq(irq));
	return false;
}

static void follow_mouse(void *unused){
	(void)unused;
	follow(MOUSE_IRQ);
	printf("KeyBoard: can't wait for the mouse\n");
}

bool ps2_run(void){
	if(inportb(STATUS) == STATUS_NOTHING){
		printf("KeyBoard: there isn't a PS/2 controller\n");
		return false;
	}
	pthread_mutex_lock(&lock);
	for(int i = 0; (inportb(STATUS) & STATUS_FULL) && i < 32; i++){
		inportb(DATA); // (from before we started)
	}
	const bool mouse = find_mouse();
	keys_start();
	pthread_mutex_unlock(&lock);
	if(mouse){
		mouse_found();
		if(create_thread(follow_mouse, NULL, THREAD_STACK).id == 0){
			printf("KeyBoard: can't make a thread for the mouse\n");
		}
	}
	return follow(KEYBOARD_IRQ);
}
