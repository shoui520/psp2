/*
 * libsonypthread: what the library's files share. Sony's own thread library for the
 * CP's Linux: threads are clone()d processes that share everything, and every lock is
 * one word kept with the kernel's compare-and-exchange helper and futex().
 */

#ifndef _PTHREAD_PRIVATE_H_
#define _PTHREAD_PRIVATE_H_

#include <sys/types.h>
#include <sys/time.h>
#include <errno.h>
#include <pthread.h>
#include <netinet/in.h>
#include <resolv.h>
#include <stdlib.h>

/* futex()'s operations */
#define	FUTEX_WAIT	0
#define	FUTEX_WAKE	1

/* a lock word: held, and the number of threads waiting for it */
#define	LOCK_HELD	0x80000000
#define	LOCK_WAITERS	0x7fffffff

/* the sizes a thread's stack may have */
#define	PTHREAD_STACK_MIN	16384
#define	PTHREAD_STACK_LIMIT	0x200000

/* the kernel's futex call (libsonyc) */
int futex(int *, int, int, const struct timespec *);

/*
 * What every initializer of the library is copied from; each file that needs one has
 * its own copy of the table.
 */
struct pthread_defaults {
	pthread_attr_t		attr;
	pthread_mutexattr_t	mutexattr;
	pthread_condattr_t	condattr;
	pthread_rwlockattr_t	rwlockattr;
	pthread_barrierattr_t	barrierattr;
};

#define	PTHREAD_DEFAULTS						\
	{								\
		{ 0, 0, PTHREAD_CREATE_JOINABLE, 0, 1, NULL, 0x1ff000, 0x1000 },	\
		{ 0, 0, _PTHREAD_MUTEX_DEFAULT, 0 }			\
	}

/* a circular, doubly linked list; an empty one and a free node point to themselves */
struct pthread_list {
	struct pthread_list	*next;
	struct pthread_list	*prev;
};

/*
 * The word at an address set to a new value if it holds the expected one, with the
 * kernel's helper at 0xffff0fc0 (the expected value in r0, the new one in r1, the address
 * in r2; carry set when the store was made). Nonzero when the store was made.
 */
static __inline int
pthread_cas(int *address, int expected, int replacement)
{
	register int old __asm__("r4") = expected;
	register int scratch __asm__("r0");
	register int new __asm__("r1") = replacement;
	register int *ptr __asm__("r2") = address;
	register int done __asm__("r5");
	register int seen __asm__("r6");

	__asm__ __volatile__(
	    "0:\tldr\t%[seen], [%[ptr]]\n"
	    "\tmov\t%[done], #0\n"
	    "\tcmp\t%[seen], %[old]\n"
	    "\tbne\t1f\n"
	    "\tmov\t%[scratch], %[old]\n"
	    "\tmvn\tip, #0xf000\n"
	    "\tmov\tlr, pc\n"
	    "\tsub\tpc, ip, #63\n"
	    "\tbcc\t0b\n"
	    "\tmov\t%[done], #1\n"
	    "1:"
	    : [scratch] "=&r" (scratch), [seen] "=&r" (seen), [done] "=&r" (done)
	    : [new] "r" (new), [ptr] "r" (ptr), [old] "r" (old)
	    : "r3", "ip", "lr", "cc", "memory");
	return done;
}

#define	pthread_list_init(node)						\
	do {								\
		(node)->prev = (node);					\
		(node)->next = (node);					\
	} while (0)

#define	pthread_list_empty(head)	((head)->next == (head))

#define	pthread_list_add_tail(head, node)				\
	do {								\
		struct pthread_list *list_last = (head)->prev;		\
									\
		(node)->prev = list_last;				\
		list_last->next = (node);				\
		(head)->prev = (node);					\
		(node)->next = (head);					\
	} while (0)

#define	pthread_list_remove(node)					\
	do {								\
		(node)->next->prev = (node)->prev;			\
		(node)->prev->next = (node)->next;			\
		(node)->prev = (node);					\
		(node)->next = (node);					\
	} while (0)

