//              ---- main.c ----
// this source code (making up part of the console engine)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "sys/os.h"
#include "string.h"
#include "extra/diag.h"
#include "auth/auth.h"
#include "devmgr/devmgr.h"
#include "console/console.h"
#include "vc.h"

// Get a driver of this class. It might not have started yet, so this asks a few times
static cap_id find_driver(const char *classname){
	cap_id driver = { 0 };
	for(int i = 0; i < 1000 && driver.id == 0; i++){
		driver = devmgr_find_by_class(classname);
		for(int j = 0; j < 100 && driver.id == 0; j++){
			yield();
		}
	}
	return driver;
}

// Clear a screen
static void clear(cap_id video){
	console_draw_instruct cdi = {
		.header = { CONSOLE_DRAW, sizeof(cdi) - sizeof(console_packet) },
		.cdt = console_cls,
		.fgcolor = 0xF, // white
		.bgcolor = 0x1, // on blue
	};
	if(!ipc_reply(video, &cdi, sizeof(cdi), NULL, 0)){
		printf("CONSOLE: couldn't talk to video\n");
	}
}

// Say if it's to be drawn on, or printed to
static void set_mode(cap_id video, console_mode to){
	console_mode_switch cms = {
		.header = { CONSOLE_MODE, sizeof(cms) - sizeof(console_packet) },
		.to = to,
	};
	if(!ipc_reply(video, &cms, sizeof(cms), NULL, 0)){
		printf("CONSOLE: couldn't talk to video\n");
	}
}

// Print on a screen (that's in append mode)
static void print(cap_id video, const char *text){
	size_t length = strlen(text);
	char message[sizeof(console_append_mesg) + 80] __attribute__((aligned(4)));
	console_append_mesg *ca = (console_append_mesg *)message;
	if(length > 80){
		length = 80;
	}
	ca->header.type = CONSOLE_APPEND;
	ca->header.data_length = length;
	memcpy(ca->data, text, length);
	if(!ipc_reply(video, ca, sizeof(*ca) + length, NULL, 0)){
		printf("CONSOLE: couldn't talk to video\n");
	}
}

int main(void){
	set_description("console");
	if(!vcs_init()){
		printf("CONSOLE: could not start, vcs_init() failed\n");
		return 1;
	}
	if(!auth_init_connect()){
		printf("CONSOLE: could not start, there's no auth\n");
		return 1;
	}
	if(!devmgr_init(auth_get_service("devmgr"))){
		printf("CONSOLE: could not start, there's no devmgr\n");
		return 1;
	}
	printf("CONSOLE: started\n");
	cap_id video = find_driver("VIDEO");
	if(video.id == 0){
		printf("CONSOLE: there isn't any video\n");
	}else{
		printf("CONSOLE: found video, cap = 0x%x\n", (unsigned)video.id);
		clear(video);
		set_mode(video, console_append);
		for(int i = 0; i < 80; i++){
			print(video, "CONSOLE\t ");
		}
	}

	while(1){
		// (there's nothing to do yet)
		cap_id from = { CAP_ALL };
		char message;
		if(ipc_recv(&from, &message, sizeof(message), NULL, 0, true) == 0){
			yield();
		}
	}
}
