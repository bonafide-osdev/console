#include "os.h"
#include "vmlayout.h"
#include "string.h"
#include "types.h"
#include "io.h"
#include "malloc.h"
#include "threads.h"
#include "locks.h"

#include "console.h"

#include "vc.h"
#include "screen.h"

// Not called at the moment (screen_init grabs the ports itself)
static void __attribute__((unused)) init(void) {
	grab_ioports(0xe9, 1);
	
	vcs_init();
}

// Big enough for any message the console takes
#define BUFFER_SIZE (CONSOLE_MESSAGE_MAX + 1)

void entry(void)
{
	u32 code;
	set_ipc_name("console");
//	thread_num con_owner;
//	lock con_lock = initial_lock;
	
	screen_init();
	vcs_init();
	
	out( "Console started \n" );
//	init();
	
	char* buffer = (char*)malloc(BUFFER_SIZE);
	char *out_b = malloc(512);
	console_vc_create_t *vc_create = (console_vc_create_t *)buffer;
	
	while( 1 )
	{
		thread_num sender;
		
		// Clear the buffer first: senders needn't null terminate, and
		// malloc's memory isn't zeroed
		memset( buffer, 0, BUFFER_SIZE );
		receive_ipc( &sender, &code, buffer, BUFFER_SIZE - 1, NULL, 0 );
		
		switch( code )
		{
//		case CODE_console_device_register:
//			break;
		case CODE_console_print:;
			console_print_t* printmsg = (console_print_t*)buffer;
			if (printmsg->data_length < BUFFER_SIZE - sizeof(console_print_t))
				printmsg->data[printmsg->data_length] = '\0';
			out( printmsg->data );
			break;
		case CODE_console_vc_create:;
			vc_create->name[sizeof(vc_create->name) - 1] = '\0';
			console *new_console = vc_create_console(sender, vc_create->console_size, vc_create->name);
			send_ipc( sender , code , new_console , sizeof(console), NULL , 0);
			free(new_console);
			break;
		default:
			sprintf(out_b, "Console received %i as code from (%x:%x)\n", (int)code, (int)sender.pid, (int)sender.tid);
			out( out_b );
		}
	}
/*		// Make sure the string's null terminated
		buffer[BUFFER_SIZE - 1] = 0;

		
		// the old lock system required everyone to comply the new system is now forced upon you
		if (code == 0){
			if(sender.pid == con_owner.pid){ // processes can share the console
			} // else packet is rejected
		}
		//else if (code == 1) // THIS IS B0RKED!
			// We'll happily let anyone else have the screen if they ask us
			// at the moment
		//	give_screen_to(sender);
		else if (code == 2){ // Switch VC
		//	switch_vc(buffer[0]);
		}else if (code == 3){ // grab console
			if(con_lock == initial_lock){ // give them the lock
				grab_lock(&con_lock);
				con_owner.pid = sender.pid;
				con_owner.tid = sender.tid;
				send_ipc(sender,2,NULL,0,NULL,0); // you have console now
			}else{ // they will have to wait
				end_list->wanter.pid = sender.pid;
				end_list->wanter.tid = sender.tid;
				end_list->next = malloc(sizeof(struct con_want));
				end_list = end_list->next;
			}
		}else if(code == 4){ // release the lock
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
			}
		}
		else{
		}
		memset(buffer, 0, BUFFER_SIZE -1); // clear the buffer
	}
*/
}
