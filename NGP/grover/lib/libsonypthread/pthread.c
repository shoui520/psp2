/*
 * The threads themselves: the list of them, their stacks, their beginning and their
 * end.
 */

#include <sys/mman.h>

#include <sched.h>
#include <string.h>
#include <unistd.h>

#include "pthread_private.h"

__strong_alias(__libc_thr_self,pthread_self)
__strong_alias(__libc_thr_terminate_other_threads_np,pthread_terminate_other_threads_np)
__strong_alias(__libc_thr_initialize,slibc_pthread_initialize)
__strong_alias(__libc_thr_exit,pthread_exit)

int	pthread_key_create(pthread_key_t *, void (*)(void *));
void	*pthread_getspecific(pthread_key_t);
int	pthread_setspecific(pthread_key_t, const void *);
int	pthread_once(pthread_once_t *, void (*)(void));

/* what the child of fork() gives the thread list's mutex again */
static const struct pthread_defaults defaults;

/*
 * The stacks of the library's threads: slots of 2 MiB one below the other, the first
 * below the slot the main thread's stack was in when the library started.
 */
struct pthread_stacks {
	char		*base;		/* an address on the main thread's stack */
	unsigned long	limit;		/* the top of the first slot */
	int		slots;
	int		foreign;	/* a thread runs on a stack of its creator's */
	unsigned int	used[PTHREAD_SLOTS_MAX / 32];
};

static struct pthread_stacks stacks = { 0 };
static int initialized = 0;
static struct __pthread_st main_thread = { 0 };

/* the debugger library finds these two by their names */
static struct pthread_entries x_pthread_entries = {
	{ &x_pthread_entries.threads, &x_pthread_entries.threads },
	{ &x_pthread_entries.dead, &x_pthread_entries.dead },
	PTHREAD_MUTEX_INITIALIZER,
	0
};
static struct __pthread_st *_main_thread = &main_thread;

/* the C library reaches these through the pointers */
int (*slibc_pthread_key_create)(pthread_key_t *, void (*)(void *)) = pthread_key_create;
void *(*slibc_pthread_getspecific)(pthread_key_t) = pthread_getspecific;
int (*slibc_pthread_setspecific)(pthread_key_t, const void *) = pthread_setspecific;
int (*slibc_pthread_once)(pthread_once_t *, void (*)(void)) = pthread_once;

int
pthread_equal(pthread_t thread, pthread_t other)
{
	return thread == other;
}

/* The running thread, found by where its stack is. */
static __inline struct __pthread_st *
thread_self(void)
{
	struct pthread_list *node;
	struct __pthread_st *thread;
	int here;
	char *sp = (char *)&here;

	if ((unsigned long)sp > stacks.limit)
		return _main_thread;
	if (!stacks.foreign)
		return (struct __pthread_st *)(((unsigned long)sp | (PTHREAD_SLOT_SIZE - 1)) +
		    1 - sizeof(*thread));
	for (node = x_pthread_entries.threads.next; node != &x_pthread_entries.threads;
	    node = node->next) {
		thread = ((struct pthread_entry *)node)->thread;
		if (sp >= thread->pt_stackaddr &&
		    sp < thread->pt_stackaddr + thread->pt_stacksize)
			return thread;
	}
	return NULL;
}

pthread_t
pthread_self(void)
{
	return thread_self();
}

struct __pthread_st *
pthread_thread_self(void)
{
	return thread_self();
}

int
thr_main(void)
{
	return pthread_thread_self() == _main_thread;
}

struct __res_state *
__res_state(void)
{
	return &pthread_thread_self()->pt_res_state;
}

int *
addr_of_h_errno(void)
{
	return &pthread_thread_self()->pt_h_errno;
}

int *
__libc_thr_errno(void)
{
	return &pthread_thread_self()->pt_errno;
}

int
pthread_stack_slot_free(unsigned int slot)
{
	unsigned int *used = stacks.used;

	used[slot >> 5] &= ~(1 << (slot & 31));
	return 0;
}

