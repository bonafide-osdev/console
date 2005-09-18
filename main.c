#include "os.h"
#include "vmlayout.h"
#include "string.h"
#include "stdio.h"
#include "diag.h"
#include "types.h"
#include "io.h"
#include "malloc.h"
#include "threads.h"
#include "locks.h"

#include "console/console.h"

#include "vc.h"

// Big enough for any message the console takes
#define BUFFER_SIZE (CONSOLE_MESSAGE_MAX + 1)

void entry(void)
{
	set_ipc_name("console");
	
	vcs_init();
	
//	init();
	
	char* buffer = (char*)malloc(BUFFER_SIZE);
	console_vc_create_t *vc_create = (console_vc_create_t *)buffer;
	
	while( 1 )
	{
		// Clear the buffer first: senders needn't null terminate, and
		// malloc's memory isn't zeroed
		memset( buffer, 0, BUFFER_SIZE );
		struct ipc_mesg ipc_in = { .to = INVALID_PID, .copy_data = buffer, .copy_length = BUFFER_SIZE - 1 };
		receive_ipc( &ipc_in );
		pid_t sender = ipc_in.to;
		
		switch( ipc_in.message )
		{
		case CODE_console_device_register:;
			console_device_register_t *vc_device = (console_device_register_t *)buffer;
			vc_reg_device(sender , vc_device->max_size , vc_device->id);
			break;
		case CODE_console_print:;
			console_print_t* printmsg = (console_print_t*)buffer;
			if (printmsg->data_length < BUFFER_SIZE - sizeof(console_print_t))
				printmsg->data[printmsg->data_length] = '\0';
			vc_print(printmsg , sender);
			break;
		case CODE_move_cursor:;
			console_cursor_move_t* cursormov = (console_cursor_move_t*)buffer;
			vc_move_cursor(cursormov , sender);
			break;
		case VC_dev_move_cur:;
			console_cursor_update_t *ccu = (console_cursor_update_t *)buffer;
			if(check_device(sender,ccu->did)){
				set_cursor(ccu,sender);
			}
			break;
		case CODE_console_get:;
			int *console_id = (int *)buffer;
			int a = get_key(*console_id,sender);
			if(a != 0){	// (0: no key yet; the console answers when one comes)
				post_ipc(sender,0,&a,sizeof(int),NULL,0);
			}
			break;
		case CODE_keypress:;
			vc_keypress((console_keypress_t *)buffer, sender);
			break;
		case CODE_console_vc_create:;
			vc_create->name[sizeof(vc_create->name) - 1] = '\0';
			console *new_console = vc_create_console(sender, vc_create->console_size, vc_create->name);
			post_ipc(sender, CODE_console_vc_create, new_console, sizeof(console), NULL, 0);
			free(new_console);
			break;
		case CODE_console_device_auth:; // maybe we shouldnt do this this way , maybe console should create a fake virtual console to run login with , just maybe
			console_device_auth_t *dev_auth = (console_device_auth_t *)buffer;
			if(check_device(sender,dev_auth->id)){
				if(vc_set_user_device(sender,dev_auth)){
					post_ipc(sender, VC_authorized, NULL, 0, NULL, 0);
				}else{
					post_ipc(sender, VC_not_authorized, NULL, 0, NULL, 0);
				}
			}
			break;
		case CODE_console_device_control:;
			console_device_control_t *dev_control = (console_device_control_t *)buffer;
			if(check_device(sender,dev_control->id)){ // make sure the device is reg'd
				printf_bochs("dev_control->value = %i\n", (int)dev_control->value);
				device_control(sender,dev_control);
			}
			break;
		default:
			printf_bochs("got message with code = %i (0x%x)\n", (int)ipc_in.message, (unsigned)ipc_in.message);
			break;
		}
	}
}
