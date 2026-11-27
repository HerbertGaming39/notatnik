#define _POSIX_C_SOURCE 200809L

#include "laptop.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define PATH_LEN 1024
#define NAME_LEN 256

static char g_root[NAME_LEN];
static int g_root_ready = 0;

static const char *sysroot(void)
{
    if (!g_root_ready) {
        const char *env = getenv("LESSON_OS_SYSROOT");
        g_root[0] = '\0';
        if (env && *env) {
            size_t length = strlen(env);
            while (length > 1 && env[length - 1] == '/') length--;
            if (length >= sizeof(g_root)) length = sizeof(g_root) - 1;
            memcpy(g_root, env, length);
            g_root[length] = '\0';
        }
        g_root_ready = 1;
    }
    return g_root;
}

static void join3(char *out, size_t size, const char *first, const char *second, const char *third)
{
    size_t a = strlen(first);
    size_t b = strlen(second);
    size_t c = strlen(third);
    if (a + b + c + 1 > size) {
        if (size > 0) out[0] = '\0';
        return;
    }
    memcpy(out, first, a);
    memcpy(out + a, second, b);
    memcpy(out + a + b, third, c + 1);
}

static void join2(char *out, size_t size, const char *first, const char *second)
{
    join3(out, size, first, second, "");
}

/* Path inside the (possibly redirected) system root. */
static void sys_path(char *out, size_t size, const char *relative)
{
    join2(out, size, sysroot(), relative);
}

static long long read_number_at(const char *path)
{
    FILE *file = fopen(path, "r");
    if (!file) return -1;
    long long value = 0;
    int ok = fscanf(file, "%lld", &value) == 1;
    fclose(file);
    return ok ? value : -1;
}

static int write_number_at(const char *path, int value)
{
    FILE *file = fopen(path, "w");
    if (!file) return 0;
    int ok = fprintf(file, "%d\n", value) > 0;
    fclose(file);
    return ok;
}

static int read_text_at(const char *path, char *out, size_t size)
{
    FILE *file = fopen(path, "r");
    if (!file) return 0;
    int ok = fgets(out, (int)size, file) != NULL;
    fclose(file);
    if (!ok) return 0;
    size_t length = strlen(out);
    while (length > 0 && (out[length - 1] == '\n' || out[length - 1] == '\r')) {
        out[--length] = '\0';
    }
    return 1;
}

static long long read_number(char *buffer, size_t size, const char *directory, const char *leaf)
{
    join2(buffer, size, directory, leaf);
    return read_number_at(buffer);
}

static int read_text(char *buffer, size_t size, const char *directory, const char *leaf,
                     char *out, size_t out_size)
{
    join2(buffer, size, directory, leaf);
    return read_text_at(buffer, out, out_size);
}

static int contains(const char *haystack, const char *needle)
{
    char lower[NAME_LEN];
    size_t i = 0;
    for (; haystack[i] && i + 1 < sizeof(lower); i++) {
        lower[i] = (char)tolower((unsigned char)haystack[i]);
    }
    lower[i] = '\0';

    char wanted[64];
    size_t j = 0;
    for (; needle[j] && j + 1 < sizeof(wanted); j++) {
        wanted[j] = (char)tolower((unsigned char)needle[j]);
    }
    wanted[j] = '\0';
    return strstr(lower, wanted) != NULL;
}

typedef struct {
    long long energy_now;
    long long energy_full;
    long long power_now;
    long long charge_now;
    long long charge_full;
    long long current_now;
    int capacity;
    char status[32];
} Pack;

static int read_pack(const char *directory, Pack *pack)
{
    char path[PATH_LEN];

    long long value = read_number(path, sizeof(path), directory, "/energy_now");
    if (value >= 0) {
        pack->energy_now = value;
        pack->energy_full = read_number(path, sizeof(path), directory, "/energy_full");
        pack->power_now = read_number(path, sizeof(path), directory, "/power_now");
    }

    value = read_number(path, sizeof(path), directory, "/charge_now");
    if (value >= 0) {
        pack->charge_now = value;
        pack->charge_full = read_number(path, sizeof(path), directory, "/charge_full");
        pack->current_now = read_number(path, sizeof(path), directory, "/current_now");
    }

    pack->capacity = (int)read_number(path, sizeof(path), directory, "/capacity");
    if (!read_text(path, sizeof(path), directory, "/status", pack->status, sizeof(pack->status))) {
        pack->status[0] = '\0';
    }

    if (pack->energy_now < 0 && pack->charge_now < 0 && pack->capacity < 0) return 0;
    return 1;
}

