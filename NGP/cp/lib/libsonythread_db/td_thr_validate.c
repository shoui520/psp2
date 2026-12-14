/* libsonythread_db: every handle is taken as good. */

#include "thread_db.h"

td_err_e
td_thr_validate(const td_thrhandle_t *th)
{
	return TD_OK;
}
