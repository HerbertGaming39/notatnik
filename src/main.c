#define _POSIX_C_SOURCE 200809L

#include "laptop.h"
#include "term.h"
#include "update.h"
#include "util.h"
#include "version.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

/* Where the writer's texts are kept. */
#define DOC_FOLDER "lessons"
#define DOCS_MAX 200
#define SLUG_MAX 64
#define STATUS_MAX 256
#define COMMAND_MAX 160
#define LIST_TOP 4
#define TITLE_MAX 60

typedef struct {
    uint8_t bg;
    uint8_t panel;
    uint8_t ink;
    uint8_t soft;
    uint8_t accent;
    uint8_t accent_ink;
    uint8_t mark;
    uint8_t mark_ink;
    uint8_t border;
    uint8_t warn;
} Theme;

static const Theme THEMES[] = {
    {230, 223, 235, 240, 24, 230, 222, 235, 228, 130},
    {234, 236, 252, 245, 79, 234, 58, 252, 238, 203},
    {16, 16, 231, 250, 226, 16, 226, 16, 231, 196},
};
#define THEME_COUNT ((int)(sizeof(THEMES) / sizeof(THEMES[0])))
static const char *THEME_NAMES[] = {"kremowy", "noc", "kontrast"};

typedef struct {
    char *name;
    char *title;
    char *path;
    time_t modified;
    int words;
} Doc;

enum {
    SCREEN_WRITE = 0,
    SCREEN_LIST = 1,
};

typedef struct {
    Term term;
    Theme theme;

    Doc docs[DOCS_MAX];
    int doc_count;
    int doc_index;
    int list_top;

    int screen;
    int theme_index;

    char *buffer;
    size_t length;
    size_t capacity;
    size_t cursor;
    int dirty;

    WrapList wrapped;
    int wrap_width;
    int scroll;

    char *path;
    char *name;
    char auto_name[SLUG_MAX];

    LaptopStatus laptop;
    time_t laptop_at;
    char clock_text[8];

    char status[STATUS_MAX];
    time_t status_until;

    int command_mode;
    char command[COMMAND_MAX];
    int command_length;

    int help;
    int help_scroll;

    int running;
} App;

static void set_status(App *app, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(app->status, sizeof(app->status), format, args);
    va_end(args);
    app->status_until = time(NULL) + 5;
}

static void append_text(char *buffer, size_t size, size_t *used, const char *format, ...)
{
    if (*used + 1 >= size) return;
    va_list args;
    va_start(args, format);
    int written = vsnprintf(buffer + *used, size - *used, format, args);
    va_end(args);
    if (written > 0) {
        *used += (size_t)written;
        if (*used >= size) *used = size - 1;
    }
}

static Theme theme_of(App *app)
{
    return THEMES[app->theme_index % THEME_COUNT];
}

/* ---------- the writer's documents ---------- */

static void free_docs(App *app)
{
    for (int i = 0; i < app->doc_count; i++) {
        free(app->docs[i].name);
        free(app->docs[i].title);
        free(app->docs[i].path);
    }
    app->doc_count = 0;
    app->doc_index = -1;
}

static int word_count(const char *text, size_t length)
{
    int count = 0;
    int inside = 0;
    for (size_t i = 0; i < length; i++) {
        if (isspace((unsigned char)text[i])) {
            inside = 0;
        } else if (!inside) {
            inside = 1;
            count++;
        }
    }
    return count;
}

static const char *word_label(int count)
{
    if (count == 1) return "słowo";
    int last = count % 10;
    int tens = count % 100;
    if (last >= 2 && last <= 4 && !(tens >= 12 && tens <= 14)) return "słowa";
    return "słów";
}

static char *doc_title_from_file(const char *path, const char *fallback)
{
    size_t length = 0;
    char *data = read_file_text(path, &length);
    if (!data) return xstrdup(fallback);

    char *line = data;
    while (*line == ' ' || *line == '\t' || *line == '\n' || *line == '\r') line++;
    size_t used = 0;
    while (line[used] && line[used] != '\n' && line[used] != '\r' && used < TITLE_MAX) used++;
    while (used > 0 && (line[used - 1] == ' ' || line[used - 1] == '\t')) used--;

    char *title = NULL;
    if (used > 0) {
        title = malloc(used + 1);
        if (title) {
            memcpy(title, line, used);
            title[used] = '\0';
        }
    }
    free(data);
    if (!title) title = xstrdup(fallback);
    return title;
}

static int doc_file_words(const char *path)
{
    size_t length = 0;
    char *data = read_file_text(path, &length);
    if (!data) return 0;
    int count = word_count(data, length);
    free(data);
    return count;
}

static int compare_docs(const void *left, const void *right)
{
    const Doc *a = (const Doc *)left;
    const Doc *b = (const Doc *)right;
    if (a->modified != b->modified) return a->modified < b->modified ? 1 : -1;
    return strcmp(a->title ? a->title : "", b->title ? b->title : "");
}

static int doc_index_for_path(App *app, const char *path)
{
    if (!path) return -1;
    for (int i = 0; i < app->doc_count; i++) {
        if (app->docs[i].path && strcmp(app->docs[i].path, path) == 0) return i;
    }
    return -1;
}

