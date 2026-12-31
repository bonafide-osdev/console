//              ---- main.c ----
// this source code (making up part of the console engine)
// is copyright 2006-2007 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

#include <pthread.h>

#include "string.h"
#include "sys/os.h"
#include "extra/diag.h"
#include "auth/auth.h"
#include "devmgr/devmgr.h"

#include "console.h"
#include "vc.h"

// Any of the packets that devmgr, auth, the drivers or programs send
union packet {
	console_packet header; // (devmgr's is the same)
	devmgr_find_class found;
	devmgr_driver_lost lost;
	console_ident ident;
	console_keypress key;
	console_pointer pointer;
	console_screen_size size;
	console_create create;
	console_output output;
	console_get_input get_input;
	console_destroy destroy;
	console_view view;
	console_view_key view_key;
	console_view_back view_back;
	console_view_size view_size;
	console_view_type view_type;
	auth_packet auth;
	loader_start start;
	u8 space[4096];
};

// We use every driver for these
static const char *const classes[] = { "VIDEO", "TEXT", "POINTER" };
#define CLASSES (sizeof(classes) / sizeof(classes[0]))

// devmgr has a driver for us, which knows, and will say what it has
static void got_driver(devmgr_find_class *defc, cap_id driver){
	defc->classname[sizeof(defc->classname) - 1] = '\0';
	printf("CONSOLE: found %s, cap = 0x%x\n", defc->classname, (unsigned)driver.id);
	if(!devmgr_remember_driver(driver, defc->driver)){
		printf("CONSOLE: no memory for a driver\n");
	}
	if(!devmgr_want_class(defc->classname)){ // (there could be more)
		printf("CONSOLE: couldn't talk to devmgr\n");
	}
}

// auth says that a program can talk to us
static void program_add(const auth_service_cap *asc){
	if(!cap_pair(asc->cap, asc->user)){
		printf("CONSOLE: no memory for a program\n");
		cap_destroy(asc->cap); // (or we wouldn't know that it isn't a driver)
	}
}

// Only drivers send these
static bool is_from_driver(u32 type){
	return type == CONSOLE_IDENT_OUTPUT || type == CONSOLE_IDENT_INPUT || type == CONSOLE_IDENT_POINTER
		|| type == CONSOLE_SCREEN_SIZE || type == CONSOLE_KEYPRESS || type == CONSOLE_POINTER;
}

