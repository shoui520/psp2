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

/* the dynamic linker's lock, and the allocator's around fork() (libsonyld, libsonyc) */
int	*__rtld_getmutexaddr(void);
void	_malloc_prefork(void);
void	_malloc_postfork(void);
pid_t	slibc_fork(void);

/* pthread.c */
void	pthread_fork_child(void);

/* The lock taken; the caller sleeps in the kernel while another thread holds it. */
static __inline void
pthread_lowlevel_lock(int *lock)
{
	int value, new, done;

	do {
		value = *lock;
		new = value < 0 ? value + 1 : value | LOCK_HELD;
	} while (!pthread_cas(lock, value, new));

	/* held by someone else: this thread is counted as waiting now */
	while (!((new & ~value) & LOCK_HELD)) {
		value = *lock;
		if (value < 0) {
			futex(lock, FUTEX_WAIT, value, NULL);
			value = *lock;
		}
		do {
			if (value < 0) {
				new = value;
			} else {
				/* free: taken, and this thread waits no more */
				new = value;
				if ((value & LOCK_WAITERS) != 0)
					new = value - 1;
				new |= LOCK_HELD;
			}
			done = pthread_cas(lock, value, new);
			if (!done)
				value = *lock;
		} while (!done);
	}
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
