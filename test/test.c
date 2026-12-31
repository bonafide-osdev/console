// SPDX-FileCopyrightText: 2026 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

// Changing a virtual console's size, on Linux. It has to end up as another does that was always the size that it is now, however
// often it's changed and whatever's printed before, between and after. (It's built so that using the wrong memory stops it)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sys/os.h"
#include "vc.h"

static struct vcs_sys system_ = { 0 };
struct vcs_sys *vcsys = &system_;

// Nobody's looking at them
void pc_print(const struct phys_con *pc, const char *text, size_t length){ (void)pc; (void)text; (void)length; }
void pc_draw(const struct phys_con *pc, size_t x, size_t y, const char *text, size_t length){ (void)pc; (void)x; (void)y; (void)text; (void)length; }
void pc_clear(const struct phys_con *pc){ (void)pc; }
void views_moved(const struct virt_con *vc){ (void)vc; }
void views_changed(const struct virt_con *vc){ (void)vc; }
bool ipc_reply(cap_id cap, void *message, size_t size, cap_id *transfer, size_t transfer_max){
	(void)cap; (void)message; (void)size; (void)transfer; (void)transfer_max;
	return true;
}

static struct virt_con *found;
struct virt_con *vc_find(cap_id from, console id){ (void)from; (void)id; return found; }

static void failed(const char *why){
	printf("CONSOLE: FAIL: %s\n", why);
	exit(1);
}

static int between(int low, int high){
	return low + rand() % (high - low + 1);
}

static struct virt_con *make(size_t width, size_t height){
	struct virt_con *vc = calloc(1, sizeof(*vc));
	vc->text = malloc(width * height);
	memset(vc->text, ' ', width * height);
	vc->runs_on = calloc(height, 1);
	vc->size = (size_2d){ width, height };
	return vc;
}

static void drop(struct virt_con *vc){
	free(vc->text);
	free(vc->old);
	free(vc->runs_on);
	free(vc);
}

static void print(struct virt_con *vc, const char *text, size_t length, int x, int y){
	console_output *co = malloc(sizeof(*co) + length);
	*co = (console_output){ .mode = (x < 0) ? console_output_stream : console_output_block, .x = x, .y = y };
	memcpy(co->data, text, length);
	found = vc;
	vc_print((cap_id){ 0 }, co, length);
	free(co);
}

static const char *old_row(const struct virt_con *vc, size_t y){
	return vc->old + (vc->old_first + y) % OLD_ROWS * vc->size.x;
}

static void compare(const struct virt_con *a, const struct virt_con *b, bool all){
	if(a->size.x != b->size.x || a->size.y != b->size.y) failed("it isn't the size that was asked for");
	if(a->cur.x != b->cur.x || a->cur.y != b->cur.y) failed("the cursor's somewhere else");
	if(memcmp(a->text, b->text, a->size.x * a->size.y) != 0) failed("what's on it is wrong");
	if(memcmp(a->runs_on, b->runs_on, a->size.y) != 0) failed("a row that runs on doesn't, or one does");
	if(all && a->old_count != b->old_count) failed("there are too few old rows, or too many");
	for(size_t i = 1; i <= a->old_count && i <= b->old_count; i++){
		if(memcmp(old_row(a, a->old_count - i), old_row(b, b->old_count - i), a->size.x) != 0){
			if(all || i <= a->size.y) failed("an old row is wrong");
			return; // (the first of its line could have been lost)
		}
	}
}

static int printed(void){
	static char text[200000];
	size_t length = 0;
	const bool long_one = between(0, 4) == 0;
	const size_t least = 6;
	size_t widest = least, narrowest = CONSOLE_SIZE_MAX;
	size_2d size = { between(least, 90), between(1, 40) };
	struct virt_con *vc = make(size.x, size.y);
	for(int step = between(1, 12); step > 0; step--){
		const size_t from = length;
		for(int i = between(0, long_one ? 9000 : 700); i > 0 && length < sizeof(text); i--){
			// (spaces at the end of a line can't be told from there being nothing there, so there aren't any)
			const bool space = length > 0 && text[length - 1] == ' ';
			text[length++] = (!space && between(0, 30) == 0) ? '\n' : (between(0, 5) == 0) ? ' ' : between('!', '~');
		}
		print(vc, text + from, length - from, -1, 0);
		if(between(0, 4) != 0){
			size = (size_2d){ between(least, 90), between(1, 40) };
			if(!vc_resize(vc, size)) failed("it couldn't be that size");
		}
		widest = (size.x > widest) ? size.x : widest;
		narrowest = (vc->size.x < narrowest) ? vc->size.x : narrowest;
		struct virt_con *always = make(size.x, size.y);
		print(always, text, length, -1, 0);
		// (if there was ever more than the old rows have room for, some of it has gone)
		size_t rows = 1;
		for(size_t i = 0; i < length; i++) rows += text[i] == '\n';
		compare(vc, always, rows + length / least < OLD_ROWS);
		drop(always);
	}
	drop(vc);
	return 1;
}

// One that's been drawn on keeps its rows
static void drawn(void){
	const size_2d size = { between(1, 60), between(1, 30) }, to = { between(1, 60), between(1, 30) };
	struct virt_con *vc = make(size.x, size.y);
	char *before = malloc(size.x * size.y);
	for(int i = between(1, 20); i > 0; i--){
		char some[30];
		const int length = between(1, sizeof(some));
		for(int j = 0; j < length; j++) some[j] = between(' ', '~');
		print(vc, some, length, between(0, size.x), between(0, size.y - 1));
	}
	memcpy(before, vc->text, size.x * size.y);
	if(!vc_resize(vc, to)) failed("it couldn't be that size");
	for(size_t y = 0; y < to.y; y++) for(size_t x = 0; x < to.x; x++){
		if(vc->text[y * to.x + x] != ((x < size.x && y < size.y) ? before[y * size.x + x] : ' ')) failed("what was drawn has moved");
	}
	free(before);
	drop(vc);
}

int main(int argc, char **argv){
	if(argc != 3) return 2;
	srand(atoi(argv[1]));
	int count = 0;
	for(int i = 0; i < atoi(argv[2]); i++){
		count += printed();
		drawn();
	}
	struct virt_con *vc = make(80, 25);
	if(vc_resize(vc, (size_2d){ 0, 5 }) || vc_resize(vc, (size_2d){ 5, 0 }) || vc_resize(vc, (size_2d){ CONSOLE_SIZE_MAX + 1, 5 }) || vc->size.x != 80) failed("it can be a size that there isn't");
	drop(vc);
	printf("CONSOLE: PASS (%i of them)\n", count);
	return 0;
}
