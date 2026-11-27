#define _POSIX_C_SOURCE 200809L

#include "util.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <wchar.h>

int utf8_decode_one(const char *text, size_t length, uint32_t *out)
{
    if (!text || length == 0) {
        if (out) *out = 0;
        return 0;
    }
    unsigned char lead = (unsigned char)text[0];
    int need;
    uint32_t value;

    if (lead < 0x80) {
        if (out) *out = lead;
        return 1;
    } else if ((lead & 0xE0) == 0xC0) {
        need = 2;
        value = lead & 0x1Fu;
    } else if ((lead & 0xF0) == 0xE0) {
        need = 3;
        value = lead & 0x0Fu;
    } else if ((lead & 0xF8) == 0xF0) {
        need = 4;
        value = lead & 0x07u;
    } else {
        if (out) *out = lead;
        return 1;
    }

    if ((size_t)need > length) {
        if (out) *out = lead;
        return 1;
    }

    for (int i = 1; i < need; i++) {
        unsigned char continuation = (unsigned char)text[i];
        if ((continuation & 0xC0) != 0x80) {
            if (out) *out = lead;
            return 1;
        }
        value = (value << 6) | (continuation & 0x3Fu);
    }

    if (out) *out = value;
    return need;
}

int utf8_encode_one(uint32_t value, char out[4])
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

int char_width(uint32_t ch)
{
    if (ch == 0) return 1;
    if (ch == '\t') return 4;
    int width = wcwidth((wchar_t)ch);
    return width < 0 ? 1 : width;
}

int display_width(const char *text, size_t length)
{
    int total = 0;
    size_t index = 0;
    while (index < length) {
        uint32_t ch = 0;
        int used = utf8_decode_one(text + index, length - index, &ch);
        if (used <= 0) break;
        index += (size_t)used;
        total += char_width(ch);
    }
    return total;
}

int text_width(const char *text)
{
    return display_width(text, strlen(text));
}

char *read_file_text(const char *path, size_t *out_length)
{
    FILE *file = fopen(path, "rb");
    if (!file) {
        return NULL;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }
    long size = ftell(file);
    if (size < 0) {
        fclose(file);
        return NULL;
    }
    if (fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }
    char *buffer = malloc((size_t)size + 1);
    if (!buffer) {
        fclose(file);
        return NULL;
    }
    size_t read = fread(buffer, 1, (size_t)size, file);
    fclose(file);
    buffer[read] = '\0';
    if (out_length) *out_length = read;
    return buffer;
}

int write_file_text(const char *path, const char *text, size_t length)
{
    if (!ensure_parent_dir(path)) {
        return 0;
    }
    FILE *file = fopen(path, "wb");
    if (!file) {
        return 0;
    }
    size_t written = fwrite(text, 1, length, file);
    int closed = fclose(file) == 0;
    return written == length && closed;
}

int ensure_dir(const char *path)
{
    if (!path || !*path) {
        return 0;
    }
    char *copy = xstrdup(path);
    if (!copy) return 0;

    size_t length = strlen(copy);
    if (length > 1 && copy[length - 1] == '/') {
        copy[length - 1] = '\0';
    }

    for (char *cursor = copy + 1; *cursor; cursor++) {
        if (*cursor == '/') {
            *cursor = '\0';
            if (mkdir(copy, 0755) != 0 && errno != EEXIST) {
                free(copy);
                return 0;
            }
            *cursor = '/';
        }
    }
    int ok = mkdir(copy, 0755) == 0 || errno == EEXIST;
    free(copy);
    return ok;
}

int ensure_parent_dir(const char *path)
{
    char *copy = xstrdup(path);
    if (!copy) return 0;
    char *slash = strrchr(copy, '/');
    if (!slash) {
        free(copy);
        return 1;
    }
    *slash = '\0';
    int ok = ensure_dir(copy);
    free(copy);
    return ok;
}

