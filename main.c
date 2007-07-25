//              ---- main.c ----
// this source code (making up part of the console engine)
// is copyright 2006-2007 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "string.h"
#include "sys/os.h"
#include "extra/diag.h"
#include "auth/auth.h"
#include "devmgr/devmgr.h"

#include "console.h"
#include "vc.h"

// Any of the packets that devmgr or the drivers send
union packet {
	console_packet header; // (devmgr's is the same)
	devmgr_find_class found;
	console_ident ident;
	console_keypress key;
};

// We use every driver for these
static const char *const classes[] = { "VIDEO", "TEXT" };
#define CLASSES (sizeof(classes) / sizeof(classes[0]))

// devmgr has a driver for us, which knows, and will say what it has
static void got_driver(devmgr_find_class *defc, cap_id driver){
	defc->classname[sizeof(defc->classname) - 1] = '\0';
	printf("CONSOLE: found %s, cap = 0x%x\n", defc->classname, (unsigned)driver.id);
	if(!devmgr_want_class(defc->classname)){ // (there could be more)
		printf("CONSOLE: couldn't talk to devmgr\n");
	}
}

static void handle_message(cap_id from, union packet *p, size_t size, cap_id cap){
	bool ok = true;
	if(from.id == devmgr_get_cap().id){
		if(size == sizeof(p->found) && p->header.type == DEVMGR_ENGINE_FIND_CLASS && cap.id != 0){
			got_driver(&p->found, cap);
			return;
		}
	}else if(size == sizeof(p->ident) && p->header.type == CONSOLE_IDENT_OUTPUT){
		ok = output_add(from, p->ident.drivid);
	}else if(size == sizeof(p->ident) && p->header.type == CONSOLE_IDENT_INPUT){
		ok = input_add(from, p->ident.drivid);
	}else if(size == sizeof(p->key) && p->header.type == CONSOLE_KEYPRESS){
		input_key(from, &p->key);
	}else{
		printf("CONSOLE: not sure how to handle 0x%x (%u bytes)\n", (unsigned)p->header.type, (unsigned)size);
	}
	if(!ok){
		printf("CONSOLE: couldn't add what a driver has\n");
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
	for(size_t i = 0; i < CLASSES; i++){
		if(!devmgr_want_class(classes[i])){
			printf("CONSOLE: couldn't ask for %s\n", classes[i]);
		}
	}
	printf("CONSOLE: started\n");
	while(1){
		union packet p;
		cap_id from = { CAP_ALL }, cap = { 0 };
		size_t size = ipc_recv(&from, &p, sizeof(p), &cap, 1, true);
		if(size >= sizeof(p.header)){
			handle_message(from, &p, size, cap);
		}else if(size == 0){
			yield(); // (NPM's doesn't wait)
		}
	}
}
