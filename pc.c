//              ---- pc.c ----
// this source code (making up part of the console engine)
// is copyright 2006-2007 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "stdlib.h"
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