static void read_power_supply(LaptopStatus *status)
{
    char base[PATH_LEN];
    sys_path(base, sizeof(base), "/sys/class/power_supply");
    DIR *directory = opendir(base);
    if (!directory) return;

    Pack packs[8];
    int pack_count = 0;
    memset(packs, 0, sizeof(packs));
    status->ac_online = -1;

    char path[PATH_LEN];
    struct dirent *entry;
    while ((entry = readdir(directory)) != NULL) {
        if (entry->d_name[0] == '.') continue;

        char pack_path[PATH_LEN];
        join3(pack_path, sizeof(pack_path), base, "/", entry->d_name);

        char type[64] = {0};
        read_text(path, sizeof(path), pack_path, "/type", type, sizeof(type));

        long long online = read_number(path, sizeof(path), pack_path, "/online");

        int is_battery = contains(type, "battery") ||
                         (type[0] == '\0' && strncmp(entry->d_name, "BAT", 3) == 0);
        int is_mains = contains(type, "mains") || contains(type, "ac") ||
                       strncmp(entry->d_name, "AC", 2) == 0 ||
                       strncmp(entry->d_name, "ADP", 3) == 0;

        if (is_battery && pack_count < (int)(sizeof(packs) / sizeof(packs[0]))) {
            Pack pack;
            memset(&pack, 0, sizeof(pack));
            pack.capacity = -1;
            pack.energy_now = -1;
            pack.energy_full = -1;
            pack.power_now = -1;
            pack.charge_now = -1;
            pack.charge_full = -1;
            pack.current_now = -1;
            if (read_pack(pack_path, &pack)) packs[pack_count++] = pack;
        } else if (is_mains && online >= 0) {
            status->ac_online = online > 0 ? 1 : 0;
        }
    }
    closedir(directory);

    status->packs = pack_count;
    if (pack_count == 0) return;

    long long energy_now = 0, energy_full = 0, power = 0;
    long long charge_now = 0, charge_full = 0, current = 0;
    int have_energy = 0, have_charge = 0, capacity_sum = 0, capacity_count = 0;
    int charging = 0, discharging = 0, full = 0, not_charging = 0;

    for (int i = 0; i < pack_count; i++) {
        Pack *pack = &packs[i];
        if (pack->energy_now >= 0 && pack->energy_full > 0) {
            energy_now += pack->energy_now;
            energy_full += pack->energy_full;
            have_energy = 1;
            if (pack->power_now > 0) power += pack->power_now;
        }
        if (pack->charge_now >= 0 && pack->charge_full > 0) {
            charge_now += pack->charge_now;
            charge_full += pack->charge_full;
            have_charge = 1;
            if (pack->current_now > 0) current += pack->current_now;
        }
        if (pack->capacity >= 0) {
            capacity_sum += pack->capacity;
            capacity_count++;
        }
        if (contains(pack->status, "discharging")) discharging++;
        else if (contains(pack->status, "not charging")) not_charging++;
        else if (contains(pack->status, "charging")) charging++;
        else if (contains(pack->status, "full")) full++;
    }

    status->known = 1;

    if (have_energy) {
        status->percent = (int)((energy_now * 100 + energy_full / 2) / energy_full);
    } else if (have_charge) {
        status->percent = (int)((charge_now * 100 + charge_full / 2) / charge_full);
    } else if (capacity_count > 0) {
        status->percent = capacity_sum / capacity_count;
    } else {
        status->percent = 0;
    }
    if (status->percent > 100) status->percent = 100;
    if (status->percent < 0) status->percent = 0;

    if (discharging > 0) {
        status->state = POWER_DISCHARGING;
    } else if (charging > 0) {
        status->state = POWER_CHARGING;
    } else if (full > 0 && not_charging == 0) {
        status->state = POWER_FULL;
    } else if (not_charging > 0) {
        status->state = POWER_NOT_CHARGING;
    } else {
        status->state = POWER_UNKNOWN;
    }

    if (status->ac_online < 0 && (charging || full || not_charging)) status->ac_online = 1;
    if (status->ac_online < 0 && discharging) status->ac_online = 0;

    status->charging = status->state == POWER_CHARGING || status->state == POWER_FULL ||
                       (status->ac_online == 1 && status->state != POWER_DISCHARGING);

    if (status->state == POWER_DISCHARGING) {
        if (have_energy && power > 0) {
            status->minutes_left = (int)(energy_now * 60 / power);
        } else if (have_charge && current > 0) {
            status->minutes_left = (int)(charge_now * 60 / current);
        }
    } else if (status->state == POWER_CHARGING) {
        if (have_energy && power > 0 && energy_full > energy_now) {
            status->minutes_left = (int)((energy_full - energy_now) * 60 / power);
        } else if (have_charge && current > 0 && charge_full > charge_now) {
            status->minutes_left = (int)((charge_full - charge_now) * 60 / current);
        }
    }
}

