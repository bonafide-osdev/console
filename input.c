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
#include "graphics/engine.h"

#define KEY_F5 (CONSOLE_KEY_F1 + 4)

struct input_device {
	cap_id cap; // its driver (CAP_ALL: that has ended)
	u32 driver_id; // devmgr's id for that
	u32 drivid; // the driver's id for it
	bool connected; // is it part of a physical console yet ? (Nothing that it does is used until it is)
	// a keyboard's
	size_t pc; // which one
	u8 held[256 / 8]; // which keys are (a bit for each)
	// a mouse's
	u32 buttons;
	bool joining; // those are still the ones that it joined with
	int x, y; // from where it joined
	// both
	u32 seat; // which one it's part of (0: the first, as almost everything is)
};

struct input_list {
	struct input_device *devices;
	size_t count;
};
static struct input_list keyboards, pointers;

// A seat is a keyboard and mouse that someone uses together, to see windows. They're all in the first, until someone hits
// alt and F5 on a keyboard, and then clicks a mouse: those are a seat of their own. (Alt and F5 again puts them back)
#define SEATS 8
static size_t last_pc[SEATS]; // the last whose keyboard was used: so that's where the seat's mice are
static u32 last_seat = 0; // and the seat of the last one of all
static u32 waiting = 0; // which seat needs a mouse (0: none)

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

// What's held on this keyboard is let go, as its seat won't hear when it is
static void release(const struct input_device *in){
	for(int key = 0; key < 256; key++){
		if(in->held[key / 8] >> (key % 8) & 1){
			const console_keypress ck = {
				.header = { CONSOLE_KEYPRESS, sizeof(ck) - sizeof(console_packet) },
				.id = (in - keyboards.devices) + 1, .key = key, .state = CONSOLE_KEY_RELEASED,
			};
			pc_add_input(in->pc, in->seat, &ck);
		}
	}
}

void input_driver_gone(cap_id driver){
	for(size_t i = 0; i < keyboards.count; i++){
		if(keyboards.devices[i].cap.id == driver.id && keyboards.devices[i].connected){
			release(&keyboards.devices[i]);
		}
	}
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

static bool any_keyboard(void){
	for(size_t i = 0; i < keyboards.count; i++){
		if(keyboards.devices[i].connected){
			return true;
		}
	}
	return false;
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

#define JOIN_BUTTONS 3 // (left and right)

// It's part of the same as the keyboard that was used last, once both of its buttons are pressed
static void pointer_join(struct input_device *in, u32 id){
	if((in->buttons & JOIN_BUTTONS) != JOIN_BUTTONS || !any_keyboard()){
		return;
	}
	in->connected = in->joining = true;
	in->seat = last_seat;
	in->x = in->y = 0;
	printf("CONSOLE: mouse %u is for screen %u now\n", (unsigned)id, (unsigned)pc_screen(last_pc[last_seat]) + 1);
	pc_joined(last_pc[last_seat], GRAPHICS_HAS_MOUSE);
}

// (Text doesn't use mice, so this only says in the log when a button's pressed)
void input_pointer(cap_id from, const console_pointer *cp){
	struct input_device *in = find(&pointers, from, cp->id);
	if(in == NULL){
		return;
	}
	const u32 pressed = cp->buttons & ~in->buttons;
	in->buttons = cp->buttons;
	if(pressed != 0 && waiting != 0){
		in->seat = waiting;
		in->connected = in->joining = true;
		printf("CONSOLE: mouse %u is in seat %u\n", (unsigned)cp->id, (unsigned)in->seat + 1);
		pc_seat(last_pc[waiting], waiting, GRAPHICS_SEAT_READY);
		waiting = 0;
		return;
	}
	if(in->joining){
		in->joining = in->buttons != 0; // (the windows don't hear of those)
		return;
	}
	if(!in->connected){
		pointer_join(in, cp->id);
		return;
	}
	in->x += cp->x;
	in->y += cp->y;
	if(pc_add_pointer(last_pc[in->seat], in->seat, cp)){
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

static void leave_seat(struct input_list *list, u32 seat){
	for(size_t i = 0; i < list->count; i++){
		if(list->devices[i].seat == seat){
			list->devices[i].seat = 0;
		}
	}
}

static bool is_seat(u32 seat){
	for(size_t i = 0; i < keyboards.count; i++){
		if(keyboards.devices[i].seat == seat){
			return true;
		}
	}
	return false;
}

bool input_has_seats(size_t pc){
	for(u32 seat = 1; seat < SEATS; seat++){
		if(is_seat(seat) && last_pc[seat] == pc){
			return true;
		}
	}
	return false;
}

// Give this keyboard a seat of its own, or put it back in the first
static void change_seat(struct input_device *in){
	const u32 old = in->seat;
	if(old != 0){
		printf("CONSOLE: seat %u is gone\n", (unsigned)old + 1);
		leave_seat(&keyboards, old);
		leave_seat(&pointers, old);
		waiting = (waiting == old) ? 0 : waiting;
		last_seat = (last_seat == old) ? 0 : last_seat;
		pc_seat(in->pc, old, GRAPHICS_SEAT_GONE);
		return;
	}
	u32 seat = 1;
	while(seat < SEATS && is_seat(seat)){
		seat++;
	}
	if(seat == SEATS || waiting != 0){
		return; // (only one at a time, or nobody knows which a mouse is for)
	}
	release(in);
	in->seat = waiting = seat;
	last_pc[seat] = in->pc;
	printf("CONSOLE: seat %u has keyboard %u\n", (unsigned)seat + 1, (unsigned)(in - keyboards.devices) + 1);
	pc_seat(in->pc, seat, GRAPHICS_SEAT_WAITING);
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
		if(ck->state == CONSOLE_KEY_PRESSED && ck->value == KEY_F5 && (ck->keymasks & CONSOLE_KP_ALT) && pc_shows_windows(in->pc)){
			change_seat(in);
			return;
		}
		last_pc[in->seat] = in->pc;
		last_seat = in->seat;
		pc_add_input(in->pc, in->seat, ck);
		return;
	}
	if(ck->state == CONSOLE_KEY_RELEASED){
		return;
	}
	if((ck->keymasks & CONSOLE_KP_CTRL) && screen_of_key(ck->value, &screen)){
		if(output_can_pair(screen)){
			in->connected = output_pair(ck->id - 1, screen, &in->pc);
			if(in->connected){
				last_pc[in->seat] = in->pc;
				last_seat = in->seat;
			}
		}else{
			printf("CONSOLE: cant pair with %u\n", (unsigned)screen + 1);
		}
	}
}
