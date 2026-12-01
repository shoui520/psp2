/*
 * libsonythread_db: the description of a process, with the addresses of the thread
 * library's objects the other functions read.
 */

#include <stdlib.h>

#include "thread_db.h"

#define	LIBPTHREAD_SO	"libsonypthread.so"

td_err_e
td_ta_new(struct ps_prochandle *ps, td_thragent_t **ta)
{
	td_thragent_t *agent;

	agent = malloc(sizeof(*agent));
	if (agent == NULL)
		return TD_MALLOC;
	agent->ph = ps;
	if (ps_pglobal_lookup(ps, LIBPTHREAD_SO, "xxx_create_event",
	    &agent->create_event) != PS_OK)
		return TD_NOLIBTHREAD;
	if (ps_pglobal_lookup(agent->ph, LIBPTHREAD_SO, "event_msg",
	    &agent->event_msg) != PS_OK)
		return TD_ERR;
	if (ps_pglobal_lookup(agent->ph, LIBPTHREAD_SO, "xxx_death_event",
	    &agent->death_event) != PS_OK)
		return TD_ERR;
	if (ps_pglobal_lookup(agent->ph, LIBPTHREAD_SO, "x_pthread_entries",
	    &agent->entries) != PS_OK)
		return TD_ERR;
	if (ps_pglobal_lookup(agent->ph, LIBPTHREAD_SO, "_main_thread",
	    &agent->main_thread) != PS_OK)
		return TD_ERR;
	*ta = agent;
	return TD_OK;
}
