#ifndef LESSON_OS_UTIL_H
#define LESSON_OS_UTIL_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    char *text;
    size_t start;
    size_t end;
} WrapLine;

typedef struct {
    WrapLine *lines;
    int count;
    int capacity;
} WrapList;

int utf8_decode_one(const char *text, size_t length, uint32_t *out);
int utf8_encode_one(uint32_t value, char out[4]);
int char_width(uint32_t ch);
int display_width(const char *text, size_t length);
int text_width(const char *text);

char *read_file_text(const char *path, size_t *out_length);
int write_file_text(const char *path, const char *text, size_t length);
int ensure_dir(const char *path);
int ensure_parent_dir(const char *path);
char *path_join(const char *left, const char *right);
char *home_file(const char *relative);
char *xstrdup(const char *text);
void copy_trimmed(char *destination, size_t size, const char *source);

WrapList wrap_text(const char *text, size_t length, int width);
void wrap_free(WrapList *list);

#endif
