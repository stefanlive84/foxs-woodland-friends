/* Woodland Tools: the interface the pet game uses. Include as "woodland_tools/woodland_tools.h". */
#ifndef WOODLAND_TOOLS_H
#define WOODLAND_TOOLS_H
#include <stdbool.h>

int  woodland_tools_menu(void);        /* the Tools menu; returns 1 if USB was connected, else 0 */
void woodland_tools_tick(void);        /* call about every 250 ms: fires due alarms/reminders/countdown */
bool woodland_tools_keep_awake(void);  /* true while an alarm, reminder or countdown is armed */

#endif
