#include "os.h"
#include "malloc.h"
#include "types.h"
#include "console.h"
#include "string.h"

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
	console *rcon = malloc(sizeof(console));
	rcon->id = vcsys->vc_c;
	vcsys->vc_c++;
	vcsys->vcs = realloc(vcsys->vcs,sizeof(vconsole_t*) * vcsys->vc_c);
	vcsys->vcs[ID] = malloc(sizeof(vconsole_t));
	vcsys->vcs[ID]->size = size;
	vcsys->vcs[ID]->backlog = 100;
	vcsys->vcs[ID]->backlog_p = 0;
	vcsys->vcs[ID]->buffer = (char *)virt_alloc((size.x * size.y) + vcsys->vcs[ID]->backlog);
	vcsys->vcs[ID]->screen = (char *)(vcsys->vcs[ID]->buffer + vcsys->vcs[ID]->backlog);
	vcsys->vcs[ID]->xpos = 0;
	vcsys->vcs[ID]->ypos = 0;
	vcsys->vcs[ID]->did = -1;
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

void console_connect(device_t *device, vconsole_t *vcon){ // connects a new console to the device (disconnecting any previous one)
	console_device_change_t *dev_change = (console_device_change_t *)malloc(sizeof(console_device_change_t));
	if(device->vcon != NULL){ // device connected
		console_disconnect(device); // disconnect it
	}
	dev_change->size.x = vcon->size.x;
	dev_change->size.y = vcon->size.y;
	dev_change->backlog = vcon->backlog;
	dev_change->backlog_p = vcon->backlog_p;
	device->vcon = vcon;
	send_ipc(device->driver,VC_dev_control_change, dev_change , sizeof(console_device_change_t), vcon->screen, dev_change->size.x * dev_change->size.y); // set the device to the vcon it wanted
	free(dev_change);
}

void console_disconnect(device_t *device){ // disconnects the vconsole from the device
	console_device_change_t *dev_change = (console_device_change_t *)malloc(sizeof(console_device_change_t));
	u32 code;
	dev_change->size.x = 0;
	dev_change->size.y = 0;
	send_ipc(device->driver,VC_dev_control_change,dev_change,sizeof(console_device_change_t),NULL,0); // set device to noting
	receive_ipc_from(device->driver,&code, dev_change, sizeof(console_device_change_t), NULL, 0); // wait for a return message
	device->vcon->backlog_p = dev_change->backlog_p;
	free(dev_change);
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
		struct vcon_list *vlist = malloc((sizeof(struct vcon_list)) * 20);
		memset(vlist, 0, (sizeof(struct vcon_list)) * 20);
		if(dev_control->value == (u32)-1){
			for(a = 0,i = 0; i < vcsys->vc_c && a < 20 ; i++){
				if(vcsys->vcs[i] != NULL){
					if(vcsys->devices[did]->user != NULL && vcsys->vcs[i]->user != NULL &&
					   strcmp(vcsys->devices[did]->user,vcsys->vcs[i]->user)==0){
						vlist[a].id = i;
						strcpy(vlist[a].uname,vcsys->vcs[i]->user);
						a++;
					}
				}
			}
			// just searching for the same user
		}else{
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
		free(vlist);
		break;
	case console_control_change:;
		if(dev_control->value >= vcsys->vc_c || vcsys->vcs[dev_control->value] == NULL){
			break; // no such virtual console
		}
		console_device_change_t *dev_change = (console_device_change_t *)malloc(sizeof(console_device_change_t));
		if(vcsys->devices[did]->vcon != NULL){
			// already have a vcon connected (disconnect it)
			u32 code;
			dev_change->size.x = 0;
			dev_change->size.y = 0;
			send_ipc(vcsys->devices[did]->driver,VC_dev_control_change,dev_change,sizeof(console_device_change_t),NULL,0); // set device to noting
			receive_ipc_from(vcsys->devices[did]->driver,&code, dev_change, sizeof(console_device_change_t), NULL, 0); // wait for a return message
			vcsys->devices[did]->vcon->backlog_p = dev_change->backlog_p;
		}
		for(i = 0; i < vcsys->device_c; i++){
			if(vcsys->devices[i]->vcon == vcsys->vcs[dev_control->value]){
				u32 code;
				dev_change->size.x = 0;
				dev_change->size.y = 0;
				send_ipc(vcsys->devices[i]->driver, VC_dev_control_change, dev_change, sizeof(console_device_change_t), NULL, 0); // set the device to nothing (ie chooser screen)
				receive_ipc_from(vcsys->devices[i]->driver, &code, dev_change, sizeof(console_device_change_t), NULL, 0); // wait for them to send back acceptance and tell use where in the keylog they are
				vcsys->devices[i]->vcon = NULL; // no vcon connected
				vcsys->vcs[dev_control->value]->backlog_p = dev_change->backlog_p;
			}
		}
		vcsys->vcs[dev_control->value]->did = did;
		dev_change->size.x = vcsys->vcs[dev_control->value]->size.x;
		dev_change->size.y = vcsys->vcs[dev_control->value]->size.y;
		dev_change->backlog = vcsys->vcs[dev_control->value]->backlog;
		dev_change->backlog_p = vcsys->vcs[dev_control->value]->backlog_p;
		vcsys->devices[did]->vcon = vcsys->vcs[dev_control->value];
		send_ipc(vcsys->devices[did]->driver, VC_dev_control_change, &did, sizeof(did), vcsys->vcs[dev_control->value]->screen, dev_change->size.x * dev_change->size.y); // set the device to the vcon it wanted
		free(dev_change);
		break;					
	default:
		break;
	}
}