static void load_docs(App *app)
{
    char *keep = app->path ? xstrdup(app->path) : NULL;
    free_docs(app);

    if (!ensure_dir(DOC_FOLDER)) {
        set_status(app, "Nie można utworzyć folderu %s.", DOC_FOLDER);
        return;
    }

    DIR *directory = opendir(DOC_FOLDER);
    if (!directory) return;

    struct dirent *entry;
    while ((entry = readdir(directory)) != NULL && app->doc_count < DOCS_MAX) {
        if (entry->d_name[0] == '.') continue;
        size_t name_length = strlen(entry->d_name);
        if (name_length < 5 || strcmp(entry->d_name + name_length - 4, ".txt") != 0) continue;

        char *path = path_join(DOC_FOLDER, entry->d_name);
        if (!path) continue;
        struct stat info;
        if (stat(path, &info) != 0 || !S_ISREG(info.st_mode)) {
            free(path);
            continue;
        }

        char *stem = xstrdup(entry->d_name);
        if (!stem) {
            free(path);
            continue;
        }
        stem[strlen(stem) - 4] = '\0';
        for (char *cursor = stem; *cursor; cursor++) {
            if (*cursor == '-') *cursor = ' ';
        }

        Doc *doc = &app->docs[app->doc_count];
        memset(doc, 0, sizeof(*doc));
        doc->name = xstrdup(entry->d_name);
        doc->path = path;
        doc->title = doc_title_from_file(path, stem);
        doc->modified = info.st_mtime;
        doc->words = doc_file_words(path);
        free(stem);

        if (doc->name && doc->title) {
            app->doc_count++;
        } else {
            free(doc->name);
            free(doc->title);
            free(doc->path);
            memset(doc, 0, sizeof(*doc));
        }
    }
    closedir(directory);

    if (app->doc_count > 1) {
        qsort(app->docs, (size_t)app->doc_count, sizeof(Doc), compare_docs);
    }
    app->doc_index = doc_index_for_path(app, keep);
    free(keep);
}

static int fold_char(uint32_t ch)
{
    if (ch < 128) {
        if (ch >= 'a' && ch <= 'z') return (int)ch;
        if (ch >= 'A' && ch <= 'Z') return (int)(ch - 'A' + 'a');
        if (ch >= '0' && ch <= '9') return (int)ch;
        return -1;
    }
    switch (ch) {
        case 0x0105: case 0x0104: return 'a'; /* ą Ą */
        case 0x0107: case 0x0106: return 'c'; /* ć Ć */
        case 0x0119: case 0x0118: return 'e'; /* ę Ę */
        case 0x0142: case 0x0141: return 'l'; /* ł Ł */
        case 0x0144: case 0x0143: return 'n'; /* ń Ń */
        case 0x00F3: case 0x00D3: return 'o'; /* ó Ó */
        case 0x015B: case 0x015A: return 's'; /* ś Ś */
        case 0x017A: case 0x0179: return 'z'; /* ź Ź */
        case 0x017C: case 0x017B: return 'z'; /* ż Ż */
        /* nearby alphabets, so other keyboards still name files well */
        case 0x00E1: case 0x00C1: return 'a';
        case 0x00E4: case 0x00C4: return 'a';
        case 0x00E5: case 0x00C5: return 'a';
        case 0x00E9: case 0x00C9: return 'e';
        case 0x011B: case 0x011A: return 'e';
        case 0x00ED: case 0x00CD: return 'i';
        case 0x00F6: case 0x00D6: return 'o';
        case 0x00F4: case 0x00D4: return 'o';
        case 0x0159: case 0x0158: return 'r';
        case 0x0161: case 0x0160: return 's';
        case 0x0165: case 0x0164: return 't';
        case 0x00FA: case 0x00DA: return 'u';
        case 0x016F: case 0x016E: return 'u';
        case 0x00FC: case 0x00DC: return 'u';
        case 0x00FD: case 0x00DD: return 'y';
        case 0x017E: case 0x017D: return 'z';
        case 0x010D: case 0x010C: return 'c';
        case 0x00F1: case 0x00D1: return 'n';
        case 0x00DF: return 's';
        default: return -1;
    }
}

/* The first five words of the text become the file name:
   "Mój pierwszy list do mamy" -> moj-pierwszy-list-do-mamy */
static void slug_from_text(const char *text, size_t length, char *out, size_t size)
{
    if (size == 0) return;
    out[0] = '\0';

    char words[256];
    size_t used = 0;
    int pending_space = 0;
    size_t index = 0;
    while (index < length && used + 2 < sizeof(words)) {
        uint32_t ch = 0;
        int consumed = utf8_decode_one(text + index, length - index, &ch);
        if (consumed <= 0) break;
        index += (size_t)consumed;
        if (ch == '\n' || ch == '\r') {
            if (used == 0) continue;
            break;
        }
        int ascii = fold_char(ch);
        if (ascii < 0) {
            if (used > 0) pending_space = 1;
            continue;
        }
        if (pending_space) {
            words[used++] = ' ';
            pending_space = 0;
        }
        words[used++] = (char)ascii;
    }
    words[used] = '\0';

    size_t written = 0;
    int spaces = 0;
    for (size_t i = 0; i < used && written + 1 < size && written < 40; i++) {
        if (words[i] == ' ') {
            spaces++;
            if (spaces >= 5) break;
            out[written++] = '-';
        } else {
            out[written++] = words[i];
        }
    }
    out[written] = '\0';
    while (written > 0 && out[written - 1] == '-') out[--written] = '\0';
    if (!out[0]) snprintf(out, size, "tekst");
}

static char *unique_doc_path(const char *stem)
{
    for (int attempt = 1; attempt < 1000; attempt++) {
        char name[160];
        if (attempt == 1) snprintf(name, sizeof(name), "%s.txt", stem);
        else snprintf(name, sizeof(name), "%s-%d.txt", stem, attempt);
        char *path = path_join(DOC_FOLDER, name);
        if (!path) return NULL;
        if (access(path, F_OK) != 0) return path;
        free(path);
    }
    return NULL;
}

/* ---------- the editor ---------- */

static size_t previous_char(const char *text, size_t position)
{
    if (!text || position == 0) return 0;
    size_t index = position - 1;
    while (index > 0 && ((unsigned char)text[index] & 0xC0) == 0x80) index--;
    return index;
}

