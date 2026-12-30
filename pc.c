//              ---- pc.c ----
// this source code (making up part of the console engine)
// is copyright 2006-2007 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "sys/os.h"
#include "extra/diag.h"
#include "auth/auth.h"
#include "loader/start.h"

#include "console.h"
#include "vc.h"

bool pc_create_console(size_t input, size_t output, size_t *id){
	struct phys_con *me = calloc(1, sizeof(struct phys_con)); // (nobody's logged in, and it isn't showing a console)
	struct phys_con **t = realloc(vcsys->pcs, sizeof(struct phys_con *) * (vcsys->pc_count + 1));
	if(t != NULL){
		vcsys->pcs = t;
	}
	if(me == NULL || t == NULL){
		free(me);
		return false;
	}
	me->input = input;
	me->output = output;
	*id = vcsys->pc_count;
	vcsys->pcs[vcsys->pc_count++] = me;
	return true;
}

void pc_print(const struct phys_con *pc, const char *text, size_t length){
	if(!output_print(pc->output, text, length)){
		printf("CONSOLE: couldn't print on screen %u\n", (unsigned)pc->output + 1);
	}
}

static void print(const struct phys_con *pc, const char *text){
	pc_print(pc, text, strlen(text));
}

void pc_draw(const struct phys_con *pc, size_t x, size_t y, const char *text, size_t length){
	if(!output_draw(pc->output, x, y, text, length)){
		printf("CONSOLE: couldn't draw on screen %u\n", (unsigned)pc->output + 1);
	}
}

void pc_clear(const struct phys_con *pc){
	if(!output_cls(pc->output)){
		printf("CONSOLE: couldn't clear screen %u\n", (unsigned)pc->output + 1);
	}
}

void pc_do_login(size_t id){
	struct phys_con *pc = vcsys->pcs[id];
	print(pc, "This system requires you to authenticate please provide your details below\nLogin: ");
	memset(pc->username, 0, sizeof(pc->username));
	pc->user_length = 0;
	pc->state = pc_login_user;
}

static void do_pass(struct phys_con *pc){
	print(pc, "\nPassword: ");
	pc->state = pc_login_pass;
}

// Ask auth if it's really them
static bool authenticate(struct phys_con *pc){
	const size_t size = sizeof(auth_packet) + sizeof(user_auth_t);
	auth_packet *ap = calloc(1, size);
	if(ap == NULL){
		return false;
	}
	ap->type = AUTH_AUTH_USER;
	ap->data_length = sizeof(user_auth_t);
	user_auth_t *aau = (user_auth_t *)ap->data;
	_Static_assert(sizeof(aau->name) == sizeof(pc->username) && sizeof(aau->secret) == sizeof(pc->password), "they fit");
	memcpy(aau->name, pc->username, sizeof(aau->name));
	memcpy(aau->secret, pc->password, sizeof(aau->secret));
	bool success = ipc_send(auth_get_cap(), ap, size, NULL, 0) == size && ap->type == AUTH_AUTH_USER && aau->success;
	pc->user = success ? aau->uid : 0;
	memset(ap, 0, size);
	free(ap);
	return success;
}

#define KEY_F1 CONSOLE_KEY_F1
#define KEY_F2 (CONSOLE_KEY_F1 + 1)
#define KEY_F3 (CONSOLE_KEY_F1 + 2)
#define KEY_F4 (CONSOLE_KEY_F1 + 3)

static void do_menu(const struct phys_con *pc){
	const struct user_cons *uc = user_find(pc->user);
	if(uc == NULL){
		return;
	}
	char line[80];
	snprintf(line, sizeof(line), "Hello %s you have %u running process%s\n", pc->username, (unsigned)uc->vc_count, (uc->vc_count == 1) ? "" : "es");
	print(pc, line);
	for(size_t i = 0; i < uc->vc_count; i++){
		snprintf(line, sizeof(line), "%u: %s\n", (unsigned)i + 1, uc->vcs[i]->name);
		print(pc, line);
	}
	print(pc, "Hit ctrl + [num] to access application [num]\n F1 to get back here, F2 to start a new program, F3 to logout\n");
	if(output_has_size(pc->output)){
		print(pc, " F4 to see your windows\n");
	}
}

