//              ---- lc.h ----
// this source code (making up part of the console engine)
// is copyright 2007 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#ifndef lc_h
#define lc_h

#include "os/types.h"
#include "os/cap.h"

// The local console: this machine's screen and keyboard. This starts a thread for it.
// It asks auth who can log in
bool lc_init(cap_id auth);

#endif
