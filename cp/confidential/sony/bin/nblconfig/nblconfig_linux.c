/*
 * nblconfig_linux.c - the boot config on Linux: the SDM driver's /dev/nblcfg
 */
#include <sys/ioctl.h>
#include <fcntl.h>
#include <stddef.h>
#include <unistd.h>

#include "nblcfg.h"
#include "nblconfig.h"

#define NBLCFG_DEVICE	"/dev/nblcfg"

static int
nblconfig_linux_show(struct nblconfig *config)
{
	struct nblcfg_info info;
	int fd, ret;

	if (config == NULL)
		return NBLCONFIG_EINVAL;
	fd = open(NBLCFG_DEVICE, O_RDWR);
	if (fd < 0)
		return NBLCONFIG_EOPEN;
	if (ioctl(fd, NBLCFG_IOC_SHOW, &info) < 0) {
		close(fd);
		return NBLCONFIG_ESHOW;
	}
	close(fd);
	switch (info.bootstat) {
	case NBLCFG_BOOTSTAT_BOOTING:
		ret = 0;
		config->bootstat = NBLCONFIG_BOOTSTAT_BOOTING;
		break;
	case NBLCFG_BOOTSTAT_BOOTDONE:
		ret = 0;
		config->bootstat = NBLCONFIG_BOOTSTAT_BOOTDONE;
		break;
	default:
		ret = NBLCONFIG_ESHOW;
		break;
	}
	switch (info.ksel) {
	case NBLCFG_KSEL_RECOVERY:
		config->ksel = NBLCONFIG_KSEL_RECOVERY;
		break;
	case NBLCFG_KSEL_NORMAL:
		config->ksel = NBLCONFIG_KSEL_NORMAL;
		break;
	default:
		ret = NBLCONFIG_ESHOW;
		break;
	}
	config->retry_count = info.retry_count;
	return ret;
}

static int
nblconfig_linux_ksel(int ksel)
{
	int fd, ret, arg;

	fd = open(NBLCFG_DEVICE, O_RDWR);
	if (fd < 0)
		return NBLCONFIG_EOPEN;
	ret = 0;
	switch (ksel) {
	case NBLCONFIG_KSEL_RECOVERY:
		arg = NBLCFG_KSEL_RECOVERY;
		break;
	case NBLCONFIG_KSEL_NORMAL:
		arg = NBLCFG_KSEL_NORMAL;
		break;
	default:
		ret = NBLCONFIG_EINVAL;
		break;
	}
	if (ret == 0) {
		if (ioctl(fd, NBLCFG_IOC_KSEL, arg) < 0)
			ret = NBLCONFIG_EKSEL;
		else
			ret = 0;
	}
	close(fd);
	return ret;
}

static int
nblconfig_linux_bootdone(void)
{
	int fd, ret;

	fd = open(NBLCFG_DEVICE, O_RDWR);
	if (fd < 0)
		return NBLCONFIG_EOPEN;
	if (ioctl(fd, NBLCFG_IOC_BOOTDONE, 0) < 0)
		ret = NBLCONFIG_EBOOTDONE;
	else
		ret = 0;
	close(fd);
	return ret;
}

struct nblconfig_ops nblconfig_ops = {
	nblconfig_linux_bootdone,
	nblconfig_linux_ksel,
	nblconfig_linux_show,
};
