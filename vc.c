//              ---- vc.c ----
// this source code (making up part of the console engine)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "sys/os.h"
#include "stdlib.h"
#include "string.h"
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

console *vc_create_console(cap_id owner, size_2d size, const char *username, const char *name){
	if(owner.id == 0){
		return NULL; // cant handle this
	}
	struct virt_con *me = calloc(1, sizeof(struct virt_con)); // (no lines or keys, and the cursor's at the start)
	console *c = malloc(sizeof(console));
	char *name_copy = malloc(strlen(name) + 1);
	struct virt_con **t = realloc(vcsys->vcs, sizeof(struct virt_con *) * (vcsys->vc_count + 1));
	if(t != NULL){
		vcsys->vcs = t;
	}
	bool ok = (me != NULL && c != NULL && name_copy != NULL && t != NULL);
	if(ok){
		me->app = owner;
		me->size = size;
		me->name = strcpy(name_copy, name);
		me->uid = vcsys->uidn;
		ok = vc_user_add(username, me);
	}
	if(!ok){
		free(me);
		free(c);
		free(name_copy);
		return NULL;
	}
	vcsys->uidn++;
	vcsys->vcs[vcsys->vc_count++] = me;
	c->id = me->uid;
	return c;
}
