#ifndef LESSON_OS_LAPTOP_H
#define LESSON_OS_LAPTOP_H

#include <stdio.h>

typedef enum {
    POWER_UNKNOWN = 0,
    POWER_DISCHARGING,
    POWER_CHARGING,
    POWER_FULL,
    POWER_NOT_CHARGING
} PowerState;

typedef struct {
    int known;             /* at least one battery pack was found */
    int percent;           /* 0 - 100 */
    int charging;          /* charging or full */
    PowerState state;
    int ac_online;         /* 1 plugged in, 0 on battery, -1 unknown */
    int minutes_left;      /* minutes to empty (or to full while charging), -1 unknown */
    int packs;             /* number of battery packs, e.g. 2 on dual battery ThinkPads */
    int temp_c;            /* hottest thermal zone, -1 unknown */
    int fan_rpm;           /* -1 unknown */
    int fan_level;         /* -1 unknown, -2 means "auto" */
    int brightness;        /* -1 unknown */
    int brightness_max;
    int charge_start;      /* ThinkPad charge threshold start, -1 unknown */
    int charge_end;        /* ThinkPad charge threshold stop, -1 unknown */
    int thinkpad_acpi;     /* thinkpad_acpi module is loaded */
    char vendor[32];
    char model[64];
    char product[64];
    int is_thinkpad;
} LaptopStatus;

/* Reads battery, AC, thermal, fan and backlight state. Never fails: unknown
   values stay -1 and known is 0 when no battery is reported.
   LESSON_OS_SYSROOT prefixes every /sys and /proc path (useful for tests).
   LESSON_OS_BATTERY=82 or 82,charging forces a battery reading. */
void laptop_read(LaptopStatus *status);

/* "charging", "discharging", "full", "not charging", "unknown" */
const char *laptop_power_word(const LaptopStatus *status);

/* Short text for the top bar, e.g. "82% · 2h 10m left". */
const char *laptop_summary(const LaptopStatus *status, char *buffer, size_t size);

/* Multi line report, used by "lesson-os --status" and the status command. */
void laptop_report(const LaptopStatus *status, FILE *out);

/* Moves the screen backlight by delta steps (negative is darker).
   Returns the new brightness value, or -1 when it cannot be changed. */
int laptop_brightness_step(int delta);

#endif
