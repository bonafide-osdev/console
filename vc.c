#include "os.h"
#include "malloc.h"
#include "types.h"
#include "console/console.h"
#include "string.h"
#include "stdio.h"
#include "io.h"
#include "auth.h"

#include "vc.h"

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
	u32 idx;
	console *rcon = malloc(sizeof(console));
	rcon->id = vcsys->vc_c;
	vcsys->vc_c++;
	vcsys->vcs = realloc(vcsys->vcs,sizeof(vconsole_t*) * vcsys->vc_c);
	vcsys->vcs[ID] = malloc(sizeof(vconsole_t));
	vcsys->vcs[ID]->size = size;
	vcsys->vcs[ID]->keyb.data = malloc(64);
	vcsys->vcs[ID]->keyb.size = 64;
	vcsys->vcs[ID]->keyb.in_ptr = 0;
	vcsys->vcs[ID]->keyb.out_ptr = 0;
	vcsys->vcs[ID]->screen = (char *)virt_alloc((size.x * size.y));
	vcsys->vcs[ID]->curr.x = 0;
	vcsys->vcs[ID]->curr.y = 0;
	vcsys->vcs[ID]->did = -1;
	vcsys->vcs[ID]->owners = malloc(sizeof(thread_num *));
	vcsys->vcs[ID]->owners[0] = malloc(sizeof(thread_num));
	vcsys->vcs[ID]->owners[0]->pid = owner.pid;
	vcsys->vcs[ID]->owners[0]->tid = owner.tid;
	vcsys->vcs[ID]->owner_c = 1;
	vcsys->vcs[ID]->key_waiter.pid = INVALID_PID;	// no one is waiting for a key
	vcsys->vcs[ID]->key_waiter.tid = INVALID_TID;
	vcsys->vcs[ID]->user = get_user_pid(owner);	// (the owner's user name, from AUTH; NULL if it has none)
	if(vcsys->vcs[ID]->user == NULL){
		// (AUTH may not have been told about the process yet: give it a turn and ask again)
		yield();
		vcsys->vcs[ID]->user = get_user_pid(owner);
	}
	strcpy(vcsys->vcs[ID]->name,name);
	for (idx = 0; idx < (u32)(vcsys->vcs[ID]->size.x * vcsys->vcs[ID]->size.y); idx++)
	{
		vcsys->vcs[ID]->screen[idx] = ' ';
	}
	return rcon;
}

void vc_reg_device(thread_num owner, size_2d size, u32 devid){
	vcsys->device_c++;
	vcsys->devices = realloc(vcsys->devices, sizeof(device_t*) * vcsys->device_c);
	vcsys->devices[DID] = malloc(sizeof(device_t));
	vcsys->devices[DID]->driver.pid = owner.pid;
	vcsys->devices[DID]->driver.tid = owner.tid;
	vcsys->devices[DID]->size = size;
	vcsys->devices[DID]->did = devid;
	vcsys->devices[DID]->vcon = NULL;
	vcsys->devices[DID]->user = NULL;
}

bool vc_set_user_device(thread_num owner, console_device_auth_t *dev_auth){
	u32 i;

	for(i=0;i < vcsys->device_c;i++){
		if(vcsys->devices[i]->driver.pid == owner.pid && vcsys->devices[i]->did == dev_auth->id){
			break;
		}
	}

	if(i < vcsys->device_c){
		// check if "AUTH" will let them login
		size_t len = 0;
		while(len < sizeof(dev_auth->uname) - 1 && dev_auth->uname[len] != '\0') len++;
		free(vcsys->devices[i]->user);
		vcsys->devices[i]->user = malloc(len + 1);
		memcpy(vcsys->devices[i]->user, dev_auth->uname, len);
		vcsys->devices[i]->user[len] = '\0';
		return true; // done
	}

	return false;
}

bool check_device(thread_num owner, u32 devid){
	u32 i;
	for(i=0;i < vcsys->device_c;i++){
		if(vcsys->devices[i]->driver.pid == owner.pid && vcsys->devices[i]->did == devid){
			return true;
		}
	}
	return false;
}

