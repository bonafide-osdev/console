#include "string.h"
#include "console.h"
#include "io.h"
#include "vc.h"

/*****************************************************************************
returns 0 and sets 'data' if byte available,
else returns -1
*****************************************************************************/
int deq(queue_t *q, unsigned char *data)
{
/* if out_ptr reaches in_ptr, the queue is empty */
	if(q->out_ptr == q->in_ptr)
		return -1;
	*data = q->data[q->out_ptr++];
	if(q->out_ptr >= q->size)
		q->out_ptr = 0;
	return 0;
}
/*****************************************************************************
returns 0 if byte stored in queue,
else returns -1 if queue is full
*****************************************************************************/
int inq(queue_t *q, unsigned char data)
{
	unsigned i;
	if(data != '\b'){
		i = q->in_ptr + 1;
		if(i >= q->size)
			i = 0;
	/* if in_ptr reaches out_ptr, the queue is full */
		if(i == q->out_ptr)
			return -1;
		q->data[q->in_ptr] = data;
		q->in_ptr = i;
		return 0;
	}else{ // should delete last char if backspace is pressed before data read (otherwise will queue backspace)
		if(q->in_ptr == q->out_ptr){ // oops no data: queue the backspace
			i = q->in_ptr + 1;
			if(i >= q->size)
				i = 0;
			q->data[q->in_ptr] = '\b';
			q->in_ptr = i;
			return 0;
		}
		if(q->in_ptr == 0)
			i = q->size - 1;
		else
			i = q->in_ptr - 1;
		q->in_ptr = i;
		return 0;
	}
}

// probably broken
static void scroll(vconsole_t *vcon, size_2d size){
	unsigned char *src;

	src = (unsigned char *)(vcon->screen + vcon->size.x); // line 2

	if(vcon->curr.y >= size.y){
		memcpy(vcon->screen, src , (vcon->size.x * (size.y - 1))); // move up
		memset((unsigned char *)(vcon->screen + vcon->size.x * (size.y - 1)),'\0',vcon->size.x);
		vcon->curr.y--;
	}
}

// yikes should work
static void print_vcon_c(vconsole_t *vcon, char c, size_2d size){
#ifdef OUT_BOCHS
	outb(0xE9, c);
#endif
	switch(c) {
	case '\n':
		vcon->curr.y++;
		vcon->curr.x = 0;
		break;
	case '\t':
		vcon->curr.x = (vcon->curr.x + 8) & ~(8 - 1);
		break;
	case '\b':
		// wont do this atm (get to it latter)
		break;
	case '\0':
		break;
	default:
		vcon->screen[vcon->curr.x + (vcon->curr.y * vcon->size.x)] = c;
		vcon->curr.x++;
		break;
	}
	if (vcon->curr.x >= size.x) {
		// Wrap on the console only: the debug port gets just what was printed
		vcon->curr.y++;
		vcon->curr.x = 0;
	}
	scroll(vcon , size);
}

// no idea how to track the size_2d of the first byte (but we can try)

size_2d print_vcon(vconsole_t *vcon, char *string, size_2d size){
	size_2d start;
	start.x = vcon->curr.x;
	start.y = vcon->curr.y;
	while(*string) {
		print_vcon_c(vcon,*string,size);
		if(*string == '\n'){
			start.y--;
			start.x = 0;
		}else{
			start.x++;
		}
		if(start.x > size.x){
			start.y--;
			start.x = 0;
		}
		string++;
	}
	return start;
}
