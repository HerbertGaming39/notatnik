#define _POSIX_C_SOURCE 200809L

#include "term.h"

#include <errno.h>
#include <locale.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <wchar.h>

static volatile sig_atomic_t resize_pending = 0;
static volatile sig_atomic_t quit_pending = 0;
static Term *active_term = NULL;

static void on_resize(int signal_number)
{
    (void)signal_number;
    resize_pending = 1;
}

static void on_quit(int signal_number)
{
    (void)signal_number;
    quit_pending = 1;
}

int term_quit_requested(void)
{
    return quit_pending != 0;
}

static void write_all(const char *data, size_t length)
{
    while (length > 0) {
        ssize_t written = write(STDOUT_FILENO, data, length);
        if (written <= 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
        data += written;
        length -= (size_t)written;
    }
}

static void write_str(const char *text)
{
    write_all(text, strlen(text));
}

typedef struct {
    char *data;
    size_t length;
    size_t capacity;
} OutBuf;

static int out_reserve(OutBuf *buf, size_t extra)
{
    if (buf->length + extra + 1 <= buf->capacity) {
        return 1;
    }
    size_t capacity = buf->capacity ? buf->capacity : 4096;
    while (capacity < buf->length + extra + 1) {
        capacity *= 2;
    }
    char *grown = realloc(buf->data, capacity);
    if (!grown) {
        return 0;
    }
    buf->data = grown;
    buf->capacity = capacity;
    return 1;
}

static void out_add(OutBuf *buf, const char *text, size_t length)
{
    if (!out_reserve(buf, length)) {
        return;
    }
    memcpy(buf->data + buf->length, text, length);
    buf->length += length;
    buf->data[buf->length] = '\0';
}

static void out_str(OutBuf *buf, const char *text)
{
    out_add(buf, text, strlen(text));
}

static int utf8_length(unsigned char lead)
{
    if (lead < 0x80) return 1;
    if ((lead & 0xE0) == 0xC0) return 2;
    if ((lead & 0xF0) == 0xE0) return 3;
    if ((lead & 0xF8) == 0xF0) return 4;
    return 0;
}

static int utf8_decode(const unsigned char *text, int length, uint32_t *out)
{
    if (length <= 0) {
        return 0;
    }
    int need = utf8_length(text[0]);
    if (need == 0 || need > length) {
        *out = text[0];
        return 1;
    }
    uint32_t value;
    if (need == 1) {
        value = text[0];
    } else if (need == 2) {
        value = ((uint32_t)(text[0] & 0x1F) << 6) | (text[1] & 0x3F);
    } else if (need == 3) {
        value = ((uint32_t)(text[0] & 0x0F) << 12) | ((uint32_t)(text[1] & 0x3F) << 6) | (text[2] & 0x3F);
    } else {
        value = ((uint32_t)(text[0] & 0x07) << 18) | ((uint32_t)(text[1] & 0x3F) << 12) |
                ((uint32_t)(text[2] & 0x3F) << 6) | (text[3] & 0x3F);
    }
    *out = value;
    return need;
}

static int utf8_encode(uint32_t value, char out[4])
{
    if (value < 0x80) {
        out[0] = (char)value;
        return 1;
    }
    if (value < 0x800) {
        out[0] = (char)(0xC0 | (value >> 6));
        out[1] = (char)(0x80 | (value & 0x3F));
        return 2;
    }
    if (value < 0x10000) {
        out[0] = (char)(0xE0 | (value >> 12));
        out[1] = (char)(0x80 | ((value >> 6) & 0x3F));
        out[2] = (char)(0x80 | (value & 0x3F));
        return 3;
    }
    out[0] = (char)(0xF0 | (value >> 18));
    out[1] = (char)(0x80 | ((value >> 12) & 0x3F));
    out[2] = (char)(0x80 | ((value >> 6) & 0x3F));
    out[3] = (char)(0x80 | (value & 0x3F));
    return 4;
}

static void cleanup_terminal(void)
{
    if (active_term && active_term->active) {
        term_stop(active_term);
    }
}

/* The Linux console only understands the 16 basic colours, so map the
   xterm 256 colour palette onto the nearest one when we boot into it. */
static int nearest_basic(uint8_t index)
{
    static const int basic[16][3] = {
        {0, 0, 0}, {128, 0, 0}, {0, 128, 0}, {128, 128, 0},
        {0, 0, 128}, {128, 0, 128}, {0, 128, 128}, {192, 192, 192},
        {128, 128, 128}, {255, 0, 0}, {0, 255, 0}, {255, 255, 0},
        {0, 0, 255}, {255, 0, 255}, {0, 255, 255}, {255, 255, 255}
    };
    static const int steps[6] = {0, 95, 135, 175, 215, 255};

    int r, g, b;
    if (index < 16) {
        r = basic[index][0];
        g = basic[index][1];
        b = basic[index][2];
    } else if (index < 232) {
        int value = index - 16;
        r = steps[value / 36];
        g = steps[(value / 6) % 6];
        b = steps[value % 6];
    } else {
        int level = 8 + 10 * (index - 232);
        r = g = b = level;
    }

    int best = 0;
    int best_distance = -1;
    for (int i = 0; i < 16; i++) {
        int dr = r - basic[i][0];
        int dg = g - basic[i][1];
        int db = b - basic[i][2];
        int distance = dr * dr + dg * dg + db * db;
        if (best_distance < 0 || distance < best_distance) {
            best_distance = distance;
            best = i;
        }
    }
    return best;
}

int term_start(Term *term)
{
    memset(term, 0, sizeof(*term));
    setlocale(LC_ALL, "");

    const char *term_name = getenv("TERM");
    const char *colors = getenv("LESSON_OS_COLORS");
    if ((colors && strcmp(colors, "16") == 0) ||
        (term_name && (strcmp(term_name, "linux") == 0 || strcmp(term_name, "cons25") == 0))) {
        term->basic16 = 1;
    }

    if (tcgetattr(STDIN_FILENO, &term->original) != 0) {
        return 0;
    }

    struct termios raw = term->original;
    raw.c_iflag &= (tcflag_t)~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
    raw.c_oflag &= (tcflag_t)~OPOST;
    raw.c_lflag &= (tcflag_t)~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
    raw.c_cflag &= (tcflag_t)~(CSIZE | PARENB);
    raw.c_cflag |= CS8;
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) != 0) {
        return 0;
    }

    term->active = 1;
    active_term = term;

    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_handler = on_resize;
    sigaction(SIGWINCH, &action, NULL);
    action.sa_handler = on_quit;
    sigaction(SIGTERM, &action, NULL);
    sigaction(SIGINT, &action, NULL);

    atexit(cleanup_terminal);

    term_resize(term);
    write_str("\x1b[?1049h");
    write_str("\x1b[?1000h");
    write_str("\x1b[?1006h");
    write_str("\x1b[?25l");
    write_str("\x1b[2J\x1b[H");
    return 1;
}

