/*
 * The system dfcpm runs on: Linux, with the C library's files, processes and signals.
 */

#include <sys/types.h>
#include <sys/select.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "os.h"

#define DESCRIPTION_SIZE	44
#define DESCRIPTION_WORD	0x40000000
#define EXEC_LINE_SIZE		256

void
os_tcp_term(void)
{
}

int
os_tcp_init(void)
{
	return 0;
}

/*
 * The TCP thread polls: there is nobody to wake.
 */
void
os_tcp_wakeup(void)
{
}

int
os_device_init(void)
{
	return 0;
}

void
os_device_term(void)
{
}

void
os_device_wakeup(void)
{
}

int
os_init(int enable)
{
	return 0;
}

/*
 * A device's description, as much of it as `size' holds; the bytes filled.
 */
size_t
os_device_describe(int fd, struct os_device_description *description, size_t size)
{
	if (size > DESCRIPTION_SIZE)
		size = DESCRIPTION_SIZE;
	memset(description, 0, size);
	if (size >= sizeof(description->size))
		description->size = DESCRIPTION_SIZE;
	if (size >= 3 * sizeof(u_int32_t))
		description->contents[1] = DESCRIPTION_WORD;
	return size;
}

/*
 * Whether a device can be read (OS_POLL_READ) and written (OS_POLL_WRITE) at once.
 */
int
os_device_poll(int fd)
{
	fd_set readfds, writefds;
	struct timeval timeout;
	int status = 0;

	FD_ZERO(&readfds);
	FD_ZERO(&writefds);
	FD_SET(fd, &readfds);
	FD_SET(fd, &writefds);
	timeout.tv_sec = 0;
	timeout.tv_usec = 0;
	if (select(fd + 1, &readfds, &writefds, NULL, &timeout) > 0) {
		if (FD_ISSET(fd, &readfds))
			status |= OS_POLL_READ;
		if (FD_ISSET(fd, &writefds))
			status |= OS_POLL_WRITE;
	}
	return status;
}

int
os_device_close(int fd)
{
	return close(fd);
}

/*
 * A device opened, not to be inherited by the programs dfcpm runs.
 */
int
os_device_open(const char *path)
{
	int fd, error;

	fd = open(path, O_RDWR);
	if (fd >= 0) {
		error = fcntl(fd, F_SETFD, FD_CLOEXEC);
		if (error < 0) {
			close(fd);
			fd = error;
		}
	}
	return fd;
}

/*
 * The device thread polls too, and does not sleep between its rounds.
 */
void
os_device_wait(int busy, unsigned int microseconds)
{
}

/*
 * A device opened for good, `handler' called (SIGIO) whenever it has something.
 */
int
os_open_signalled(const char *path, void (*handler)(int))
{
	struct sigaction action, previous;
	int fd;

	fd = open(path, O_RDWR);
	if (fd < 0)
		return -1;
	memset(&action, 0, sizeof(action));
	action.sa_handler = handler;
	action.sa_flags = SA_RESTART;
	sigaction(SIGIO, &action, &previous);
	if (previous.sa_handler == SIG_ERR) {
		close(fd);
		return -1;
	}
	fcntl(fd, F_SETOWN, getpid());
	fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_ASYNC);
	return 0;
}

/*
 * A program run to its end with `arguments', its output (to `size' bytes, without the last
 * line's end) read into `output'; what waitpid() tells of it.
 */
int
os_exec(char *program, const char *arguments, char *output, int size, int *length)
{
	int status;
	int argc;
	char **argv;
	int fds[2];
	char line[EXEC_LINE_SIZE];
	pid_t pid;
	ssize_t count;
	int fd;

	pipe(fds);
	pid = fork();
	strncpy(line, arguments, sizeof(line));
	if (pid == 0) {
		os_split_arguments(&argc, &argv, line, program);
		close(fds[0]);
		dup2(fds[1], STDOUT_FILENO);
		close(fds[1]);
		fd = open("/dev/null", O_RDWR);
		dup2(fd, STDERR_FILENO);
		close(fd);
		if (execvp(argv[0], argv) < 0)
			exit(1);
	} else {
		close(fds[1]);
	}
	if (output != NULL && length != NULL) {
		count = 0;
		*length = 0;
		do {
			*length += count;
			count = read(fds[0], output + count, size - count);
		} while (count > 0);
		output[*length] = '\0';
		if (*length > 0 && output[*length - 1] == '\n')
			output[*length - 1] = '\0';
	}
	status = 0;
	waitpid(pid, &status, 0);
	close(fds[0]);
	return status;
}

/*
 * A line from the console: its length, -1 at the end of the input.
 */
int
os_gets(char *line, unsigned int size)
{
	unsigned int length;

	if (fgets(line, size, stdin) == NULL)
		return -1;
	for (length = 0; line[length] != '\0' && length < size; length++)
		;
	return length;
}

int
os_puts(const char *string, int length)
{
	int result;

	result = fputs(string, stdout);
	fflush(stdout);
	return result;
}

ssize_t
os_write(int fd, const void *bytes, size_t size, int flags)
{
	return write(fd, bytes, size);
}

ssize_t
os_read(int fd, void *bytes, size_t size, int flags)
{
	return read(fd, bytes, size);
}

/*
 * The TCP thread's rest between two rounds that found nothing to do.
 */
void
os_tcp_wait(int busy, unsigned int microseconds)
{
	if (!busy)
		usleep(microseconds);
}

void
os_free_arguments(int count, char **arguments)
{
	free(arguments);
}

/*
 * A command line cut in place into its words, at blanks outside double quotes (the quotes
 * go); `program', if any, becomes the first argument. No arguments when memory is short.
 */
void
os_split_arguments(int *count, char ***arguments, char *line, char *program)
{
	bool quoted, word;
	char **vector;
	int length, size, next, i;

	*count = (program != NULL) ? 1 : 0;
	length = strlen(line);
	size = length + 1;
	quoted = false;
	for (i = 0; i < size; i++) {
		if (!quoted && (line[i] == ' ' || line[i] == '\t')) {
			line[i] = '\0';
		} else if (line[i] == '"') {
			quoted = !quoted;
			line[i] = '\0';
		}
	}
	word = false;
	for (i = 0; i < size; i++) {
		if (line[i] != '\0' && !word)
			(*count)++;
		word = line[i] != '\0';
	}
	vector = (char **)os_malloc((*count + 1) * sizeof(char *));
	*arguments = vector;
	if (vector == NULL) {
		*count = 0;
		return;
	}
	next = 0;
	if (program != NULL)
		vector[next++] = program;
	word = false;
	for (i = 0; i < size; i++) {
		if (line[i] != '\0' && !word)
			vector[next++] = &line[i];
		word = line[i] != '\0';
	}
	vector[*count] = NULL;
}
