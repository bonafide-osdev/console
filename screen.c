#include "os.h"
#include "vmlayout.h"
#include "string.h"
#include "types.h"
#include "io.h"
#include "malloc.h"
#include "threads.h"

#include "vc.h"
#include "screen.h"

#define CUR_LOC (screen + (curr_vc->xpos + curr_vc->ypos * MAX_X) * 2)

#ifdef OUT_SCREEN
static volatile unsigned char *screen;
extern vconsole_t *curr_vc;
 
static void mov_csr(void);
static void scroll(void);
#endif

int screen_init(void) {
#ifdef OUT_SCREEN
	grab_ioports(0x03D4, 1);
	// First of all get the screen into our address space
	screen = (unsigned char *)grab_physical(0xB8000, MAX_X*MAX_Y*2);
	if (screen == NULL) {
		// err...
		outportb(0xe9,'!');
		return -1;
	}
	
	// We look for a character 255, which the kernel has put to tell us
	// where to start drawing on the screen.
	int x = 0, y = 0;
	while (y < MAX_Y) {
		if (*(screen + (x + y * MAX_X) * 2) == 255) {
			curr_vc->xpos = x;
			curr_vc->ypos = y;
			goto fm;
		} else
			x++;
		if (x >= MAX_X) {
			y++;
			x = 0;
		}
	}

	// Clear the screen
	cls();
	
	// set up vc0 & other vars
	curr_vc->xpos = 0;
	curr_vc->ypos = 0;
fm:
	curr_vc->attrib = 7;
	
	mov_csr();
	return 0;
#endif
}

void cls(void)
{
#ifdef OUT_SCREEN
	memsetw((void *)screen, 0x720, MAX_Y*MAX_X);
#endif
}

void find_mark(void)
{
	int x = 0, y = 0;
	while (y < MAX_Y) {
		if (*(screen + (x + y * MAX_X) * 2) == 255) {
			curr_vc->xpos = x;
			curr_vc->ypos = y;
			return;
		} else
			x++;
		if (x >= MAX_X) {
			y++;
			x = 0;
		}
	}
	curr_vc->xpos = 0;
	curr_vc->ypos = 0;
}

static void writech(unsigned char c) {
#ifdef OUT_SCREEN
	//if (*CUR_LOC != 255) // FIXME
	//	find_mark();
	switch(c) {
	case '\n':
		curr_vc->ypos++;
		curr_vc->xpos = 0;
		break;
	case '\t':
		curr_vc->xpos = (curr_vc->xpos + 8) & ~(8 - 1);
		break;
	case '\b':
		if (!curr_vc->xpos) {
			break;
		}
		curr_vc->xpos--;
		*CUR_LOC = ' ';
		break;
	case '\0':
		break;
	default:
		*CUR_LOC = c;
		*(CUR_LOC + 1) = curr_vc->attrib;
		curr_vc->xpos++;
		break;
	}
	if (curr_vc->xpos >= MAX_X) {
		writech('\n');
	}
	scroll();
	
	// Write the mark
	*CUR_LOC = 255;
#endif

#ifdef OUT_BOCHS
	outportb(0xe9, c);
#endif
}

void out(char const *string) {
	while(*string) {
		writech(*string);
		string++;
	}
	mov_csr();
}

void save(void)
{
	memcpy(curr_vc->screen, (unsigned char *)screen, curr_vc->size);
}

void reload(void)
{
	memcpy((unsigned char *)screen, curr_vc->screen, curr_vc->size);
	mov_csr();
}

void get_attrib(char *attrib) {
	*attrib = curr_vc->attrib;
}

void set_attrib(char attrib) {
	curr_vc->attrib = attrib;
}

void getxy(int *x, int *y) {
	*x = curr_vc->xpos;
	*y = curr_vc->ypos;
}

void setxy(int x, int y) {
	curr_vc->xpos = x;
	curr_vc->ypos = y;
}

/////////////////////////////////////////////////////////////////////////

static void scroll(void)
{
	unsigned char *src;

	src = (unsigned char *)(screen + (MAX_X * 2));	// line 2
	if (curr_vc->ypos >= MAX_Y) {
		/* copy up */
		memcpy((void *)screen, src, (MAX_Y - 1) * MAX_X * 2);
		
		/* blank the bottom */
		memsetw((unsigned char *)(screen + (MAX_Y - 1) * MAX_X * 2), 0x720, MAX_X);
		
		/* and move to it */
		curr_vc->ypos = MAX_Y - 1;
	}
}

static void mov_csr(void)
{
	unsigned short int offset;
	
	offset = curr_vc->xpos + curr_vc->ypos * MAX_X;
		
	outportb(0x03D4 + 0, 14);	/* MSB of offset to CRTC reg 14 */
	outportb(0x03D4 + 1, offset >> 8);
	outportb(0x03D4 + 0, 15);	/* LSB of offset to CRTC reg 15 */
	outportb(0x03D4 + 1, offset);
}
