#ifndef DRUSH_NANOJAVA_BRIDGE_H
#define DRUSH_NANOJAVA_BRIDGE_H

#include <stdbool.h>

int nanojava_run(const char *classlib_path, const char *game_path, void (*poll)(void));
void nanojava_request_exit(void);
bool nanojava_is_exiting(void);
const char *nanojava_error(void);

#endif
