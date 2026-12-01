/* libsonythread_db: where the debugger puts its breakpoint to learn of an event. */

#include "thread_db.h"

td_err_e
td_ta_event_addr(const td_thragent_t *ta, td_event_e event, td_notify_t *notify)
{
	td_notify_t bpt;

	if (event == TD_DEATH)
		bpt.u.bptaddr = ta->death_event;
	else if (event == TD_CREATE)
		bpt.u.bptaddr = ta->create_event;
	else
		return TD_ERR;
	bpt.type = NOTIFY_BPT;
	*notify = bpt;
	return TD_OK;
}