void term_stop(Term *term)
{
    if (!term || !term->active) {
        return;
    }
    write_str("\x1b[0m\x1b[?25h\x1b[?1006l\x1b[?1000l\x1b[?1049l");
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &term->original);
    free(term->cells);
    term->cells = NULL;
    term->active = 0;
    if (active_term == term) {
        active_term = NULL;
    }
}

void term_resize(Term *term)
{
    struct winsize size;
    int width = 80;
    int height = 24;

    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 && size.ws_col > 0 && size.ws_row > 0) {
        width = size.ws_col;
        height = size.ws_row;
    }
    if (width < 20) width = 20;
    if (height < 10) height = 10;

    Cell *cells = calloc((size_t)width * (size_t)height, sizeof(Cell));
    if (!cells) {
        return;
    }
    free(term->cells);
    term->cells = cells;
    term->width = width;
    term->height = height;
    if (term->cursor_x >= width) term->cursor_x = width - 1;
    if (term->cursor_y >= height) term->cursor_y = height - 1;
}

void term_clear(Term *term, uint8_t fg, uint8_t bg)
{
    Cell *cell = term->cells;
    int total = term->width * term->height;
    for (int i = 0; i < total; i++) {
        cell[i].ch = ' ';
        cell[i].fg = fg;
        cell[i].bg = bg;
        cell[i].bold = 0;
    }
}

