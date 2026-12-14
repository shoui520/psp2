/* libsonythread_db: every event is always reported; nothing to choose. */

#include "thread_db.h"

td_err_e
td_ta_set_event(const td_thragent_t *ta, td_thr_events_t *event)
{
	return TD_OK;
}
