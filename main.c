//              ---- main.c ----
// this source code (making up part of the keyboard driver)
// is copyright 2006-2007 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "sys/os.h"
#include "stdio.h"
#include "devmgr/devmgr.h"

#include "keyboard.h"

int main(void){
	if(!devmgr_driv_init("KeyBoard", "TEXT", "UI")){
		printf("KeyBoard: FAILED TO INIT DevMgr\n");
		return 1;
	}
	if(devmgr_dev_add_nonPnP(1) == 0){
		printf("KeyBoard: FAILURE telling devmgr about it\n");
	}
	unsigned char key;
	while((key = input_get_key()) != 0){
		printf("got keypress '%c'\n", key);
	}
	printf("KeyBoard: can't wait for keys\n"); // (NPM's wait_irq doesn't work yet)
	while(1){ // (loader and devmgr have caps for it, so it can't end)
		devmgr_packet p;
		cap_id from = devmgr_get_cap();
		if(ipc_recv(&from, &p, sizeof(p), NULL, 0, true) != 0){
			printf("KeyBoard: not handling 0x%x atm\n", (unsigned)p.type);
		}
	}
}
