#include "malloc.h"
#include "types.h"
#include "string.h"

#include "vc.h"
#include "screen.h"

#ifdef OUT_SCREEN
static vconsole_t *console_0;
static vconsole_t *console_end;
static int total_vc = 0; 
vconsole_t *curr_vc;
#endif

void switch_vc(int vc_num)
{
	vconsole_t *tmp = console_0;
	if(vc_num < 0 || vc_num > total_vc)
		return;
	save();
	for(; vc_num != 0; vc_num--)
		tmp = tmp->next;
	curr_vc = tmp;
	reload();
}

static void create_console(int size)
{
	if(console_end == NULL)
		return; //uhoh
	
	console_end->next = (vconsole_t *)malloc(sizeof(vconsole_t));
	console_end = console_end->next;
	
	console_end->size = size;
	console_end->screen = (char *)malloc(console_0->size);
	memsetw(console_end->screen, 0x720, size / 2); // a blank screen
	console_end->xpos = 0;
	console_end->ypos = 0;
	console_end->attrib = 7;
	console_end->next = NULL;
	total_vc++;
}

void vc_init(void)
{
	int i;
	
	console_end = console_0 = (vconsole_t *)malloc(sizeof(vconsole_t));
	
	console_0->size = MAX_X*MAX_Y*2;
	console_0->screen = (char *)malloc(console_0->size);
	console_0->xpos = 0;
	console_0->ypos = 0;
	console_0->attrib = 7;
	console_0->next = NULL;
	
	curr_vc = console_0;
	
	for(i=0; i <= NUM_CONSOLES; i++)
		create_console(MAX_X*MAX_Y*2);
	
}
