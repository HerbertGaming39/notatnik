#ifndef LESSON_OS_UPDATE_H
#define LESSON_OS_UPDATE_H

#include <stddef.h>

typedef enum {
    UPDATE_FAILED = -1,
    UPDATE_CURRENT = 0,
    UPDATE_AVAILABLE = 1
} UpdateResult;

/* Asks GitHub for the newest release of LESSON_OS_REPO.
   Writes a human readable sentence into message.
   Set LESSON_OS_REPO=owner/repo to check a different repository. */
UpdateResult update_check(char *message, size_t size);

/* Compares two dotted versions, e.g. "v1.2.0" and "1.1.9".
   Returns 1 when right is newer, 0 when equal, -1 when older. */
int version_compare(const char *left, const char *right);

#endif
