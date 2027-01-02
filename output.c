//              ---- output.c ----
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

struct output_device {
	cap_id cap; // its driver (CAP_ALL: that has ended)
	u32 driver_id; // devmgr's id for that
	u32 drivid; // the driver's id for it
	bool connected; // is it part of a physical console yet ?
	size_t pc; // which one
	bool paired; // does that have a keyboard ? (One that can show pixels is one before then, for the login screen)
	u32 width, height; // in pixels (0: it can only show text)
	bool lent; // can the graphics engine draw on it ?
};

static struct output_device *outputs;
static size_t output_count = 0;

static bool set_mode(cap_id driver, u32 mode){
	console_mode_switch cms = {
		.header = { CONSOLE_MODE, sizeof(cms) - sizeof(console_packet) },
		.to = mode,
	};
	return ipc_reply(driver, &cms, sizeof(cms), NULL, 0);
}

bool output_print(size_t id, const char *text, size_t length){
	if(id >= output_count){
		return false;
	}
	if(outputs[id].cap.id == CAP_ALL){
		return true; // (it's drawn again if the driver's back)
	}
	console_append_mesg *ca = malloc(sizeof(console_append_mesg) + length);
	if(ca == NULL){
		return false;
	}
	ca->header.type = CONSOLE_APPEND;
	ca->header.data_length = length;
	memcpy(ca->data, text, length);
	bool ok = ipc_reply(outputs[id].cap, ca, sizeof(console_append_mesg) + length, NULL, 0);
	free(ca);
	return ok;
}

bool output_cls(size_t id){
	if(id >= output_count){
		return false;
	}
	if(outputs[id].cap.id == CAP_ALL){
		return true; // (it's drawn again if the driver's back)
	}
	console_draw_instruct cdi = {
		.header = { CONSOLE_DRAW, sizeof(cdi) - sizeof(console_packet) },
		.cdt = console_cls,
		.fgcolor = 0xF, // (white on black)
	};
	return ipc_reply(outputs[id].cap, &cdi, sizeof(cdi), NULL, 0);
}

bool output_draw(size_t id, size_t x, size_t y, const char *text, size_t length){
	if(id >= output_count){
		return false;
	}
	if(outputs[id].cap.id == CAP_ALL){
		return true; // (it's drawn again if the driver's back)
	}
	console_draw_instruct *cdi = malloc(sizeof(console_draw_instruct) + length);
	if(cdi == NULL){
		return false;
	}
	*cdi = (console_draw_instruct){
		.header = { CONSOLE_DRAW, sizeof(console_draw_instruct) - sizeof(console_packet) + length },
		.cdt = console_text,
		.x = x,
		.y = y,
		.fgcolor = 0xF, // (white on black)
		.len = length,
	};
	memcpy(cdi->data, text, length);
	bool ok = ipc_reply(outputs[id].cap, cdi, sizeof(console_draw_instruct) + length, NULL, 0);
	free(cdi);
	return ok;
}

void output_driver_gone(cap_id driver){
	for(size_t i = 0; i < output_count; i++){
		if(outputs[i].cap.id == driver.id){
			outputs[i].cap.id = CAP_ALL;
			outputs[i].width = outputs[i].height = 0;
			outputs[i].lent = false;
		}
	}
}

bool output_ask_pair(size_t id){
	char how[] = "Hit ctrl-1 to pair a keyboard with this screen\n";
	const size_t place = strlen("Hit ctrl-");
	if(id >= 9 + 26){
		return true; // (there isn't a key for it)
	}
	how[place] = (id < 9) ? '1' + id : 'a' + (id - 9);
	return output_print(id, how, strlen(how));
}

bool output_add(cap_id driver, u32 drivid){
	const u32 driver_id = devmgr_driver_id(driver);
	size_t id = 0;
	while(id < output_count && (outputs[id].cap.id != CAP_ALL || outputs[id].driver_id != driver_id || outputs[id].drivid != drivid)){
		id++;
	}
	if(id < output_count){
		outputs[id].cap = driver; // (it's back)
	}else{
		struct output_device *t = realloc(outputs, sizeof(struct output_device) * (output_count + 1));
		if(t == NULL){
			return false;
		}
		outputs = t;
		outputs[output_count++] = (struct output_device){ .cap = driver, .driver_id = driver_id, .drivid = drivid };
	}
	console_ident ci = {
		.header = { CONSOLE_IDENT_OUTPUT, sizeof(ci) - sizeof(console_packet) },
		.conid = id + 1,
		.drivid = drivid,
	};
	printf("CONSOLE: screen %u\n", (unsigned)id + 1);
	if(!ipc_reply(driver, &ci, sizeof(ci), NULL, 0) || !set_mode(driver, console_append)){
		return false;
	}
	if(outputs[id].paired){
		pc_redraw(outputs[id].pc);
		return true;
	}
	return output_ask_pair(id);
}

bool output_mode(size_t id, u32 mode){
	if(id >= output_count){
		return false;
	}
	return outputs[id].cap.id == CAP_ALL || set_mode(outputs[id].cap, mode); // (it's text again when it's back)
}

void output_set_size(cap_id from, const console_screen_size *css){
	if(css->id == 0 || css->id > output_count || outputs[css->id - 1].cap.id != from.id){
		printf("CONSOLE: a driver has a screen that isn't its own\n");
		return;
	}
	struct output_device *o = &outputs[css->id - 1];
	o->width = css->width;
	o->height = css->height;
	if(output_has_size(css->id - 1)){
		o->connected = o->connected || pc_create_console(css->id - 1, &o->pc);
	}
	if(o->connected){
		pc_screen_ready(o->pc);
	}
}

bool output_has_size(size_t id){
	return id < output_count && outputs[id].width > 0 && outputs[id].height > 0;
}

bool output_lend(size_t id, bool (*lend)(size_t id, cap_id driver, u32 width, u32 height)){
	if(!output_has_size(id)){
		return false;
	}
	struct output_device *o = &outputs[id];
	o->lent = o->lent || lend(id, o->cap, o->width, o->height);
	return o->lent;
}

void output_lend_again(void){
	for(size_t i = 0; i < output_count; i++){
		outputs[i].lent = false;
	}
}

bool output_can_pair(size_t id){
	return id < output_count;
}

bool output_pair(size_t input, size_t output, size_t *pc){
	if(output_can_pair(output) && outputs[output].paired){
		*pc = outputs[output].pc; // (it's another keyboard for that)
		printf("CONSOLE: keyboard %u is for screen %u too\n", (unsigned)input + 1, (unsigned)output + 1);
		return true;
	}
	if(!output_can_pair(output) || (!outputs[output].connected && !pc_create_console(output, &outputs[output].pc))){
		return false;
	}
	outputs[output].connected = outputs[output].paired = true;
	*pc = outputs[output].pc;
	printf("CONSOLE: keyboard %u and screen %u are a console now\n", (unsigned)input + 1, (unsigned)output + 1);
	pc_joined(*pc, GRAPHICS_HAS_KEYBOARD);
	if(pc_shows_windows(*pc)){
		return true; // (the login screen says what to do)
	}
	const char done[] = "Pairing successful\n", mouse[] = "Press both buttons of a mouse to use that here too\n";
	output_print(output, done, strlen(done));
	if(output_has_size(output)){ // (text doesn't use them)
		output_print(output, mouse, strlen(mouse));
	}
	pc_do_login(*pc);
	return true;
}
