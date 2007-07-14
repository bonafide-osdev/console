//              ---- main.c ----
// this source code (making up part of the console engine)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "sys/os.h"
#include "extra/diag.h"
#include "auth/auth.h"
#include "devmgr/devmgr.h"
#include "vc.h"

int main(void){
	set_description("console");
	if(!vcs_init()){
		printf("CONSOLE: could not start, vcs_init() failed\n");
		return 1;
	}
	if(!auth_init_connect()){
		printf("CONSOLE: could not start, there's no auth\n");
		return 1;
	}
	if(!devmgr_init(auth_get_service("devmgr"))){
		printf("CONSOLE: could not start, there's no devmgr\n");
		return 1;
	}
	printf("CONSOLE: started\n");

	while(1){
		// (there's nothing to do yet)
		cap_id from = { CAP_ALL };
		char message;
		if(ipc_recv(&from, &message, sizeof(message), NULL, 0, true) == 0){
			yield();
		}
	}
}
