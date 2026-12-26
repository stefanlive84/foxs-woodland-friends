/* Each arcade game is its own .so: it gets the API table from the host before plugin_start. */
#include "plugin.h"
const struct plugin_api *rb;
void fwf_set_api(const struct plugin_api *a) { rb = a; }
