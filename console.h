//              ---- console.h ----
// this source code (making up part of the console engine)
// is copyright 2007 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#ifndef console_h
#define console_h

#include "sys/types.h"
#include "sys/cap.h"
#include "console/console.h"

// Keyboards and screens have ids (places in a list, from 0). Their drivers are told
// one more than that

// A driver has told us about a keyboard, or a screen
bool input_add(cap_id driver, u32 drivid);
bool output_add(cap_id driver, u32 drivid);
// Its driver has ended. If it's started again, what it had is still the same one
void input_driver_gone(cap_id driver);
void output_driver_gone(cap_id driver);

// A key was pressed
void input_key(cap_id from, const console_keypress *ck);

// Can a keyboard be paired with this screen ?
bool output_can_pair(size_t id);
// Pair them, which makes a physical console. false: it didn't work
bool output_pair(size_t input, size_t output, size_t *pc);

// Print on a screen
bool output_print(size_t id, const char *text, size_t length);
bool output_cls(size_t id);
bool output_draw(size_t id, size_t x, size_t y, const char *text, size_t length);

#endif
