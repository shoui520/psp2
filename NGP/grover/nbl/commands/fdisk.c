/*
 * fdisk.c - fdisk: show or change a disk's MBR partitions
 *
 * Without -p, or with nothing to change, fdisk shows the partitions. -p changes one: its type
 * (-t), start (-f), length (-l), boot flag (-b sets it, -B clears it), or deletes it (-d).
 * -a replaces the partitions by the target's defaults; -A does so only when the MBR is not
 * valid.
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"
#include "dkio.h"
#include "mbr.h"
#include "nbl.h"

#define	FDISK_NDEFAULT	4	/* the default partitions, at most */

static int
display_partition(int fd, int maxpart)
{
	struct dkpart dp;
	int boot, i;

	printf("Num. Boot    Start      Length    SystemID\n");
	for (i = 1; i <= maxpart; i++) {
		dp.dp_index = i;
		if (ioctl(fd, DIOCGPARTN, (char *)&dp) < 0) {
#line 81
			NBL_ERR("cannot get partition %d\n", i);
			return (errno);
		}
		if (dp.dp_type == 0)
			continue;
		if (dp.dp_flag == 0)
			boot = ' ';
		else if (dp.dp_flag == MBR_FLAGS_ACTIVE)
			boot = '*';
		else
			boot = '?';
		printf("%1d    %c %11u %11u    0x%02x (%s)\n", i, boot, dp.dp_start, dp.dp_size,
		    dp.dp_type, mbr_type_name(dp.dp_type));
	}
	return (0);
}

int
shell_fdisk(int argc, char **argv)
{
	struct dkpart parts[FDISK_NDEFAULT];
	struct dkpart dp;
	char *device;
	u_long start, length;
	int part, type, maxpart, mbrok, nparts, show, display;
	int fflag, lflag, dflag, aflag, Aflag, bflag, Bflag;
	int fd, ret, n, i;

	part = -1;
	type = -1;
	start = 0;
	length = 0;
	fflag = lflag = dflag = aflag = Aflag = bflag = Bflag = 0;
	device = NULL;
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-p") == 0) {
			if (++i < argc) {
				part = strtoul(argv[i], NULL, 0);
			} else {
#line 137
				NBL_ERR("invalid argument -p\n");
				return (1);
			}
		} else if (strcmp(argv[i], "-t") == 0) {
			if (++i < argc) {
				type = strtoul(argv[i], NULL, 0);
			} else {
#line 145
				NBL_ERR("invalid argument -t\n");
				return (1);
			}
		} else if (strcmp(argv[i], "-f") == 0) {
			if (++i < argc) {
				start = strtoul(argv[i], NULL, 0);
				fflag = 1;
			} else {
#line 154
				NBL_ERR("invalid argument -f\n");
				return (1);
			}
		} else if (strcmp(argv[i], "-l") == 0) {
			if (++i < argc) {
				length = strtoul(argv[i], NULL, 0);
				lflag = 1;
			} else {
#line 163
				NBL_ERR("invalid argument -l\n");
				return (1);
			}
		} else if (strcmp(argv[i], "-d") == 0) {
			dflag = 1;
		} else if (strcmp(argv[i], "-a") == 0) {
			aflag = 1;
		} else if (strcmp(argv[i], "-A") == 0) {
			Aflag = 1;
		} else if (strcmp(argv[i], "-b") == 0) {
			bflag = 1;
		} else if (strcmp(argv[i], "-B") == 0) {
			Bflag = 1;
		} else if (device == NULL) {
			device = argv[i];
		} else {
#line 188
			NBL_ERR("invalid argument: device is already specified\n");
			return (1);
		}
	}
	if (device == NULL) {
#line 195
		NBL_ERR("device name is not specified\n");
		return (2);
	}
	if (aflag & Aflag) {
#line 200
		NBL_ERR("cannot specify option -a and -A at a time\n");
		return (2);
	}
	if (bflag & Bflag) {
#line 205
		NBL_ERR("cannot specify option -b and -B at a time\n");
		return (2);
	}
	if (part == -1)
		show = 1;
	else
		show = fflag == 0 && lflag == 0 && type == -1 && dflag == 0 && bflag == 0 &&
		    Bflag == 0;

	fd = open(device, F_READ | F_WRITE | F_RAW | F_NOINFLATE);
	if (dflag)
		type = 0;
	if (fd < 0) {
#line 223
		NBL_ERR("cannot open device %s\n", device);
		return (2);
	}
	display = 0;
	if (ioctl(fd, DIOCGMAXPART, (char *)&maxpart) < 0) {
#line 230
		NBL_ERR("cannot get max partition number\n");
		ret = errno;
	} else if (Aflag && ioctl(fd, SAIOD_CHECKMBR, (char *)&mbrok) < 0) {
#line 238
		NBL_ERR("ioctl SAIOD_CHECKMBR failed\n");
		ret = errno;
	} else if (Aflag && mbrok != 0) {
		ret = 0;
	} else if (Aflag || aflag) {
		/* the target's partitions, in place of all */
		n = maxpart < FDISK_NDEFAULT ? maxpart : FDISK_NDEFAULT;
		for (i = 1; i <= n; i++) {
			dp.dp_index = i;
			dp.dp_type = 0;
			dp.dp_start = 0;
			dp.dp_size = 0;
			dp.dp_flag = 0;
			if (ioctl(fd, DIOCSPARTN, (char *)&dp) < 0)
				break;
		}
		if (i <= n) {
#line 263
			NBL_ERR("cannot delete partition table #%d\n", i);
			ret = 5;
		} else {
			memset(parts, 0, sizeof(parts));
			ret = get_default_partitions(fd, parts, &nparts);
			if (ret == 0) {
				for (i = 0; i < nparts; i++)
					if (ioctl(fd, DIOCSPARTN, (char *)&parts[i]) < 0)
						break;
				if (i < nparts) {
#line 279
					NBL_ERR("cannot write partition table #1\n");
					ret = errno;
				} else
					display = 1;
			}
		}
	} else if (show) {
		display = 1;
	} else if (part > maxpart) {
#line 287
		NBL_ERR("partition %d > last partition %d\n", part, maxpart);
		ret = EINVAL;
	} else {
		dp.dp_index = part;
		if (ioctl(fd, DIOCGPARTN, (char *)&dp) < 0) {
#line 296
			NBL_ERR("cannot get partition #%d\n", part);
			ret = errno;
		} else {
			if (type != -1)
				dp.dp_type = type;
			if (fflag)
				dp.dp_start = start;
			if (lflag)
				dp.dp_size = length;
			if (bflag)
				dp.dp_flag = MBR_FLAGS_ACTIVE;
			if (Bflag)
				dp.dp_flag = 0;
			if (ioctl(fd, DIOCSPARTN, (char *)&dp) < 0) {
#line 315
				NBL_ERR("cannot write partition table #%d\n", part);
				ret = errno;
			} else
				display = 1;
		}
	}
	if (display)
		ret = display_partition(fd, maxpart);
	close(fd);
	return (ret);
}