void term_put(Term *term, int x, int y, uint32_t ch, uint8_t fg, uint8_t bg, int bold)
{
    if (x < 0 || y < 0 || x >= term->width || y >= term->height) {
        return;
    }
    Cell *cell = &term->cells[y * term->width + x];
    cell->ch = ch ? ch : ' ';
    cell->fg = fg;
    cell->bg = bg;
    cell->bold = bold ? 1 : 0;
}

void term_fill(Term *term, int x, int y, int width, uint8_t fg, uint8_t bg)
{
    for (int i = 0; i < width; i++) {
        term_put(term, x + i, y, ' ', fg, bg, 0);
    }
}

int term_cell_width(uint32_t ch)
{
    if (ch == 0) return 1;
    int width = wcwidth((wchar_t)ch);
    return width < 0 ? 1 : width;
}

void term_puts(Term *term, int x, int y, int max_width, const char *text, uint8_t fg, uint8_t bg, int bold)
{
    if (!text || max_width <= 0) {
        return;
    }
    int used = 0;
    int length = (int)strlen(text);
    const unsigned char *bytes = (const unsigned char *)text;
    int index = 0;

    while (index < length && used < max_width) {
        uint32_t ch = 0;
        int consumed = utf8_decode(bytes + index, length - index, &ch);
        if (consumed <= 0) {
            consumed = 1;
            ch = bytes[index];
        }
        index += consumed;
        if (ch == '\n' || ch == '\r') {
            break;
        }
        if (ch == '\t') {
            int spaces = 4 - (used % 4);
            if (used + spaces > max_width) {
                break;
            }
            for (int i = 0; i < spaces; i++) {
                term_put(term, x + used + i, y, ' ', fg, bg, bold);
            }
            used += spaces;
            continue;
        }
        int width = term_cell_width(ch);
        if (width < 1) {
            width = 1;
        }
        if (used + width > max_width) {
            break;
        }
        term_put(term, x + used, y, ch, fg, bg, bold);
        if (width == 2) {
            term_put(term, x + used + 1, y, ' ', fg, bg, bold);
        }
        used += width;
    }
}

void term_set_cursor(Term *term, int x, int y, int visible)
{
    term->cursor_x = x;
    term->cursor_y = y;
    term->cursor_on = visible;
}

/* The Linux console font has no typographic punctuation, so fall back to
   plain ASCII there instead of drawing empty boxes. */
static uint32_t console_char(uint32_t ch)
{
    switch (ch) {
        case 0x2010: case 0x2011: case 0x2012:
        case 0x2013: case 0x2014: case 0x2015: return '-';
        case 0x2018: case 0x2019: case 0x201A: return '\'';
        case 0x201C: case 0x201D: case 0x201E: return '"';
        case 0x2026: return '.';
        case 0x2022: return '*';
        case 0x00A0: return ' ';
        case 0x00B7: return '-';
        case 0x2190: return '<';
        case 0x2191: return '^';
        case 0x2192: return '>';
        case 0x2193: return 'v';
        default: return ch;
    }
}

static void out_sgr(OutBuf *buf, uint8_t fg, uint8_t bg, int bold, int basic16)
{
    char code[64];
    if (basic16) {
        int front = nearest_basic(fg);
        int back = nearest_basic(bg);
        snprintf(code, sizeof(code), "\x1b[0;%d;%d%sm",
                 front < 8 ? 30 + front : 90 + front - 8,
                 back < 8 ? 40 + back : 100 + back - 8,
                 bold ? ";1" : "");
    } else {
        snprintf(code, sizeof(code), "\x1b[0;38;5;%u;48;5;%u%sm", fg, bg, bold ? ";1" : "");
    }
    out_str(buf, code);
}

