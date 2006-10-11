//              ---- main.c ----
// this source code (making up part of the console engine)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "os/os.h"
#include "extra/diag.h"

void entry(void){
	debug_printf("CONSOLE: started\n");

	while(1){
		yield(); // (there's nothing to do yet)
	}
}