/* The slot of an address in a stack. */
int
pthread_stack_slot_free_at(unsigned long address)
{
	return pthread_stack_slot_free(
	    ((stacks.limit - (address & ~(PTHREAD_SLOT_SIZE - 1))) >> 21) - 1);
}

/* A deleted key's value in every thread becomes NULL. */
void
pthread_key_clear(int key)
{
	struct pthread_list *node;
	struct pthread_entry *entry;
	struct __pthread_st *thread;

	pthread_mutex_lock(&x_pthread_entries.mutex);
	if (_main_thread->pt_specific != NULL)
		_main_thread->pt_specific[key] = NULL;
	node = x_pthread_entries.threads.next;
	while (node != &x_pthread_entries.threads) {
		entry = (struct pthread_entry *)node;
		node = node->next;
		pthread_mutex_lock(&entry->thread->pt_mutex);
		thread = entry->thread;
		if (!thread->pt_exited && thread->pt_nspecific > key)
			thread->pt_specific[key] = NULL;
		pthread_mutex_unlock(&thread->pt_mutex);
	}
	pthread_mutex_unlock(&x_pthread_entries.mutex);
}

/* Nonzero for a thread of the list, and for the main thread. */
int
pthread_thread_valid(struct __pthread_st *thread)
{
	struct pthread_list *node;

	pthread_mutex_lock(&x_pthread_entries.mutex);
	for (node = x_pthread_entries.threads.next; node != &x_pthread_entries.threads;
	    node = node->next) {
		if (((struct pthread_entry *)node)->thread == thread) {
			pthread_mutex_unlock(&x_pthread_entries.mutex);
			return 1;
		}
	}
	if (_main_thread == thread) {
		pthread_mutex_unlock(&x_pthread_entries.mutex);
		return 1;
	}
	pthread_mutex_unlock(&x_pthread_entries.mutex);
	return 0;
}

int
pthread_getattr_np(pthread_t thread, pthread_attr_t *attr)
{
	int error = EINVAL;

	if (attr != NULL) {
		error = ESRCH;
		if (pthread_thread_valid(thread)) {
			*attr = thread->pt_attr;
			error = 0;
			attr->pta_guardsize = thread->pt_guardsize;
			attr->pta_stacksize = thread->pt_stacksize - thread->pt_guardsize;
			attr->pta_stackaddr = thread->pt_stackaddr + thread->pt_stacksize;
		}
	}
	return error;
}

int
pthread_detach(pthread_t thread)
{
	if (!pthread_thread_valid(thread))
		return ESRCH;
	pthread_mutex_lock(&thread->pt_mutex);
	if (thread->pt_detached) {
		pthread_mutex_unlock(&thread->pt_mutex);
		return EINVAL;
	}
	thread->pt_detached = 1;
	pthread_mutex_unlock(&thread->pt_mutex);
	return 0;
}

/*
 * The thread's entry taken off the list and freed: 0. Without a thread, every entry
 * is taken off. 1 when the thread has none.
 */
int
pthread_thread_unlist(struct __pthread_st *thread)
{
	struct pthread_list *node;
	struct pthread_entry *entry;

	pthread_mutex_lock(&x_pthread_entries.mutex);
	node = x_pthread_entries.threads.next;
	while (node != &x_pthread_entries.threads) {
		entry = (struct pthread_entry *)node;
		node = node->next;
		if (entry->thread == thread || thread == NULL) {
			pthread_list_remove(&entry->link);
			if (thread != NULL) {
				pthread_mutex_unlock(&x_pthread_entries.mutex);
				free(entry);
				return 0;
			}
		}
	}
	pthread_mutex_unlock(&x_pthread_entries.mutex);
	return 1;
}

/*
 * Every other thread is waited for, after it was cancelled when asked; the main
 * thread is cancelled too when another thread calls.
 */
