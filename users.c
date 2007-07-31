//              ---- users.c ----
// this source code (making up part of the console engine)
// is copyright 2006-2007 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "stdlib.h"
#include "string.h"

#include "vc.h"

struct user_cons *user_find(const char *username){
	for(size_t i = 0; i < vcsys->uc_count; i++){
		if(strcmp(vcsys->ucs[i]->username, username) == 0){
			return vcsys->ucs[i];
		}
	}
	struct user_cons *uc = calloc(1, sizeof(struct user_cons));
	char *name = malloc(strlen(username) + 1);
	struct user_cons **t = realloc(vcsys->ucs, sizeof(struct user_cons *) * (vcsys->uc_count + 1));
	if(t != NULL){
		vcsys->ucs = t;
	}
	if(uc == NULL || name == NULL || t == NULL){
		free(uc);
		free(name);
		return NULL;
	}
	uc->username = strcpy(name, username);
	vcsys->ucs[vcsys->uc_count++] = uc;
	return uc;
}

bool vc_user_add(const char *username, struct virt_con *c){
	struct user_cons *uc = user_find(username);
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

bool pc_user_add(const char *username, struct phys_con *c){
	struct user_cons *uc = user_find(username);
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

void pc_user_del(const char *username, const struct phys_con *c){
	struct user_cons *uc = user_find(username);
	if(uc == NULL){
		return;
	}
	for(size_t i = 0; i < uc->pc_count; i++){
		if(uc->pcs[i] == c){
			uc->pcs[i] = uc->pcs[--uc->pc_count];
			return;
		}
	}
}