static void read_thermal(LaptopStatus *status)
{
    char base[PATH_LEN];
    sys_path(base, sizeof(base), "/sys/class/thermal");
    DIR *directory = opendir(base);
    if (directory) {
        char path[PATH_LEN];
        struct dirent *entry;
        while ((entry = readdir(directory)) != NULL) {
            if (strncmp(entry->d_name, "thermal_zone", 12) != 0) continue;
            char zone[PATH_LEN];
            join3(zone, sizeof(zone), base, "/", entry->d_name);
            long long milli = read_number(path, sizeof(path), zone, "/temp");
            if (milli <= 0) continue;
            int celsius = (int)(milli / 1000);
            if (celsius > status->temp_c) status->temp_c = celsius;
        }
        closedir(directory);
    }

    if (status->temp_c < 0) {
        char path[PATH_LEN];
        sys_path(path, sizeof(path), "/proc/acpi/ibm/thermal");
        FILE *file = fopen(path, "r");
        if (file) {
            char line[NAME_LEN];
            while (fgets(line, sizeof(line), file)) {
                if (strncmp(line, "temperatures:", 13) != 0) continue;
                const char *cursor = line + 13;
                while (*cursor) {
                    while (*cursor && !isdigit((unsigned char)*cursor) && *cursor != '-') cursor++;
                    if (!*cursor) break;
                    int value = atoi(cursor);
                    if (value > status->temp_c) status->temp_c = value;
                    while (*cursor && (*cursor == '-' || isdigit((unsigned char)*cursor))) cursor++;
                }
            }
            fclose(file);
        }
    }
}

static void read_thinkpad(LaptopStatus *status)
{
    char path[PATH_LEN];
    sys_path(path, sizeof(path), "/proc/acpi/ibm/fan");
    FILE *file = fopen(path, "r");
    if (file) {
        char line[NAME_LEN];
        while (fgets(line, sizeof(line), file)) {
            if (strncmp(line, "speed:", 6) == 0) {
                const char *cursor = line + 6;
                while (*cursor && !isdigit((unsigned char)*cursor)) cursor++;
                if (*cursor) status->fan_rpm = atoi(cursor);
            } else if (strncmp(line, "level:", 6) == 0) {
                const char *cursor = line + 6;
                while (*cursor && isspace((unsigned char)*cursor)) cursor++;
                if (strncmp(cursor, "auto", 4) == 0) status->fan_level = -2;
                else if (isdigit((unsigned char)*cursor)) status->fan_level = atoi(cursor);
            }
        }
        fclose(file);
    }

    char value[32];
    sys_path(path, sizeof(path), "/sys/module/thinkpad_acpi");
    if (read_text_at(path, value, sizeof(value))) status->thinkpad_acpi = 1;
    sys_path(path, sizeof(path), "/proc/acpi/ibm/driver");
    if (read_text_at(path, value, sizeof(value))) status->thinkpad_acpi = 1;

    char base[PATH_LEN];
    sys_path(base, sizeof(base), "/sys/devices/virtual/dmi/id");
    if (read_text(path, sizeof(path), base, "/sys_vendor", status->vendor, sizeof(status->vendor))) {
        if (contains(status->vendor, "lenovo") || contains(status->vendor, "ibm")) {
            status->thinkpad_acpi = 1;
        }
    }
    read_text(path, sizeof(path), base, "/product_version", status->model, sizeof(status->model));
    read_text(path, sizeof(path), base, "/product_name", status->product, sizeof(status->product));

    if (status->model[0] == '\0') {
        snprintf(status->model, sizeof(status->model), "%s", status->product);
    }
    if (contains(status->model, "thinkpad") || contains(status->product, "thinkpad") ||
        contains(status->vendor, "lenovo") || status->thinkpad_acpi) {
        status->is_thinkpad = 1;
    }

    char supply[PATH_LEN];
    sys_path(supply, sizeof(supply), "/sys/class/power_supply");
    static const char *names[] = {"BAT0", "BAT1"};
    for (int i = 0; i < 2; i++) {
        char pack[PATH_LEN];
        join3(pack, sizeof(pack), supply, "/", names[i]);
        if (status->charge_start < 0) {
            status->charge_start = (int)read_number(path, sizeof(path), pack,
                                                    "/charge_control_start_threshold");
        }
        if (status->charge_end < 0) {
            status->charge_end = (int)read_number(path, sizeof(path), pack,
                                                  "/charge_control_end_threshold");
        }
    }
}

