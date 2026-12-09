/*
 * fork() in a process with threads, and the handlers pthread_atfork() registers for it.
 */

#include <unistd.h>

#include "pthread_private.h"

/* the C library's own are used by a process without this library */
#pragma weak fork
#pragma weak vfork

enum atfork_phase {
	ATFORK_PREPARE,
	ATFORK_PARENT,
	ATFORK_CHILD
};

struct atfork_handler {
	struct pthread_list	link;
	void			(*prepare)(void);
	void			(*parent)(void);
	void			(*child)(void);
};

static struct {
	struct pthread_list	list;
	pthread_mutex_t		mutex;
} atfork = {
	{ &atfork.list, &atfork.list },
	PTHREAD_MUTEX_INITIALIZER
};

static void
atfork_run(int phase)
{
	struct atfork_handler *handler;
	void (*function)(void);

	for (handler = (struct atfork_handler *)atfork.list.next;
	    &handler->link != &atfork.list;
	    handler = (struct atfork_handler *)handler->link.next) {
		if (phase == ATFORK_PARENT)
			function = handler->parent;
		else if (phase == ATFORK_CHILD)
			function = handler->child;
		else if (phase == ATFORK_PREPARE)
			function = handler->prepare;
		else
			continue;
		if (function != NULL)
			function();
	}
}

pid_t
fork(void)
{
	int *rtld_mutex = __rtld_getmutexaddr();
	pid_t pid;

	pthread_mutex_lock(&atfork.mutex);
	atfork_run(ATFORK_PREPARE);
	_malloc_prefork();
	pid = slibc_fork();
	if (pid == 0) {
		/* the child has this one thread, and nobody holds its locks */
		*rtld_mutex = 0;
		atfork.mutex = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
		_malloc_postfork();
		pthread_fork_child();
		atfork_run(ATFORK_CHILD);
	} else {
		_malloc_postfork();
		atfork_run(ATFORK_PARENT);
		pthread_mutex_unlock(&atfork.mutex);
	}
	return pid;
}

pid_t
vfork(void)
{
	return fork();
}

static void atfork_free(void);

int
pthread_atfork(void (*prepare)(void), void (*parent)(void), void (*child)(void))
{
	struct atfork_handler *handler;
	int error = ENOMEM;

	handler = malloc(sizeof(*handler));
	if (handler != NULL) {
		pthread_mutex_lock(&atfork.mutex);
		if (pthread_list_empty(&atfork.list))
			atexit(atfork_free);
		pthread_list_init(&handler->link);
		pthread_list_add_tail(&atfork.list, &handler->link);
		handler->prepare = prepare;
		handler->parent = parent;
		handler->child = child;
		pthread_mutex_unlock(&atfork.mutex);
		error = 0;
	}
	return error;
}

static void
atfork_free(void)
{
	struct pthread_list *node, *handler;

	pthread_mutex_lock(&atfork.mutex);
	node = atfork.list.next;
	while (node != &atfork.list) {
		handler = node;
		node = node->next;
		pthread_list_remove(handler);
		free(handler);
	}
	pthread_mutex_unlock(&atfork.mutex);
}
