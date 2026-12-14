/*
 * What dfcpm asks of the system it runs on.
 */

#ifndef OS_H
#define OS_H

#include <sys/types.h>
#include <stdlib.h>

#define OS_POLL_READ		1
#define OS_POLL_WRITE		2

/* what a device says of itself; this system knows its size and one word of it */
struct os_device_description {
	u_int32_t size;
	u_int32_t contents[10];
};

/* nothing for no bytes */
static inline void *
os_malloc(size_t size)
{
	if (size == 0)
		return NULL;
	return malloc(size);
}

void os_tcp_term(void);
int os_tcp_init(void);
void os_tcp_wakeup(void);
int os_device_init(void);
void os_device_term(void);
void os_device_wakeup(void);
int os_init(int enable);
size_t os_device_describe(int fd, struct os_device_description *description, size_t size);
int os_device_poll(int fd);
int os_device_close(int fd);
int os_device_open(const char *path);
void os_device_wait(int busy, unsigned int microseconds);
int os_open_signalled(const char *path, void (*handler)(int));
int os_exec(char *program, const char *arguments, char *output, int size, int *length);
int os_gets(char *line, unsigned int size);
int os_puts(const char *string, int length);
ssize_t os_write(int fd, const void *bytes, size_t size, int flags);
ssize_t os_read(int fd, void *bytes, size_t size, int flags);
void os_tcp_wait(int busy, unsigned int microseconds);
void os_free_arguments(int count, char **arguments);
void os_split_arguments(int *count, char ***arguments, char *line, char *program);

#endif /* OS_H */
