//              ---- views.c ----
// this source code (making up part of the console engine)
// is copyright 2026 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

// Virtual consoles that a program shows somewhere else, such as in a window. (See CONSOLE_VIEW_US.) It's told what's on one
// when it asks, so however much is printed there's never more than one answer waiting for it

#include "stdlib.h"
#include "string.h"
#include "sys/os.h"

#include "vc.h"

struct view {
	struct view *next;
	cap_id cap; // the program
	u32 user; // whose it is, so whose consoles it can show
	u64 place;
	struct virt_con *vc; // (NULL: there isn't one there)
	bool asked; // it's waiting for an answer
	bool changed; // since the last one
	size_t row; // the next that it hasn't been sent (0: it has them all)
};

static struct view *views = NULL;
static u64 next_place = 1;

static struct view *find(cap_id from, u64 place){
	struct view *v = views;
	while(v != NULL && (v->place != place || v->cap.id != from.id)){ // (only its own program can use it)
		v = v->next;
	}
	return v;
}

static void answer(struct view *v){
	const struct virt_con *vc = v->vc;
	const size_t width = (vc != NULL) ? vc->size.x : 0, height = (vc != NULL) ? vc->size.y : 0;
	const size_t most = (vc != NULL) ? CONSOLE_VIEW_TEXT / width : 0;
	if(v->changed && v->row == 0){
		v->changed = false; // (if it changes before it's all been sent, it's all sent again after that)
	}
	const size_t rows = (height - v->row < most) ? height - v->row : most, size = sizeof(console_view_answer) + rows * width;
	console_view_answer *a = calloc(1, size);
	if(a == NULL){
		return; // (the next time that something changes)
	}
	a->header = (console_packet){ CONSOLE_VIEW_US, size - sizeof(console_packet) };
	a->place = v->place;
	a->width = width;
	a->height = height;
	a->row = v->row;
	a->rows = rows;
	if(vc != NULL){
		a->cursor_x = vc->cur.x;
		a->cursor_y = vc->cur.y;
		strncpy(a->name, vc->name, sizeof(a->name) - 1);
		memcpy(a->text, vc->text + v->row * width, rows * width);
	}
	v->row = (v->row + rows < height) ? v->row + rows : 0;
	v->asked = false;
	ipc_reply(v->cap, a, size, NULL, 0); // (if it's gone, we'll hear)
	free(a);
}

static void answer_if_ready(struct view *v){
	if(v->asked && (v->changed || v->row != 0)){
		answer(v);
	}
}

void view_ask(cap_id from, const console_view *cv){
	const u32 user = cap_find_uid(from);
	struct view *v = (cv->place != 0) ? find(from, cv->place) : NULL;
	if(cv->place == 0 && user != 0 && (v = calloc(1, sizeof(*v))) != NULL){
		*v = (struct view){ .next = views, .cap = from, .user = user, .place = next_place++, .changed = true };
		views = v;
	}
	if(v == NULL){
		console_view_answer none = { .header = { CONSOLE_VIEW_US, sizeof(none) - sizeof(console_packet) } };
		ipc_reply(from, &none, sizeof(none), NULL, 0);
		return;
	}
	v->asked = true;
	answer_if_ready(v);
}

void view_key(cap_id from, const console_view_key *cvk){
	const struct view *v = find(from, cvk->place);
	const console_keypress ck = { .keymasks = cvk->keymasks, .value = cvk->value };
	if(v != NULL && v->vc != NULL && cvk->value != 0){
		vc_add_keypress(v->vc, &ck);
	}
}

static void set(struct view *v, struct virt_con *vc){
	v->vc = vc;
	v->changed = true;
	v->row = 0;
	answer_if_ready(v);
}

bool views_new(struct virt_con *vc, u64 place){
	for(struct view *v = views; v != NULL && place != 0; v = v->next){
		if(v->place == place && v->user == vc->user && v->vc == NULL){
			set(v, vc);
			return true;
		}
	}
	return false;
}

void views_changed(const struct virt_con *vc){
	for(struct view *v = views; v != NULL; v = v->next){
		if(v->vc == vc){
			v->changed = true;
			answer_if_ready(v);
		}
	}
}

void views_vc_gone(const struct virt_con *vc){
	for(struct view *v = views; v != NULL; v = v->next){
		if(v->vc == vc){
			set(v, NULL);
		}
	}
}

void views_owner_gone(cap_id owner){
	struct view **at = &views;
	while(*at != NULL){
		struct view *v = *at;
		if(v->cap.id == owner.id){
			*at = v->next;
			free(v);
		}else{
			at = &v->next;
		}
	}
}
