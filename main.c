#define ROWS 24

// This thing prints stuff in response to IPCs :-)
// Actually, diag.c sends all print things through it,
// so it should be useful

// Also, it doesn't touch the last line (so that "test" can put spinny 
// things there :-) (change ROWS here and in kernel/diag.c to 25 to use all
// the screen)

#include "os.h"
#include "vmlayout.h"
#include "string.h"
#include "types.h"
#include "io.h"
#include "malloc.h"
#include "threads.h"

#ifdef OUT_SCREEN
static pointer offset = 0;
static unsigned char * screen;
#endif

// Find the 255 character mark on the screen
static pointer find_mark(void) {
	for (int i = 0; i < 160*ROWS; i += 2)
		if (screen[i] == 255)
			return i;

	// No mark here
	screen[0] = 255;
	return 0;
}


static void writech(unsigned char c) {
#ifdef OUT_SCREEN
	if (screen[offset] != 255)
		offset = find_mark();

	if (c == '\n') {
		screen[offset] = 0;

		offset -= offset % 160;
		offset += 160;
	} else {
		screen[offset] = c;
		offset += 2;
	}
	while (offset >= 80*ROWS*2) {
		offset -= 160;
		memcpy(screen, screen + 160, 80*(ROWS - 1)*2);

		for (int i = 0; i < 160; i += 2)
			screen[80*(ROWS - 1)*2 + i] = 0;
	}

	// Write the mark
	screen[offset] = 255;
#endif

#ifdef OUT_BOCHS
	outportb(0xe9, c);
#endif
}

static void out(char const *string){
	while(*string) {
		writech(*string);
		string++;
	}
}

static void find_start(void) {
#ifdef OUT_SCREEN
	// First of all get the screen into our address space
	screen = (unsigned char *)grab_physical(0xB8000, 160*25);
	if (screen == NULL) {
		// err...
		outportb(0xe9,'!');
		exit_thread(); }

	// We look for a character 255, which the kernel has put to tell us
	// where to start drawing on the screen.

	while (offset < 160*ROWS) {
		if ((unsigned char) screen[offset] == 255)
			return;
		else
			offset += 2;
	}

	// Clear the screen as the kernel doesn't seem to be using it
	offset = 0;

	for (int i = 0; i < 160*ROWS*2; i += 2) {
		screen[i] = 0;
		screen[i+1] = 7;
	}

	screen[offset] = 255;
#endif
}

static void give_screen_to(thread_num sender) {
#ifdef OUT_SCREEN
	// Send them our screen
	send_ipc(sender, 1, NULL, 0, screen, 160*25);
#else
	// They'd better do something themselves
	send_ipc(sender, 0, NULL, 0, NULL, 0);
#endif
}

#define BUFFER_SIZE 1024

void entry(void) {
	u32 code;
	set_ipc_name("console");

	find_start();

	char * buffer = (char *) malloc(BUFFER_SIZE);

#ifdef OUT_BOCHS
	grab_ioports(0xe9, 1);
#endif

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
		else if (code == 1)
			// We'll happily let anyone else have the screen if they ask us
			// at the moment
			give_screen_to(sender);
		else
			out("I got an unknown IPC from someone\n");
	}
}
