/*
 * initrd.c - the initial RAM disk a profile loads with the kernel
 *
 * The initrd loads at the machine's address for it (nbl_mach.initrd_addr): a TRF file by
 * the TRF library, verified, any other file read whole from its device. The kernel finds
 * it by marks[MARK_INITRD_*]. An initrd that is not verified leaves no image to run.
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>
#include <lib/libsa/loadfile.h>

#include "stand.h"
#include "cmd.h"
#include "trf.h"
#include "nbl_mach.h"
#include "nbl.h"

#define INITRD_BLKSIZE	512	/* what a read of a plain initrd asks for */

/* load the initrd file name; 0, or -1 */
int
initrd_load(char *name)
{
	struct trf *trf;
	u_long addr, size;
	int fd, len;

	addr = nbl_mach.initrd_addr;
	if (suffixcmp(name, "trf") == 0) {
		if (trf_open(&trf, name) < 0) {
#line 50
			NBL_ERR("cannot open initrd image: %s\n", name);
			exec_disable();
			return (-1);
		}
		if (trf_get_size(trf, &size) < 0) {
#line 56
			NBL_ERR("cannot get initrd size: %s\n", name);
			trf_close(trf);
			exec_disable();
			return (-1);
		}
		if (size > nbl_mach.initrd_size) {
#line 61
			NBL_ERR("too large initrd size: %s\n", name);
			trf_close(trf);
			exec_disable();
			return (-1);
		}
		if ((len = trf_load(trf, addr, 1)) < 0) {
#line 69
			NBL_ERR("cannot load initrd image: %s\n", name);
			trf_close(trf);
			exec_disable();
			return (-1);
		}
		addr += len;
		trf_close(trf);
	} else {
		/* a plain initrd is not verified */
		exec_disable();
		if ((fd = open(name, F_NOINFLATE)) < 0) {
#line 87
			NBL_ERR("cannot open initrd image: %s\n", name);
			return (-1);
		}
		do {
			if ((len = read(fd, (void *)addr, INITRD_BLKSIZE)) < 0) {
#line 95
				NBL_ERR("cannot load initrd image: %s\n", name);
				close(fd);
				return (-1);
			}
			addr += len;
		} while (len != 0);
		close(fd);
	}
	marks[MARK_INITRD_SIZE] = addr - nbl_mach.initrd_addr;
	marks[MARK_INITRD_START] = nbl_mach.initrd_addr;
	return (0);
}
