//              ---- size.c ----
// this source code (making up part of the console engine)
// is copyright 2026 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

// Making a virtual console another size. What was printed ends up where it would be if the console had always been that size, as far
// as there are old rows to do that with. If a program has drawn at places on it, its rows stay as they are, as they mean something

#include "stdlib.h"
#include "string.h"

#include "vc.h"

// The rows for the new size: the last of them, and they go around
struct rows {
	char *text;
	u8 *runs_on;
	size_t width, room; // (room: how many there are here)
	size_t at, x; // where the next character goes
};

static char *row_in(const struct rows *r, size_t y){
	return r->text + y % r->room * r->width;
}

static void next_row(struct rows *r, bool runs_on){
	r->runs_on[r->at % r->room] = runs_on;
	r->at++;
	r->x = 0;
	memset(row_in(r, r->at), ' ', r->width);
	r->runs_on[r->at % r->room] = false;
}

static void put(struct rows *r, char c){
	if(r->x == r->width){
		next_row(r, true);
	}
	row_in(r, r->at)[r->x++] = c;
}

// A row of the old size, from the first of the old ones to the one with the cursor
static const char *old_row(const struct virt_con *vc, size_t y, bool *runs_on){
	if(y < vc->old_count){
		const size_t at = (vc->old_first + y) % OLD_ROWS;
		*runs_on = vc->old_runs_on[at];
		return vc->old + at * vc->size.x;
	}
	*runs_on = vc->runs_on[y - vc->old_count];
	return vc->text + (y - vc->old_count) * vc->size.x;
}

static size_t length_of(const char *row, size_t width){
	while(width > 0 && row[width - 1] == ' '){
		width--;
	}
	return width;
}

// Put it all in rows of the new width, a line at a time
static void flow(const struct virt_con *vc, struct rows *r){
	const size_t last = vc->old_count + vc->cur.y;
	for(size_t y = 0; y <= last; y++){
		bool runs_on;
		const char *from = old_row(vc, y, &runs_on);
		const size_t length = (y == last) ? vc->cur.x : runs_on ? vc->size.x : length_of(from, vc->size.x);
		for(size_t x = 0; x < length; x++){
			put(r, from[x]);
		}
		if(y != last && !runs_on){
			next_row(r, false);
		}
	}
}

// Or keep each as it is, as far as it fits
static void copy(const struct virt_con *vc, struct rows *r, size_t height){
	const size_t rows = vc->old_count + ((vc->size.y < height) ? vc->size.y : height), width = (vc->size.x < r->width) ? vc->size.x : r->width;
	for(size_t y = 0; y < rows; y++){
		bool runs_on;
		memcpy(row_in(r, r->at), old_row(vc, y, &runs_on), width);
		if(y + 1 < rows){
			next_row(r, false);
		}
	}
	while(r->at + 1 < vc->old_count + height){
		next_row(r, false);
	}
}

bool vc_resize(struct virt_con *vc, size_2d size){
	if(size.x == 0 || size.x > CONSOLE_SIZE_MAX || size.y == 0 || size.y > CONSOLE_SIZE_MAX){
		return false;
	}
	if(size.x == vc->size.x && size.y == vc->size.y){
		return true;
	}
	struct rows r = { .width = size.x, .room = OLD_ROWS + size.y };
	r.text = malloc(r.width * r.room);
	r.runs_on = calloc(r.room, sizeof(*r.runs_on));
	char *text = malloc(size.x * size.y), *old = malloc(size.x * OLD_ROWS);
	u8 *runs_on = calloc(size.y, sizeof(*runs_on));
	if(r.text == NULL || r.runs_on == NULL || text == NULL || old == NULL || runs_on == NULL){
		free(r.text);
		free(r.runs_on);
		free(text);
		free(old);
		free(runs_on);
		return false;
	}
	memset(r.text, ' ', r.width);
	memset(text, ' ', size.x * size.y);
	if(vc->drawn){
		copy(vc, &r, size.y);
	}else{
		flow(vc, &r);
	}
	const size_t rows = r.at + 1, first = (rows > size.y) ? rows - size.y : 0; // (the first that's on the screen)
	const size_t kept = (first < OLD_ROWS) ? first : OLD_ROWS;
	for(size_t y = first; y < rows; y++){
		memcpy(text + (y - first) * size.x, row_in(&r, y), size.x);
		runs_on[y - first] = r.runs_on[y % r.room];
	}
	for(size_t y = 0; y < kept; y++){
		memcpy(old + y * size.x, row_in(&r, first - kept + y), size.x);
		vc->old_runs_on[y] = r.runs_on[(first - kept + y) % r.room];
	}
	free(r.text);
	free(r.runs_on);
	free(vc->text);
	free(vc->old);
	free(vc->runs_on);
	vc->text = text;
	vc->old = old;
	vc->runs_on = runs_on;
	vc->old_first = 0;
	vc->old_count = kept;
	if(vc->drawn){
		vc->cur.x = (vc->cur.x < size.x) ? vc->cur.x : size.x;
		vc->cur.y = (vc->cur.y < size.y) ? vc->cur.y : size.y - 1;
	}else{
		vc->cur = (size_2d){ r.x, r.at - first };
	}
	vc->size = size;
	vc_redraw(vc);
	return true;
}
