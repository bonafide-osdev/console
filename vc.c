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

console *vc_create_console(cap_id owner, size_2d size, user_t user, const char *name){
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
		ok = vc_user_add(user, me);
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

// Find a user's consoles. If they haven't had any, they're added
static struct user_cons *find_user(user_t u){
	for(size_t i = 0; i < vcsys->uc_count; i++){
		if(auth_user_compare(vcsys->ucs[i]->user, u)){
			return vcsys->ucs[i];
		}
	}
	struct user_cons *uc = malloc(sizeof(struct user_cons));
	struct user_cons **t = realloc(vcsys->ucs, sizeof(struct user_cons *) * (vcsys->uc_count + 1));
	if(t != NULL){
		vcsys->ucs = t;
	}
	if(uc == NULL || t == NULL){
		free(uc);
		return NULL;
	}
	memset(uc, 0, sizeof(struct user_cons));
	uc->user = u;
	vcsys->ucs[vcsys->uc_count++] = uc;
	return uc;
}

bool vc_user_add(user_t u, struct virt_con *c){
	struct user_cons *uc = find_user(u);
	if(uc == NULL){
		return false;
	}
	struct virt_con **t = realloc(uc->vcs, sizeof(struct virt_con *) * (uc->vc_count + 1));
	if(t == NULL){
		return false;
	}
	uc->vcs = t;
	uc->vcs[uc->vc_count++] = c;
	return true;
}

bool pc_user_add(user_t u, struct phys_con *c){
	struct user_cons *uc = find_user(u);
	if(uc == NULL){
		return false;
	}
	struct phys_con **t = realloc(uc->pcs, sizeof(struct phys_con *) * (uc->pc_count + 1));
	if(t == NULL){
		return false;
	}
	uc->pcs = t;
	uc->pcs[uc->pc_count++] = c;
	return true;
}