/* A time with its nanoseconds brought into the second. */
static __inline void
pthread_timespec_normalize(struct timespec *time)
{
	while (time->tv_nsec < 0) {
		time->tv_sec--;
		time->tv_nsec += 1000000000;
	}
	while (time->tv_nsec >= 1000000000) {
		time->tv_sec++;
		time->tv_nsec -= 1000000000;
	}
}

/* a handler pthread_cleanup_push() registered */
struct pthread_cleanup {
	struct pthread_cleanup	*next;
	void			(*function)(void *);
	void			*argument;
};

/*
 * A thread. The library's own threads lie at the top of their stacks, each stack in a
 * slot of 2 MiB below the main thread's.
 */
struct __pthread_st {
	pid_t			pt_pid;		/* the thread is a process */
	pthread_mutex_t		pt_mutex;
	pthread_attr_t		pt_attr;
	struct pthread_cleanup	*pt_cleanup;
	struct pthread_cleanup	*pt_cond_cleanup;	/* while it waits on a condition */
	union {
		struct {
			short	state;
			short	type;
		} cancel;
		int	word;
	} pt_cancel;
	int			pt_cancel_requested;
	int			pt_exiting;
	char			*pt_stackaddr;	/* the lowest address */
	size_t			pt_stacksize;
	void			*pt_stackptr;	/* what the thread starts with */
	size_t			pt_guardsize;
	void			*(*pt_start)(void *);
	void			*pt_argument;
	void			*pt_result;
	int			pt_exited;
	int			pt_detached;
	int			pt_nspecific;
	void			**pt_specific;	/* the values of the keys */
	int			pt_errno;
	int			pt_h_errno;
	struct __res_state	pt_res_state;
	int			pt_alive;	/* cleared by the kernel at the end */
	int			pt_sigwait_signal;
	pid_t			pt_creator;
	void			*pt_tp;		/* the thread pointer */
};

#define	PTHREAD_SLOT_SIZE	0x200000
#define	PTHREAD_SLOTS_MAX	1024
/* the thread's static storage lies below it, and its stack starts below that */
#define	PTHREAD_TLS_SIZE	3408

/* cancel state enabled and type asynchronous, as pt_cancel's word */
#define	PTHREAD_CANCEL_NOW	(PTHREAD_CANCEL_ASYNCHRONOUS << 16)
/* the signal that cancels a thread, and the one after it, kept from the applications */
#define	PTHREAD_SIGNAL_CANCEL	33
#define	PTHREAD_SIGNAL_SPARE	34

/* one thread on x_pthread_entries' lists */
struct pthread_entry {
	struct pthread_list	link;
	struct __pthread_st	*thread;
	pid_t			pid;		/* of a dead thread still to wait for */
	pid_t			creator;
	int			exit_stack[8];	/* the thread ends on it, its own unmapped */
};

struct pthread_entries {
	struct pthread_list	threads;
	struct pthread_list	dead;
	pthread_mutex_t		mutex;
	int			terminating;
};

/* what the debugger reads at xxx_create_event() and xxx_death_event() */
struct pthread_event_msg {
	struct __pthread_st	*thread;
	int			event;
};

#define	PTHREAD_EVENT_CREATE	8
#define	PTHREAD_EVENT_DEATH	9

extern pthread_mutex_t		pthread_event_mutex;
extern struct pthread_event_msg	event_msg;

/* the dynamic linker's lock, and the allocator's around fork() (libsonyld, libsonyc) */
int	*__rtld_getmutexaddr(void);
void	_malloc_prefork(void);
void	_malloc_postfork(void);
void	_malloc_thread_cleanup(void);
pid_t	slibc_fork(void);
pid_t	slibc_waitpid(pid_t, int *, int);
extern int __isthreaded;

/* the dynamic linker's thread-local storage (libsonyld) */
void	*__aeabi_read_tp(void);
void	_rtld_tls_set_pthread_parms(int (*)(void *));
void	_rtld_tls_setup_image_pth(void *, void **);
void	_rtld_tls_setup_image_of_obj_pth(void *, void *);
void	_rtld_set_cancel_val(int (*)(int, int *), struct __pthread_st *);