void
pthread_terminate_others(int cancel)
{
	struct __pthread_st *self = pthread_thread_self();
	struct pthread_list *node;
	struct pthread_entry *entry;
	struct __pthread_st *thread;

	pthread_mutex_lock(&x_pthread_entries.mutex);
	x_pthread_entries.terminating = 1;
	node = x_pthread_entries.threads.next;
	while (node != &x_pthread_entries.threads) {
		entry = (struct pthread_entry *)node;
		node = node->next;
		pthread_mutex_lock(&entry->thread->pt_mutex);
		thread = entry->thread;
		if (self != thread) {
			if (!thread->pt_exited && !thread->pt_cancel_requested) {
				if (cancel) {
					thread->pt_cancel.cancel.state = PTHREAD_CANCEL_ENABLE;
					thread->pt_cancel_requested++;
					thread->pt_cancel.cancel.type =
					    PTHREAD_CANCEL_ASYNCHRONOUS;
					pthread_signal_cancel(thread);
				}
			}
			pthread_mutex_unlock(&x_pthread_entries.mutex);
			pthread_mutex_unlock(&entry->thread->pt_mutex);
			pthread_thread_wait(entry->thread);
			pthread_mutex_lock(&x_pthread_entries.mutex);
			pthread_mutex_lock(&entry->thread->pt_mutex);
		}
		pthread_list_remove(&entry->link);
		free(entry);
	}
	pthread_mutex_unlock(&x_pthread_entries.mutex);
	if (self == _main_thread)
		return;
	_main_thread->pt_cancel.cancel.state = PTHREAD_CANCEL_ENABLE;
	_main_thread->pt_cancel.cancel.type = PTHREAD_CANCEL_ASYNCHRONOUS;
	pthread_signal_cancel(_main_thread);
}

/* The library's destructor: no thread outlives the one that leaves the process. */
static void __attribute__((__destructor__))
pthread_finalize(void)
{
	pthread_terminate_others(1);
}

void
pthread_terminate_other_threads_np(void)
{
	pthread_terminate_others(1);
}

/* The thread's stack given back, unless its creator gave it. */
int
pthread_stack_free(struct __pthread_st *thread)
{
	void *given = thread->pt_attr.pta_stackaddr;
	char *address = thread->pt_stackaddr;
	unsigned long limit;
	size_t size;

	thread->pt_stackaddr = NULL;
	size = thread->pt_stacksize;
	if (given != NULL)
		return 0;
	limit = stacks.limit;
	if (address != NULL)
		munmap(address, size);
	pthread_stack_slot_free(
	    ((limit - ((unsigned long)address & ~(PTHREAD_SLOT_SIZE - 1))) >> 21) - 1);
	return 0;
}

int
pthread_join(pthread_t thread, void **result)
{
	struct __pthread_st *self = pthread_thread_self();
	int error;

	if (!pthread_thread_valid(thread))
		return ESRCH;
	pthread_mutex_lock(&thread->pt_mutex);
	if (self == thread) {
		pthread_mutex_unlock(&thread->pt_mutex);
		return EDEADLK;
	}
	if (thread->pt_attr.pta_detachstate != PTHREAD_CREATE_JOINABLE ||
	    thread->pt_detached) {
		pthread_mutex_unlock(&thread->pt_mutex);
		return EINVAL;
	}
	pthread_mutex_unlock(&thread->pt_mutex);
	error = pthread_thread_wait(thread);
	if (error != 0)
		return error;
	if (result != NULL)
		*result = thread->pt_result;
	pthread_thread_unlist(thread);
	pthread_stack_free(thread);
	return error;
}

/*
 * The detached threads that have ended are waited for, as far as the calling process
 * made them (the thread's, or the caller's).
 */
void
pthread_reap(struct __pthread_st *thread)
{
	struct pthread_list *node;
	struct pthread_entry *entry;
	struct __pthread_st *dead;
	pid_t pid;

	if (thread != NULL)
		pid = thread->pt_pid;
	else
		pid = getpid();
	pthread_mutex_lock(&x_pthread_entries.mutex);
	node = x_pthread_entries.dead.next;
	while (node != &x_pthread_entries.dead) {
		entry = (struct pthread_entry *)node;
		node = node->next;
		if (entry->pid != 0) {
			/* its stack is unmapped already */
			if (pid == entry->creator &&
			    pthread_wait_pid(entry->pid) == entry->pid) {
				pthread_list_remove(&entry->link);
				free(entry);
			}
		} else {
			dead = entry->thread;
			if (pid == dead->pt_creator && !dead->pt_alive &&
			    (dead->pt_attr.pta_detachstate == PTHREAD_CREATE_DETACHED ||
			    dead->pt_detached) &&
			    pthread_thread_reap(dead) == entry->thread->pt_pid) {
				pthread_list_remove(&entry->link);
				pthread_stack_free(entry->thread);
				free(entry);
			}
		}
	}
	pthread_mutex_unlock(&x_pthread_entries.mutex);
}