void console_connect(device_t *device, vconsole_t *vcon){ // connects a new console to the device (disconnecting any previous one , should be checking if the user matchs but what the hell AUTH isnt working atm)
	console_device_change_t *dev_change = (console_device_change_t *)malloc(sizeof(console_device_change_t));
	if(device->vcon != NULL){ // device connected
		console_disconnect(device); // disconnect it
	}
	if(vcon->did != -1){ // vcon already connected to a device
		console_disconnect(vcsys->devices[vcon->did]); // disconnect it
	}
	dev_change->size.x = vcon->size.x;
	dev_change->size.y = vcon->size.y;
	dev_change->curr.x = vcon->curr.x;
	dev_change->curr.y = vcon->curr.y;

	// The console remembers which device shows it, by its place in the list
	for (u32 i = 0; i < vcsys->device_c; i++)
		if (vcsys->devices[i] == device)
			vcon->did = (int)i;

	device->vcon = vcon;

	send_ipc(device->driver,VC_dev_control_change, dev_change , sizeof(console_device_change_t), NULL , 0); // set the device to the vcon (it wanted/was forced to take)
	send_ipc(device->driver,VC_dev_control_change, NULL , 0 , vcon->screen, dev_change->size.x * dev_change->size.y); // send it the data 
	free(dev_change); // prevents a memory leak
}

void console_disconnect(device_t *device){ // disconnects the vconsole from the device
	console_device_change_t *dev_change = (console_device_change_t *)malloc(sizeof(console_device_change_t));
	device->vcon->did = -1; // disconnected
	dev_change->size.x = 0;
	dev_change->size.y = 0;
	send_ipc(device->driver,VC_dev_control_change,dev_change,sizeof(console_device_change_t),NULL,0); // set device to noting
	free(dev_change);
}

static bool check_owner_list(vconsole_t *vcon, thread_num t_n){
	for(u32 i=0;i<vcon->owner_c;i++){
		if(vcon->owners[i]->pid == t_n.pid){
			return true;
		}
	}
	return false;
}

void vc_print(console_print_t* printmsg, thread_num sender){ //prints data onto the console (or into memory)
	if(printmsg->to.id >= vcsys->vc_c || vcsys->vcs[printmsg->to.id] == NULL){
		return; // no such virtual console
	}
	if(!check_owner_list(vcsys->vcs[printmsg->to.id],sender)){
		//error
		return; // do not print (invalid sender of console print)
	}
	vconsole_t *vcon = vcsys->vcs[printmsg->to.id];
	// Each print is copied to the debug port as one line, prefixed with the
	// virtual console's number: the only record of consoles not on a screen
	// (the boot test reads it)
	char temp[16];
	snprintf(temp,sizeof(temp),"%u: ",(unsigned)printmsg->to.id);
	e9_print(temp);
	e9_print(printmsg->data);
	e9_print("\n");
	if(vcon->did == -1){ // no device connected
		print_vcon(vcon,printmsg->data);
	}else{ // probably could send it printmsg directly (if you changed the to.id)
		size_t size = sizeof(console_phys_print_t)+printmsg->data_length+1;
		console_phys_print_t* print_do = malloc(size);
		if (print_do == NULL)
			return;
		print_do->did = vcsys->devices[vcon->did]->did;
		print_do->length = printmsg->data_length;
		memcpy(print_do->data,printmsg->data,print_do->length);
		print_do->data[print_do->length] = '\0';
		// tell the device to update
		send_ipc(vcsys->devices[vcon->did]->driver,CODE_phys_print,print_do,size,NULL,0); // send the driver the data and it can print it itself
		free(print_do);
	}
}

void vc_move_cursor(console_cursor_move_t* cursormov, thread_num sender){
	if(cursormov->to.id >= vcsys->vc_c || vcsys->vcs[cursormov->to.id] == NULL){
		return; // no such virtual console
	}
	vconsole_t *vcon = vcsys->vcs[cursormov->to.id];
	if(!check_owner_list(vcon,sender)){
		//error
		return; // do not move (invalid sender of cursor move)
	}
	if(vcon->did == -1){ // no device (this is easy)
		vcon->curr.x = cursormov->loc.x;
		vcon->curr.y = cursormov->loc.y;
	}else{ // send it directly to the device (it can send a reply once its done)
		console_cursor_update_t ccu;
		ccu.did = vcsys->devices[vcon->did]->did;
		ccu.loc.x = cursormov->loc.x;
		ccu.loc.y = cursormov->loc.y;
		send_ipc(vcsys->devices[vcon->did]->driver,CODE_move_cursor,&ccu,sizeof(ccu),NULL,0); // send the driver the new location
	}
}

