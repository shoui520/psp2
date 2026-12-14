/*
 * libsonythread_db: a thread's registers, read and written through its process. A thread
 * that has exited has none, and the call does nothing.
 */

#include "thread_db.h"
#include "../libsonypthread/pthread_private.h"

td_err_e
td_thr_getfpregs(const td_thrhandle_t *th, prfpregset_t *fpregs)
{
	struct __pthread_st thread;
	lwpid_t lid;
	ps_err_e error;

	if (ps_pdread(th->th_ta_p->ph, th->th_unique, &thread, sizeof(thread)) != PS_OK)
		return TD_ERR;
	if (thread.pt_exited)
		return TD_OK;
	lid = thread.pt_pid;
	if (lid == 0)
		lid = ps_getpid(th->th_ta_p->ph);
	error = ps_lgetfpregs(th->th_ta_p->ph, lid, fpregs);
	if (error == PS_OK)
		return TD_OK;
	if (error == PS_NOFREGS)
		return TD_NOFPREGS;
	return TD_ERR;
}

td_err_e
td_thr_getgregs(const td_thrhandle_t *th, prgregset_t gregs)
{
	struct __pthread_st thread;
	td_err_e result = TD_ERR;
	lwpid_t lid;

	if (ps_pdread(th->th_ta_p->ph, th->th_unique, &thread, sizeof(thread)) == PS_OK) {
		result = TD_OK;
		if (!thread.pt_exited) {
			lid = thread.pt_pid;
			if (lid == 0)
				lid = ps_getpid(th->th_ta_p->ph);
			if (ps_lgetregs(th->th_ta_p->ph, lid, gregs) != PS_OK)
				result = TD_ERR;
		}
	}
	return result;
}

td_err_e
td_thr_setfpregs(const td_thrhandle_t *th, const prfpregset_t *fpregs)
{
	struct __pthread_st thread;
	lwpid_t lid;
	ps_err_e error;

	if (ps_pdread(th->th_ta_p->ph, th->th_unique, &thread, sizeof(thread)) != PS_OK)
		return TD_ERR;
	if (thread.pt_exited)
		return TD_OK;
	lid = thread.pt_pid;
	if (lid == 0)
		lid = ps_getpid(th->th_ta_p->ph);
	error = ps_lsetfpregs(th->th_ta_p->ph, lid, fpregs);
	if (error == PS_OK)
		return TD_OK;
	if (error == PS_NOFREGS)
		return TD_NOFPREGS;
	return TD_ERR;
}

td_err_e
td_thr_setgregs(const td_thrhandle_t *th, const prgregset_t gregs)
{
	struct __pthread_st thread;
	td_err_e result = TD_ERR;
	lwpid_t lid;

	if (ps_pdread(th->th_ta_p->ph, th->th_unique, &thread, sizeof(thread)) == PS_OK) {
		result = TD_OK;
		if (!thread.pt_exited) {
			lid = thread.pt_pid;
			if (lid == 0)
				lid = ps_getpid(th->th_ta_p->ph);
			if (ps_lsetregs(th->th_ta_p->ph, lid, gregs) != PS_OK)
				result = TD_ERR;
		}
	}
	return result;
}
