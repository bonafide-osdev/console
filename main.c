#include "os.h"
#include "vmlayout.h"
#include "string.h"
#include "types.h"
#include "io.h"
#include "malloc.h"
#include "threads.h"

#include "screen.h"
#include "vc.h"

static void init(void) {
	grab_ioports(0xe9, 1);
	
	vc_init();
	if(screen_init() == -1) {
		// uhoh
		outportb(0xe9,'!');
		exit_thread();
	}
}

#define BUFFER_SIZE 1024

void entry(void) {
	u32 code;
	set_ipc_name("console");

	init();

	char * buffer = (char *) malloc(BUFFER_SIZE);

	while(1) {
		thread_num sender;
		
		// Clear the buffer first: senders needn't null terminate, and
		// malloc's memory isn't zeroed
		memset(buffer, 0, BUFFER_SIZE);
		receive_ipc(&sender, &code, buffer, BUFFER_SIZE - 1, NULL, 0);

		// Make sure the string's null terminated
		buffer[BUFFER_SIZE - 1] = 0;

		if (code == 0)
			out(buffer);
		//else if (code == 1) /* THIS IS B0RKED! */
			// We'll happily let anyone else have the screen if they ask us
			// at the moment
		//	give_screen_to(sender);
		else if (code == 2) // Switch VC
			switch_vc(buffer[0]);
		else
			out("I got an unknown IPC from someone\n");
	}
}
