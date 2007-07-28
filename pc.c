//              ---- pc.c ----
// this source code (making up part of the console engine)
// is copyright 2006-2007 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "stdlib.h"
#include "string.h"
#include "sys/os.h"
#include "extra/diag.h"
#include "auth/auth.h"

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

static void print(const struct phys_con *pc, const char *text){
	if(!output_print(pc->output, text, strlen(text))){
		printf("CONSOLE: couldn't print on screen %u\n", (unsigned)pc->output + 1);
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
static bool authenticate(const struct phys_con *pc){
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
	memset(ap, 0, size);
	free(ap);
	return success;
}

static void login(size_t id){
	struct phys_con *pc = vcsys->pcs[id];
	print(pc, "\n");
	bool success = authenticate(pc);
	memset(pc->password, 0, sizeof(pc->password));
	pc->pass_length = 0;
	printf("CONSOLE: auth has said '%s' about '%s'\n", success ? "yes" : "no", pc->username);
	if(!success){
		pc_do_login(id);
		return;
	}
	pc->state = pc_menu;
	print(pc, "Ok, so now I would show you some pretty menu of all your applications, but it's not finished\n");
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

void pc_add_input(size_t id, const console_keypress *ck){
	if(id >= vcsys->pc_count){
		return;
	}
	struct phys_con *pc = vcsys->pcs[id];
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
		case pc_menu:
			break;
	}
}