static size_t next_char(const char *text, size_t length, size_t position)
{
    if (!text || position >= length) return length;
    uint32_t ch = 0;
    int used = utf8_decode_one(text + position, length - position, &ch);
    if (used <= 0) used = 1;
    return position + (size_t)used;
}

static int edit_reserve(App *app, size_t extra)
{
    if (app->capacity >= app->length + extra + 1) return 1;
    size_t capacity = app->capacity ? app->capacity : 1024;
    while (capacity < app->length + extra + 1) capacity *= 2;
    char *grown = realloc(app->buffer, capacity);
    if (!grown) return 0;
    app->buffer = grown;
    app->capacity = capacity;
    return 1;
}

static void edit_insert(App *app, const char *bytes, size_t length)
{
    if (!edit_reserve(app, length)) {
        set_status(app, "Brak pamięci na więcej tekstu.");
        return;
    }
    memmove(app->buffer + app->cursor + length, app->buffer + app->cursor,
            app->length - app->cursor + 1);
    memcpy(app->buffer + app->cursor, bytes, length);
    app->length += length;
    app->cursor += length;
    app->dirty = 1;
    app->wrap_width = -1;
}

static void edit_backspace(App *app)
{
    if (app->cursor == 0) return;
    size_t start = previous_char(app->buffer, app->cursor);
    size_t length = app->cursor - start;
    if (length == 0) return;
    memmove(app->buffer + start, app->buffer + app->cursor,
            app->length - app->cursor + 1);
    app->length -= length;
    app->cursor = start;
    app->dirty = 1;
    app->wrap_width = -1;
}

static void edit_delete(App *app)
{
    if (app->cursor >= app->length) return;
    size_t end = next_char(app->buffer, app->length, app->cursor);
    size_t length = end - app->cursor;
    memmove(app->buffer + app->cursor, app->buffer + end,
            app->length - end + 1);
    app->length -= length;
    app->dirty = 1;
    app->wrap_width = -1;
}

static size_t line_start_of(const char *text, size_t position)
{
    while (position > 0 && text[position - 1] != '\n') position--;
    return position;
}

static size_t line_end_of(const char *text, size_t length, size_t position)
{
    while (position < length && text[position] != '\n') position++;
    return position;
}

static size_t offset_for_column(const char *text, size_t start, size_t end, int column)
{
    size_t position = start;
    int used = 0;
    while (position < end) {
        uint32_t ch = 0;
        int consumed = utf8_decode_one(text + position, end - position, &ch);
        if (consumed <= 0) break;
        int cell = char_width(ch);
        if (cell < 1) cell = 1;
        if (used + cell > column) break;
        used += cell;
        position += (size_t)consumed;
    }
    return position;
}

static void edit_move_vertical(App *app, int direction)
{
    if (app->length == 0 || !app->buffer) return;
    size_t start = line_start_of(app->buffer, app->cursor);
    int column = display_width(app->buffer + start, app->cursor - start);

    if (direction < 0) {
        if (start == 0) return;
        size_t previous_end = start - 1;
        size_t previous_start = line_start_of(app->buffer, previous_end);
        app->cursor = offset_for_column(app->buffer, previous_start, previous_end, column);
    } else {
        size_t end = line_end_of(app->buffer, app->length, app->cursor);
        if (end >= app->length) return;
        size_t next_start = end + 1;
        size_t next_end = line_end_of(app->buffer, app->length, next_start);
        app->cursor = offset_for_column(app->buffer, next_start, next_end, column);
    }
}

/* ---------- saving ---------- */

static int save_doc(App *app)
{
    if (!app->path && app->length == 0) return 1;

    if (!app->path) {
        char stem[SLUG_MAX];
        slug_from_text(app->buffer ? app->buffer : "", app->length, stem, sizeof(stem));
        char *path = unique_doc_path(stem);
        if (!path) {
            set_status(app, "Nie można wybrać nazwy pliku.");
            return 0;
        }
        app->path = path;
        const char *slash = strrchr(path, '/');
        free(app->name);
        app->name = xstrdup(slash ? slash + 1 : path);
    }

    if (!write_file_text(app->path, app->buffer ? app->buffer : "", app->length)) {
        set_status(app, "Nie udało się zapisać. Spróbuj ponownie.");
        return 0;
    }

    app->dirty = 0;
    app->wrap_width = -1;
    load_docs(app);
    set_status(app, "Zapisano w %s/%s", DOC_FOLDER, app->name ? app->name : "tekst.txt");
    return 1;
}

static int confirm_save(App *app)
{
    if (!app->dirty) return 1;
    return save_doc(app);
}

static void new_doc(App *app)
{
    if (!confirm_save(app)) return;

    free(app->buffer);
    app->buffer = NULL;
    app->length = 0;
    app->capacity = 0;
    app->cursor = 0;
    app->scroll = 0;
    app->dirty = 0;
    app->wrap_width = -1;
    wrap_free(&app->wrapped);
    app->wrap_width = -1;

    free(app->path);
    app->path = NULL;
    free(app->name);
    app->name = NULL;
    app->doc_index = -1;
    app->auto_name[0] = '\0';
    app->screen = SCREEN_WRITE;
    set_status(app, "Nowy tekst. Nazwa zrobi się z pierwszych słów.");
}

static void open_doc(App *app, int index)
{
    if (index < 0 || index >= app->doc_count) return;
    if (!confirm_save(app)) return;

    size_t length = 0;
    char *data = read_file_text(app->docs[index].path, &length);
    if (!data) {
        set_status(app, "Nie można otworzyć tego tekstu.");
        return;
    }

    free(app->buffer);
    app->buffer = data;
    app->length = length;
    app->capacity = length + 1;
    app->cursor = length;
    app->scroll = 0;
    app->dirty = 0;
    app->wrap_width = -1;
    wrap_free(&app->wrapped);
    app->wrap_width = -1;

    free(app->path);
    app->path = xstrdup(app->docs[index].path);
    free(app->name);
    app->name = xstrdup(app->docs[index].name);
    app->doc_index = index;
    app->screen = SCREEN_WRITE;
    set_status(app, "Otwarto: %s", app->docs[index].title ? app->docs[index].title : app->name);
}

