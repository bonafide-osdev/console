//              ---- vc_io.c ----
// this source code (making up part of the console engine)
// is copyright 2006-2008 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "string.h"
#include "sys/os.h"

#include "vc.h"

static char *row(const struct virt_con *vc, size_t y){
	return vc->text + y * vc->size.x;
}

static void next_line(struct virt_con *vc){
	vc->cur.x = 0;
	if(++vc->cur.y == vc->size.y){ // the first row goes
		memmove(row(vc, 0), row(vc, 1), vc->size.x * (vc->size.y - 1));
		memset(row(vc, vc->size.y - 1), ' ', vc->size.x);
		vc->cur.y--;
	}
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

// Print a character. (Lines end where the virtual console's do, as the screen can be wider)
static void put(struct virt_con *vc, struct shown *s, char c){
	if(c == '\n'){
		next_line(vc);
	}else if(c == '\b'){
		if(vc->cur.x == 0){
			return;
		}
		row(vc, vc->cur.y)[--vc->cur.x] = ' ';
	}else{
		if(vc->cur.x == vc->size.x){
			next_line(vc);
			show(s, '\n');
		}
		row(vc, vc->cur.y)[vc->cur.x++] = c;
	}
	show(s, c);
}

static struct virt_con *find_vc(cap_id from, console id){
	for(size_t i = 0; i < vcsys->vc_count; i++){
		struct virt_con *vc = vcsys->vcs[i];
		if(vc->uid == id.id && vc->app.id == from.id){ // (only its own program can use it)
			return vc;
		}
	}
	return NULL;
}

#define TAB 8

void vc_print(cap_id from, const console_output *co, size_t length){
	struct virt_con *vc = find_vc(from, co->id);
	if(vc == NULL || co->mode != console_output_stream){ // (blocks can't be printed yet)
		return;
	}
	struct shown s = { .vc = vc };
	for(size_t i = 0; i < length; i++){
		const char c = co->data[i];
		if(c == '\t'){
			do{
				put(vc, &s, ' ');
			}while(vc->cur.x % TAB != 0 && vc->cur.x < vc->size.x);
		}else if(c == '\n' || c == '\b' || (c >= ' ' && c <= '~')){
			put(vc, &s, c);
		}
	}
	flush(&s);
}

void vc_show(const struct virt_con *vc, const struct phys_con *pc){
	struct shown s = { .vc = vc, .pc = pc };
	for(size_t y = 0; y < vc->cur.y; y++){
		size_t length = vc->size.x;
		while(length > 0 && row(vc, y)[length - 1] == ' '){
			length--;
		}
		for(size_t x = 0; x < length; x++){
			show(&s, row(vc, y)[x]);
		}
		show(&s, '\n');
	}
	for(size_t x = 0; x < vc->cur.x; x++){
		show(&s, row(vc, vc->cur.y)[x]);
	}
	flush(&s);
}

// Give the program its next key. (none: it doesn't want to wait for one)
static void answer(struct virt_con *vc, bool have_key){
	console_input ci = {
		.header = { CONSOLE_GET_INPUT_US, sizeof(ci) - sizeof(console_packet) },
		.id = { vc->uid },
		.valid = have_key,
	};
	if(have_key){
		const struct keypress *k = &vc->keys[vc->key_first];
		ci.keymasks = k->keymasks;
		ci.scancode = k->scancode;
		ci.value = k->value;
		vc->key_first = (vc->key_first + 1) % KEYS;
		vc->key_count--;
	}
	vc->waiting = false;
	ipc_reply(vc->app, &ci, sizeof(ci), NULL, 0); // (if it can't, the program's gone)
}

void vc_get_input(cap_id from, const console_get_input *cgi){
	struct virt_con *vc = find_vc(from, cgi->id);
	if(vc == NULL){ // (it isn't theirs)
		const console_input ci = {
			.header = { CONSOLE_GET_INPUT_US, sizeof(ci) - sizeof(console_packet) },
			.id = cgi->id,
		};
		ipc_reply(from, (void *)&ci, sizeof(ci), NULL, 0);
	}else if(vc->key_count > 0 || cgi->poll || vc->waiting){
		answer(vc, vc->key_count > 0);
	}else{
		vc->waiting = true;
	}
}

void vc_add_keypress(struct virt_con *vc, const console_keypress *ck){
	if(vc->key_count == KEYS){
		return; // (the program isn't getting them)
	}
	vc->keys[(vc->key_first + vc->key_count++) % KEYS] = (struct keypress){ ck->keymasks, ck->scancode, ck->value };
	if(vc->waiting){
		answer(vc, true);
	}
}
