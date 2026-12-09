/*
 * The thread debugging library's interface: what a debugger (gdbserver) calls to see the
 * threads of a process that runs on libsonypthread. The interface of Solaris' and the GNU
 * C library's <thread_db.h>, as far as the library has it.
 */

#ifndef _THREAD_DB_H_
#define _THREAD_DB_H_

#include <sys/types.h>

#include "proc_service.h"

typedef enum {
	TD_OK,			/* no error */
	TD_ERR,			/* no further specified error */
	TD_NOTHR,		/* no matching thread found */
	TD_NOSV,		/* no matching synchronization handle found */
	TD_NOLWP,		/* no matching light-weighted process found */
	TD_BADPH,		/* invalid process handle */
	TD_BADTH,		/* invalid thread handle */
	TD_BADSH,		/* invalid synchronization handle */
	TD_BADTA,		/* invalid thread agent */
	TD_BADKEY,		/* invalid key */
	TD_NOMSG,		/* no event available */
	TD_NOFPREGS,		/* no floating-point register content available */
	TD_NOLIBTHREAD,		/* the application is not linked with the thread library */
	TD_NOEVENT,		/* requested event is not supported */
	TD_NOCAPAB,		/* capability not available */
	TD_DBERR,		/* internal debug library error */
	TD_NOAPLIC,		/* operation is not applicable */
	TD_NOTSD,		/* no thread-specific data available */
	TD_MALLOC		/* out of memory */
} td_err_e;

typedef enum {
	TD_THR_ANY_STATE,
	TD_THR_UNKNOWN,
	TD_THR_STOPPED,
	TD_THR_RUN,
	TD_THR_ACTIVE,
	TD_THR_ZOMBIE,
	TD_THR_SLEEP,
	TD_THR_STOPPED_ASLEEP
} td_thr_state_e;

typedef enum {
	TD_THR_ANY_TYPE,
	TD_THR_USER,
	TD_THR_SYSTEM
} td_thr_type_e;

/* the events the library reports: a thread was created, a thread died */
typedef enum {
	TD_CREATE = 8,
	TD_DEATH = 9
} td_event_e;

typedef struct td_thr_events {
	uint32_t	event_bits[2];
} td_thr_events_t;

/* how the debugger learns of an event: a breakpoint at an address */
typedef enum {
	NOTIFY_BPT,
	NOTIFY_AUTOBPT,
	NOTIFY_SYSCALL
} td_notify_e;

typedef struct td_notify {
	td_notify_e	type;
	union {
		psaddr_t	bptaddr;
		int		syscallno;
	} u;
} td_notify_t;

/* the library's description of a process, from td_ta_new() */
typedef struct td_thragent {
	struct ps_prochandle	*ph;
	/* the addresses of the thread library's objects in the process */
	psaddr_t		create_event;
	psaddr_t		death_event;
	psaddr_t		event_msg;
	psaddr_t		entries;
	psaddr_t		main_thread;
} td_thragent_t;

/* a thread of the process: the address of its struct __pthread_st */
typedef struct td_thrhandle {
	td_thragent_t	*th_ta_p;
	psaddr_t	th_unique;
} td_thrhandle_t;

typedef struct td_event_msg {
	td_event_e		event;
	const td_thrhandle_t	*th_p;
	union {
		uintptr_t	data;
	} msg;
} td_event_msg_t;

/* a signal set as the interface has it, 1024 signals */
typedef struct td_sigset {
	unsigned char	bits[128];
} td_sigset_t;

typedef struct td_thrinfo {
	td_thragent_t	*ti_ta_p;
	unsigned int	ti_user_flags;
	psaddr_t	ti_tid;			/* the thread */
	char		*ti_tls;		/* its key values */
	psaddr_t	ti_startfunc;
	psaddr_t	ti_stkbase;
	long		ti_stksize;
	psaddr_t	ti_ro_area;
	int		ti_ro_size;
	td_thr_state_e	ti_state;
	unsigned char	ti_db_suspended;
	td_thr_type_e	ti_type;
	intptr_t	ti_pc;
	intptr_t	ti_sp;
	short		ti_flags;
	int		ti_pri;
	lwpid_t		ti_lid;			/* the thread's process */
	td_sigset_t	ti_sigmask;
	unsigned char	ti_traceme;
	unsigned char	ti_preemptflag;
	unsigned char	ti_pirecflag;
	td_sigset_t	ti_pending;
	td_thr_events_t	ti_events;
} td_thrinfo_t;

typedef int td_thr_iter_f(const td_thrhandle_t *, void *);

td_err_e td_init(void);
const char **td_symbol_list(void);
td_err_e td_ta_new(struct ps_prochandle *, td_thragent_t **);
td_err_e td_ta_map_id2thr(const td_thragent_t *, psaddr_t, td_thrhandle_t *);
td_err_e td_ta_map_lwp2thr(const td_thragent_t *, lwpid_t, td_thrhandle_t *);
td_err_e td_ta_thr_iter(const td_thragent_t *, td_thr_iter_f *, void *,
	    td_thr_state_e, int, td_sigset_t *, unsigned int);
td_err_e td_ta_event_addr(const td_thragent_t *, td_event_e, td_notify_t *);
td_err_e td_ta_set_event(const td_thragent_t *, td_thr_events_t *);
td_err_e td_ta_event_getmsg(const td_thragent_t *, td_event_msg_t *);
td_err_e td_thr_validate(const td_thrhandle_t *);
td_err_e td_thr_get_info(const td_thrhandle_t *, td_thrinfo_t *);
td_err_e td_thr_getfpregs(const td_thrhandle_t *, prfpregset_t *);
td_err_e td_thr_getgregs(const td_thrhandle_t *, prgregset_t);
td_err_e td_thr_setfpregs(const td_thrhandle_t *, const prfpregset_t *);
td_err_e td_thr_setgregs(const td_thrhandle_t *, const prgregset_t);
td_err_e td_thr_event_enable(const td_thrhandle_t *, int);

#endif /* !_THREAD_DB_H_ */
