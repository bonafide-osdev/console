#ifndef __VC_H 
#define __VC_H

#define NUM_CONSOLES 4 // this does NOT include console 0

typedef struct vconsole_s {
	char *screen;
	int xpos, ypos;
	int attrib;
	int size;
	
	struct vconsole_s *next;
} vconsole_t;

void vc_init(void);
void switch_vc(int);

#endif
