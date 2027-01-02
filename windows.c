//              ---- windows.c ----
// this source code (making up part of the console engine)
// is copyright 2026 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

// Lending screens to the graphics engine, so someone can see their windows. It gets the keys and the mouse too, but F1 to
// F3 always come back here (unless it's locked)

#include "string.h"
#include "sys/os.h"
#include "extra/diag.h"
#include "auth/auth.h"
#include "graphics/engine.h"

#include "console.h"
#include "vc.h"

static cap_id engine = { CAP_ALL }; // (CAP_ALL: we haven't got one)

static bool send(void *packet, size_t size, cap_id *cap){
	if(!ipc_reply(engine, packet, size, cap, (cap != NULL) ? 1 : 0)){
		printf("CONSOLE: couldn't talk to the graphics engine\n");
		return false;
	}
	return true;
}

// Let the graphics engine talk to this screen's driver
static bool lend(size_t output, cap_id driver, u32 width, u32 height){
	graphics_screen gs = {
		.header = { GRAPHICS_SCREEN, sizeof(gs) - sizeof(graphics_packet) },
		.screen = output + 1,
		.width = width,
		.height = height,
	};
	console_screen_lend csl = {
		.header = { CONSOLE_SCREEN_LEND, sizeof(csl) - sizeof(console_packet) },
	};
	cap_id caps[2]; // (ours, and the driver's)
	if(!create_cap(driver, caps)){
		printf("CONSOLE: couldn't make a cap for screen %u\n", (unsigned)output + 1);
		return false;
	}
	csl.cap = caps[1];
	if(!ipc_reply(driver, &csl, sizeof(csl), NULL, 0) || !send(&gs, sizeof(gs), &caps[0])){
		cap_destroy(caps[0]);
		return false;
	}
	return true;
}

bool windows_enter(const struct phys_con *pc){
	if(engine.id == CAP_ALL){
		engine = auth_get_service(GRAPHICS_SERVICE);
		if(engine.id == CAP_ALL){
			return false;
		}
	}
	graphics_enter ge = {
		.header = { GRAPHICS_ENTER, sizeof(ge) - sizeof(graphics_packet) },
		.screen = pc->output + 1,
		.user = pc->user,
	};
	_Static_assert(sizeof(ge.name) == sizeof(pc->username) && sizeof(ge.name) == sizeof(pc->last_name), "it fits");
	memcpy(ge.name, (pc->user != 0) ? pc->username : pc->last_name, sizeof(ge.name));
	ge.locked = pc->locked;
	if(!output_lend(pc->output, lend) || !send(&ge, sizeof(ge), NULL) || !output_mode(pc->output, console_windows)){
		return false;
	}
	windows_joined(pc);
	return true;
}

void windows_joined(const struct phys_con *pc){
	graphics_joined gj = {
		.header = { GRAPHICS_JOINED, sizeof(gj) - sizeof(graphics_packet) },
		.screen = pc->output + 1,
		.what = pc->joined,
	};
	send(&gj, sizeof(gj), NULL);
}

void windows_leave(const struct phys_con *pc){
	graphics_leave gl = {
		.header = { GRAPHICS_LEAVE, sizeof(gl) - sizeof(graphics_packet) },
		.screen = pc->output + 1,
	};
	if(engine.id != CAP_ALL){
		send(&gl, sizeof(gl), NULL);
	}
	output_mode(pc->output, console_append);
}

void windows_key(const struct phys_con *pc, u32 seat, const console_keypress *ck){
	graphics_key gk = {
		.header = { GRAPHICS_KEY, sizeof(gk) - sizeof(graphics_packet) },
		.screen = pc->output + 1,
		.seat = seat + 1,
		.key = *ck,
	};
	send(&gk, sizeof(gk), NULL);
}

void windows_pointer(const struct phys_con *pc, u32 seat, const console_pointer *cp){
	graphics_pointer gp = {
		.header = { GRAPHICS_POINTER, sizeof(gp) - sizeof(graphics_packet) },
		.screen = pc->output + 1,
		.seat = seat + 1,
		.pointer = *cp,
	};
	send(&gp, sizeof(gp), NULL);
}

void windows_seat(const struct phys_con *pc, u32 seat, u32 state){
	graphics_seat gs = {
		.header = { GRAPHICS_SEAT, sizeof(gs) - sizeof(graphics_packet) },
		.screen = pc->output + 1,
		.seat = seat + 1,
		.state = state,
	};
	if(engine.id != CAP_ALL){
		send(&gs, sizeof(gs), NULL);
	}
}

void windows_lock(u32 user){
	graphics_lock gl = {
		.header = { GRAPHICS_LOCK, sizeof(gl) - sizeof(graphics_packet) },
		.user = user,
	};
	if(engine.id != CAP_ALL){
		send(&gl, sizeof(gl), NULL);
	}
}

bool windows_from_engine(cap_id from, const void *packet, size_t size){
	const graphics_locked *gl = packet;
	const graphics_login *in = packet;
	if(engine.id == CAP_ALL || from.id != engine.id){
		return false;
	}
	if(size == sizeof(*gl) && gl->header.type == GRAPHICS_LOCKED && gl->screen != 0){
		pc_windows_locked(gl->screen - 1, gl->locked != 0);
	}else if(size == sizeof(*in) && in->header.type == GRAPHICS_LOGIN && in->screen != 0 && in->user != 0){
		pc_windows_login(in->screen - 1, in->user, in->name);
	}else{
		printf("CONSOLE: not sure what the graphics engine means (0x%x)\n", (unsigned)gl->header.type);
	}
	return true;
}

void windows_engine_gone(cap_id cap){
	if(engine.id == CAP_ALL || cap.id != engine.id){
		return;
	}
	printf("CONSOLE: the graphics engine has gone\n");
	engine.id = CAP_ALL;
	output_lend_again(); // (to the next one)
	pc_windows_gone();
}