// Stop looking at a virtual console
static void leave_vc(struct phys_con *pc){
	pc->vc = NULL;
	pc->state = pc_menu;
	pc_clear(pc);
}

void pc_vc_gone(const struct virt_con *vc){
	for(size_t i = 0; i < vcsys->pc_count; i++){
		struct phys_con *pc = vcsys->pcs[i];
		if(pc->vc == vc){
			leave_vc(pc);
			do_menu(pc);
		}
	}
}

// Look at one. (Others can be: they all show the same, and their keys all go to it)
static void go_to_vc(struct phys_con *pc, struct virt_con *vc){
	pc->vc = vc;
	pc->state = pc_vc;
	printf("CONSOLE: '%s' is looking at '%s'\n", pc->username, vc->name);
	pc_clear(pc);
	vc_show(vc, pc);
}

void pc_vc_new(struct virt_con *vc){
	for(size_t i = 0; i < vcsys->pc_count; i++){
		struct phys_con *pc = vcsys->pcs[i];
		if(pc->starting && pc->state == pc_menu && pc->user == vc->user){
			pc->starting = false;
			go_to_vc(pc, vc);
			return;
		}
	}
}

void pc_app_started(const loader_start *ls){
	printf("CONSOLE: '%s' %s for user %u\n", ls->name, ls->ok ? "has started" : "couldn't be started", (unsigned)ls->user);
	for(size_t i = 0; i < vcsys->pc_count && !ls->ok; i++){
		struct phys_con *pc = vcsys->pcs[i];
		if(pc->starting && pc->user == ls->user && strcmp(pc->app, ls->name) == 0){
			pc->starting = false;
			print(pc, "Sorry, that can't be started\n");
		}
	}
}

// ctrl and a number, in the menu
static void number_key(struct phys_con *pc, u8 key){
	const struct user_cons *uc = user_find(pc->user);
	if(uc != NULL && key >= '1' && key <= '9' && (size_t)(key - '1') < uc->vc_count){
		go_to_vc(pc, uc->vcs[key - '1']);
	}
}

// Lend the screen to the graphics engine
static void do_windows(struct phys_con *pc){
	if(windows_enter(pc)){
		pc->state = pc_windows;
		printf("CONSOLE: '%s' is looking at their windows\n", pc->username);
	}else{
		print(pc, "Sorry, there isn't a graphics engine\n");
	}
}

static void leave_windows(struct phys_con *pc){
	pc->state = pc_menu;
	windows_leave(pc);
}

void pc_windows_gone(void){
	for(size_t i = 0; i < vcsys->pc_count; i++){
		struct phys_con *pc = vcsys->pcs[i];
		if(pc->state == pc_windows){
			leave_windows(pc);
			print(pc, "Sorry, the graphics engine has stopped\n");
			do_menu(pc);
		}
	}
}

void pc_screen_ready(size_t id){
	struct phys_con *pc = vcsys->pcs[id];
	if(pc->state == pc_windows && !windows_enter(pc)){ // (its driver was started again)
		leave_windows(pc);
		do_menu(pc);
	}
}

bool pc_shows_windows(size_t id){
	return id < vcsys->pc_count && vcsys->pcs[id]->state == pc_windows;
}

bool pc_add_pointer(size_t id, u32 seat, const console_pointer *cp){
	if(!pc_shows_windows(id)){
		return false;
	}
	windows_pointer(vcsys->pcs[id], seat, cp);
	return true;
}

void pc_seat(size_t id, u32 seat, u32 state){
	if(id < vcsys->pc_count){
		windows_seat(vcsys->pcs[id], seat, state);
	}
}

static void do_app(struct phys_con *pc){
	print(pc, "\nWhich program to start ? ( crash, or a file: /dir/program.bin )\n");
	memset(pc->app, 0, sizeof(pc->app));
	pc->app_length = 0;
	pc->state = pc_app;
}

static void start_app(struct phys_con *pc){
	pc->state = pc_menu;
	pc->starting = (pc->app_length > 0) && program_ask(pc->app, pc->user);
	print(pc, pc->starting ? "\nIt's starting\n" : "\nSorry, that can't be started\n");
}

