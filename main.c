//              ---- main.c ----
// this source code (making up part of the console engine)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "os/os.h"
#include "extra/diag.h"
#include "vc.h"
#include "lc.h"

void entry(void){
	if(!vcs_init()){
		debug_printf("CONSOLE: could not start, vcs_init() failed\n");
		return;
	}
	if(!lc_init()){
		debug_printf("CONSOLE: there isn't a local one\n"); // (others can still use it)
	}
	debug_printf("CONSOLE: started\n");

	while(1){
		yield(); // (there's nothing to do yet)
	}
}