static void open_list(App *app)
{
    if (!confirm_save(app)) return;
    load_docs(app);
    if (app->doc_index < 0 && app->doc_count > 0) app->doc_index = 0;
    app->list_top = 0;
    if (app->doc_index > 0) app->list_top = app->doc_index;
    app->screen = SCREEN_LIST;
}

static void rename_doc(App *app, const char *text)
{
    if (!app->path) {
        set_status(app, "Najpierw zapisz tekst (Ctrl+S), potem zmień nazwę.");
        return;
    }
    if (!text || !*text) {
        set_status(app, "Użyj: nazwij nowa nazwa");
        return;
    }

    char stem[SLUG_MAX];
    slug_from_text(text, strlen(text), stem, sizeof(stem));
    char *path = unique_doc_path(stem);
    if (!path) {
        set_status(app, "Nie można wybrać nowej nazwy.");
        return;
    }
    if (rename(app->path, path) != 0) {
        free(path);
        set_status(app, "Zmiana nazwy nie udała się.");
        return;
    }
    free(app->path);
    app->path = path;
    const char *slash = strrchr(path, '/');
    free(app->name);
    app->name = xstrdup(slash ? slash + 1 : path);
    load_docs(app);
    set_status(app, "Nazwa: %s", app->name);
}

/* ---------- laptop ---------- */

static int refresh_battery(App *app)
{
    time_t now = time(NULL);
    int interval = app->laptop.ac_online == 0 ? 60 : 20;
    if (app->laptop_at == 0 || now - app->laptop_at >= interval) {
        laptop_read(&app->laptop);
        app->laptop_at = now;
        return 1;
    }
    return 0;
}

static void show_status(App *app)
{
    laptop_read(&app->laptop);
    app->laptop_at = time(NULL);

    char text[STATUS_MAX];
    size_t used = 0;
    text[0] = '\0';

    if (app->laptop.model[0]) append_text(text, sizeof(text), &used, "%s", app->laptop.model);
    else append_text(text, sizeof(text), &used, "Ten komputer");

    char battery[64];
    laptop_summary(&app->laptop, battery, sizeof(battery));
    append_text(text, sizeof(text), &used, " · %s", battery);

    if (app->laptop.ac_online == 1) append_text(text, sizeof(text), &used, " · zasilanie");
    else if (app->laptop.ac_online == 0) append_text(text, sizeof(text), &used, " · na baterii");
    if (app->laptop.temp_c >= 0) append_text(text, sizeof(text), &used, " · %d C", app->laptop.temp_c);
    if (app->laptop.fan_rpm >= 0) append_text(text, sizeof(text), &used, " · wentylator %d obr/min", app->laptop.fan_rpm);

    set_status(app, "%s", text);
}

/* ---------- drawing ---------- */

static int body_height(App *app, int footer_rows)
{
    int height = app->term.height - footer_rows - 3;
    return height < 1 ? 1 : height;
}

static void draw_top_bar(App *app)
{
    Theme theme = app->theme;
    int width = app->term.width;

    term_fill(&app->term, 0, 0, width, theme.ink, theme.panel);
    term_puts(&app->term, 2, 0, width - 2, "LESSON OS", theme.accent, theme.panel, 1);
    int brand_width = text_width("LESSON OS");
    term_puts(&app->term, 2 + brand_width + 2, 0, width - brand_width - 4, app->clock_text,
              theme.soft, theme.panel, 0);

    char battery[64];
    laptop_summary(&app->laptop, battery, sizeof(battery));
    int battery_width = text_width(battery);
    int x = width - battery_width - 2;
    if (x > 0) term_puts(&app->term, x, 0, width - x - 1, battery, theme.soft, theme.panel, 0);
}

static void doc_label(App *app, char *out, size_t size)
{
    if (app->length == 0) {
        snprintf(out, size, "Nowy tekst");
        return;
    }
    size_t used = 0;
    const char *text = app->buffer ? app->buffer : "";
    while (text[used] && text[used] != '\n' && text[used] != '\r' && used < TITLE_MAX) used++;
    while (used > 0 && (text[used - 1] == ' ' || text[used - 1] == '\t')) used--;
    if (used == 0) {
        snprintf(out, size, "Nowy tekst");
        return;
    }
    size_t copy = used < size - 1 ? used : size - 1;
    memcpy(out, text, copy);
    out[copy] = '\0';
}

static int cursor_row(App *app, int *column)
{
    if (app->wrapped.count == 0) {
        *column = 0;
        return 0;
    }
    int row = 0;
    for (int i = 0; i < app->wrapped.count; i++) {
        if (app->cursor >= app->wrapped.lines[i].start) row = i;
        else break;
    }
    WrapLine *line = &app->wrapped.lines[row];
    size_t position = app->cursor;
    if (position > line->end) position = line->end;
    if (position < line->start) position = line->start;
    *column = display_width((app->buffer ? app->buffer : "") + line->start, position - line->start);
    return row;
}

