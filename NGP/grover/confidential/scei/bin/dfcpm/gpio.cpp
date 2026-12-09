/*
 * The pins the kernel's sce_gpio driver gives as files: a level is written and read as
 * a digit and a line feed.
 */

#include <sys/types.h>

#include <fcntl.h>
#include <unistd.h>

#include "gpio.h"

int
gpio_write(const char *path, const char *level)
{
	int fd;

	fd = open(path, O_WRONLY, 0);
	if (fd < 0)
		return -1;
	write(fd, level, 2);
	close(fd);
	return 0;
}

ssize_t
gpio_read(const char *path, void *bytes, size_t size)
{
	ssize_t count = -1;
	int fd;

	fd = open(path, O_RDONLY, 0);
	if (fd >= 0) {
		count = read(fd, bytes, size);
		close(fd);
	}
	return count;
}