/* The end of a thread, with what its function returned. */
void
pthread_thread_exit(struct __pthread_st *thread, void *result)
{
	struct pthread_list *node;
	struct pthread_entry *entry;
	struct __pthread_st *listed;

	pthread_mutex_lock(&pthread_event_mutex);
	event_msg.event = PTHREAD_EVENT_DEATH;
	event_msg.thread = thread;
	xxx_death_event();
	pthread_mutex_unlock(&pthread_event_mutex);

	pthread_cleanup_run(thread, 0);
	pthread_mutex_lock(&thread->pt_mutex);
	thread->pt_exited = 1;
	pthread_mutex_unlock(&thread->pt_mutex);
	pthread_key_destroy_values(thread);
	thread->pt_result = result;
	pthread_mutex_destroy(&thread->pt_mutex);

	if (thread == _main_thread) {
		pthread_terminate_others(0);
		exit(0);
	}
	pthread_reap(thread);
	if (!thread->pt_detached && thread->pt_attr.pta_detachstate != PTHREAD_CREATE_DETACHED) {
		/* pthread_join() gives the stack back */
		_malloc_thread_cleanup();
		_exit(0);
	}

	thread->pt_detached = 1;
	pthread_mutex_lock(&x_pthread_entries.mutex);
	if (x_pthread_entries.terminating) {
		pthread_mutex_unlock(&x_pthread_entries.mutex);
		_malloc_thread_cleanup();
		_exit(0);
	}
	/* its entry goes to the dead threads */
	entry = NULL;
	node = x_pthread_entries.threads.next;
	while (node != &x_pthread_entries.threads) {
		entry = (struct pthread_entry *)node;
		node = node->next;
		if (thread == entry->thread) {
			pthread_list_remove(&entry->link);
			pthread_list_add_tail(&x_pthread_entries.dead, &entry->link);
			entry->creator = 0;
			entry->pid = 0;
			break;
		}
	}
	listed = entry->thread;
	if (listed->pt_attr.pta_stackaddr != NULL) {
		pthread_mutex_unlock(&x_pthread_entries.mutex);
		_malloc_thread_cleanup();
		_exit(0);
	}
	entry->pid = listed->pt_pid;
	entry->creator = listed->pt_creator;
	pthread_mutex_unlock(&x_pthread_entries.mutex);
	_malloc_thread_cleanup();
	pthread_memory_barrier();
	pthread_exit_unmap(thread->pt_stackaddr, thread->pt_stacksize, &entry->exit_stack[7]);
	_exit(0);
}

/* The library's start, in the main thread. */
void
slibc_pthread_initialize(void)
{
	int here;

	if (initialized)
		return;
	memset(_main_thread, 0, sizeof(*_main_thread));
	_main_thread->pt_creator = getppid();
	pthread_mutex_init(&_main_thread->pt_mutex, NULL);
	_main_thread->pt_attr = defaults.attr;
	pthread_thread_set_pid(_main_thread);
	pthread_cancel_handler_install();

	stacks.limit = ((unsigned long)&here & ~(PTHREAD_SLOT_SIZE - 1)) - PTHREAD_SLOT_SIZE;
	stacks.slots = (stacks.limit >> 21) - 1;
	stacks.base = (char *)&here;
	if (stacks.slots > PTHREAD_SLOTS_MAX)
		stacks.slots = PTHREAD_SLOTS_MAX;
	memset(stacks.used, 0, sizeof(stacks.used));

	_main_thread->pt_tp = __aeabi_read_tp();
	pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED, NULL);
	_rtld_set_cancel_val(pthread_setcanceltype, _main_thread);
	initialized = 1;
	__isthreaded = 1;
}

