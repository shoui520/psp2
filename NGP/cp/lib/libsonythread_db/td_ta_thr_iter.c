/*
 * libsonythread_db: a function called for every thread of the process, the main thread
 * first and then the thread library's list.
 */

#include "thread_db.h"
#include "../libsonypthread/pthread_private.h"

td_err_e
td_ta_thr_iter(const td_thragent_t *ta, td_thr_iter_f *callback, void *cbdata,
    td_thr_state_e state, int priority, td_sigset_t *sigmask, unsigned int user_flags)
{
	struct pthread_entries entries;
	struct pthread_entry entry;
	td_thrhandle_t handle;
	psaddr_t head, next;

	handle.th_ta_p = (td_thragent_t *)ta;
	handle.th_unique = ta->main_thread;
	callback(&handle, cbdata);
	head = ta->entries;
	if (ps_pdread(ta->ph, head, &entries, sizeof(entries)) != PS_OK)
		return TD_ERR;
	for (next = entries.threads.next; next != head; next = entry.link.next) {
		if (ps_pdread(ta->ph, next, &entry, sizeof(entry)) != PS_OK)
			return TD_ERR;
		handle.th_unique = entry.thread;
		callback(&handle, cbdata);
	}
	return TD_OK;
}
