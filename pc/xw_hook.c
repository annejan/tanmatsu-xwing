/* Script commands of X-Wing: "mission NAME" replaces the mission before the flight starts. */
#include "headless.h"
#include "xw/frontend/shipext.h"
#include "xw/flight/shell_flight.h"
#include <stdio.h>
#include <string.h>
extern char g_shellMissionName[];
int xw_hook(const char* l) {
	if (!strncmp(l, "mission ", 8)) { printf("[mission] %s -> %s\n", g_shellMissionName, l + 8); strcpy(g_shellMissionName, l + 8); return 1; }
	return 0;
}
