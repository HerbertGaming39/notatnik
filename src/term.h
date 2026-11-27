#ifndef LESSON_OS_TERM_H
#define LESSON_OS_TERM_H

#include <stdint.h>
#include <termios.h>

typedef struct {
    uint32_t ch;
    uint8_t fg;
    uint8_t bg;
    uint8_t bold;
} Cell;

typedef struct {
    Cell *cells;
    int width;
    int height;
    int cursor_x;
    int cursor_y;
    int cursor_on;
    int basic16;
    struct termios original;
    int active;
    unsigned char inbuf[512];
    int inlen;
} Term;

typedef enum {
    K_NONE = 0,
    K_CHAR,
    K_ENTER,
    K_TAB,
    K_BACKSPACE,
    K_ESC,
    K_UP,
    K_DOWN,
    K_LEFT,
    K_RIGHT,
    K_HOME,
    K_END,
    K_PGUP,
    K_PGDN,
    K_DELETE,
    K_F1,
    K_CTRL,
    K_MOUSE_WHEEL_UP,
    K_MOUSE_WHEEL_DOWN,
    K_MOUSE_CLICK,
    K_RESIZE
} KeyType;

typedef struct {
    KeyType type;
    uint32_t ch;
    int mx;
    int my;
} Key;

int term_start(Term *term);
void term_stop(Term *term);
void term_resize(Term *term);
void term_clear(Term *term, uint8_t fg, uint8_t bg);
void term_put(Term *term, int x, int y, uint32_t ch, uint8_t fg, uint8_t bg, int bold);
void term_puts(Term *term, int x, int y, int max_width, const char *text, uint8_t fg, uint8_t bg, int bold);
void term_fill(Term *term, int x, int y, int width, uint8_t fg, uint8_t bg);
void term_set_cursor(Term *term, int x, int y, int visible);
void term_present(Term *term);
Key term_next_key(Term *term, int timeout_ms);
int term_quit_requested(void);

#endif
