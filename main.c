// This thing prints stuff in response to IPCs :-)
// Actually, diag.c sends all print things through it,
// so it should be useful

// Also, it doesn't touch the last line (so that "test" can put spinny things there :-)

#include "os.h"
#include "vmlayout.h"
#include "string.h"
#include "types.h"
#include "io.h"
#include "malloc.h"

#define MEM_BASE SCREEN_START - 0xA0000

#ifdef OUT_SCREEN
static pointer offset = 0;
static char * screen = (char *)(MEM_BASE + 0xB8000);
#endif

static void writech(char c) {
#ifdef OUT_SCREEN

	if (c == '\n') {
		offset -= offset % 160;
		offset += 160;
	} else {
		screen[offset] = c;
		offset += 2;
	}
	while (offset >= 80*24*2) {
		offset -= 160;
		memcpy(screen, screen + 160, 80*23*2);

		for (int i = 0; i < 160; i += 2)
			screen[80*23*2 + i] = 0;
	}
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
	// We look for a character 255, which the kernel has put to tell us
	// where to start drawing on the screen.

	while (offset < 160*24) {
		if ((unsigned char) screen[offset] == 255)
			return;
		else
			offset += 2;
	}

	offset = 0;
	out("Couldn\'t find start of screen\n");
#endif
}

#define BUFFER_SIZE 1024

void entry(void) {
	u32 code;
	set_ipc_name("console");
	find_start();

	char * buffer = (char *) malloc(BUFFER_SIZE);

	while(1) {
		receive_ipc(NULL, &code, buffer, BUFFER_SIZE, NULL, 0);

		// Make sure the string's null terminated
		buffer[BUFFER_SIZE - 1] = 0;

		if (code == 0)
			out(buffer);
		else
			out("I got an unknown IPC from someone\n");
	}
}
