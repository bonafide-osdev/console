//              ---- vc_io.c ----
// this source code (making up part of the console engine)
// is copyright 2006-2008 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

#include "stdlib.h"
#include "string.h"
#include "sys/os.h"

#include "vc.h"

static char *row(const struct virt_con *vc, size_t y){
	return vc->text + y * vc->size.x;
}

// The first row's about to go. (If there's no memory for that, it's gone)
static void keep_first(struct virt_con *vc){
	if(vc->old == NULL && (vc->old = malloc(vc->size.x * OLD_ROWS)) == NULL){
		return;
	}
	const size_t at = (vc->old_first + vc->old_count) % OLD_ROWS;
	memcpy(vc->old + at * vc->size.x, row(vc, 0), vc->size.x);
	vc->old_runs_on[at] = vc->runs_on[0];
	if(vc->old_count < OLD_ROWS){
		vc->old_count++;
	}else{
		vc->old_first = (vc->old_first + 1) % OLD_ROWS;
	}
	views_moved(vc);
}

// true: all of the rows have moved up
static bool next_line(struct virt_con *vc){
	vc->cur.x = 0;
	if(++vc->cur.y < vc->size.y){
		return false;
	}
	keep_first(vc);
	memmove(row(vc, 0), row(vc, 1), vc->size.x * (vc->size.y - 1)); // the first one goes
	memset(row(vc, vc->size.y - 1), ' ', vc->size.x);
	memmove(vc->runs_on, vc->runs_on + 1, vc->size.y - 1);
	vc->runs_on[vc->size.y - 1] = false;
	vc->cur.y--;
	return true;
}

// What's to be printed on the physical consoles that look at a virtual one
struct shown {
	const struct virt_con *vc;
	const struct phys_con *pc; // only this one (NULL: all of them)
	size_t length;
	char text[256];
};

static void flush(struct shown *s){
	for(size_t i = 0; i < vcsys->pc_count && s->length > 0; i++){
		const struct phys_con *pc = vcsys->pcs[i];
		if(pc->vc == s->vc && (s->pc == NULL || s->pc == pc)){
			pc_print(pc, s->text, s->length);
		}
	}
	s->length = 0;
}

static void show(struct shown *s, char c){
	if(s->length == sizeof(s->text)){
		flush(s);
	}
	s->text[s->length++] = c;
}

// Print a character. true: all of the rows have moved up. (Lines end where the virtual
// console's do, as the screen can be wider)
static bool put(struct virt_con *vc, struct shown *s, char c){
	bool moved = false;
	if(c == '\n'){
		moved = next_line(vc);
	}else if(c == '\b'){
		if(vc->cur.x == 0){
			return false;
		}
		row(vc, vc->cur.y)[--vc->cur.x] = ' ';
	}else{
		if(vc->cur.x == vc->size.x){
			vc->runs_on[vc->cur.y] = true;
			moved = next_line(vc);
			show(s, '\n');
		}
		row(vc, vc->cur.y)[vc->cur.x++] = c;
	}
	show(s, c);
	return moved;
}

// Do it all again, on every physical console that looks at this
void vc_redraw(const struct virt_con *vc){
	for(size_t i = 0; i < vcsys->pc_count; i++){
		const struct phys_con *pc = vcsys->pcs[i];
		if(pc->vc == vc){
			pc_clear(pc);
			vc_show(vc, pc);
		}
	}
}

static bool printable(char c){
	return c >= ' ' && c <= '~';
}

#define TAB 8

// Print after what's already there
static void print_stream(struct virt_con *vc, const char *data, size_t length){
	struct shown s = { .vc = vc };
	bool moved = false;
	for(size_t i = 0; i < length; i++){
		const char c = data[i];
		if(c == '\t'){
			do{
				moved |= put(vc, &s, ' ');
			}while(vc->cur.x % TAB != 0 && vc->cur.x < vc->size.x);
		}else if(c == '\n' || c == '\b' || printable(c)){
			moved |= put(vc, &s, c);
		}
	}
	flush(&s);
	if(moved && vc->drawn){ // (the screen can have more rows, so what's drawn isn't where it should be)
		vc_redraw(vc);
	}
}

// Draw some of a row
static void draw(const struct virt_con *vc, const struct phys_con *pc, size_t x, size_t y, size_t length){
	if(length > 0){
		pc_draw(pc, x, y, row(vc, y) + x, length);
	}
}

// Print at a place
static void print_block(struct virt_con *vc, size_t x, size_t y, const char *data, size_t length){
	const bool first = !vc->drawn;
	vc->drawn = true;
	if(x >= vc->size.x){
		return;
	}
	for(size_t i = 0; i < length && y < vc->size.y; y++, x = 0){
		const size_t start = x;
		while(i < length && x < vc->size.x && data[i] != '\n'){
			row(vc, y)[x++] = printable(data[i]) ? data[i] : ' ';
			i++;
		}
		if(i < length && data[i] == '\n'){
			i++;
		}
		for(size_t p = 0; p < vcsys->pc_count && !first; p++){
			if(vcsys->pcs[p]->vc == vc){
				draw(vc, vcsys->pcs[p], start, y, x - start);
			}
		}
	}
	if(first){
		vc_redraw(vc);
	}
}

