#define _POSIX_C_SOURCE 200809L

#include "update.h"
#include "version.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>

static int run_capture(const char *command, char *out, size_t size, int *exit_code)
{
    *exit_code = -1;
    FILE *pipe = popen(command, "r");
    if (!pipe) return 0;

    size_t used = 0;
    while (used + 1 < size) {
        size_t got = fread(out + used, 1, size - 1 - used, pipe);
        if (got == 0) break;
        used += got;
    }
    out[used] = '\0';

    /* Keep reading so the writer is never killed by a closed pipe; a large
       release listing is fine, we only need the start of it. */
    char discard[4096];
    while (fread(discard, 1, sizeof(discard), pipe) > 0) {
    }

    int status = pclose(pipe);
    if (status != -1 && WIFEXITED(status)) *exit_code = WEXITSTATUS(status);
    if (used > 0) return 1;
    return *exit_code == 0;
}

static int parse_number(const char **cursor)
{
    while (**cursor && (**cursor < '0' || **cursor > '9')) (*cursor)++;
    if (!**cursor) return 0;
    int value = 0;
    while (**cursor >= '0' && **cursor <= '9') {
        value = value * 10 + (**cursor - '0');
        (*cursor)++;
    }
    return value;
}

int version_compare(const char *left, const char *right)
{
    const char *a = left;
    const char *b = right;
    for (int i = 0; i < 4; i++) {
        int first = parse_number(&a);
        int second = parse_number(&b);
        if (first != second) return second > first ? 1 : -1;
    }
    return 0;
}

static int extract_tag(const char *json, char *out, size_t size)
{
    const char *key = strstr(json, "\"tag_name\"");
    if (!key) return 0;
    const char *start = strchr(key, ':');
    if (!start) return 0;
    start = strchr(start, '"');
    if (!start) return 0;
    start++;
    const char *end = strchr(start, '"');
    if (!end) return 0;
    size_t length = (size_t)(end - start);
    if (length == 0 || length >= size) return 0;
    memcpy(out, start, length);
    out[length] = '\0';
    return 1;
}

UpdateResult update_check(char *message, size_t size)
{
    const char *repository = getenv("LESSON_OS_REPO");
    if (!repository || !*repository) repository = LESSON_OS_REPO;

    char url[256];
    snprintf(url, sizeof(url), "https://api.github.com/repos/%s/releases/latest", repository);

    static char json[98304];
    char command[512];
    int code = 0;
    snprintf(command, sizeof(command),
             "curl -fsSL -m 8 -H 'Accept: application/vnd.github+json' '%s' 2>/dev/null", url);
    if (!run_capture(command, json, sizeof(json), &code)) {
        int first_code = code;
        snprintf(command, sizeof(command), "wget -q -T 8 -O - '%s' 2>/dev/null", url);
        if (!run_capture(command, json, sizeof(json), &code)) {
            if (first_code == 22 || code == 8) {
                snprintf(message, size, "No release found for %s yet.", repository);
            } else {
                snprintf(message, size,
                         "Update check failed: no network, or curl/wget is missing.");
            }
            return UPDATE_FAILED;
        }
    }

    char tag[64];
    if (!extract_tag(json, tag, sizeof(tag))) {
        snprintf(message, size, "Update check failed: no release found for %s.", repository);
        return UPDATE_FAILED;
    }

    int comparison = version_compare(LESSON_OS_VERSION, tag);
    if (comparison > 0) {
        snprintf(message, size, "Lesson OS %s is available. You have %s. Get it at github.com/%s/releases",
                 tag, LESSON_OS_VERSION, repository);
        return UPDATE_AVAILABLE;
    }

    snprintf(message, size, "Lesson OS %s is the newest version.", LESSON_OS_VERSION);
    return UPDATE_CURRENT;
}
