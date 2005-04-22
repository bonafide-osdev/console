#ifndef __VC_H 
#define __VC_H

/* thanks to Chris Giese for the queue stuff :-)
	http://my.execpc.com/~geezer */
typedef struct	queue_s /* circular queue */
{
	unsigned char *data;
	unsigned char size, in_ptr, out_ptr;
} queue_t;

typedef struct vconsole_s {
	char *screen; // full screen data
	queue_t keyb; // keyb queue
	size_2d size; // size of screen
	size_2d curr; // cursor location
	int did; // which device is in control atm
	thread_num **owners; // who can read/write this console
	u8 owner_c; // how many processes own this vc
	thread_num key_waiter; // the thread waiting for a keypress (INVALID_PID when none)
	char *user; // username of owner
	char name[80]; // insanely long name for vconsole
} vconsole_t;

typedef struct device_s {
	thread_num driver; // how to contact them
	size_2d size; // max size of device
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
void vc_print(console_print_t* printmsg, thread_num sender); // prints to a vcon
void vc_keypress(console_keypress_t *kp, thread_num sender); // adds a keypress to the queue
int get_key(int console_id, thread_num sender); // gives the console owner the next keypress from thier console (0 if none yet: the asker is then answered when one comes; -1 if it may not have one)
void vc_move_cursor(console_cursor_move_t* cursormov, thread_num sender); // should allow user appz to move thier cursor around
void set_cursor(console_cursor_update_t *ccu, thread_num sender); // allows the device to move the cursor (prevents a known bug also helps out froggey)
// from vc_io.c
int inq(queue_t *q, unsigned char data); // adds key to queue (or fails)
int deq(queue_t *q, unsigned char *data); // removes a key from queue (or fails)
int print_vcon(vconsole_t *vcon, char *string); // prints onto the vcon (only for vcons that arent connected to a device)

#endif
