#ifndef __VC_H 
#define __VC_H

typedef struct vconsole_s {
	char *screen; // full screen data
	char *buffer; // input backlog
	u8 backlog; // how long the buffer is
	u8 backlog_p; // where are we atm
	size_2d size; // size of screen
	u8 xpos, ypos; // cursor location
	int did; // which device is in control atm
	thread_num **owners; // who can read/write this console
	u8 owner_c; // how many processes own this vc
	char *user; // username of owner
	char name[80]; // insanely long name for vconsole
} vconsole_t;

typedef struct device_s {
	thread_num driver; // how to contact them
	u32 did; // device id
	char *user; // username the device is running as
	vconsole_t *vcon; // currently displayed virtual console
} device_t;

struct vcs_sys {
	u32 vc_c;
	u32 device_c;
	vconsole_t **vcs;
	device_t **devices;
};

void vcs_init(void); // create the data we need
console *vc_create_console(thread_num owner,size_2d size,char *name); // create a new virtual console
void vc_reg_device(thread_num owner, size_2d size, u32 devid); // register a new device
bool vc_set_user_device(thread_num owner, console_device_auth_t *dev_auth); // set the user if "AUTH" says alright
bool check_device(thread_num owner, u32 devid); // check if the device is registered
void device_control(thread_num sender,console_device_control_t *dev_control); // handles device control messages
void console_connect(device_t *device, vconsole_t *vcon); // connects a vcon to a device
void console_disconnect(device_t *device); // disconnects a vcon from a device
#endif