static void draw_write(App *app, int footer_rows)
{
    Theme theme = app->theme;
    int width = app->term.width;

    char label[96];
    doc_label(app, label, sizeof(label));
    term_puts(&app->term, 2, 1, width - 4, label, theme.ink, theme.bg, 1);

    if (app->path) {
        char right[160];
        snprintf(right, sizeof(right), "%s · %s", app->name ? app->name : "", app->dirty ? "do zapisania" : "zapisane");
        int right_width = text_width(right);
        if (width - right_width - 3 > 0) {
            term_puts(&app->term, width - right_width - 2, 1, right_width, right,
                      app->dirty ? theme.warn : theme.soft, theme.bg, 0);
        }
    } else {
        char stem[SLUG_MAX];
        slug_from_text(app->buffer ? app->buffer : "", app->length, stem, sizeof(stem));
        snprintf(app->auto_name, sizeof(app->auto_name), "%s.txt", stem);
        char right[160];
        snprintf(right, sizeof(right), "zapisze się jako: %s", app->auto_name);
        int right_width = text_width(right);
        if (width - right_width - 3 > 0) {
            term_puts(&app->term, width - right_width - 2, 1, right_width, right, theme.soft, theme.bg, 0);
        }
    }

    int x = 2;
    int text_width_available = width - 4;
    if (text_width_available < 8) text_width_available = 8;
    int top = 3;
    int height = body_height(app, footer_rows);

    if (app->wrap_width != text_width_available) {
        wrap_free(&app->wrapped);
        app->wrapped = wrap_text(app->buffer ? app->buffer : "", app->length, text_width_available);
        app->wrap_width = text_width_available;
    }

    int column = 0;
    int row = cursor_row(app, &column);
    if (row < app->scroll) app->scroll = row;
    if (row >= app->scroll + height) app->scroll = row - height + 1;
    if (app->scroll < 0) app->scroll = 0;
    int max_scroll = app->wrapped.count - height;
    if (max_scroll < 0) max_scroll = 0;
    if (app->scroll > max_scroll) app->scroll = max_scroll;

    for (int line = 0; line < height; line++) {
        int index = app->scroll + line;
        if (index >= app->wrapped.count) break;
        term_puts(&app->term, x, top + line, text_width_available,
                  app->wrapped.lines[index].text, theme.ink, theme.bg, 0);
    }

    int cursor_y = top + row - app->scroll;
    if (cursor_y >= top && cursor_y < top + height) {
        term_set_cursor(&app->term, x + column, cursor_y, 1);
    }
}

static void draw_list(App *app, int footer_rows)
{
    Theme theme = app->theme;
    int width = app->term.width;
    int height = app->term.height;

    term_puts(&app->term, 2, 1, width - 4, "TWOJE TEKSTY", theme.accent, theme.bg, 1);

    char subtitle[96];
    snprintf(subtitle, sizeof(subtitle), "%d %s w %s/", app->doc_count,
             app->doc_count == 1 ? "tekst" : "tekstów", DOC_FOLDER);
    term_puts(&app->term, 2, 2, width - 4, subtitle, theme.soft, theme.bg, 0);

    int rows = height - footer_rows - LIST_TOP;
    if (rows < 1) rows = 1;

    if (app->doc_count == 0) {
        term_puts(&app->term, 2, LIST_TOP + 1, width - 4, "Jeszcze nic tu nie ma.", theme.ink, theme.bg, 1);
        term_puts(&app->term, 2, LIST_TOP + 2, width - 4, "Napisany tekst zapisze się tutaj sam.", theme.soft, theme.bg, 0);
        term_puts(&app->term, 2, LIST_TOP + 3, width - 4, "N zacznij nowy, Esc wróć do pisania.", theme.soft, theme.bg, 0);
        return;
    }

    if (app->list_top > app->doc_count - rows) app->list_top = app->doc_count - rows;
    if (app->list_top < 0) app->list_top = 0;
    if (app->doc_index < app->list_top) app->list_top = app->doc_index;
    if (app->doc_index >= app->list_top + rows) app->list_top = app->doc_index - rows + 1;

    for (int line = 0; line < rows; line++) {
        int index = app->list_top + line;
        if (index >= app->doc_count) break;
        Doc *doc = &app->docs[index];
        int y = LIST_TOP + line;
        int active = index == app->doc_index;
        uint8_t fg = active ? theme.accent_ink : theme.ink;
        uint8_t bg = active ? theme.accent : theme.bg;
        term_fill(&app->term, 1, y, width - 2, fg, bg);

        char meta[96];
        if (doc->modified > 0) {
            struct tm when;
            localtime_r(&doc->modified, &when);
            snprintf(meta, sizeof(meta), "%d %s · %02d.%02d.%04d %02d:%02d", doc->words,
                     word_label(doc->words), when.tm_mday, when.tm_mon + 1,
                     when.tm_year + 1900, when.tm_hour, when.tm_min);
        } else {
            snprintf(meta, sizeof(meta), "%d %s", doc->words, word_label(doc->words));
        }
        int meta_width = text_width(meta);
        int title_width = width - meta_width - 6;
        if (title_width < 8) title_width = 8;
        term_puts(&app->term, 2, y, title_width, doc->title ? doc->title : doc->name, fg, bg, active);
        term_puts(&app->term, width - meta_width - 2, y, meta_width, meta,
                  active ? theme.accent_ink : theme.soft, bg, 0);
    }
}