void term_present(Term *term)
{
    OutBuf out = {0};
    if (!term->cells) {
        return;
    }

    out_str(&out, "\x1b[H");

    for (int y = 0; y < term->height; y++) {
        int x = 0;
        while (x < term->width) {
            Cell *start = &term->cells[y * term->width + x];
            int end = x + 1;
            while (end < term->width) {
                Cell *next = &term->cells[y * term->width + end];
                if (next->fg != start->fg || next->bg != start->bg || next->bold != start->bold) {
                    break;
                }
                end++;
            }
            out_sgr(&out, start->fg, start->bg, start->bold, term->basic16);
            for (int i = x; i < end; i++) {
                uint32_t ch = term->cells[y * term->width + i].ch;
                if (ch == 0) ch = ' ';
                if (term->basic16) ch = console_char(ch);
                char bytes[4];
                int length = utf8_encode(ch, bytes);
                out_add(&out, bytes, (size_t)length);
            }
            x = end;
        }
        out_str(&out, "\x1b[0m\x1b[K");
        if (y != term->height - 1) {
            out_str(&out, "\r\n");
        }
    }

    if (term->cursor_on) {
        char position[40];
        snprintf(position, sizeof(position), "\x1b[%d;%dH\x1b[?25h", term->cursor_y + 1, term->cursor_x + 1);
        out_str(&out, position);
    } else {
        out_str(&out, "\x1b[?25l");
    }

    write_all(out.data ? out.data : "", out.length);
    free(out.data);
    term->cursor_on = 0;
}

static void fill_more(Term *term, int timeout_ms)
{
    struct pollfd pfd;
    pfd.fd = STDIN_FILENO;
    pfd.events = POLLIN;
    pfd.revents = 0;
    int ready = poll(&pfd, 1, timeout_ms);
    if (ready <= 0) {
        return;
    }
    ssize_t got = read(STDIN_FILENO, term->inbuf + term->inlen, sizeof(term->inbuf) - (size_t)term->inlen);
    if (got > 0) {
        term->inlen += (int)got;
    }
}