void set_cursor(console_cursor_update_t *ccu, thread_num sender){
	u32 did;

	for(did=0;did < vcsys->device_c;did++){
		if(vcsys->devices[did]->driver.pid == sender.pid && vcsys->devices[did]->did == ccu->did){
			break;
		}
	}

	if(!(did < vcsys->device_c) || vcsys->devices[did]->vcon == NULL){
		return; // device not found, or showing no virtual console
	}

	vcsys->devices[did]->vcon->curr.x = ccu->loc.x;
	vcsys->devices[did]->vcon->curr.y = ccu->loc.y;
}

void vc_keypress(console_keypress_t *kp, thread_num sender){
	u32 did;
	for(did=0;did < vcsys->device_c;did++){
		if(vcsys->devices[did]->driver.pid == sender.pid && vcsys->devices[did]->did == (u32)kp->did){
			break;
		}
	}
	
	if(!(did < vcsys->device_c) || vcsys->devices[did]->vcon == NULL){
		return; // device not found, or showing no console
	}

	vconsole_t *vcon = vcsys->devices[did]->vcon;
	if(vcon->key_waiter.pid != INVALID_PID){ // someone is waiting for this key
		int a = (int)kp->key;
		send_ipc(vcon->key_waiter,0,&a,sizeof(int),NULL,0); // send it to them
		vcon->key_waiter.pid = INVALID_PID; // yippy no one is waiting
		vcon->key_waiter.tid = INVALID_TID;
	}else{ // no one is waiting
		inq(&vcsys->devices[did]->vcon->keyb, kp->key); // queue it
	}
}

int get_key(int console_id, thread_num sender){
	unsigned char c[1];
	if(console_id < 0 || (u32)console_id >= vcsys->vc_c || vcsys->vcs[console_id] == NULL){
		return -1; // no such console (answered: 0 would leave the asker waiting)
	}
	if(!check_owner_list(vcsys->vcs[console_id],sender)){
		return -1; // not the console's owner
	}
	if(!deq(&vcsys->vcs[console_id]->keyb,c)){
		return (int)c[0];
	}
	// no key yet: the asker is answered when one comes (only one can wait)
	vcsys->vcs[console_id]->key_waiter = sender;
	return 0;
}

void device_control(thread_num sender,console_device_control_t *dev_control){
	u32 i,a,did;
	for(did=0;did < vcsys->device_c;did++){
		if(vcsys->devices[did]->driver.pid == sender.pid && vcsys->devices[did]->did == dev_control->id){
			break;
		}
	}
	
	if(!(did < vcsys->device_c)){
		return; // device not found
	}

	switch(dev_control->function){
	case console_control_list:;
		// Shared memory has to be page aligned: virt_alloc, not malloc
		struct vcon_list *vlist = virt_alloc((sizeof(struct vcon_list)) * 20);
		if (vlist == NULL)
			break;
		memset(vlist, 0, (sizeof(struct vcon_list)) * 20);
		if(dev_control->value == (u32)-1)
		{
			for(a = 0,i = 0; i < vcsys->vc_c && a < 20 ; i++)
			{
				if (vcsys->vcs[i] != NULL)
				{
					if (!vcsys->devices[did]->user || !vcsys->vcs[i]->user || !strcmp(vcsys->devices[did]->user, vcsys->vcs[i]->user))
					{
						vlist[a].id = i;
						if (vcsys->vcs[i]->user)
						{
							strcpy(vlist[a].uname,vcsys->vcs[i]->user);
						}
						else
						{
							strcpy(vlist[a].uname, "");
						}
						a++;
					}
				}
			}
			// just searching for the same user
		}
		else
		{
			for(a = 0,i = dev_control->value; i < vcsys->vc_c && a < 20 ; i++){
				if(vcsys->vcs[i] != NULL){
					vlist[a].id = i;
					if(vcsys->vcs[i]->user!=NULL){
						strcpy(vlist[a].uname,vcsys->vcs[i]->user);
					}else{
						vlist[a].uname[0] = '\0';
					}
					a++;
				}
			}
			// list them all (most is 20,starting at value)
		}
		send_ipc(sender, VC_dev_control_list, &a, sizeof(a), vlist, (sizeof(struct vcon_list)) * 20);
		virt_free(vlist, (sizeof(struct vcon_list)) * 20);
		break;
	case console_control_change:;
		if(dev_control->value >= vcsys->vc_c || vcsys->vcs[dev_control->value] == NULL){
			break; // no such virtual console
		}
		console_connect(vcsys->devices[did] , vcsys->vcs[dev_control->value]); // connect the console
		break;					
	default:
		break;
	}
}
