//              ---- input.c ----
// this source code (making up part of the console engine)
// is copyright 2007 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

#include "stdlib.h"
#include "string.h"
#include "sys/os.h"
#include "extra/diag.h"
#include "devmgr/devmgr.h"

#include "console.h"
#include "vc.h"

struct input_device {
	cap_id cap; // its driver (CAP_ALL: that has ended)
	u32 driver_id; // devmgr's id for that
	u32 drivid; // the driver's id for it
	// a keyboard's
	bool connected; // is it part of a physical console yet ?
	size_t pc; // which one
	u8 held[256 / 8]; // which keys are (a bit for each)
	// a mouse's
	u32 buttons;
	int x, y; // from where it was first
};

struct input_list {
	struct input_device *devices;
	size_t count;
};
static struct input_list keyboards, pointers;
static size_t last_pc = 0; // the last whose keyboard was used: so that's where the mice are

// Its driver has told us about it: type is what it said
static bool add(struct input_list *list, const char *what, u32 type, cap_id driver, u32 drivid){
	const u32 driver_id = devmgr_driver_id(driver);
	size_t id = 0;
	while(id < list->count && (list->devices[id].cap.id != CAP_ALL || list->devices[id].driver_id != driver_id
			|| list->devices[id].drivid != drivid)){
		id++;
	}
	if(id < list->count){
		list->devices[id].cap = driver; // (it's back)
	}else{
		struct input_device *t = realloc(list->devices, sizeof(struct input_device) * (list->count + 1));
		if(t == NULL){
			return false;
		}
		list->devices = t;
		t[list->count++] = (struct input_device){ .cap = driver, .driver_id = driver_id, .drivid = drivid };
	}
	console_ident ci = {
		.header = { type, sizeof(ci) - sizeof(console_packet) },
		.conid = id + 1,
		.drivid = drivid,
	};
	printf("CONSOLE: %s %u\n", what, (unsigned)id + 1);
	return ipc_reply(driver, &ci, sizeof(ci), NULL, 0);
}

bool input_add(cap_id driver, u32 drivid){
	return add(&keyboards, "keyboard", CONSOLE_IDENT_INPUT, driver, drivid);
}

bool pointer_add(cap_id driver, u32 drivid){
	return add(&pointers, "mouse", CONSOLE_IDENT_POINTER, driver, drivid);
}

static void driver_gone(struct input_list *list, cap_id driver){
	for(size_t i = 0; i < list->count; i++){
		struct input_device *in = &list->devices[i];
		if(in->cap.id == driver.id){
			in->cap.id = CAP_ALL;
			memset(in->held, 0, sizeof(in->held)); // (nobody can say when they're let go)
			in->buttons = 0;
		}
	}
}

void input_driver_gone(cap_id driver){
	driver_gone(&keyboards, driver);
	driver_gone(&pointers, driver);
}

// Which one is a message about ? NULL: it isn't one that its driver has
static struct input_device *find(const struct input_list *list, cap_id from, u32 id){
	if(id == 0 || id > list->count || list->devices[id - 1].cap.id != from.id){
		printf("CONSOLE: a driver used a keyboard or a mouse that isn't its own\n");
		return NULL;
	}
	return &list->devices[id - 1];
}

static void hold(struct input_device *in, const console_keypress *ck){
	u8 *held = &in->held[ck->key / 8];
	const u8 bit = 1 << (ck->key % 8);
	*held = (ck->state == CONSOLE_KEY_RELEASED) ? (*held & ~bit) : (*held | bit);
}

static unsigned count_held(void){
	unsigned count = 0;
	for(size_t i = 0; i < keyboards.count; i++){
		for(size_t j = 0; j < sizeof(keyboards.devices[i].held); j++){
			count += __builtin_popcount(keyboards.devices[i].held[j]);
		}
	}
	return count;
}

// (Text doesn't use mice, so this only says in the log when a button's pressed)
void input_pointer(cap_id from, const console_pointer *cp){
	struct input_device *in = find(&pointers, from, cp->id);
	if(in == NULL){
		return;
	}
	const u32 pressed = cp->buttons & ~in->buttons;
	in->buttons = cp->buttons;
	in->x += cp->x;
	in->y += cp->y;
	if(pc_add_pointer(last_pc, cp)){
		return;
	}
	if(pressed != 0){
		printf("CONSOLE: mouse %u, button %u at %i, %i with %u keys held\n", (unsigned)cp->id,
			(unsigned)__builtin_ctz(pressed) + 1, in->x, in->y, count_held());
	}
	if(cp->wheel != 0 || cp->sideways != 0){
		printf("CONSOLE: mouse %u, wheel %i, %i\n", (unsigned)cp->id, (int)cp->wheel, (int)cp->sideways);
	}
}

// Which screen is this key for ? They're 1 to 9, and then a to z
static bool screen_of_key(u8 key, size_t *id){
	if(key >= '1' && key <= '9'){
		*id = key - '1';
		return true;
	}
	if(key >= 'a' && key <= 'z'){
		*id = key - 'a' + 9;
		return true;
	}
	return false;
}

void input_key(cap_id from, const console_keypress *ck){
	struct input_device *in = find(&keyboards, from, ck->id);
	size_t screen;
	if(in == NULL){
		return;
	}
	if(ck->key != 0 && ck->state != CONSOLE_KEY_AGAIN){
		hold(in, ck);
	}
	if(in->connected){
		last_pc = in->pc;
		pc_add_input(in->pc, ck);
		return;
	}
	if(ck->state == CONSOLE_KEY_RELEASED){
		return;
	}
	if((ck->keymasks & CONSOLE_KP_CTRL) && screen_of_key(ck->value, &screen)){
		if(output_can_pair(screen)){
			in->connected = output_pair(ck->id - 1, screen, &in->pc);
		}else{
			printf("CONSOLE: cant pair with %u\n", (unsigned)screen + 1);
		}
	}
}
