/* libsonythread_db: the names of the thread library the debugger must be able to find. */

#include <stddef.h>

#include "thread_db.h"

static const char *symbol_list[] = {
	"xxx_create",
	"xxx_death_event",
	"event_msg",
	"x_pthread_entries",
	"_main_thread",
	NULL
};

const char **
td_symbol_list(void)
{
	return symbol_list;
}