static void handle_message(cap_id from, union packet *p, size_t size, cap_id cap){
	bool ok = true;
	if(is_from_driver(p->header.type) && cap_find_uid(from) != 0){
		printf("CONSOLE: a program says it's a driver\n"); // (it would see what's on the screen, or type)
		return;
	}
	if(from.id == devmgr_get_cap().id){
		if(size == sizeof(p->found) && p->header.type == DEVMGR_ENGINE_FIND_CLASS && cap.id != 0){
			got_driver(&p->found, cap);
			return;
		}
		if(size == sizeof(p->lost) && p->header.type == DEVMGR_DRIVER_LOST){
			return; // (there's nothing else to use: it could still be started by hand)
		}
	}else if(from.id == auth_get_cap().id){
		if(p->auth.type == AUTH_SERVICE_CAP && size == sizeof(auth_packet) + sizeof(auth_service_cap)){
			auth_service_cap asc;
			memcpy(&asc, p->auth.data, sizeof(asc));
			program_add(&asc);
		}
	}else if(from.id == program_loader().id){
		if(size == sizeof(p->start) && p->start.type == LOADER_START){
			p->start.name[sizeof(p->start.name) - 1] = '\0';
			pc_app_started(&p->start);
		}
	}else if(windows_from_engine(from, p, size)){
		return;
	}else if(size == sizeof(p->header) && p->header.type == CONSOLE_LOCK_US){
		pcs_lock(cap_find_uid(from));
	}else if(size >= sizeof(p->create) && p->header.type == CONSOLE_CREATE_US){
		vc_create_console(from, &p->create, size - sizeof(p->create));
	}else if(size >= sizeof(p->output) && p->header.type == CONSOLE_OUTPUT_US){
		vc_print(from, &p->output, size - sizeof(p->output));
	}else if(size == sizeof(p->get_input) && p->header.type == CONSOLE_GET_INPUT_US){
		vc_get_input(from, &p->get_input);
	}else if(size == sizeof(p->destroy) && p->header.type == CONSOLE_DESTROY_US){
		vc_destroy(from, p->destroy.id);
	}else if(size == sizeof(p->view) && p->header.type == CONSOLE_VIEW_US){
		view_ask(from, &p->view);
	}else if(size == sizeof(p->view_key) && p->header.type == CONSOLE_VIEW_KEY_US){
		view_key(from, &p->view_key);
	}else if(size == sizeof(p->view_back) && p->header.type == CONSOLE_VIEW_BACK_US){
		view_back(from, &p->view_back);
	}else if(size == sizeof(p->view_size) && p->header.type == CONSOLE_VIEW_SIZE_US){
		view_size(from, &p->view_size);
	}else if(size > sizeof(p->view_type) && p->header.type == CONSOLE_VIEW_TYPE_US){
		view_type(from, &p->view_type, size - sizeof(p->view_type));
	}else if(size == sizeof(p->ident) && p->header.type == CONSOLE_IDENT_OUTPUT){
		ok = output_add(from, p->ident.drivid);
	}else if(size == sizeof(p->ident) && p->header.type == CONSOLE_IDENT_INPUT){
		ok = input_add(from, p->ident.drivid);
	}else if(size == sizeof(p->ident) && p->header.type == CONSOLE_IDENT_POINTER){
		ok = pointer_add(from, p->ident.drivid);
	}else if(size == sizeof(p->size) && p->header.type == CONSOLE_SCREEN_SIZE){
		output_set_size(from, &p->size);
	}else if(size == sizeof(p->pointer) && p->header.type == CONSOLE_POINTER){
		input_pointer(from, &p->pointer);
	}else if(size == sizeof(p->key) && p->header.type == CONSOLE_KEYPRESS){
		input_key(from, &p->key);
	}else{
		printf("CONSOLE: not sure how to handle 0x%x (%u bytes)\n", (unsigned)p->header.type, (unsigned)size);
	}
	if(!ok){
		printf("CONSOLE: no memory for what we were told\n");
	}
}

// Programs that auth told us about while we waited for something else from it
static void pair_kept(void){
	auth_service_cap client;
	while(auth_kept_client(&client)){
		program_add(&client);
	}
}

// ---- Time ----
// A thread sends us a message now and then, so that screens that have been left can be locked
#define TICK 2000 // (ms)
static cap_id ticks[2]; // (ours, and the thread's)

static void *send_ticks(void *unused){
	(void)unused;
	char nothing = 0;
	while(1){
		thread_sleep(TICK);
		ipc_reply(ticks[1], &nothing, sizeof(nothing), NULL, 0);
	}
	return NULL;
}

static void ticks_start(void){
	pthread_t thread;
	if(!create_cap((cap_id){ 0 }, ticks) || pthread_create(&thread, NULL, send_ticks, NULL) != 0){
		printf("CONSOLE: screens won't lock by themselves\n");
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
	pair_kept();
	for(size_t i = 0; i < CLASSES; i++){
		if(!devmgr_want_class(classes[i])){
			printf("CONSOLE: couldn't ask for %s\n", classes[i]);
		}
	}
	ticks_start();
	printf("CONSOLE: started\n");
	while(1){
		static union packet p;
		cap_id from = { CAP_ALL }, cap = { 0 };
		size_t size = ipc_recv(&from, &p, sizeof(p), &cap, 1, true);
		if(size > 0 && from.id == ticks[0].id){
			pcs_check_time();
			pcs_return();
			pair_kept();
		}else if(size >= sizeof(p.header)){
			handle_message(from, &p, size, cap);
			pair_kept();
		}else if(size == 0){
			if(from.id != CAP_ALL){
				vc_owner_gone(from);
				input_driver_gone(from);
				output_driver_gone(from);
				windows_engine_gone(from);
				devmgr_forget_driver(from);
				cap_destroy(from); // (its cap is ours to free)
			}
			yield(); // (NPM's doesn't wait)
		}
	}
}
