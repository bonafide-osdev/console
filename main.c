#include "os.h"
#include "vmlayout.h"
#include "string.h"
#include "stdio.h"
#include "types.h"
#include "io.h"
#include "malloc.h"
#include "threads.h"
#include "locks.h"

#include "console.h"

#include "vc.h"

// Big enough for any message the console takes
#define BUFFER_SIZE (CONSOLE_MESSAGE_MAX + 1)

void entry(void)
{
	u32 code;
	set_ipc_name("console");
	
#ifdef OUT_BOCHS
	grab_ioports(0xe9, 1);	// print_vcon_c copies everything printed there
#endif
	vcs_init();
	
//	init();
	
	char* buffer = (char*)malloc(BUFFER_SIZE);
	console_vc_create_t *vc_create = (console_vc_create_t *)buffer;
	char debug[128];
	
	while( 1 )
	{
		thread_num sender;
		
		// Clear the buffer first: senders needn't null terminate, and
		// malloc's memory isn't zeroed
		memset( buffer, 0, BUFFER_SIZE );
		receive_ipc( &sender, &code, buffer, BUFFER_SIZE - 1, NULL, 0 );
		
		switch( code )
		{
		case CODE_console_device_register:;
			char string[150];
			console_device_register_t *vc_device = (console_device_register_t *)buffer;
			snprintf(string,sizeof(string),"vc_reg_dev( 0x%x:0x%x , %u x %u , 0x%x ); ",(unsigned)sender.pid , (unsigned)sender.tid , (unsigned)vc_device->max_size.x , (unsigned)vc_device->max_size.y , (unsigned)vc_device->id);
			e9_print(string);
			vc_reg_device(sender , vc_device->max_size , vc_device->id);
			break;
		case CODE_console_print:;
			console_print_t* printmsg = (console_print_t*)buffer;
			if (printmsg->data_length < BUFFER_SIZE - sizeof(console_print_t))
				printmsg->data[printmsg->data_length] = '\0';
			vc_print(printmsg , sender);
			break;
		case CODE_console_get:;
			int *console_id = (int *)buffer;
			int a = get_key(*console_id);
			send_ipc(sender,0,&a,sizeof(int),NULL,0);
			break;
		case CODE_keypress:;
			vc_keypress((console_keypress_t *)buffer, sender);
			break;
		case CODE_console_vc_create:;
			vc_create->name[sizeof(vc_create->name) - 1] = '\0';
			console *new_console = vc_create_console(sender, vc_create->console_size, vc_create->name);
			send_ipc(sender, code, new_console, sizeof(console), NULL, 0);
			free(new_console);
			break;
		case CODE_console_device_auth:; // maybe we shouldnt do this this way , maybe console should create a fake virtual console to run login with , just maybe
			console_device_auth_t *dev_auth = (console_device_auth_t *)buffer;
			if(check_device(sender,dev_auth->id)){
				if(vc_set_user_device(sender,dev_auth)){
					send_ipc(sender, VC_authorized, NULL, 0, NULL, 0);
				}else{
					send_ipc(sender, VC_not_authorized, NULL, 0, NULL, 0);
				}
			}
			break;
		case CODE_console_device_control:;
			console_device_control_t *dev_control = (console_device_control_t *)buffer;
			snprintf(debug,sizeof(debug),"dev_control from 0x%x:0x%x (%i) mode = %s value = %i\n",(unsigned)sender.pid,(unsigned)sender.tid,(int)dev_control->id,dev_control->function == console_control_change ? "change" : "list" , (int)dev_control->value);
			e9_print(debug);
			if(check_device(sender,dev_control->id)){ // make sure the device is reg'd
				device_control(sender,dev_control);
			}else{
				e9_print("console: device not registered\n");
			}
			break;
		default:
			break;
		}
	}
}
