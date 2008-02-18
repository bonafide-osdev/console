//              ---- vc.h ----
// this source code (making up part of the console engine)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#ifndef vc_h
#define vc_h

#include "sys/types.h"
#include "sys/cap.h"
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
	u32 user; // whose it is
	cap_id wait; // which of the apps is waiting for a keypress (if any)
	struct phys_con *pc; // which console are we connected to for IO ?
	char *name; // the name of this vc (displayed when user is given choice of consoles)
};

typedef enum { pc_login_user, pc_login_pass, pc_menu, pc_app } pc_state;

struct phys_con {
	pc_state state; // what are keys for ?
	char username[32]; // who they say they are (ended by a 0, as auth wants)
	char password[64]; // (all 0s as soon as possible)
	size_t user_length;
	u32 user; // who they are, once they've logged in (0: they haven't)
	size_t pass_length;
	char app[256]; // which application to start
	size_t app_length;
	size_t input; // which keyboard is it ? (ids from console.h)
	size_t output; // and which screen ?
	size_2d size; // how big is this console really ?
	struct virt_con *vc; // which virtual console is currently connected to this device ?
};

struct user_cons {
	u32 uid; // which user is this ? (auth says)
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
struct user_cons *user_find(u32 uid); // their consoles. If they haven't had any, they're added
// application (virtual console) side
// create a virtual console for a program, which can be told about it. (It's its user's)
bool vc_create_console(cap_id owner, const console_create *cc, size_t name_length);
void vc_owner_gone(cap_id owner); // a program has ended, so its consoles go too
bool vc_user_add(u32 uid, struct virt_con *c); // this virtual console (c) is owned by the user
bool pc_user_add(u32 uid, struct phys_con *c); // this physical console (c) is controlled by the user
void pc_user_del(u32 uid, const struct phys_con *c); // and now it isn't
// (these are still to be written)
bool vc_print(cap_id from, console *con, size_t len, char *data); // print (data of length len) to console (con) from cap (from)
bool vc_cursor_move(cap_id from, console *con, size_2d to); // move the cursor on (con) to (to) as told by (from)
s32 vc_get(cap_id from, console *con); // get the first queued keypress on console (con) as told by (from)
size_t vc_gets(cap_id from, console *con, size_t mlen, u16 *buffer); // get the first (mlen or all if less) keypresses for the console (con) and dump them into (buffer) as told by (from)

// caps.c: which user has each program that can talk to us
bool cap_pair(cap_id cap, u32 uid); // (from auth)
u32 cap_find_uid(cap_id cap); // 0: it hasn't become one
void cap_unpair(cap_id cap);

// device (physical console) side
bool pc_create_console(size_t input, size_t output, size_t *id); // add a new physical console to the system
void pc_do_login(size_t id); // prompt for login on the console
void pc_add_input(size_t id, const console_keypress *ck); // a key was pressed on this physical console

#endif