static void do_logout(size_t id){
	struct phys_con *pc = vcsys->pcs[id];
	pc_user_del(pc->user, pc);
	pc->user = 0;
	printf("CONSOLE: '%s' has logged out\n", pc->username);
	print(pc, "Goodbye ");
	print(pc, pc->username);
	print(pc, "\n");
	pc_do_login(id);
}

static void login(size_t id){
	struct phys_con *pc = vcsys->pcs[id];
	print(pc, "\n");
	bool success = authenticate(pc);
	memset(pc->password, 0, sizeof(pc->password));
	pc->pass_length = 0;
	printf("CONSOLE: auth has said '%s' about '%s'\n", success ? "yes" : "no", pc->username);
	if(!success || !pc_user_add(pc->user, pc)){
		pc_do_login(id);
		return;
	}
	pc->state = pc_menu;
	do_menu(pc);
}

void pc_redraw(size_t id){
	struct phys_con *pc = vcsys->pcs[id];
	switch(pc->state){
		case pc_login_user:
		case pc_login_pass:
			memset(pc->password, 0, sizeof(pc->password));
			pc->pass_length = 0;
			pc_do_login(id);
			break;
		case pc_menu:
			do_menu(pc);
			break;
		case pc_app:
			do_app(pc);
			break;
		case pc_vc:
			vc_show(pc->vc, pc);
			break;
		case pc_windows: // (see pc_screen_ready)
			break;
	}
}

// A key for some text that's being typed. It shows as 'show' (0: as itself)
static void text_key(const struct phys_con *pc, char *text, size_t *length, size_t size, u8 key, char show){
	if(key == '\b' && *length > 0){
		text[--*length] = '\0';
		print(pc, "\b");
	}else if(key >= ' ' && key <= '~' && *length < size - 1){ // (there's always a 0 after it)
		text[(*length)++] = key;
		char shown[] = { (show != 0) ? show : (char)key, '\0' };
		print(pc, shown);
	}
}

void pc_add_input(size_t id, u32 seat, const console_keypress *ck){
	if(id >= vcsys->pc_count){
		return;
	}
	struct phys_con *pc = vcsys->pcs[id];
	const bool ours = ck->state != CONSOLE_KEY_RELEASED && ck->value >= KEY_F1 && ck->value <= KEY_F3;
	const bool shared = seat != 0; // (someone else could be logged in there, and this has all of the screen)
	const bool launch = ck->value == KEY_F2 && (ck->keymasks & CONSOLE_KP_ALT); // (that's for starting a program there)
	if(pc->state == pc_windows && (!ours || launch || shared)){
		windows_key(pc, seat, ck);
		return;
	}
	if(ck->state == CONSOLE_KEY_RELEASED || ck->value == 0){
		return; // (text only needs what was typed)
	}
	switch(pc->state){
		case pc_login_user:
			if(ck->value == '\n'){
				do_pass(pc);
			}else{
				text_key(pc, pc->username, &pc->user_length, sizeof(pc->username), ck->value, 0);
			}
			break;
		case pc_login_pass:
			if(ck->value == '\n'){
				login(id);
			}else{
				text_key(pc, pc->password, &pc->pass_length, sizeof(pc->password), ck->value, '*');
			}
			break;
		case pc_vc:
			if(!ours){
				vc_add_keypress(pc->vc, ck);
				break;
			}
			leave_vc(pc);
			// FALLTHROUGH
		case pc_windows:
			if(pc->state == pc_windows){
				leave_windows(pc);
			}
			// FALLTHROUGH
		case pc_menu:
			pc->starting = false; // (they want something else)
			if(ck->value == KEY_F1){
				do_menu(pc);
			}else if(ck->value == KEY_F2){
				do_app(pc);
			}else if(ck->value == KEY_F3){
				do_logout(id);
			}else if(ck->value == KEY_F4 && output_has_size(pc->output)){
				do_windows(pc);
			}else if(ck->keymasks & CONSOLE_KP_CTRL){
				number_key(pc, ck->value);
			}
			break;
		case pc_app:
			if(ck->value == '\n'){
				start_app(pc);
			}else if(ck->value == KEY_F1){
				pc->state = pc_menu;
				print(pc, "\n");
				do_menu(pc);
			}else{
				text_key(pc, pc->app, &pc->app_length, sizeof(pc->app), ck->value, 0);
			}
			break;
	}
}
