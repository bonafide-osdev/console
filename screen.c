#include "os.h"
#include "types.h"
#include "io.h"

#include "screen.h"

// The console's own output, kept until lconsole shows the virtual consoles.
// lconsole owns the screen since svn r269, so this writes to the debug port
// only.

int screen_init(void) {
#ifdef OUT_BOCHS
	grab_ioports(0xe9, 1);
#endif
	return 0;
}

void out(char const *string) {
#ifdef OUT_BOCHS
	while(*string) {
		outportb(0xe9, *string);
		string++;
	}
#else
	(void)string;
#endif
}
