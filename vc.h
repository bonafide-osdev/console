//              ---- vc.h ----
// this source code (making up part of the console engine)
// is copyright 2006, 2027 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

#ifndef vc_h
#define vc_h

#include "sys/types.h"
#include "sys/cap.h"
#include "auth/auth.h"
#include "console/console.h"
#include "loader/start.h"

struct keypress {
	u32 keymasks; // CONSOLE_KP_*
	u8 scancode;
	u8 value; // its char
};

#define KEYS 64 // how many can wait for the program to get them
#define OLD_ROWS 500

struct virt_con {
	u64 uid; // unique id for this virtual console
	char *text; // what's on it: size.y rows of size.x characters
	char *old; // the rows that went off the top of that: the last OLD_ROWS (NULL: none have)
	size_t old_first, old_count; // (they go around)
	u8 *runs_on; // for each row, was it full, and what's on the next is the rest of it ?
	u8 old_runs_on[OLD_ROWS]; // (and for each of the old ones)
	struct keypress keys[KEYS]; // the ones that the program hasn't got yet
	size_t key_first; // (they go around)
	size_t key_count;
	char *typed; // what's to be typed after those (NULL: nothing)
	size_t typed_at, typed_length;
	size_2d size; // size the application considers the console to be
	size_2d cur; // where the cursor is inside the console (x is size.x once a row is full)
	bool drawn; // has it been printed on at a place ? (its rows are then the screen's too)
	cap_id app; // which application can write to this console
	u32 user; // whose it is
	bool waiting; // is the program waiting for a keypress ?
	char *name; // the name of this vc (displayed when user is given choice of consoles)
};

typedef enum { pc_login_user, pc_login_pass, pc_menu, pc_app, pc_vc, pc_windows, pc_locked } pc_state;

