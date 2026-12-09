/*
 * libsonythread_db: the event the thread library left in its event_msg, taken out of the
 * process.
 */

#include "thread_db.h"
#include "../libsonypthread/pthread_private.h"

td_err_e
td_ta_event_getmsg(const td_thragent_t *ta, td_event_msg_t *msg)
{
	static td_thrhandle_t handle;
	struct pthread_event_msg event;
	td_event_msg_t message;
	struct __pthread_st *thread;
	psaddr_t address = ta->event_msg;
	int number, result;

	if (ps_pdread(ta->ph, address, &event, sizeof(event)) != PS_OK)
		return TD_ERR;
	number = event.event;
	thread = event.thread;
	if (thread == NULL || number == 0)
		return TD_NOMSG;
	if (td_ta_map_id2thr(ta, thread, &handle) != TD_OK)
		return TD_ERR;
	/* taken: the thread library's copy is cleared */
	event.event = 0;
	event.thread = NULL;
	result = ps_pdwrite(ta->ph, address, &event, sizeof(event));
	if (result != PS_OK)
		return TD_ERR;
	message.event = number;
	message.th_p = &handle;
	message.msg.data = 0;
	*msg = message;
	return result;
}
