/*
 * sdmregdev.c - the SDM registry from a program: the SDM driver's /dev/sdmreg
 */
#include <sys/ioctl.h>
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

#include "sdmreg.h"
#include "sdmregdev.h"

#define SDMREG_DEVICE	"/dev/sdmreg"
#define SDMREG_VAL_MAX	0x10000		/* a value is shorter */

static int sdmregdev_open_count;

int
sdmregdev_open(void)
{
	int fd;

	fd = open(SDMREG_DEVICE, O_RDWR);
	if (fd < 0)
		return SDMREG_ERR_GENERIC;
	sdmregdev_open_count++;
	return fd;
}

int
sdmregdev_close(int fd)
{
	if (close(fd) < 0)
		return SDMREG_ERR_GENERIC;
	sdmregdev_open_count--;
	return 0;
}

int
sdmregdev_add(int fd, const char *name, const void *val, int len)
{
	struct sdmreg_add_arg arg;
	int ret;

	if (name == NULL || val == NULL || len <= 0 || len >= SDMREG_VAL_MAX ||
	    strlen(name) > SDMREG_NAME_LEN)
		return SDMREG_ERR_INVAL;
	arg.name = name;
	arg.val = val;
	arg.len = len;
	ret = ioctl(fd, SDMREG_IOC_ADD, &arg);
	if (ret == -1) {
		if (errno == EBADF)
			ret = SDMREG_ERR_GENERIC;
		else
			ret = -errno;
	}
	return ret;
}

int
sdmregdev_add_async(int fd, const char *name, const void *val, int len)
{
	struct sdmreg_add_arg arg;
	int ret;

	if (name == NULL || val == NULL || len <= 0 || len >= SDMREG_VAL_MAX ||
	    strlen(name) > SDMREG_NAME_LEN)
		return SDMREG_ERR_INVAL;
	arg.name = name;
	arg.val = val;
	arg.len = len;
	ret = ioctl(fd, SDMREG_IOC_ADD_ASYNC, &arg);
	if (ret == -1) {
		if (errno == EBADF)
			ret = SDMREG_ERR_GENERIC;
		else
			ret = -errno;
	}
	return ret;
}

int
sdmregdev_del(int fd, const char *name)
{
	int ret;

	if (name == NULL || strlen(name) > SDMREG_NAME_LEN)
		return SDMREG_ERR_INVAL;
	ret = ioctl(fd, SDMREG_IOC_DEL, name);
	if (ret == -1) {
		if (errno == EBADF)
			ret = SDMREG_ERR_GENERIC;
		else
			ret = -errno;
	}
	return ret;
}

int
sdmregdev_del_async(int fd, const char *name)
{
	int ret;

	if (name == NULL || strlen(name) > SDMREG_NAME_LEN)
		return SDMREG_ERR_INVAL;
	ret = ioctl(fd, SDMREG_IOC_DEL_ASYNC, name);
	if (ret == -1) {
		if (errno == EBADF)
			ret = SDMREG_ERR_GENERIC;
		else
			ret = -errno;
	}
	return ret;
}

int
sdmregdev_clear(int fd)
{
	int ret;

	ret = ioctl(fd, SDMREG_IOC_CLEAR, 0);
	if (ret == -1) {
		if (errno == EBADF)
			ret = SDMREG_ERR_GENERIC;
		else
			ret = -errno;
	}
	return ret;
}

int
sdmregdev_clear_async(int fd)
{
	int ret;

	ret = ioctl(fd, SDMREG_IOC_CLEAR_ASYNC, 0);
	if (ret == -1) {
		if (errno == EBADF)
			ret = SDMREG_ERR_GENERIC;
		else
			ret = -errno;
	}
	return ret;
}

int
sdmregdev_sync(int fd)
{
	int ret;

	ret = ioctl(fd, SDMREG_IOC_SYNC, 0);
	if (ret == -1) {
		if (errno == EBADF)
			ret = SDMREG_ERR_GENERIC;
		else
			ret = -errno;
	}
	return ret;
}

int
sdmregdev_get(int fd, const char *name, void *val, int len)
{
	struct sdmreg_get_arg arg;
	int ret;

	if (name == NULL || val == NULL || len <= 0 || len >= SDMREG_VAL_MAX ||
	    strlen(name) > SDMREG_NAME_LEN)
		return SDMREG_ERR_INVAL;
	arg.name = name;
	arg.len = len;
	arg.val = val;
	ret = ioctl(fd, SDMREG_IOC_GET, &arg);
	if (ret == -1) {
		if (errno == EBADF)
			ret = SDMREG_ERR_GENERIC;
		else
			ret = -errno;
	}
	return ret;
}

int
sdmregdev_query_len(int fd, const char *name)
{
	int ret;

	if (name == NULL || strlen(name) > SDMREG_NAME_LEN)
		return SDMREG_ERR_INVAL;
	ret = ioctl(fd, SDMREG_IOC_QUERY_LEN, name);
	if (ret == -1) {
		if (errno == EBADF)
			ret = SDMREG_ERR_GENERIC;
		else
			ret = -errno;
	}
	return ret;
}

int
sdmregdev_dump(int fd)
{
	int ret;

	ret = ioctl(fd, SDMREG_IOC_DUMP, 0);
	if (ret == -1) {
		if (errno == EBADF)
			ret = SDMREG_ERR_GENERIC;
		else
			ret = -errno;
	}
	return ret;
}

int
sdmregdev_protect(int fd, const char *name)
{
	int ret;

	if (name == NULL || strlen(name) > SDMREG_NAME_LEN)
		return SDMREG_ERR_INVAL;
	ret = ioctl(fd, SDMREG_IOC_PROTECT, name);
	if (ret == -1) {
		if (errno == EBADF)
			ret = SDMREG_ERR_GENERIC;
		else
			ret = -errno;
	}
	return ret;
}

int
sdmregdev_protect_async(int fd, const char *name)
{
	int ret;

	if (name == NULL || strlen(name) > SDMREG_NAME_LEN)
		return SDMREG_ERR_INVAL;
	ret = ioctl(fd, SDMREG_IOC_PROTECT_ASYNC, name);
	if (ret == -1) {
		if (errno == EBADF)
			ret = SDMREG_ERR_GENERIC;
		else
			ret = -errno;
	}
	return ret;
}

int
sdmregdev_hide(int fd, const char *name)
{
	int ret;

	if (name == NULL || strlen(name) > SDMREG_NAME_LEN)
		return SDMREG_ERR_INVAL;
	ret = ioctl(fd, SDMREG_IOC_HIDE, name);
	if (ret == -1) {
		if (errno == EBADF)
			ret = SDMREG_ERR_GENERIC;
		else
			ret = -errno;
	}
	return ret;
}

int
sdmregdev_hide_async(int fd, const char *name)
{
	int ret;

	if (name == NULL || strlen(name) > SDMREG_NAME_LEN)
		return SDMREG_ERR_INVAL;
	ret = ioctl(fd, SDMREG_IOC_HIDE_ASYNC, name);
	if (ret == -1) {
		if (errno == EBADF)
			ret = SDMREG_ERR_GENERIC;
		else
			ret = -errno;
	}
	return ret;
}
