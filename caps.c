//              ---- caps.c ----
// this source code (making up part of the console engine)
// is copyright 2007-2008 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "stdlib.h"

#include "vc.h"

struct cap_user {
	cap_id cap;
	u32 user;
};

static struct cap_user *pairs;
static size_t pair_count = 0;

static struct cap_user *find(cap_id cap){
	for(size_t i = 0; i < pair_count; i++){
		if(pairs[i].cap.id == cap.id){
			return &pairs[i];
		}
	}
	return NULL;
}

bool cap_pair(cap_id cap, u32 uid){
	if(uid == 0){
		return true; // (cap_find_uid says that for all the others)
	}
	struct cap_user *t = realloc(pairs, sizeof(struct cap_user) * (pair_count + 1));
	if(t == NULL){
		return false;
	}
	pairs = t;
	pairs[pair_count++] = (struct cap_user){ cap, uid };
	return true;
}

u32 cap_find_uid(cap_id cap){
	const struct cap_user *p = find(cap);
	return (p != NULL) ? p->user : 0;
}

void cap_unpair(cap_id cap){
	struct cap_user *p = find(cap);
	if(p != NULL){
		*p = pairs[--pair_count];
	}
}
