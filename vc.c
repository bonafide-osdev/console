#include "os.h"
#include "malloc.h"
#include "types.h"
#include "console.h"
#include "string.h"

#include "vc.h"
#include "screen.h"

#define ID rcon->id
#define DID (vcsys->device_c - 1)

struct vcs_sys *vcsys;

void vcs_init(void){
	vcsys = malloc(sizeof(struct vcs_sys));
	vcsys->vcs = NULL;
	vcsys->devices = NULL;
	vcsys->vc_c = 0;
	vcsys->device_c = 0;
}

console *vc_create_console(thread_num owner,size_2d size,char *name){
	console *rcon = malloc(sizeof(console));
	rcon->id = vcsys->vc_c;
	vcsys->vc_c++;
	vcsys->vcs = realloc(vcsys->vcs,sizeof(vconsole_t*) * vcsys->vc_c);
	vcsys->vcs[ID] = malloc(sizeof(vconsole_t));
	vcsys->vcs[ID]->size = size;
	vcsys->vcs[ID]->screen = (char *)virt_alloc(size.x * size.y);
	vcsys->vcs[ID]->xpos = 0;
	vcsys->vcs[ID]->ypos = 0;
	vcsys->vcs[ID]->owners = malloc(sizeof(thread_num *));
	vcsys->vcs[ID]->owners[0] = malloc(sizeof(thread_num));
	vcsys->vcs[ID]->owners[0]->pid = owner.pid;
	vcsys->vcs[ID]->owners[0]->tid = owner.tid;
	strcpy(vcsys->vcs[ID]->name,name);
	vcsys->vcs[ID]->user = NULL;
	return rcon;
}

void vc_reg_device(thread_num owner, size_2d size, u32 devid){
	(void)size; // not kept yet
	vcsys->device_c++;
	vcsys->devices = realloc(vcsys->devices, sizeof(device_t*) * vcsys->device_c);
	vcsys->devices[DID] = malloc(sizeof(device_t));
	vcsys->devices[DID]->driver.pid = owner.pid;
	vcsys->devices[DID]->driver.tid = owner.tid;
	vcsys->devices[DID]->did = devid;
	vcsys->devices[DID]->vcon = NULL;
	vcsys->devices[DID]->user = NULL;
}