static void draw_footer(App *app, int footer_rows)
{
    Theme theme = app->theme;
    int width = app->term.width;
    int y = app->term.height - 1;

    if (app->command_mode) {
        term_fill(&app->term, 0, y - 1, width, theme.ink, theme.panel);
        term_puts(&app->term, 1, y - 1, width - 2,
                  "Polecenia: nowy · otworz 2 · zapisz · nazwij jan · motyw · bateria · pomoc · wyjdz",
                  theme.soft, theme.panel, 0);
        term_fill(&app->term, 0, y, width, theme.accent_ink, theme.accent);
        term_puts(&app->term, 1, y, 10, "Polecenie:", theme.accent_ink, theme.accent, 1);
        term_puts(&app->term, 11, y, width - 12, app->command, theme.accent_ink, theme.accent, 0);
        term_set_cursor(&app->term, 11 + text_width(app->command), y, 1);
        return;
    }

    term_fill(&app->term, 0, y, width, theme.ink, theme.panel);
    if (time(NULL) < app->status_until && app->status[0]) {
        term_puts(&app->term, 1, y, width - 2, app->status, theme.accent, theme.panel, 1);
        return;
    }

    const char *hint;
    if (app->screen == SCREEN_LIST) {
        hint = "↑↓ wybór · Enter otwórz · N nowy · Esc pisz · Q wyjdz · F1 pomoc";
    } else {
        hint = "Ctrl+S zapisz · Esc lista · Ctrl+N nowy · Ctrl+O otwórz · F1 pomoc";
    }
    char stats[96];
    if (app->screen == SCREEN_LIST) {
        snprintf(stats, sizeof(stats), "%d %s", app->doc_count, app->doc_count == 1 ? "tekst" : "tekstów");
    } else {
        int words = word_count(app->buffer ? app->buffer : "", app->length);
        snprintf(stats, sizeof(stats), "%d %s · %zu znaków", words, word_label(words), app->length);
    }
    int stats_width = text_width(stats);
    int hint_width = width - stats_width - 4;
    term_puts(&app->term, 1, y, hint_width, hint, theme.soft, theme.panel, 0);
    if (width - stats_width - 2 > 0) {
        term_puts(&app->term, width - stats_width - 1, y, stats_width, stats, theme.soft, theme.panel, 0);
    }
    (void)footer_rows;
}

static void draw_help(App *app)
{
    Theme theme = app->theme;
    int width = app->term.width;
    int height = app->term.height;

    for (int y = 0; y < height; y++) term_fill(&app->term, 0, y, width, theme.ink, theme.panel);

    const char *lines[] = {
        "LESSON OS — prosty program do pisania",
        "",
        "Piszesz zaraz po włączeniu. Nic nie trzeba ustawiać.",
        "Gdy zapiszesz, tekst trafia do folderu lessons/,",
        "a nazwę pliku bierze z pierwszych słów, na przykład",
        "„Mój list do mamy” zapisze się jako moj-list-do-mamy.txt.",
        "",
        "PISANIE",
        "  Ctrl+S     zapisz",
        "  Esc        zapisz i pokaż listę tekstów",
        "  Ctrl+N     nowy tekst",
        "  Ctrl+O     lista zapisanych tekstów",
        "  Ctrl+K     polecenia (nowy, nazwij, motyw...)",
        "  Ctrl+Q     zapisz i wyjdź",
        "  strzałki, Home, End, PgUp, PgDn, Backspace, Delete",
        "",
        "LISTA TEKSTÓW",
        "  ↑ ↓        wybierz",
        "  Enter      otwórz",
        "  N          nowy tekst",
        "  Esc        wróć do pisania",
        "  Q          wyjdź",
        "",
        "POLECENIA (Ctrl+K)",
        "  nowy · otworz 2 · zapisz · nazwij nowa-nazwa",
        "  motyw · motyw noc · bateria · aktualizacja · wyjdz",
        "",
        "LAPTOP",
        "  B          bateria, zasilanie, temperatura, wentylator",
        "  U          sprawdź, czy jest nowsza wersja",
        "",
        "Polskie znaki: na laptopie z systemem z ISO działa",
        "prawy Alt (AltGr) + litera. W zwykłym terminalu",
        "wystarczy polska klawiatura systemowa.",
    };
    int count = (int)(sizeof(lines) / sizeof(lines[0]));
    int visible = height - 3;
    if (visible < 1) visible = 1;
    if (app->help_scroll > count - visible) app->help_scroll = count - visible;
    if (app->help_scroll < 0) app->help_scroll = 0;

    int row = 1;
    for (int i = app->help_scroll; i < count && row < height - 1; i++) {
        int bold = i == 0 || strcmp(lines[i], "PISANIE") == 0 || strcmp(lines[i], "LISTA TEKSTÓW") == 0 ||
                   strcmp(lines[i], "POLECENIA (Ctrl+K)") == 0 || strcmp(lines[i], "LAPTOP") == 0;
        term_puts(&app->term, 3, row, width - 4, lines[i],
                  bold ? theme.accent : theme.ink, theme.panel, bold);
        row++;
    }

    term_puts(&app->term, 3, height - 1, width - 4, "F1 zamyka pomoc.", theme.soft, theme.panel, 0);
}

static void draw(App *app)
{
    Theme theme = app->theme;
    int footer_rows = app->command_mode ? 2 : 1;

    time_t now = time(NULL);
    struct tm local;
    localtime_r(&now, &local);
    strftime(app->clock_text, sizeof(app->clock_text), "%H:%M", &local);
    refresh_battery(app);

    term_clear(&app->term, theme.ink, theme.bg);
    draw_top_bar(app);

    if (app->help) {
        draw_help(app);
        term_present(&app->term);
        return;
    }

    if (app->screen == SCREEN_LIST) draw_list(app, footer_rows);
    else draw_write(app, footer_rows);

    draw_footer(app, footer_rows);
    term_present(&app->term);
}

/* ---------- commands ---------- */