struct phys_con {
	pc_state state; // what are keys for ?
	char username[32]; // who they say they are (ended by a 0, as auth wants)
	char password[64]; // (all 0s as soon as possible)
	size_t user_length;
	u32 user; // who they are, once they've logged in (0: they haven't)
	size_t pass_length;
	char app[256]; // which application to start
	size_t app_length;
	bool starting; // has it started one, whose console it should go to ?
	size_t output; // which screen is it ? (ids from console.h)
	u32 joined; // and what is there to use it with ? (GRAPHICS_HAS_*)
	char last_name[32]; // who logged in there last (ended by a 0)
	size_2d size; // how big is this console really ?
	struct virt_con *vc; // which virtual console is it looking at ? (NULL: none. Others can be looking at it too)
	bool locked; // its user has to give their password before anything else (with pc_windows, that's up to the graphics engine)
	struct virt_con *hidden; // (pc_locked) and then it's looking at this (NULL: the menu)
	u64 used_at; // when a key or a mouse was last used there
	u64 returns_at; // since when has it been waiting for a graphics engine, to have its windows or the login screen (back) ? (0: it isn't)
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
void vc_print(cap_id from, const console_output *co, size_t length); // a program prints on its console (vc_io.c)
void vc_get_input(cap_id from, const console_get_input *cgi); // a program wants a key
void vc_add_keypress(struct virt_con *vc, const console_keypress *ck); // there's a key for its program
void vc_add_text(struct virt_con *vc, const char *text, size_t length); // and this many
void vc_show(const struct virt_con *vc, const struct phys_con *pc); // print all that's on it, on this physical console (which is clear)
struct virt_con *vc_find(cap_id from, console id); // NULL: they don't have one with that id
bool vc_resize(struct virt_con *vc, size_2d size); // (size.c) false: it can't be that size, and is still the old one
void vc_redraw(const struct virt_con *vc); // on every physical console that's looking at it
void vc_destroy(cap_id from, console id); // a program doesn't want its console any more
void vc_owner_gone(cap_id owner); // a program has ended, so its consoles go too
bool vc_user_add(u32 uid, struct virt_con *c); // this virtual console (c) is owned by the user
bool pc_user_add(u32 uid, struct phys_con *c); // this physical console (c) is controlled by the user
void pc_user_del(u32 uid, const struct phys_con *c); // and now it isn't
// (these are still to be written)
bool vc_cursor_move(cap_id from, console *con, size_2d to); // move the cursor on (con) to (to) as told by (from)

// caps.c: which user has each program that can talk to us
bool cap_pair(cap_id cap, u32 uid); // (from auth)
u32 cap_find_uid(cap_id cap); // 0: it hasn't become one
void cap_unpair(cap_id cap);

// device (physical console) side
bool pc_create_console(size_t output, size_t *id); // add a new physical console to the system
void pc_joined(size_t id, u32 what); // there's a keyboard or a mouse for it now (GRAPHICS_HAS_*)
void pc_do_login(size_t id); // prompt for login on the console
void pc_redraw(size_t id); // its screen was cleared
void pc_print(const struct phys_con *pc, const char *text, size_t length);
void pc_draw(const struct phys_con *pc, size_t x, size_t y, const char *text, size_t length);
void pc_clear(const struct phys_con *pc);
void pc_app_started(const loader_start *ls); // loader has said if it could start a program
void pc_vc_new(struct virt_con *vc); // a program has made this, so whoever started it can see it
void pc_vc_gone(const struct virt_con *vc); // this is about to go, so the physical consoles that look at it can't
void pc_add_input(size_t id, u32 seat, const console_keypress *ck); // a key was pressed on this physical console, or let go
bool pc_add_pointer(size_t id, u32 seat, const console_pointer *cp); // a mouse was used there. false: nothing there wants it
void pc_screen_ready(size_t id); // its screen can show windows
bool pc_shows_windows(size_t id);
size_t pc_screen(size_t id); // which screen it has
void pc_seat(size_t id, u32 seat, u32 state); // a seat there is new, or gone (GRAPHICS_SEAT_*)
void pc_windows_gone(void); // the graphics engine has ended
void pc_windows_login(size_t output, u32 user, const char *name); // someone's logged in there, with its login screen (0: or out)
void pc_windows_locked(size_t output, bool locked); // or it's locked this screen (or not any more)
void pcs_lock(u32 user); // lock all that this user is looking at
void pcs_return(void); // give those whose graphics engine stopped their windows back, if there's another now
void pcs_check_time(void); // lock those that have been left for too long

// windows.c: what the graphics engine is told
bool windows_enter(const struct phys_con *pc); // its user wants to see their windows (or nobody has logged in: it asks who they are)
void windows_joined(const struct phys_con *pc);
void windows_leave(const struct phys_con *pc);
void windows_key(const struct phys_con *pc, u32 seat, const console_keypress *ck);
void windows_pointer(const struct phys_con *pc, u32 seat, const console_pointer *cp);
void windows_seat(const struct phys_con *pc, u32 seat, u32 state);
void windows_engine_gone(cap_id cap); // (if it was that)
void windows_lock(u32 user); // lock what they have, at every screen that shows windows
bool windows_from_engine(cap_id from, const void *packet, size_t size); // is this from it ? If so, do what it says

// views.c: consoles that programs show somewhere else
void view_ask(cap_id from, const console_view *cv);
void view_key(cap_id from, const console_view_key *cvk);
void view_back(cap_id from, const console_view_back *cvb);
void view_size(cap_id from, const console_view_size *cvs);
void view_type(cap_id from, const console_view_type *cvt, size_t length);
void views_moved(const struct virt_con *vc); // its rows have all moved up by one
bool views_new(struct virt_con *vc, u64 place); // this was created for that place. true: it's there now
void views_changed(const struct virt_con *vc); // something was printed on it
void views_vc_gone(const struct virt_con *vc); // it's about to go
void views_owner_gone(cap_id owner); // a program has ended

#endif
