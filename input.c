//              ---- input.c ----
// this source code (making up part of the console engine)
// is copyright 2007 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "stdlib.h"
#include "sys/os.h"
#include "extra/diag.h"
#include "devmgr/devmgr.h"

#include "console.h"
#include "vc.h"

struct input_device {
	cap_id cap; // its driver (CAP_ALL: that has ended)
	u32 driver_id; // devmgr's id for that
	u32 drivid; // the driver's id for it
	bool connected; // is it part of a physical console yet ?
	size_t pc; // which one
};

static struct input_device *inputs;
static size_t input_count = 0;

bool input_add(cap_id driver, u32 drivid){
	const u32 driver_id = devmgr_driver_id(driver);
	size_t id = 0;
	while(id < input_count && (inputs[id].cap.id != CAP_ALL || inputs[id].driver_id != driver_id || inputs[id].drivid != drivid)){
		id++;
	}
	if(id < input_count){
		inputs[id].cap = driver; // (it's back)
	}else{
		struct input_device *t = realloc(inputs, sizeof(struct input_device) * (input_count + 1));
		if(t == NULL){
			return false;
		}
		inputs = t;
		inputs[input_count++] = (struct input_device){ .cap = driver, .driver_id = driver_id, .drivid = drivid };
	}
	console_ident ci = {
		.header = { CONSOLE_IDENT_INPUT, sizeof(ci) - sizeof(console_packet) },
		.conid = id + 1,
		.drivid = drivid,
	};
	printf("CONSOLE: keyboard %u\n", (unsigned)id + 1);
	return ipc_reply(driver, &ci, sizeof(ci), NULL, 0);
}

void input_driver_gone(cap_id driver){
	for(size_t i = 0; i < input_count; i++){
		if(inputs[i].cap.id == driver.id){
			inputs[i].cap.id = CAP_ALL;
		}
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
	if(ck->id == 0 || ck->id > input_count || inputs[ck->id - 1].cap.id != from.id){
		printf("CONSOLE: a key from a keyboard that isn't theirs\n");
		return;
	}
	struct input_device *in = &inputs[ck->id - 1];
	size_t screen;
	if(in->connected){
		pc_add_input(in->pc, ck);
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