static int backlight_dir(char *out, size_t size)
{
    static const char *preferred[] = {
        "thinkpad_screen", "acpi_video0", "acpi_video1", "intel_backlight",
        "amdgpu_bl0", "amdgpu_bl1", "nouveau_bl0", "radeon_bl0"
    };

    char base[PATH_LEN];
    sys_path(base, sizeof(base), "/sys/class/backlight");
    DIR *directory = opendir(base);
    if (!directory) return 0;

    char chosen[NAME_LEN] = {0};
    struct dirent *entry;
    while ((entry = readdir(directory)) != NULL) {
        if (entry->d_name[0] == '.') continue;
        if (!chosen[0]) {
            snprintf(chosen, sizeof(chosen), "%s", entry->d_name);
        }
        for (size_t i = 0; i < sizeof(preferred) / sizeof(preferred[0]); i++) {
            if (strcmp(entry->d_name, preferred[i]) == 0) {
                snprintf(chosen, sizeof(chosen), "%s", entry->d_name);
                closedir(directory);
                join3(out, size, base, "/", chosen);
                return 1;
            }
        }
    }
    closedir(directory);
    if (!chosen[0]) return 0;
    join3(out, size, base, "/", chosen);
    return 1;
}

static void read_backlight(LaptopStatus *status)
{
    char directory[PATH_LEN];
    if (!backlight_dir(directory, sizeof(directory))) return;

    char path[PATH_LEN];
    long long current = read_number(path, sizeof(path), directory, "/brightness");
    if (current < 0) {
        current = read_number(path, sizeof(path), directory, "/actual_brightness");
    }
    long long maximum = read_number(path, sizeof(path), directory, "/max_brightness");
    if (current >= 0) status->brightness = (int)current;
    if (maximum > 0) status->brightness_max = (int)maximum;
}

void laptop_read(LaptopStatus *status)
{
    memset(status, 0, sizeof(*status));
    status->percent = 0;
    status->ac_online = -1;
    status->minutes_left = -1;
    status->temp_c = -1;
    status->fan_rpm = -1;
    status->fan_level = -1;
    status->brightness = -1;
    status->brightness_max = -1;
    status->charge_start = -1;
    status->charge_end = -1;

    const char *override = getenv("LESSON_OS_BATTERY");
    if (override && *override) {
        int value = atoi(override);
        if (value > 0) {
            status->known = 1;
            status->packs = 1;
            status->percent = value > 100 ? 100 : value;
            status->charging = strstr(override, "charg") != NULL || strstr(override, "AC") != NULL;
            status->state = status->charging ? POWER_CHARGING : POWER_DISCHARGING;
            status->ac_online = status->charging ? 1 : 0;
        }
    }

    read_power_supply(status);
    read_thinkpad(status);
    read_thermal(status);
    read_backlight(status);

    if (!status->known) {
        /* macOS fallback, only when no sysfs battery exists. */
        FILE *pipe = popen("pmset -g batt 2>/dev/null", "r");
        if (pipe) {
            char line[512];
            while (fgets(line, sizeof(line), pipe)) {
                char *percent = strchr(line, '%');
                if (!percent) continue;
                int value = 0;
                int found = 0;
                for (char *cursor = percent; cursor >= line; cursor--) {
                    if (isdigit((unsigned char)*cursor)) {
                        value = atoi(cursor);
                        found = 1;
                        break;
                    }
                }
                if (found) {
                    status->known = 1;
                    status->packs = 1;
                    status->percent = value > 100 ? 100 : value;
                    status->charging = strstr(line, "charging") != NULL ||
                                       strstr(line, "AC Power") != NULL;
                    status->state = status->charging ? POWER_CHARGING : POWER_DISCHARGING;
                    status->ac_online = status->charging ? 1 : 0;
                    break;
                }
            }
            pclose(pipe);
        }
    }
}

const char *laptop_power_word(const LaptopStatus *status)
{
    switch (status->state) {
        case POWER_DISCHARGING: return "discharging";
        case POWER_CHARGING: return "charging";
        case POWER_FULL: return "full";
        case POWER_NOT_CHARGING: return "not charging";
        default: break;
    }
    return "unknown";
}

