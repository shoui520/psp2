/* libsonythread_db: every thread always reports its events. */

#include "thread_db.h"

td_err_e
td_thr_event_enable(const td_thrhandle_t *th, int enable)
{
	return TD_OK;
}