char *path_join(const char *left, const char *right)
{
    size_t left_length = strlen(left);
    size_t right_length = strlen(right);
    int needs_slash = left_length > 0 && left[left_length - 1] != '/';
    char *joined = malloc(left_length + right_length + (size_t)needs_slash + 1);
    if (!joined) return NULL;
    memcpy(joined, left, left_length);
    if (needs_slash) {
        joined[left_length] = '/';
        left_length++;
    }
    memcpy(joined + left_length, right, right_length + 1);
    return joined;
}

char *home_file(const char *relative)
{
    const char *home = getenv("HOME");
    if (!home || !*home) home = ".";
    char *config = path_join(home, relative);
    if (config) ensure_parent_dir(config);
    return config;
}

char *xstrdup(const char *text)
{
    if (!text) return NULL;
    size_t length = strlen(text);
    char *copy = malloc(length + 1);
    if (!copy) return NULL;
    memcpy(copy, text, length + 1);
    return copy;
}

void copy_trimmed(char *destination, size_t size, const char *source)
{
    if (size == 0) return;
    while (*source == ' ' || *source == '\t') source++;
    snprintf(destination, size, "%s", source);
    size_t length = strlen(destination);
    while (length > 0 && (destination[length - 1] == ' ' || destination[length - 1] == '\t' ||
                          destination[length - 1] == '\r' || destination[length - 1] == '\n')) {
        destination[length - 1] = '\0';
        length--;
    }
}

static int wrap_push(WrapList *list, const char *text, size_t start, size_t end)
{
    if (list->count == list->capacity) {
        int capacity = list->capacity ? list->capacity * 2 : 64;
        WrapLine *grown = realloc(list->lines, (size_t)capacity * sizeof(WrapLine));
        if (!grown) return 0;
        list->lines = grown;
        list->capacity = capacity;
    }
    size_t length = end > start ? end - start : 0;
    char *copy = malloc(length + 1);
    if (!copy) return 0;
    if (length > 0 && text) {
        memcpy(copy, text + start, length);
    }
    copy[length] = '\0';
    WrapLine *line = &list->lines[list->count++];
    line->text = copy;
    line->start = start;
    line->end = end;
    return 1;
}

WrapList wrap_text(const char *text, size_t length, int width)
{
    WrapList list;
    memset(&list, 0, sizeof(list));
    if (!text || width < 4) width = 4;

    size_t line_start = 0;
    while (line_start <= length) {
        size_t line_end = line_start;
        while (line_end < length && text[line_end] != '\n') line_end++;

        if (line_end == line_start) {
            wrap_push(&list, text, line_start, line_start);
        } else {
            size_t start = line_start;
            while (start < line_end) {
                while (start < line_end && text[start] == ' ') start++;
                if (start >= line_end) {
                    wrap_push(&list, text, line_start, line_start);
                    break;
                }

                size_t position = start;
                size_t last_space = 0;
                int used = 0;
                size_t end = start;

                while (position < line_end) {
                    uint32_t ch = 0;
                    int consumed = utf8_decode_one(text + position, line_end - position, &ch);
                    if (consumed <= 0) break;
                    int cell = char_width(ch);
                    if (cell < 1) cell = 1;
                    if (used + cell > width) break;
                    if (ch == ' ') last_space = position;
                    used += cell;
                    position += (size_t)consumed;
                    end = position;
                }

                if (end == start) {
                    uint32_t ch = 0;
                    int consumed = utf8_decode_one(text + start, line_end - start, &ch);
                    if (consumed <= 0) consumed = 1;
                    end = start + (size_t)consumed;
                }

                size_t cut = end;
                if (position < line_end && last_space > start) {
                    cut = last_space;
                }

                while (cut > start && text[cut - 1] == ' ') cut--;
                wrap_push(&list, text, start, cut);

                start = cut;
                while (start < line_end && text[start] == ' ') start++;
                if (start == cut && cut == line_end) break;
            }
        }

        if (line_end >= length) break;
        line_start = line_end + 1;
        if (line_start == length) {
            wrap_push(&list, text, length, length);
            break;
        }
    }

    return list;
}

void wrap_free(WrapList *list)
{
    if (!list) return;
    for (int i = 0; i < list->count; i++) {
        free(list->lines[i].text);
    }
    free(list->lines);
    list->lines = NULL;
    list->count = 0;
    list->capacity = 0;
}
