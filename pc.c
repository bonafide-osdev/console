//              ---- pc.c ----
// this source code (making up part of the console engine)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "sys/os.h"
#include "stdlib.h"
#include "string.h"
#include "vc.h"

bool pc_create_console(cap_id driver, size_2d size, u32 id){
	if(driver.id == 0){
		return false; // cant handle this
	}
	struct phys_con *me = malloc(sizeof(struct phys_con));
	struct phys_con **t = realloc(vcsys->pcs, sizeof(struct phys_con *) * (vcsys->pc_count + 1));
	if(t != NULL){
		vcsys->pcs = t;
	}
	if(me == NULL || t == NULL){
		free(me);
		return false;
	}
	memset(me, 0, sizeof(struct phys_con)); // (it isn't showing a console yet)
	me->IO = driver;
	me->size = size;
	me->id = id;
	vcsys->pcs[vcsys->pc_count++] = me;
	return true;
}
