//              ---- vc.c ----
// this source code (making up part of the console engine)
// is copyright 2006 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

#include "sys/os.h"
#include "stdlib.h"
#include "string.h"
#include "extra/diag.h"
#include "vc.h"

struct vcs_sys *vcsys;

bool vcs_init(void){
	vcsys = malloc(sizeof(struct vcs_sys));
	if(vcsys == NULL){
		return false;
	}
	memset(vcsys, 0, sizeof(struct vcs_sys)); // (no consoles or users)
	vcsys->uidn = 1;
	return true;
}

static struct virt_con *new_console(cap_id owner, u32 user, const console_create *cc, size_t name_length){
	struct virt_con *me = calloc(1, sizeof(struct virt_con)); // (no lines or keys, and the cursor's at the start)
	char *name = malloc(name_length + 1);
	char *text = malloc((size_t)cc->width * cc->height);
	u8 *runs_on = calloc(cc->height, sizeof(*runs_on));
	struct virt_con **t = realloc(vcsys->vcs, sizeof(struct virt_con *) * (vcsys->vc_count + 1));
	if(t != NULL){
		vcsys->vcs = t;
	}
	if(me == NULL || name == NULL || text == NULL || runs_on == NULL || t == NULL){
		free(me);
		free(name);
		free(text);
		free(runs_on);
		return NULL;
	}
	memcpy(name, cc->name, name_length);
	name[name_length] = '\0';
	memset(text, ' ', (size_t)cc->width * cc->height);
	me->text = text;
	me->runs_on = runs_on;
	me->name = name;
	me->app = owner;
	me->user = user;
	me->size = (size_2d){ cc->width, cc->height };
	me->uid = vcsys->uidn;
	if(!vc_user_add(user, me)){
		free(me);
		free(name);
		free(text);
		free(runs_on);
		return NULL;
	}
	vcsys->uidn++;
	vcsys->vcs[vcsys->vc_count++] = me;
	return me;
}

#define MAX_NAME 64 // (it's in a list on the screen)

bool vc_create_console(cap_id owner, const console_create *cc, size_t name_length){
	const u32 user = cap_find_uid(owner);
	struct virt_con *vc = NULL;
	if(user != 0 && name_length <= MAX_NAME && cc->width > 0 && cc->width <= CONSOLE_SIZE_MAX && cc->height > 0 && cc->height <= CONSOLE_SIZE_MAX){
		vc = new_console(owner, user, cc, name_length);
	}
	console_create_ack cca = {
		.header = { CONSOLE_CREATE_US, sizeof(cca) - sizeof(console_packet) },
	};
	if(vc != NULL){
		printf("CONSOLE: '%s' is a new console for user %u\n", vc->name, (unsigned)user);
		cca.id.id = vc->uid;
		cca.width = vc->size.x;
		cca.height = vc->size.y;
	}else{
		printf("CONSOLE: couldn't create a console for user %u\n", (unsigned)user);
	}
	bool ok = ipc_reply(owner, &cca, sizeof(cca), NULL, 0);
	if(ok && vc != NULL && !views_new(vc, cc->place)){
		pc_vc_new(vc);
	}
	return ok;
}

static void remove_console(struct virt_con **list, size_t *count, const struct virt_con *vc){
	for(size_t i = 0; i < *count; i++){
		if(list[i] == vc){
			memmove(&list[i], &list[i + 1], sizeof(list[0]) * (*count - i - 1)); // (they stay in order)
			(*count)--;
			return;
		}
	}
}

struct virt_con *vc_find(cap_id from, console id){
	for(size_t i = 0; i < vcsys->vc_count; i++){
		struct virt_con *vc = vcsys->vcs[i];
		if(vc->uid == id.id && vc->app.id == from.id){ // (only its own program can use it)
			return vc;
		}
	}
	return NULL;
}

static void destroy(struct virt_con *vc){
	struct user_cons *uc = user_find(vc->user);
	if(uc != NULL){
		remove_console(uc->vcs, &uc->vc_count, vc);
	}
	remove_console(vcsys->vcs, &vcsys->vc_count, vc);
	pc_vc_gone(vc);
	views_vc_gone(vc);
	printf("CONSOLE: '%s' of user %u is gone\n", vc->name, (unsigned)vc->user);
	free(vc->name);
	free(vc->text);
	free(vc->old);
	free(vc->runs_on);
	free(vc->typed);
	free(vc);
}

void vc_destroy(cap_id from, console id){
	struct virt_con *vc = vc_find(from, id);
	if(vc != NULL){
		destroy(vc);
	}
}

void vc_owner_gone(cap_id owner){
	for(size_t i = 0; i < vcsys->vc_count; ){
		if(vcsys->vcs[i]->app.id == owner.id){
			destroy(vcsys->vcs[i]); // (the next one is here now)
		}else{
			i++;
		}
	}
	views_owner_gone(owner);
	cap_unpair(owner);
}
