#include "os.h"
#include "vmlayout.h"
#include "string.h"
#include "types.h"
#include "io.h"
#include "malloc.h"
#include "threads.h"
#include "locks.h"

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
	// Nobody owns the console to begin with
	thread_num con_owner = { INVALID_PID, INVALID_TID };
	lock con_lock = initial_lock;

	// Output from other processes while someone owns the console waits
	// here, in order, until it's released
	struct held_out {
		struct held_out *next;
		char text[];
	} *held = NULL, **held_end = &held;

	struct con_want {
		thread_num wanter;
		struct con_want *next;
	} *end_list, *want_list , *temp_list;
	end_list = want_list = malloc(sizeof(struct con_want));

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

		
		// the old lock system required everyone to comply the new system is now forced upon you
		if (code == 0){
			if(con_owner.pid == INVALID_PID || sender.pid == con_owner.pid){ // processes can share the console
				out(buffer);
			} else { // hold it until the owner's done
				struct held_out *h = malloc(sizeof(struct held_out) + strlen(buffer) + 1);
				if (h) {
					strcpy(h->text, buffer);
					h->next = NULL;
					*held_end = h;
					held_end = &h->next;
				}
			}
		}
		//else if (code == 1) /* THIS IS B0RKED! */
			// We'll happily let anyone else have the screen if they ask us
			// at the moment
		//	give_screen_to(sender);
		else if (code == 2) // Switch VC
			switch_vc(buffer[0]);
		else if (code == 3){ // grab console
			if(con_lock == initial_lock){ // give them the lock
				grab_lock(&con_lock);
				con_owner.pid = sender.pid;
				con_owner.tid = sender.tid;
				send_ipc(con_owner,2,NULL,0,NULL,0); // you have console now
			}else{ // they will have to wait
				end_list->wanter.pid = sender.pid;
				end_list->wanter.tid = sender.tid;
				end_list->next = malloc(sizeof(struct con_want));
				end_list = end_list->next;
			}
		}else if(code == 4 && sender.pid == con_owner.pid){ // release the lock (only the owner can)
			if(end_list != want_list){ // someone is waiting for the console
				// hold the lock and tell them they have the console now
				con_owner.pid = want_list->wanter.pid;
				con_owner.tid = want_list->wanter.tid;
				send_ipc(want_list->wanter,2,NULL,0,NULL,0); // you have console now
				temp_list = want_list->next;
				free(want_list);
				want_list = temp_list;
			}else{
				// no one else wants the console so release the lock
				release_lock(&con_lock);
				con_owner.pid = INVALID_PID;
				con_owner.tid = INVALID_TID;

				// and show what everyone else said meanwhile
				while (held) {
					struct held_out *h = held;
					out(h->text);
					held = h->next;
					free(h);
				}
				held_end = &held;
			}
		}
		else
			out("I got an unknown IPC from someone\n");
	}
}
