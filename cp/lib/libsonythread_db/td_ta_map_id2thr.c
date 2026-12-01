/* libsonythread_db: the handle of a thread, from its pthread_t. */

#include "thread_db.h"

td_err_e
td_ta_map_id2thr(const td_thragent_t *ta, psaddr_t thread, td_thrhandle_t *th)
{
	th->th_ta_p = (td_thragent_t *)ta;
	th->th_unique = thread;
	return TD_OK;
}