static void execute_command(App *app, const char *input)
{
    char command[COMMAND_MAX];
    copy_trimmed(command, sizeof(command), input);
    if (!command[0]) return;

    char word[64] = {0};
    char argument[128] = {0};
    sscanf(command, "%63s %127[^\n]", word, argument);

    if (strcmp(word, "nowy") == 0 || strcmp(word, "new") == 0) {
        new_doc(app);
    } else if (strcmp(word, "otworz") == 0 || strcmp(word, "otwórz") == 0 || strcmp(word, "open") == 0) {
        int number = atoi(argument);
        if (number >= 1 && number <= app->doc_count) {
            open_doc(app, number - 1);
        } else {
            set_status(app, "Jest %d tekstów. Użyj: otworz 1", app->doc_count);
        }
    } else if (strcmp(word, "zapisz") == 0 || strcmp(word, "save") == 0) {
        save_doc(app);
    } else if (strcmp(word, "nazwij") == 0 || strcmp(word, "rename") == 0) {
        rename_doc(app, argument);
    } else if (strcmp(word, "motyw") == 0 || strcmp(word, "theme") == 0) {
        int found = 0;
        for (int i = 0; i < THEME_COUNT; i++) {
            if (strcmp(argument, THEME_NAMES[i]) == 0) {
                app->theme_index = i;
                found = 1;
            }
        }
        if (!found) app->theme_index = (app->theme_index + 1) % THEME_COUNT;
        set_status(app, "Kolory: %s.", THEME_NAMES[app->theme_index]);
    } else if (strcmp(word, "bateria") == 0 || strcmp(word, "battery") == 0 ||
               strcmp(word, "status") == 0) {
        show_status(app);
    } else if (strcmp(word, "aktualizacja") == 0 || strcmp(word, "update") == 0) {
        char message[STATUS_MAX];
        update_check(message, sizeof(message));
        set_status(app, "%s", message);
    } else if (strcmp(word, "pomoc") == 0 || strcmp(word, "help") == 0) {
        app->help = 1;
        app->help_scroll = 0;
    } else if (strcmp(word, "wyjdz") == 0 || strcmp(word, "wyjdź") == 0 ||
               strcmp(word, "quit") == 0 || strcmp(word, "q") == 0) {
        if (confirm_save(app)) app->running = 0;
    } else {
        set_status(app, "Nie znam polecenia: %s", word);
    }
}

static void open_command_bar(App *app)
{
    app->command_mode = 1;
    app->command[0] = '\0';
    app->command_length = 0;
}

static void handle_command_key(App *app, Key key)
{
    if (key.type == K_ESC) {
        app->command_mode = 0;
        app->command[0] = '\0';
        app->command_length = 0;
        return;
    }
    if (key.type == K_ENTER) {
        char input[COMMAND_MAX];
        snprintf(input, sizeof(input), "%s", app->command);
        app->command_mode = 0;
        app->command[0] = '\0';
        app->command_length = 0;
        execute_command(app, input);
        return;
    }
    if (key.type == K_BACKSPACE) {
        if (app->command_length > 0) {
            size_t start = previous_char(app->command, (size_t)app->command_length);
            app->command_length = (int)start;
            app->command[start] = '\0';
        }
        return;
    }
    if (key.type == K_CHAR && app->command_length < COMMAND_MAX - 5) {
        char bytes[4];
        int length = utf8_encode_one(key.ch, bytes);
        if (length <= 0) return;
        memcpy(app->command + app->command_length, bytes, (size_t)length);
        app->command_length += length;
        app->command[app->command_length] = '\0';
    }
}

/* ---------- keys ---------- */

static void handle_write_key(App *app, Key key)
{
    switch (key.type) {
        case K_F1:
            app->help = 1;
            app->help_scroll = 0;
            return;
        case K_ESC:
            open_list(app);
            return;
        case K_CTRL:
            if (key.ch == 's') {
                if (!save_doc(app)) return;
            } else if (key.ch == 'q') {
                if (confirm_save(app)) app->running = 0;
            } else if (key.ch == 'n') {
                new_doc(app);
            } else if (key.ch == 'o') {
                open_list(app);
            } else if (key.ch == 'k') {
                open_command_bar(app);
            }
            return;
        case K_CHAR: {
            char bytes[4];
            int length = utf8_encode_one(key.ch, bytes);
            if (length > 0) edit_insert(app, bytes, (size_t)length);
            return;
        }
        case K_ENTER:
            edit_insert(app, "\n", 1);
            return;
        case K_TAB:
            edit_insert(app, "  ", 2);
            return;
        case K_BACKSPACE:
            edit_backspace(app);
            return;
        case K_DELETE:
            edit_delete(app);
            return;
        case K_LEFT:
            app->cursor = previous_char(app->buffer, app->cursor);
            return;
        case K_RIGHT:
            app->cursor = next_char(app->buffer, app->length, app->cursor);
            return;
        case K_UP:
            edit_move_vertical(app, -1);
            return;
        case K_DOWN:
            edit_move_vertical(app, 1);
            return;
        case K_HOME:
            app->cursor = line_start_of(app->buffer, app->cursor);
            return;
        case K_END:
            app->cursor = line_end_of(app->buffer, app->length, app->cursor);
            return;
        case K_PGUP:
            for (int i = 0; i < 10; i++) edit_move_vertical(app, -1);
            return;
        case K_PGDN:
            for (int i = 0; i < 10; i++) edit_move_vertical(app, 1);
            return;
        case K_MOUSE_WHEEL_UP:
            app->scroll -= 2;
            if (app->scroll < 0) app->scroll = 0;
            return;
        case K_MOUSE_WHEEL_DOWN:
            app->scroll += 2;
            return;
        default:
            return;
    }
}

