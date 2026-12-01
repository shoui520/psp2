/* libsonythread_db: what the debugger shows of a thread, from its struct __pthread_st. */

#include <string.h>

#include "thread_db.h"
#include "../libsonypthread/pthread_private.h"

td_err_e
td_thr_get_info(const td_thrhandle_t *th, td_thrinfo_t *infop)
{
	struct __pthread_st thread;
	td_thrinfo_t info;
	td_sigset_t empty;
	td_thragent_t *ta;
	td_thr_state_e state;
	psaddr_t tid, startfunc, stkbase;
	char *tls;
	long stksize;
	lwpid_t lid;

	if (ps_pdread(th->th_ta_p->ph, th->th_unique, &thread, sizeof(thread)) != PS_OK)
		return TD_ERR;
	state = thread.pt_exited ? TD_THR_ZOMBIE : TD_THR_ACTIVE;
	tid = th->th_unique;
	tls = (char *)thread.pt_specific;
	ta = th->th_ta_p;
	startfunc = (psaddr_t)thread.pt_start;
	stkbase = thread.pt_stackptr;
	stksize = thread.pt_stacksize;
	lid = thread.pt_pid;
	if (lid == 0)
		lid = ps_getpid(ta->ph);
	memset(&empty, 0, sizeof(empty));
	memset(&info, 0, sizeof(info));
	memcpy(&info.ti_sigmask, &empty, sizeof(info.ti_sigmask));
	memcpy(&info.ti_pending, &empty, sizeof(info.ti_pending));
	info.ti_ta_p = ta;
	info.ti_user_flags = 0;
	info.ti_tid = tid;
	info.ti_tls = tls;
	info.ti_startfunc = startfunc;
	info.ti_stkbase = stkbase;
	info.ti_stksize = stksize;
	info.ti_ro_area = NULL;
	info.ti_ro_size = 0;
	info.ti_state = state;
	info.ti_db_suspended = 0;
	info.ti_type = TD_THR_USER;
	info.ti_pc = 0;
	info.ti_sp = 0;
	info.ti_flags = 0;
	info.ti_pri = 0;
	info.ti_lid = lid;
	info.ti_traceme = 0;
	info.ti_preemptflag = 0;
	info.ti_pirecflag = 0;
	info.ti_events.event_bits[0] = 0;
	info.ti_events.event_bits[1] = 0;
	memcpy(infop, &info, sizeof(info));
	return TD_OK;
}