/* the first object */
void	pthread_exit_unmap(void *, size_t, void *);

/* cancel.c */
void	pthread_cleanup_run(struct __pthread_st *, int);
void	pthread_cleanup_run_all(struct __pthread_st *);

/* key.c */
void	pthread_key_destroy_values(struct __pthread_st *);

/* pthread.c */
struct __pthread_st *pthread_thread_self(void);
int	thr_main(void);
int	pthread_stack_slot_free(unsigned int);
int	pthread_stack_slot_free_at(unsigned long);
void	pthread_key_clear(int);
int	pthread_thread_valid(struct __pthread_st *);
int	pthread_thread_unlist(struct __pthread_st *);
void	pthread_terminate_others(int);
int	pthread_stack_free(struct __pthread_st *);
void	pthread_reap(struct __pthread_st *);
void	pthread_thread_exit(struct __pthread_st *, void *);
void	pthread_fork_child(void);
void	slibc_pthread_initialize(void);

/* sysdep.c */
int	pthread_signal_cancel(struct __pthread_st *);
void	pthread_cancel_handler_install(void);
void	pthread_cancel_handler(int);
void	xxx_create_event(void);
void	xxx_death_event(void);
int	pthread_thread_kill(struct __pthread_st *, int);
pid_t	pthread_wait_pid(pid_t);
pid_t	pthread_thread_reap(struct __pthread_st *);
int	pthread_thread_wait(struct __pthread_st *);
int	pthread_thread_set_pid(struct __pthread_st *);
int	pthread_thread_start(struct __pthread_st **, const pthread_attr_t *,
	    void *(*)(void *), void *);

/* The kernel's memory barrier helper, at 0xffff0fa0. */
static __inline void
pthread_memory_barrier(void)
{
	__asm__ __volatile__(
	    "mvn\tip, #0xf000\n"
	    "\tmov\tlr, pc\n"
	    "\tsub\tpc, ip, #95"
	    : : : "ip", "lr", "cc");
}

/*
 * The wait for a lock another thread holds; the caller is counted as waiting already.
 * It sleeps in the kernel while the lock is held, and takes it when it is free.
 */
static __inline void
pthread_lowlevel_lock_wait(int *lock)
{
	int value, new;

	do {
		value = *lock;
		if (value < 0)
			futex(lock, FUTEX_WAIT, value, NULL);
		do {
			value = *lock;
			if (value < 0) {
				new = value;
			} else {
				/* free: taken, and this thread waits no more */
				new = value;
				if ((value & LOCK_WAITERS) != 0)
					new = value - 1;
				new |= LOCK_HELD;
			}
		} while (!pthread_cas(lock, value, new));
	} while (!((new & ~value) & LOCK_HELD));
}

/* The lock taken; the caller waits while another thread holds it. */
static __inline void
pthread_lowlevel_lock(int *lock)
{
	int value, new;

	do {
		value = *lock;
		new = value < 0 ? value + 1 : value | LOCK_HELD;
	} while (!pthread_cas(lock, value, new));
	if (!((new & ~value) & LOCK_HELD))
		pthread_lowlevel_lock_wait(lock);
}

/* The lock taken if it is free: EBUSY when someone holds it. */
static __inline int
pthread_lowlevel_trylock(int *lock)
{
	int value;

	do {
		value = *lock;
		if (value < 0)
			return EBUSY;
	} while (!pthread_cas(lock, value, value | LOCK_HELD));
	return 0;
}

/* The lock given up, and one waiting thread woken. */
static __inline void
pthread_lowlevel_unlock(int *lock)
{
	int value, new;

	do {
		value = *lock;
		new = value & LOCK_WAITERS;
	} while (!pthread_cas(lock, value, new));
	if (new != 0)
		futex(lock, FUTEX_WAKE, 1, NULL);
}

#endif /* !_PTHREAD_PRIVATE_H_ */
