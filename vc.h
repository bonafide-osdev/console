//              ---- vc.h ----
// this source code (making up part of the console engine)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#ifndef vc_h
#define vc_h

#include "os/types.h"
#include "os/cap.h"
#include "auth/auth.h"
#include "console/console.h"

struct line {
	size_t len;
	char data[];
};

struct keypress {
	u16 mods; // active modifiers (ctrl,alt,caps,shift,etc)
	u16 key; // ascii char, or scancode + 256
	struct keypress *next;
};

struct virt_con {
	u64 uid; // unique id for this virtual console
	struct line **lines; // all the lines of this console (not all may be visiable)
	struct keypress *keyb; // keypresses
	size_2d size; // size the application considers the console to be
	size_2d cur; // where the cursor is inside the console
	cap_id app; // which application can write to this console
	cap_id wait; // which of the apps is waiting for a keypress (if any)
	struct phys_con *pc; // which console are we connected to for IO ?
	char *name; // the name of this vc (displayed when user is given choice of consoles)
};

struct phys_con {
	cap_id IO; // which IPC pipe does the data go via ?
	size_2d size; // how big is this console really ?
	struct virt_con *vc; // which virtual console is currently connected to this device ?
};

struct user_cons {
	user_t user; // which user is this ?
	struct virt_con **vcs; // which virtual consoles do they own ?
	struct phys_con **pcs; // which physical consoles are they logged into ?
	size_t vc_count; // how many virtual consoles are there ?
	size_t pc_count; // how many physical consoles are there ?
};

struct vcs_sys {
	struct user_cons **ucs;
	struct virt_con **vcs;
	struct phys_con **pcs;
	size_t uc_count;
	size_t vc_count;
	size_t pc_count;
	u64 uidn; // next virtual console unique id
};

extern struct vcs_sys *vcsys;

bool vcs_init(void);
console *vc_create_console(cap_id owner, size_2d size, user_t user, char *name);
bool vc_user_add(user_t u, struct virt_con *c);

#endif
