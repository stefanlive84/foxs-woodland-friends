/* Do-nothing versions of the Tools hooks, so the game links without apps/woodland_tools/.
 * The real functions in woodland_tools override these (they are weak). */
#include "woodland.h"

__attribute__((weak)) int woodland_tools_menu(void)
{
    wg_message("Tools coming soon", NULL, 2 * HZ);
    return 0;
}

__attribute__((weak)) void woodland_tools_tick(void) {}

__attribute__((weak)) bool woodland_tools_keep_awake(void) { return false; }