/* The library's constructor. */
static void __attribute__((__constructor__))
pthread_initialize(void)
{
	slibc_pthread_initialize();
}

int
pthread_setschedparam(pthread_t thread, int policy, const struct sched_param *param)
{
	int error;

	if (param == NULL || (unsigned int)policy > SCHED_RR)
		return EINVAL;
	if (!pthread_thread_valid(thread))
		return ESRCH;
	pthread_mutex_lock(&thread->pt_mutex);
	error = 0;
	if (sched_setscheduler(thread->pt_pid, policy, param) == -1) {
		error = errno;
	} else {
		thread->pt_attr.pta_schedpolicy = policy;
		thread->pt_attr.pta_schedpriority = param->sched_priority;
	}
	pthread_mutex_unlock(&thread->pt_mutex);
	return error;
}

int
pthread_getschedparam(pthread_t thread, int *policy, struct sched_param *param)
{
	if (param == NULL || policy == NULL)
		return EINVAL;
	if (!pthread_thread_valid(thread))
		return ESRCH;
	pthread_mutex_lock(&thread->pt_mutex);
	sched_getparam(thread->pt_pid, param);
	*policy = sched_getscheduler(thread->pt_pid);
	thread->pt_attr.pta_schedpolicy = *policy;
	thread->pt_attr.pta_schedpriority = param->sched_priority;
	pthread_mutex_unlock(&thread->pt_mutex);
	return 0;
}

void
pthread_exit(void *result)
{
	struct __pthread_st *self = pthread_thread_self();

	pthread_cleanup_run_all(self);
	pthread_thread_exit(self, result);
}

/*
 * The dynamic linker's call when it loads an object with thread-local storage: every
 * thread gets the object's.
 */
static int
pthread_tls_setup_object(void *object)
{
	struct pthread_list *node;
	struct __pthread_st *thread;

	pthread_mutex_lock(&x_pthread_entries.mutex);
	for (node = x_pthread_entries.threads.next; node != &x_pthread_entries.threads;
	    node = node->next) {
		pthread_mutex_lock(&((struct pthread_entry *)node)->thread->pt_mutex);
		thread = ((struct pthread_entry *)node)->thread;
		if (!thread->pt_exited)
			_rtld_tls_setup_image_of_obj_pth(object, thread->pt_tp);
		pthread_mutex_unlock(&((struct pthread_entry *)node)->thread->pt_mutex);
	}
	_rtld_tls_setup_image_of_obj_pth(object, _main_thread->pt_tp);
	pthread_mutex_unlock(&x_pthread_entries.mutex);
	return 0;
}

/* A free stack slot from the given one on, marked used; -1 when there is none. */
static __inline int
stack_slot_alloc(int slot)
{
	unsigned int mask = 1 << (slot & 31);
	unsigned int *word = &stacks.used[(unsigned int)slot >> 5];

	for (; slot < stacks.slots; slot++) {
		if (!(*word & mask)) {
			*word |= mask;
			return slot;
		}
		mask <<= 1;
		if (mask == 0) {
			word++;
			mask = 1;
		}
	}
	return -1;
}

