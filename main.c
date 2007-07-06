//              ---- main.c ----
// this source code (making up part of the console engine)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "sys/os.h"
#include "extra/diag.h"
#include "extra/threads.h"
#include "auth/auth.h"
#include "vc.h"
#include "lc.h"

int main(void){
	set_description("console");
	if(!vcs_init()){
		printf("CONSOLE: could not start, vcs_init() failed\n");
		return 1;
	}
	bool local = auth_init_connect() && lc_init();
	printf("CONSOLE: started\n");
	if(local){
		// Its thread carries on. (This one mustn't wait for messages: it could
		// get auth's answers to the other)
		exit_thread();
	}
	printf("CONSOLE: there isn't a local one\n"); // (others can still use it)

	while(1){
		// (there's nothing to do yet)
		cap_id from = { CAP_ALL };
		char message;
		if(ipc_recv(&from, &message, sizeof(message), NULL, 0, true) == 0){
			yield();
		}
	}
}