void vc_print(cap_id from, const console_output *co, size_t length){
	struct virt_con *vc = vc_find(from, co->id);
	if(vc == NULL){
		return;
	}
	if(co->mode == console_output_stream){
		print_stream(vc, co->data, length);
	}else if(co->mode == console_output_block){
		print_block(vc, co->x, co->y, co->data, length);
	}
	views_changed(vc);
}

// How much of a row there is, without the spaces at the end
static size_t row_length(const struct virt_con *vc, size_t y){
	size_t length = vc->size.x;
	while(length > 0 && row(vc, y)[length - 1] == ' '){
		length--;
	}
	return length;
}

void vc_show(const struct virt_con *vc, const struct phys_con *pc){
	struct shown s = { .vc = vc, .pc = pc };
	for(size_t y = 0; y < vc->cur.y; y++){
		const size_t length = row_length(vc, y);
		for(size_t x = 0; x < length; x++){
			show(&s, row(vc, y)[x]);
		}
		show(&s, '\n');
	}
	for(size_t x = 0; x < vc->cur.x; x++){
		show(&s, row(vc, vc->cur.y)[x]);
	}
	flush(&s);
	// What's after the cursor was drawn: printing it would move the cursor
	for(size_t y = vc->cur.y; y < vc->size.y; y++){
		const size_t start = (y == vc->cur.y) ? vc->cur.x : 0;
		const size_t length = row_length(vc, y);
		draw(vc, pc, start, y, (length > start) ? length - start : 0);
	}
}

static void forget_typed(struct virt_con *vc){
	free(vc->typed);
	vc->typed = NULL;
	vc->typed_at = vc->typed_length = 0;
}

static bool any_keys(const struct virt_con *vc){
	return vc->key_count > 0 || vc->typed != NULL;
}

// (there is one)
static struct keypress take_key(struct virt_con *vc){
	struct keypress k = { 0, 0, 0 };
	if(vc->key_count > 0){
		k = vc->keys[vc->key_first];
		vc->key_first = (vc->key_first + 1) % KEYS;
		vc->key_count--;
	}else{
		k.value = vc->typed[vc->typed_at++];
		if(vc->typed_at == vc->typed_length){
			forget_typed(vc);
		}
	}
	return k;
}

// Give the program its next key. (none: it doesn't want to wait for one)
static void answer(struct virt_con *vc, bool have_key){
	console_input ci = {
		.header = { CONSOLE_GET_INPUT_US, sizeof(ci) - sizeof(console_packet) },
		.id = { vc->uid },
		.valid = have_key,
	};
	if(have_key){
		const struct keypress k = take_key(vc);
		ci.keymasks = k.keymasks;
		ci.scancode = k.scancode;
		ci.value = k.value;
	}
	vc->waiting = false;
	ipc_reply(vc->app, &ci, sizeof(ci), NULL, 0); // (if it can't, the program's gone)
}

void vc_get_input(cap_id from, const console_get_input *cgi){
	struct virt_con *vc = vc_find(from, cgi->id);
	if(vc == NULL){ // (it isn't theirs)
		const console_input ci = {
			.header = { CONSOLE_GET_INPUT_US, sizeof(ci) - sizeof(console_packet) },
			.id = cgi->id,
		};
		ipc_reply(from, (void *)&ci, sizeof(ci), NULL, 0);
	}else if(any_keys(vc) || cgi->poll || vc->waiting){
		answer(vc, any_keys(vc));
	}else{
		vc->waiting = true;
	}
}

void vc_add_keypress(struct virt_con *vc, const console_keypress *ck){
	if((ck->keymasks & CONSOLE_KP_CTRL) && (ck->value | 0x20) == 'c'){ // (Ctrl-C)
		forget_typed(vc);
	}
	if(vc->key_count == KEYS){
		return; // (the program isn't getting them)
	}
	vc->keys[(vc->key_first + vc->key_count++) % KEYS] = (struct keypress){ ck->keymasks, ck->scancode, ck->value };
	if(vc->waiting){
		answer(vc, true);
	}
}

void vc_add_text(struct virt_con *vc, const char *text, size_t length){
	const size_t left = vc->typed_length - vc->typed_at;
	char *all = (length <= CONSOLE_TYPE_WAITING - left) ? malloc(left + length) : NULL;
	size_t have = left;
	if(all == NULL){
		return; // (the program isn't getting them)
	}
	if(left > 0){
		memcpy(all, vc->typed + vc->typed_at, left);
	}
	for(size_t i = 0; i < length; i++){
		if(printable(text[i]) || text[i] == '\n' || text[i] == '\t'){ // (the others could be something like Escape)
			all[have++] = text[i];
		}
	}
	forget_typed(vc);
	if(have == 0){
		free(all);
		return;
	}
	vc->typed = all;
	vc->typed_length = have;
	if(vc->waiting){
		answer(vc, true);
	}
}
