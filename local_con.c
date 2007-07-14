//              ---- local_con.c ----
// this source code (making up part of the console engine)
// is copyright 2007 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "sys/os.h"
#include "stdlib.h"
#include "string.h"
#include "extra/diag.h"
#include "extra/io.h"
#include <pthread.h>
#include "auth/auth.h"
#include "lc.h"

#define SCREEN 0xB8000
#define SCREEN_SIZE 0x1000 // (a page: 80 * 25 * 2 of it are used)
#define WIDTH 80
#define HEIGHT 25
#define COLOUR 0x1F // (white on blue)

static volatile u8 *screen;

static void lc_putc(int x, int y, char c){
	screen[(y * WIDTH + x) * 2] = c;
	screen[(y * WIDTH + x) * 2 + 1] = COLOUR;
}

static void lc_puts(int x, int y, const char *s){
	for(; *s != '\0' && x < WIDTH; s++, x++){
		lc_putc(x, y, *s);
	}
}

static void lc_cls(void){
	for(int i = 0; i < WIDTH * HEIGHT * 2; i++){
		screen[i] = 0;
	}
}

static void draw_box(int left, int top, int right, int bottom){
	for(int x = left; x <= right; x++){
		lc_putc(x, top, '*');
		lc_putc(x, bottom, '*');
	}
	for(int y = top; y <= bottom; y++){
		lc_putc(left, y, '*');
		lc_putc(right, y, '*');
	}
}

static void lc_draw_login(void){
	draw_box(0, 0, WIDTH - 1, HEIGHT - 1);
	draw_box(27, 8, 50, 16);
	lc_puts(28, 9, "    Welcome to BFOS   ");
	lc_puts(28, 10, " Please Ident  <Why?> ");
	lc_puts(28, 11, " Name:                ");
	lc_puts(28, 12, " <                  > ");
	lc_puts(28, 13, " Secret:              ");
	lc_puts(28, 14, " <                  > ");
	lc_puts(28, 15, " <Accept>     <Reset> ");
}

#define FIELD_LENGTH 18 // (they're this long on the screen)

static void lc_why_screen(void){
	// save screen
	u8 saved[WIDTH * HEIGHT * 2];
	for(size_t i = 0; i < sizeof(saved); i++){
		saved[i] = screen[i];
	}
	lc_cls();
	// display why
	draw_box(0, 0, WIDTH - 1, HEIGHT - 1);
	lc_puts(1, 1, "this system requires you to identify to protect your account");
	lc_puts(1, 2, "it may also require something other than your password");
	lc_puts(1, 3, "that could be a restriction on the time or date or the requirement of a device");
	lc_puts(1, 5, "Press enter to go back");
	while(lc_get_key() != '\n') ;
	// restore screen
	for(size_t i = 0; i < sizeof(saved); i++){
		screen[i] = saved[i];
	}
}

static bool lc_accept(const char *uname, const char *secret){
	const size_t size = sizeof(auth_packet) + sizeof(user_auth_t);
	printf("CONSOLE: attempting to ident as '%s'\n", uname);
	auth_packet *ap = calloc(1, size);
	if(ap == NULL){
		return false;
	}
	ap->type = AUTH_AUTH_USER;
	ap->data_length = sizeof(user_auth_t);
	user_auth_t *aau = (user_auth_t *)ap->data;
	_Static_assert(sizeof(aau->name) > FIELD_LENGTH && sizeof(aau->secret) > FIELD_LENGTH, "they fit");
	strcpy(aau->name, uname);
	strcpy(aau->secret, secret);
	bool success = ipc_send(auth_get_cap(), ap, size, NULL, 0) == size && ap->type == AUTH_AUTH_USER && aau->success;
	printf("CONSOLE: auth has said '%s' about this user\n", success ? "yes" : "no");
	free(ap);
	if(success){
		printf("CONSOLE: devmgr = 0x%x\n", (unsigned)auth_get_service("devmgr").id);
	}
	return success;
}

struct field {
	int x, y; // where it is
	char hide; // what to show for each letter (0: the letter)
	size_t length;
	char text[FIELD_LENGTH + 1];
};

static void field_key(struct field *f, unsigned char key){
	if(key > ' ' && key <= '~'){
		if(f->length < FIELD_LENGTH){
			lc_putc(f->x + f->length, f->y, f->hide ? f->hide : (char)key);
			f->text[f->length++] = key;
		}
	}else if(key == '\b' && f->length > 0){
		f->length--;
		lc_putc(f->x + f->length, f->y, ' ');
	}
	f->text[f->length] = '\0';
}

static void field_clear(struct field *f){
	while(f->length > 0){
		field_key(f, '\b');
	}
}

static void lc_login(void){
	struct field name = { .x = 30, .y = 12 };
	struct field secret = { .x = 30, .y = 14, .hide = '*' };
	// (tab goes to the next one)
	enum { why_p, name_p, secret_p, accept_p, reset_p, places } place = why_p;
	lc_draw_login();
	while(1){
		unsigned char key = lc_get_key();
		if(key == '\t'){
			place = (place + 1) % places;
			continue;
		}
		switch(place){
			case why_p:
				if(key == 'w' || key == 'W' || key == '\n'){
					lc_why_screen();
				}
				break;
			case name_p:
				field_key(&name, key);
				break;
			case secret_p:
				field_key(&secret, key);
				break;
			case accept_p:
				if(key == 'a' || key == 'A' || key == '\n'){
					if(lc_accept(name.text, secret.text)){
						return;
					}
					field_clear(&name);
					field_clear(&secret);
				}
				break;
			case reset_p:
				if(key == 'r' || key == 'R' || key == '\n'){
					field_clear(&name);
					field_clear(&secret);
				}
				break;
			default:
				break;
		}
	}
}

static void *lc_thread(void *unused){
	(void)unused;
	lc_cls();
	lc_login();
	lc_cls();
	return NULL;
}

bool lc_init(void){
	screen = palloc(SCREEN, SCREEN_SIZE);
	if(screen == NULL){
		printf("CONSOLE: can't have the screen\n");
		return false;
	}
	pthread_t thread;
	if(pthread_create(&thread, NULL, lc_thread, NULL) != 0){
		printf("CONSOLE: can't make a thread\n");
		return false;
	}
	pthread_detach(thread);
	return true;
}
