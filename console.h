//              ---- console.h ----
// this source code (making up part of the console engine)
// is copyright 2007 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

#ifndef console_h
#define console_h

#include "sys/types.h"
#include "sys/cap.h"
#include "console/console.h"

// Keyboards, mice and screens have ids (places in a list, from 0). Their drivers are told
// one more than that

// A driver has told us about a keyboard, a mouse, or a screen
bool input_add(cap_id driver, u32 drivid);
bool input_has_seats(size_t pc); // does anyone have a seat of their own there ?
bool pointer_add(cap_id driver, u32 drivid);
bool output_add(cap_id driver, u32 drivid);
// Its driver has ended. If it's started again, what it had is still the same one
void input_driver_gone(cap_id driver);
void output_driver_gone(cap_id driver);

// A key was pressed, or let go
void input_key(cap_id from, const console_keypress *ck);
// A mouse was used
void input_pointer(cap_id from, const console_pointer *cp);

// Can a keyboard be paired with this screen ?
bool output_can_pair(size_t id);
// Pair them, which makes a physical console if it isn't one. false: it didn't work
bool output_pair(size_t input, size_t output, size_t *pc);

// Say how to do that
bool output_ask_pair(size_t id);

// Print on a screen
bool output_print(size_t id, const char *text, size_t length);
bool output_cls(size_t id);
bool output_draw(size_t id, size_t x, size_t y, const char *text, size_t length);

// Its driver says that it can show pixels
void output_set_size(cap_id from, const console_screen_size *css);
bool output_has_size(size_t id);
// What the screen shows (a console_mode). This clears it, if it's text
bool output_mode(size_t id, u32 mode);
// Call this for the screen, if it hasn't been lent to the graphics engine already
bool output_lend(size_t id, bool (*lend)(size_t id, cap_id driver, u32 width, u32 height));
void output_lend_again(void); // none of them have

#endif