static void format_minutes(int minutes, char *out, size_t size)
{
    if (minutes < 0) {
        snprintf(out, size, "unknown");
        return;
    }
    if (minutes < 60) {
        snprintf(out, size, "%dm", minutes);
        return;
    }
    snprintf(out, size, "%dh %02dm", minutes / 60, minutes % 60);
}

const char *laptop_summary(const LaptopStatus *status, char *buffer, size_t size)
{
    if (!status->known) {
        snprintf(buffer, size, "Battery not reported");
        return buffer;
    }

    char left[32];
    format_minutes(status->minutes_left, left, sizeof(left));

    if (status->state == POWER_CHARGING && status->minutes_left >= 0) {
        snprintf(buffer, size, "%d%% · %s to full", status->percent, left);
    } else if (status->state == POWER_CHARGING) {
        snprintf(buffer, size, "%d%% · charging", status->percent);
    } else if (status->state == POWER_FULL) {
        snprintf(buffer, size, "%d%% · full", status->percent);
    } else if (status->state == POWER_DISCHARGING && status->minutes_left >= 0) {
        snprintf(buffer, size, "%d%% · %s left", status->percent, left);
    } else {
        snprintf(buffer, size, "%d%% · %s", status->percent, laptop_power_word(status));
    }
    return buffer;
}

void laptop_report(const LaptopStatus *status, FILE *out)
{
    char left[32];
    format_minutes(status->minutes_left, left, sizeof(left));

    fprintf(out, "Machine      : ");
    if (status->vendor[0] || status->model[0]) {
        fprintf(out, "%s %s", status->vendor, status->model);
        if (status->product[0] && strcmp(status->product, status->model) != 0) {
            fprintf(out, " (%s)", status->product);
        }
        fprintf(out, "\n");
    } else {
        fprintf(out, "not reported\n");
    }

    fprintf(out, "ThinkPad     : %s\n",
            status->is_thinkpad ? (status->thinkpad_acpi ? "yes, thinkpad_acpi loaded"
                                                         : "yes, thinkpad_acpi not loaded")
                                : "no");

    if (status->known) {
        fprintf(out, "Battery      : %d%% %s", status->percent, laptop_power_word(status));
        if (status->packs > 1) fprintf(out, ", %d packs", status->packs);
        if (status->minutes_left >= 0) {
            fprintf(out, ", %s %s", left, status->state == POWER_CHARGING ? "to full" : "left");
        }
        fprintf(out, "\n");
    } else {
        fprintf(out, "Battery      : not reported\n");
    }

    if (status->ac_online < 0) fprintf(out, "AC adapter   : unknown\n");
    else fprintf(out, "AC adapter   : %s\n", status->ac_online ? "plugged in" : "unplugged");

    if (status->brightness >= 0 && status->brightness_max > 0) {
        fprintf(out, "Brightness   : %d/%d\n", status->brightness, status->brightness_max);
    } else {
        fprintf(out, "Brightness   : not reported\n");
    }

    if (status->temp_c >= 0) fprintf(out, "Temperature  : %d C\n", status->temp_c);
    else fprintf(out, "Temperature  : not reported\n");

    if (status->fan_rpm >= 0) {
        fprintf(out, "Fan          : %d rpm", status->fan_rpm);
        if (status->fan_level == -2) fprintf(out, " (level auto)");
        else if (status->fan_level >= 0) fprintf(out, " (level %d)", status->fan_level);
        fprintf(out, "\n");
    } else {
        fprintf(out, "Fan          : not reported\n");
    }

    if (status->charge_start >= 0 || status->charge_end >= 0) {
        fprintf(out, "Charge limit : ");
        if (status->charge_start >= 0) fprintf(out, "start %d%% ", status->charge_start);
        if (status->charge_end >= 0) fprintf(out, "stop %d%%", status->charge_end);
        fprintf(out, "\n");
    }
}

int laptop_brightness_step(int delta)
{
    char directory[PATH_LEN];
    if (!backlight_dir(directory, sizeof(directory))) return -1;

    char path[PATH_LEN];
    long long maximum = read_number(path, sizeof(path), directory, "/max_brightness");
    if (maximum <= 0) maximum = 100;

    long long current = read_number(path, sizeof(path), directory, "/brightness");
    if (current < 0) return -1;

    long long step = maximum / 20;
    if (step < 1) step = 1;
    long long next = current + step * delta;
    if (next < 1) next = 1;
    if (next > maximum) next = maximum;

    join2(path, sizeof(path), directory, "/brightness");
    if (!write_number_at(path, (int)next)) return -1;
    return (int)next;
}
