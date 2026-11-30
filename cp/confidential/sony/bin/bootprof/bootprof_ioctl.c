/*
 * bootprof_ioctl.c - the boot profiles saved to and loaded from the SDM image by the SDM
 * driver, packed, through /dev/bootprof
 */
#include <sys/ioctl.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "bootprof.h"

#define BOOTPROF_DEVICE		"/dev/bootprof"

#define BOOTPROF_IOCTL_ERR(fmt, args...) \
	fprintf(stderr, "# %s: %s(): " fmt, __FILE__, __func__, ##args)

/* one request of the device: its result, or the device's error */
static int
bootprof_ioctl_do_ioctl(unsigned long request, void *data, unsigned int data_len)
{
	struct bootprof_arg arg;
	int fd, ret, error;

	fd = open(BOOTPROF_DEVICE, O_RDWR);
	if (fd < 0) {
		BOOTPROF_IOCTL_ERR("failed to open(%s) : %s\n", BOOTPROF_DEVICE,
				   strerror(errno));
		return fd;
	}

	arg.data = data;
	arg.data_len = data_len;
	ret = ioctl(fd, request, &arg);

	error = close(fd);
	if (error < 0) {
		BOOTPROF_IOCTL_ERR("failed to close() : %s\n", strerror(errno));
		ret = error;
	}
	return ret;
}

int
bootprof_ioctl_save(void)
{
	unsigned int size;
	void *data;
	int ret, error;

	ret = -ENOMEM;
	size = bootprof_data_size();
	data = malloc(size);
	if (data == NULL) {
		BOOTPROF_IOCTL_ERR("failed to malloc()\n");
	} else {
		error = bootprof_pack_data(data, size);
		if (error < 0) {
			BOOTPROF_IOCTL_ERR("failed to bootprof_pack_data()\n");
			ret = error;
		} else {
			ret = 0;
			error = bootprof_ioctl_do_ioctl(BOOTPROF_IOC_WRITE, data, size);
			if (error < 0) {
				BOOTPROF_IOCTL_ERR("failed to bootprof_ioctl_do_ioctl()\n");
				ret = error;
			}
		}
		free(data);
	}
	return ret;
}

int
bootprof_ioctl_load(void)
{
	unsigned int size;
	void *data;
	int ret, error;

	ret = -ENOMEM;
	size = bootprof_data_size();
	data = malloc(size);
	if (data == NULL) {
		BOOTPROF_IOCTL_ERR("failed to malloc()\n");
	} else {
		ret = bootprof_ioctl_do_ioctl(BOOTPROF_IOC_READ, data, size);
		if (ret >= 0) {
			ret = 0;
			error = bootprof_unpack_data(data, size);
			if (error < 0) {
				BOOTPROF_IOCTL_ERR("failed to bootprof_unpack_data()\n");
				ret = error;
			}
		}
		free(data);
	}
	return ret;
}