Key term_next_key(Term *term, int timeout_ms)
{
    Key key;
    memset(&key, 0, sizeof(key));

    if (resize_pending) {
        resize_pending = 0;
        term_resize(term);
        key.type = K_RESIZE;
        return key;
    }

    if (term->inlen == 0) {
        struct pollfd pfd;
        pfd.fd = STDIN_FILENO;
        pfd.events = POLLIN;
        pfd.revents = 0;
        int ready = poll(&pfd, 1, timeout_ms);
        if (ready <= 0) {
            return key;
        }
        ssize_t got = read(STDIN_FILENO, term->inbuf, sizeof(term->inbuf));
        if (got <= 0) {
            return key;
        }
        term->inlen = (int)got;
    }

    unsigned char *bytes = term->inbuf;
    int length = term->inlen;

    if (bytes[0] == 0x1B) {
        if (length == 1) {
            fill_more(term, 30);
            length = term->inlen;
        }
        if (length == 1) {
            term->inlen = 0;
            key.type = K_ESC;
            return key;
        }
        if (bytes[1] == '[' || bytes[1] == 'O') {
            int final = -1;
            int index = 2;
            while (index < length) {
                if (bytes[index] >= 0x40 && bytes[index] <= 0x7E) {
                    final = index;
                    break;
                }
                index++;
            }
            if (final < 0) {
                fill_more(term, 30);
                length = term->inlen;
                index = 2;
                while (index < length) {
                    if (bytes[index] >= 0x40 && bytes[index] <= 0x7E) {
                        final = index;
                        break;
                    }
                    index++;
                }
            }
            if (final < 0) {
                term->inlen = 0;
                key.type = K_ESC;
                return key;
            }

            char params[64];
            int param_length = final - 2;
            if (param_length < 0) param_length = 0;
            if (param_length > 63) param_length = 63;
            memcpy(params, bytes + 2, (size_t)param_length);
            params[param_length] = '\0';
            char final_char = (char)bytes[final];

            term->inlen = 0;
            if (bytes[1] == 'O') {
                switch (final_char) {
                    case 'A': key.type = K_UP; return key;
                    case 'B': key.type = K_DOWN; return key;
                    case 'C': key.type = K_RIGHT; return key;
                    case 'D': key.type = K_LEFT; return key;
                    case 'H': key.type = K_HOME; return key;
                    case 'F': key.type = K_END; return key;
                    case 'P': key.type = K_F1; return key;
                    default: key.type = K_NONE; return key;
                }
            }

            if (params[0] == '<') {
                int button = 0, mx = 0, my = 0;
                if (sscanf(params + 1, "%d;%d;%d", &button, &mx, &my) == 3) {
                    key.mx = mx - 1;
                    key.my = my - 1;
                    if (button & 64) {
                        int direction = button & 3;
                        key.type = direction == 0 ? K_MOUSE_WHEEL_UP : K_MOUSE_WHEEL_DOWN;
                    } else if ((button & 3) == 0 && final_char == 'M') {
                        key.type = K_MOUSE_CLICK;
                    }
                }
                return key;
            }

            switch (final_char) {
                case 'A': key.type = K_UP; break;
                case 'B': key.type = K_DOWN; break;
                case 'C': key.type = K_RIGHT; break;
                case 'D': key.type = K_LEFT; break;
                case 'H': key.type = K_HOME; break;
                case 'F': key.type = K_END; break;
                case '~': {
                    int code = atoi(params);
                    if (code == 1 || code == 7) key.type = K_HOME;
                    else if (code == 4 || code == 8) key.type = K_END;
                    else if (code == 5) key.type = K_PGUP;
                    else if (code == 6) key.type = K_PGDN;
                    else if (code == 3) key.type = K_DELETE;
                    else if (code == 11) key.type = K_F1;
                    else key.type = K_NONE;
                    break;
                }
                default: key.type = K_NONE; break;
            }
            return key;
        }

        term->inlen = 0;
        key.type = K_ESC;
        return key;
    }

    unsigned char first = bytes[0];
    if (first == 13 || first == 10) {
        term->inlen = 0;
        key.type = K_ENTER;
        return key;
    }
    if (first == 9) {
        term->inlen = 0;
        key.type = K_TAB;
        return key;
    }
    if (first == 127 || first == 8) {
        term->inlen = 0;
        key.type = K_BACKSPACE;
        return key;
    }
    if (first < 32) {
        term->inlen = 0;
        key.type = K_CTRL;
        key.ch = (uint32_t)('a' + first - 1);
        return key;
    }

    uint32_t ch = 0;
    /* A Polish letter is two bytes, and a console can deliver them in
       separate reads. Wait for the rest instead of typing half a letter. */
    int need = utf8_length(first);
    if (need <= 0) need = 1;
    if (need > length) {
        int waited = 0;
        while (length < need && waited < 250) {
            fill_more(term, 20);
            waited += 20;
            length = term->inlen;
        }
        if (length < need) {
            int left = term->inlen - 1;
            if (left > 0) {
                memmove(term->inbuf, term->inbuf + 1, (size_t)left);
            }
            term->inlen = left > 0 ? left : 0;
            return key;
        }
    }

    int consumed = utf8_decode(bytes, length, &ch);
    if (consumed <= 0) {
        consumed = 1;
        ch = first;
    }

    int remaining = term->inlen - consumed;
    if (remaining > 0) {
        memmove(term->inbuf, term->inbuf + consumed, (size_t)remaining);
    }
    term->inlen = remaining;
    key.type = K_CHAR;
    key.ch = ch;
    return key;
}