int
pthread_create(pthread_t *threadp, const pthread_attr_t *attr, void *(*start)(void *),
    void *argument)
{
	const pthread_attr_t *use = attr;
	struct __pthread_st *thread, *created;
	struct pthread_entry *entry;
	void *tp;
	char *lowest, *address;
	unsigned long top;
	size_t stacksize, guardsize;
	int slot, tries, error;

	pthread_reap(NULL);
	if (threadp == NULL)
		return EINVAL;
	if (attr == NULL)
		use = &defaults.attr;

	if (use->pta_stackaddr != NULL) {
		stacksize = use->pta_stacksize;
		guardsize = 0;
		stacks.foreign = 1;
		thread = (struct __pthread_st *)((char *)use->pta_stackaddr - sizeof(*thread));
		lowest = (char *)use->pta_stackaddr - stacksize;
	} else {
		guardsize = (use->pta_guardsize + 4095) & ~4095;
		stacksize = (guardsize + use->pta_stacksize + 4095) & ~4095;
		if (stacksize > PTHREAD_SLOT_SIZE)
			stacksize = PTHREAD_SLOT_SIZE;
		tries = 15;
		slot = 0;
		for (;;) {
			slot = stack_slot_alloc(slot);
			if (slot == -1)
				return EAGAIN;
			top = stacks.limit - (slot << 21);
			thread = (struct __pthread_st *)(top - sizeof(*thread));
			lowest = (char *)(top - PTHREAD_SLOT_SIZE);
			if (stacksize < PTHREAD_SLOT_SIZE)
				lowest += PTHREAD_SLOT_SIZE - stacksize;
			address = mmap(lowest, stacksize, PROT_READ | PROT_WRITE,
			    MAP_PRIVATE | MAP_ANON, -1, 0);
			if (address == lowest) {
				if (tries <= 0)
					return EAGAIN;
				mprotect(lowest, guardsize, PROT_NONE);
				break;
			}
			/* the slot's place is taken by something else: the next one */
			if (address == MAP_FAILED)
				return EAGAIN;
			tries--;
			munmap(address, stacksize);
			if (tries == -1)
				return EAGAIN;
			slot++;
		}
	}

	memset(thread, 0, sizeof(*thread));
	thread->pt_stackaddr = lowest;
	thread->pt_stacksize = stacksize;
	thread->pt_guardsize = guardsize;
	thread->pt_stackptr = thread;
	thread->pt_attr = *use;
	created = thread;
	_rtld_tls_set_pthread_parms(pthread_tls_setup_object);
	_rtld_tls_setup_image_pth((char *)thread - PTHREAD_TLS_SIZE, &tp);
	thread->pt_stackptr = (char *)thread - PTHREAD_TLS_SIZE;
	thread->pt_tp = tp;
	pthread_mutex_init(&created->pt_mutex, NULL);
	created->pt_detached = use->pta_detachstate == PTHREAD_CREATE_DETACHED;
	created->pt_cancel.cancel.state = PTHREAD_CANCEL_ENABLE;
	created->pt_cancel.cancel.type = PTHREAD_CANCEL_DEFERRED;
	created->pt_creator = getpid();

	entry = malloc(sizeof(*entry));
	if (entry != NULL) {
		pthread_mutex_lock(&x_pthread_entries.mutex);
		pthread_list_init(&entry->link);
		entry->thread = created;
		pthread_list_add_tail(&x_pthread_entries.threads, &entry->link);
		pthread_mutex_unlock(&x_pthread_entries.mutex);
	}
	*threadp = created;
	error = pthread_thread_start(&created, attr, start, argument);
	if (error != 0) {
		pthread_mutex_destroy(&created->pt_mutex);
		pthread_thread_unlist(created);
		pthread_stack_free(created);
		*threadp = NULL;
	}
	return error;
}

/*
 * In fork()'s child: the thread that called fork() is the one thread left, and the
 * main thread from now on.
 */
void
pthread_fork_child(void)
{
	struct pthread_list *node;
	struct pthread_entry *entry;
	struct __pthread_st *self = NULL;
	pid_t pid;

	x_pthread_entries.mutex = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
	/* the threads still have the ids they had in the parent */
	pid = getppid();
	node = x_pthread_entries.threads.next;
	while (node != &x_pthread_entries.threads) {
		entry = (struct pthread_entry *)node;
		node = node->next;
		if (pid == entry->thread->pt_pid) {
			self = entry->thread;
			pthread_list_remove(&entry->link);
		} else {
			pthread_list_remove(&entry->link);
			pthread_stack_free(entry->thread);
			free(entry);
		}
	}
	if (self != NULL)
		_main_thread = self;
	pthread_thread_set_pid(_main_thread);
}

static const struct pthread_defaults defaults = PTHREAD_DEFAULTS;
