/*
 * libsonythread_db: the handle of the thread that is a given process. The thread library's
 * list holds every thread but the main one, which is the answer when no other fits.
 */

#include "thread_db.h"
#include "../libsonypthread/pthread_private.h"

td_err_e
td_ta_map_lwp2thr(const td_thragent_t *ta, lwpid_t lwpid, td_thrhandle_t *th)
{
	struct __pthread_st thread;
	struct pthread_entries entries;
	struct pthread_entry entry;
	psaddr_t head = ta->entries;
	psaddr_t next;

	if (ps_pdread(ta->ph, head, &entries, sizeof(entries)) != PS_OK)
		return TD_ERR;
	for (next = entries.threads.next; next != head; next = entry.link.next) {
		if (ps_pdread(ta->ph, next, &entry, sizeof(entry)) != PS_OK)
			return TD_ERR;
		if (ps_pdread(ta->ph, entry.thread, &thread, sizeof(thread)) != PS_OK)
			return TD_ERR;
		if (thread.pt_pid == lwpid) {
			th->th_ta_p = (td_thragent_t *)ta;
			th->th_unique = entry.thread;
			return TD_OK;
		}
	}
	th->th_ta_p = (td_thragent_t *)ta;
	th->th_unique = ta->main_thread;
	return TD_OK;
}