static void handle_list_key(App *app, Key key)
{
    int rows = app->term.height - 2 - LIST_TOP;
    if (rows < 1) rows = 1;

    switch (key.type) {
        case K_F1:
            app->help = 1;
            app->help_scroll = 0;
            return;
        case K_ESC:
            app->screen = SCREEN_WRITE;
            return;
        case K_CTRL:
            if (key.ch == 'q') {
                if (confirm_save(app)) app->running = 0;
            } else if (key.ch == 'k') {
                open_command_bar(app);
            } else if (key.ch == 'n') {
                new_doc(app);
            }
            return;
        case K_CHAR:
            if (key.ch == 'q' || key.ch == 'Q') {
                if (confirm_save(app)) app->running = 0;
            } else if (key.ch == 'n' || key.ch == 'N') {
                new_doc(app);
            }
            return;
        case K_UP:
            if (app->doc_index > 0) app->doc_index--;
            return;
        case K_DOWN:
            if (app->doc_index + 1 < app->doc_count) app->doc_index++;
            return;
        case K_PGUP:
            app->doc_index -= rows;
            if (app->doc_index < 0) app->doc_index = 0;
            return;
        case K_PGDN:
            app->doc_index += rows;
            if (app->doc_index >= app->doc_count) app->doc_index = app->doc_count - 1;
            return;
        case K_HOME:
            app->doc_index = 0;
            return;
        case K_END:
            app->doc_index = app->doc_count - 1;
            return;
        case K_ENTER:
            open_doc(app, app->doc_index);
            return;
        case K_MOUSE_WHEEL_UP:
            app->list_top -= 2;
            if (app->list_top < 0) app->list_top = 0;
            return;
        case K_MOUSE_WHEEL_DOWN:
            app->list_top += 2;
            return;
        case K_MOUSE_CLICK: {
            int index = app->list_top + (key.my - LIST_TOP);
            if (key.my >= LIST_TOP && index >= 0 && index < app->doc_count) {
                app->doc_index = index;
                open_doc(app, index);
            }
            return;
        }
        default:
            return;
    }
}

static void handle_help_key(App *app, Key key)
{
    if (key.type == K_UP) app->help_scroll--;
    else if (key.type == K_DOWN) app->help_scroll++;
    else if (key.type == K_PGUP) app->help_scroll -= 10;
    else if (key.type == K_PGDN) app->help_scroll += 10;
    else app->help = 0;
    if (app->help_scroll < 0) app->help_scroll = 0;
}

/* ---------- startup ---------- */

static char *state_path(void)
{
    return home_file(".config/lesson-os/state");
}

static void load_state(App *app)
{
    char *path = state_path();
    if (!path) return;
    size_t length = 0;
    char *data = read_file_text(path, &length);
    if (data) {
        char *line = data;
        while (line && *line) {
            char *next = strchr(line, '\n');
            if (next) *next = '\0';
            int value = 0;
            if (sscanf(line, "theme=%d", &value) == 1) app->theme_index = value;
            line = next ? next + 1 : NULL;
        }
        free(data);
    }
    free(path);
    if (app->theme_index < 0 || app->theme_index >= THEME_COUNT) app->theme_index = 0;
}

static void save_state(App *app)
{
    char buffer[64];
    snprintf(buffer, sizeof(buffer), "theme=%d\n", app->theme_index);
    char *path = state_path();
    if (path) {
        write_file_text(path, buffer, strlen(buffer));
        free(path);
    }
}

static void init_app(App *app)
{
    memset(app, 0, sizeof(*app));
    app->doc_index = -1;
    app->screen = SCREEN_WRITE;
    app->running = 1;
    app->wrap_width = -1;
    app->theme_index = 0;
    load_state(app);
    load_docs(app);
    app->theme = theme_of(app);
    refresh_battery(app);
}

static void print_usage(FILE *out)
{
    fprintf(out, "Lesson OS %s - a simple writing program for laptops.\n\n", LESSON_OS_VERSION);
    fprintf(out, "Usage:\n");
    fprintf(out, "  lesson-os            start writing\n");
    fprintf(out, "  lesson-os --status   battery, AC, thermal and fan report\n");
    fprintf(out, "  lesson-os --update   check GitHub for a newer release\n");
    fprintf(out, "  lesson-os --version  print the version\n");
    fprintf(out, "  lesson-os --help     this text\n\n");
    fprintf(out, "Texts are saved in lessons/ under a name taken from your first words.\n");
}

static int run_flags(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        const char *argument = argv[i];
        if (strcmp(argument, "--version") == 0 || strcmp(argument, "-v") == 0) {
            printf("Lesson OS %s\n", LESSON_OS_VERSION);
            return 0;
        }
        if (strcmp(argument, "--help") == 0 || strcmp(argument, "-h") == 0) {
            print_usage(stdout);
            return 0;
        }
        if (strcmp(argument, "--status") == 0) {
            LaptopStatus status;
            laptop_read(&status);
            printf("Lesson OS %s\n", LESSON_OS_VERSION);
            laptop_report(&status, stdout);
            return 0;
        }
        if (strcmp(argument, "--update") == 0) {
            char message[STATUS_MAX];
            UpdateResult result = update_check(message, sizeof(message));
            printf("%s\n", message);
            return result == UPDATE_FAILED ? 2 : 0;
        }
        fprintf(stderr, "Unknown option: %s\n", argument);
        print_usage(stderr);
        return 2;
    }
    return -1;
}

int main(int argc, char **argv)
{
    int flags = run_flags(argc, argv);
    if (flags >= 0) return flags;

    App app;
    init_app(&app);

    if (!term_start(&app.term)) {
        fprintf(stderr, "Lesson OS needs a real terminal (raw mode failed).\n");
        return 1;
    }

    set_status(&app, "Pisz. Ctrl+S zapisuje, Esc pokazuje listę.");

    while (app.running && !term_quit_requested()) {
        app.theme = theme_of(&app);
        draw(&app);

        int wait_ms = app.laptop.ac_online == 0 ? 1000 : 300;
        Key key = term_next_key(&app.term, wait_ms);
        if (key.type == K_NONE || key.type == K_RESIZE) continue;

        if (app.help) {
            handle_help_key(&app, key);
            continue;
        }
        if (app.command_mode) {
            handle_command_key(&app, key);
            continue;
        }
        if (app.screen == SCREEN_LIST) handle_list_key(&app, key);
        else handle_write_key(&app, key);
    }

    if (app.dirty) save_doc(&app);
    save_state(&app);
    wrap_free(&app.wrapped);
    free(app.buffer);
    free(app.path);
    free(app.name);
    free_docs(&app);
    term_stop(&app.term);
    return 0;
}
