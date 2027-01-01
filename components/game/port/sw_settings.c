// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// The settings of the port itself: user/tanmatsu.cfg in the game's folder,
// next to the games' own settings and the pilots. Lines of "name = number".
#include "sw_internal.h"

static char     path[160];
static volatile uint64_t changed_at;

// The speaker volume is the launcher's until the player sets one in the game,
// and only that one is saved, as "speaker". Up to 0.1.1 the file had "volume"
// with every setting, also the 70 that nobody had chosen: 70 counts for none.
#define OLD_FIXED_VOLUME 70
static int  start_volume;
static bool volume_chosen;

static const struct { const char* name; int* value; int least, most; } items[] = {
    {"sensitivity", &sw_settings.sensitivity, 10, 300},
    {"invert", &sw_settings.invert, 0, 1},
    {"large", &sw_settings.large, 0, 1},
};
#define COUNT ((int)(sizeof(items) / sizeof(items[0])))

void sw_settings_load(const char* folder) {
    snprintf(path, sizeof(path), "%s/user/tanmatsu.cfg", folder);
    start_volume = sw_settings.volume;
    FILE* f = fopen(path, "r");
    if (f == NULL) { return; }
    char line[100], name[40];
    int  value;
    while (fgets(line, sizeof(line), f) != NULL) {
        if (sscanf(line, " %39[a-z] = %d", name, &value) != 2) { continue; }
        if (strcmp(name, "speaker") == 0 || (strcmp(name, "volume") == 0 && value != OLD_FIXED_VOLUME)) {
            sw_settings.volume = value < 0 ? 0 : value > 100 ? 100 : value;
            volume_chosen      = true;
        }
        for (int i = 0; i < COUNT; i++) {
            if (strcmp(name, items[i].name) == 0) {
                *items[i].value = value < items[i].least ? items[i].least : value > items[i].most ? items[i].most : value;
            }
        }
    }
    fclose(f);
}

void sw_settings_changed(void) { changed_at = sw_time_us(); }

void sw_settings_tick(void) {
    if (changed_at != 0 && sw_time_us() - changed_at > 2000000) { sw_settings_flush(); }
}

void sw_settings_flush(void) {
    if (changed_at == 0 || path[0] == 0) { return; }
    changed_at = 0;
    FILE* f    = fopen(path, "w");
    if (f == NULL) { return; }
    fputs("# Settings of the Tanmatsu version. Read when the game starts.\n"
          "# speaker: the volume, 0 to 100. Without this line it is the launcher's.\n"
          "# sensitivity: 10 to 300, of the arrow keys and the mouse in flight.\n"
          "# invert: 1 swaps up and down in flight. large: 1 flies TIE Fighter in 640x480.\n", f);
    for (int i = 0; i < COUNT; i++) { fprintf(f, "%s = %d\n", items[i].name, *items[i].value); }
    volume_chosen = volume_chosen || sw_settings.volume != start_volume;
    if (volume_chosen) { fprintf(f, "speaker = %d\n", sw_settings.volume); }
    fclose(f);
}
