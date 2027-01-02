//              ---- pc.c ----
// this source code (making up part of the console engine)
// is copyright 2006-2007, 2027 Scott Parlane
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
#include "graphics/engine.h"

bool pc_create_console(size_t output, size_t *id){
	struct phys_con *me = calloc(1, sizeof(struct phys_con)); // (nobody's logged in, and it isn't showing a console)
	struct phys_con **t = realloc(vcsys->pcs, sizeof(struct phys_con *) * (vcsys->pc_count + 1));
	if(t != NULL){
		vcsys->pcs = t;
	}
	if(me == NULL || t == NULL){
		free(me);
		return false;
	}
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

// Ask auth if it's really them. Returns who they are (0: it isn't). If there have been too many that weren't, they're told how long
// it is until there can be another
static u32 authenticate(const struct phys_con *pc){
	const size_t size = sizeof(auth_packet) + sizeof(user_auth_t);
	auth_packet *ap = calloc(1, size);
	if(ap == NULL){
		return 0;
	}
	ap->type = AUTH_AUTH_USER;
	ap->data_length = sizeof(user_auth_t);
	user_auth_t *aau = (user_auth_t *)ap->data;
	_Static_assert(sizeof(aau->name) == sizeof(pc->username) && sizeof(aau->secret) == sizeof(pc->password), "they fit");
	memcpy(aau->name, pc->username, sizeof(aau->name));
	memcpy(aau->secret, pc->password, sizeof(aau->secret));
	bool success = ipc_send(auth_get_cap(), ap, size, NULL, 0) == size && ap->type == AUTH_AUTH_USER && aau->success;
	const u32 user = success ? aau->uid : 0;
	if(!success && aau->wait != 0){
		char text[64];
		snprintf(text, sizeof(text), "\nToo many wrong ones. Wait %u second%s", (unsigned)aau->wait, (aau->wait == 1) ? "" : "s");
		print(pc, text);
	}
	memset(ap, 0, size);
	free(ap);
	return user;
}

#define KEY_F1 CONSOLE_KEY_F1
#define KEY_F2 (CONSOLE_KEY_F1 + 1)
#define KEY_F3 (CONSOLE_KEY_F1 + 2)
#define KEY_F4 (CONSOLE_KEY_F1 + 3)
#define KEY_F8 (CONSOLE_KEY_F1 + 7)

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
	print(pc, "Hit ctrl + [num] to access application [num]\n F1 to get back here, F2 to start a new program, F3 to logout, alt + F8 to lock\n");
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
		pc->hidden = (pc->hidden == vc) ? NULL : pc->hidden;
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

// ---- Locking ----
static u64 now(void){
	u64 time = 0;
	get_time(&time); // (100ths of a second)
	return time;
}

static void ask_unlock(struct phys_con *pc){
	print(pc, "Locked by ");
	print(pc, pc->username);
	print(pc, "\nPassword: ");
	memset(pc->password, 0, sizeof(pc->password));
	pc->pass_length = 0;
}

// What they were looking at goes on without being shown (and what's typed isn't for that)
static void lock(struct phys_con *pc){
	pc->hidden = pc->vc;
	pc->vc = NULL;
	pc->locked = true;
	pc->state = pc_locked;
	printf("CONSOLE: locked for '%s'\n", pc->username);
	pc_clear(pc);
	ask_unlock(pc);
}

static void unlock(struct phys_con *pc){
	const bool ok = authenticate(pc) == pc->user; // (somebody has logged in, so that isn't 0)
	memset(pc->password, 0, sizeof(pc->password));
	pc->pass_length = 0;
	if(!ok){
		print(pc, "\nSorry, that's not right\n");
		ask_unlock(pc);
		return;
	}
	printf("CONSOLE: '%s' is back\n", pc->username);
	pc->locked = false;
	if(pc->hidden != NULL){
		go_to_vc(pc, pc->hidden);
		pc->hidden = NULL;
	}else{
		leave_vc(pc);
		do_menu(pc);
	}
}

void pcs_lock(u32 user){
	for(size_t i = 0; i < vcsys->pc_count; i++){
		struct phys_con *pc = vcsys->pcs[i];
		if(user != 0 && pc->user == user && !pc->locked && pc->state != pc_windows){
			lock(pc);
		}
	}
	windows_lock(user); // (that knows about those who've only logged in at one of a screen's seats too)
}

void pcs_check_time(void){
	for(size_t i = 0; i < vcsys->pc_count; i++){
		struct phys_con *pc = vcsys->pcs[i];
		const u64 idle = (now() - pc->used_at) / 100;
		u32 most;
		if(pc->user != 0 && !pc->locked && pc->state != pc_windows && idle >= AUTH_LOCK_LEAST && auth_get_lock_time(pc->user, &most)
		   && most != 0 && idle >= most){
			lock(pc);
		}
	}
}

void pc_windows_locked(size_t output, bool locked){
	for(size_t i = 0; i < vcsys->pc_count; i++){
		struct phys_con *pc = vcsys->pcs[i];
		if(pc->output == output && pc->state == pc_windows){ // (or they've come back here since then)
			pc->locked = locked;
		}
	}
}

// ---- The graphics engine ----
// Let it ask who's there, when nobody has logged in. false: there isn't one
static bool login_screen(struct phys_con *pc){
	if(!windows_enter(pc)){
		return false;
	}
	memset(pc->password, 0, sizeof(pc->password));
	pc->pass_length = 0;
	pc->returns_at = 0;
	pc->state = pc_windows;
	printf("CONSOLE: screen %u has the login screen\n", (unsigned)pc->output + 1);
	return true;
}

// Ask that in text
static void login_text(size_t id){
	struct phys_con *pc = vcsys->pcs[id];
	if(pc->joined & GRAPHICS_HAS_KEYBOARD){
		pc_do_login(id);
	}else{
		pc->state = pc_login_user;
		output_ask_pair(pc->output);
	}
}

// Nobody has logged in, or started to
static bool nobody(const struct phys_con *pc){
	return pc->user == 0 && pc->state == pc_login_user && pc->user_length == 0;
}

void pc_joined(size_t id, u32 what){
	if(id < vcsys->pc_count){
		struct phys_con *pc = vcsys->pcs[id];
		pc->joined |= what;
		if(pc->state == pc_windows){
			windows_joined(pc);
		}
	}
}

// It says that whoever was there has logged out, and it's asking who's next
static void windows_logout(struct phys_con *pc){
	if(pc->user != 0){
		pc_user_del(pc->user, pc);
		pc->user = 0;
		pc->locked = false;
		pc->hidden = NULL;
		printf("CONSOLE: '%s' has logged out\n", pc->username);
	}
}

void pc_windows_login(size_t output, u32 user, const char *name){
	for(size_t i = 0; i < vcsys->pc_count; i++){
		struct phys_con *pc = vcsys->pcs[i];
		if(user == 0 && pc->output == output && pc->state == pc_windows){
			windows_logout(pc);
			continue;
		}
		if(pc->output != output || pc->state != pc_windows || pc->user != 0){
			continue; // (or they've come back here since then, so they still have to)
		}
		memcpy(pc->username, name, sizeof(pc->username));
		pc->username[sizeof(pc->username) - 1] = '\0';
		if(!pc_user_add(user, pc)){
			printf("CONSOLE: no memory for '%s' to log in\n", pc->username);
			windows_enter(pc); // (it asks again)
			continue;
		}
		pc->user = user;
		pc->used_at = now();
		memcpy(pc->last_name, pc->username, sizeof(pc->last_name));
		printf("CONSOLE: '%s' has logged in, and is looking at their windows\n", pc->username);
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

// It can't show them any more, and nobody asked for that
static void windows_stopped(size_t id, const char *why){
	struct phys_con *pc = vcsys->pcs[id];
	leave_windows(pc);
	if(pc->user == 0){
		login_text(id);
	}else if(pc->locked){
		lock(pc);
	}else{
		print(pc, why);
		do_menu(pc);
	}
}

void pc_windows_gone(void){
	for(size_t i = 0; i < vcsys->pc_count; i++){
		struct phys_con *pc = vcsys->pcs[i];
		if(pc->state == pc_windows){
			// (the next one won't know who else was logged in there, and their keyboard would be this user's)
			pc->locked = pc->user != 0 && (pc->locked || input_has_seats(i));
			windows_stopped(i, "Sorry, the graphics engine has stopped. Your windows will be back if it can be started again\n");
			pc->returns_at = now();
		}
	}
}

#define RETURN_IN 1500 // (100ths of a second) after that, there isn't going to be one

void pcs_return(void){
	for(size_t i = 0; i < vcsys->pc_count; i++){
		struct phys_con *pc = vcsys->pcs[i];
		// (not while they're doing something else)
		if(pc->returns_at == 0 || !(pc->state == pc_menu || nobody(pc) || (pc->state == pc_locked && pc->pass_length == 0))){
			continue;
		}
		if(now() - pc->returns_at > RETURN_IN){
			pc->returns_at = 0;
		}else if(pc->user == 0){
			login_screen(pc);
		}else if(windows_enter(pc)){
			pc->state = pc_windows;
			pc->returns_at = 0;
			pc->hidden = NULL;
			printf("CONSOLE: '%s' has their windows back\n", pc->username);
		}
	}
}

void pc_screen_ready(size_t id){
	struct phys_con *pc = vcsys->pcs[id];
	if(pc->state == pc_windows && !windows_enter(pc)){ // (its driver was started again)
		windows_stopped(id, "");
	}else if(nobody(pc) && !login_screen(pc)){
		pc->returns_at = now(); // (the graphics engine could still be starting)
	}
}

size_t pc_screen(size_t id){
	return (id < vcsys->pc_count) ? vcsys->pcs[id]->output : 0;
}

bool pc_shows_windows(size_t id){
	return id < vcsys->pc_count && vcsys->pcs[id]->state == pc_windows;
}

bool pc_add_pointer(size_t id, u32 seat, const console_pointer *cp){
	if(id < vcsys->pc_count){
		vcsys->pcs[id]->used_at = now();
	}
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
	if(login_screen(pc)){
		return;
	}
	print(pc, "Goodbye ");
	print(pc, pc->username);
	print(pc, "\n");
	pc_do_login(id);
}

static void login(size_t id){
	struct phys_con *pc = vcsys->pcs[id];
	print(pc, "\n");
	pc->user = authenticate(pc);
	const bool success = pc->user != 0;
	memset(pc->password, 0, sizeof(pc->password));
	pc->pass_length = 0;
	printf("CONSOLE: auth has said '%s' about '%s'\n", success ? "yes" : "no", pc->username);
	if(!success || !pc_user_add(pc->user, pc)){
		print(pc, "\nSorry, that's not right\n");
		pc_do_login(id);
		return;
	}
	memcpy(pc->last_name, pc->username, sizeof(pc->last_name));
	pc->returns_at = 0;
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
		case pc_locked:
			ask_unlock(pc);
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
	pc->used_at = now();
	// (F2 and F3 aren't anything to the login screen)
	const bool ours = ck->state != CONSOLE_KEY_RELEASED && ck->value >= KEY_F1 && ck->value <= (pc->user != 0 ? KEY_F3 : KEY_F1);
	const bool shared = seat != 0; // (someone else could be logged in there, and this has all of the screen)
	const bool launch = ck->value == KEY_F2 && (ck->keymasks & CONSOLE_KP_ALT); // (that's for starting a program there)
	if(pc->state == pc_windows && (!ours || launch || shared || pc->locked)){
		windows_key(pc, seat, ck);
		return;
	}
	if(ck->state == CONSOLE_KEY_RELEASED || ck->value == 0){
		return; // (text only needs what was typed)
	}
	if(ck->value == KEY_F8 && (ck->keymasks & CONSOLE_KP_ALT) && pc->user != 0){
		if(!pc->locked){
			lock(pc);
		}
		return;
	}
	if(pc->user == 0 && pc->state == pc_windows){ // F1: they want to do it in text
		leave_windows(pc);
		login_text(id);
		return;
	}
	if(pc->user == 0 && ck->value == KEY_F4 && login_screen(pc)){
		return;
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
		case pc_locked:
			if(ck->value == '\n'){
				unlock(pc);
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
			pc->returns_at = 0;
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
