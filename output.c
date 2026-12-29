//              ---- output.c ----
// this source code (making up part of the console engine)
// is copyright 2007 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "stdlib.h"
#include "string.h"
#include "sys/os.h"
#include "extra/diag.h"
#include "devmgr/devmgr.h"

#include "console.h"
#include "vc.h"

struct output_device {
	cap_id cap; // its driver (CAP_ALL: that has ended)
	u32 driver_id; // devmgr's id for that
	u32 drivid; // the driver's id for it
	bool connected; // is it part of a physical console yet ?
	size_t pc; // which one
};

static struct output_device *outputs;
static size_t output_count = 0;

// Print on all of it from now on, rather than draw
static bool print_mode(cap_id driver){
	console_mode_switch cms = {
		.header = { CONSOLE_MODE, sizeof(cms) - sizeof(console_packet) },
		.to = console_append,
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
		}
	}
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
	if(!ipc_reply(driver, &ci, sizeof(ci), NULL, 0) || !print_mode(driver)){
		return false;
	}
	if(outputs[id].connected){
		pc_redraw(outputs[id].pc);
		return true;
	}
	char how[] = "Hit ctrl-1 to pair a keyboard with this screen\n";
	const size_t place = strlen("Hit ctrl-");
	if(id >= 9 + 26){
		return true; // (there isn't a key for it)
	}
	how[place] = (id < 9) ? '1' + id : 'a' + (id - 9);
	return output_print(id, how, strlen(how));
}

bool output_can_pair(size_t id){
	return id < output_count;
}

bool output_pair(size_t input, size_t output, size_t *pc){
	if(output_can_pair(output) && outputs[output].connected){
		*pc = outputs[output].pc; // (it's another keyboard for that)
		printf("CONSOLE: keyboard %u is for screen %u too\n", (unsigned)input + 1, (unsigned)output + 1);
		return true;
	}
	if(!output_can_pair(output) || !pc_create_console(input, output, pc)){
		return false;
	}
	outputs[output].connected = true;
	outputs[output].pc = *pc;
	printf("CONSOLE: keyboard %u and screen %u are a console now\n", (unsigned)input + 1, (unsigned)output + 1);
	const char done[] = "Pairing successful\n";
	output_print(output, done, strlen(done));
	pc_do_login(*pc);
	return true;
}
