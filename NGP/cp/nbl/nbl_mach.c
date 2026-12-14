/*
 * nbl_mach.c - the calls of the machine (nbl_mach), which the platform fills in
 *
 * Each call goes to its member. One the platform leaves NULL is done without (the cache
 * calls do the whole cache instead of a range), has a default (nblcfg_get, target_info),
 * or stops NBL ("nbl_mach.<member> is NULL"), where nothing can go on without it.
 */
#include <sys/types.h>
#include <sys/errno.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "nbl.h"

void
nbl_hw_setup(void)
{

	if (nbl_mach.hw_setup != NULL)
		nbl_mach.hw_setup();
}

void
nbl_reset(void)
{

	if (nbl_mach.reset != NULL)
		nbl_mach.reset();
}

void
nbl_halt(void)
{

	if (nbl_mach.halt != NULL)
		nbl_mach.halt();
	for (;;)
		;
}

/* the boot configuration's item; without one, the normal kernel has booted */
int
nblcfg_get(int item)
{

	if (nbl_mach.nblcfg_get != NULL)
		return (nbl_mach.nblcfg_get(item));
	switch (item) {
	case NBLCFG_BOOT:
		return (NBLCFG_BOOTDONE);
	case NBLCFG_KERNEL:
		return (NBLCFG_NORMAL);
	case NBLCFG_RETRY:
		return (0);
	}
	return (-1);
}

void
nblcfg_set(int item, int value)
{

	if (nbl_mach.nblcfg_set != NULL)
		nbl_mach.nblcfg_set(item, value);
}

/* what the target says of item; without the platform's, 1 for the boot, console and diag */
int
target_info(int item)
{

	if (nbl_mach.target_info != NULL)
		return (nbl_mach.target_info(item));
	switch (item) {
	case TARGET_BOOT:
	case TARGET_CONSOLE:
	case TARGET_DIAG_MODE:
		return (1);
	}
	return (-1);
}

void
nbl_set_boot_timeout(int timeout)
{

	if (nbl_mach.set_boot_timeout != NULL)
		nbl_mach.set_boot_timeout(timeout);
}

void
cnputc(int c)
{

	nbl_mach.putchar(c);
}

void
cache_disable(void)
{

	if (nbl_mach.cache_disable != NULL)
		nbl_mach.cache_disable();
}

void
cache_enable(void)
{

	if (nbl_mach.cache_enable != NULL)
		nbl_mach.cache_enable();
}

void
dcache_inv_all(void)
{

	if (nbl_mach.dcache_inv_all != NULL)
		nbl_mach.dcache_inv_all();
}

void
dcache_wb_all(void)
{

	if (nbl_mach.dcache_wb_all != NULL)
		nbl_mach.dcache_wb_all();
}

void
icache_sync_all(void)
{

	if (nbl_mach.icache_sync_all != NULL)
		nbl_mach.icache_sync_all();
}

void
icache_sync_range(u_long addr, u_long size)
{

	if (nbl_mach.icache_sync_range != NULL)
		nbl_mach.icache_sync_range(addr, size);
	else
		icache_sync_all();
}

void
dcache_wbinv_all(void)
{

	if (nbl_mach.dcache_wbinv_all != NULL)
		nbl_mach.dcache_wbinv_all();
}

void
dcache_wbinv_range(u_long addr, u_long size)
{

	if (nbl_mach.dcache_wbinv_range != NULL)
		nbl_mach.dcache_wbinv_range(addr, size);
	else
		dcache_wbinv_all();
}

void
nbl_normal_mode(void)
{

	if (nbl_mach.normal_mode != NULL)
		nbl_mach.normal_mode();
}

void
nbl_recovery_mode(void)
{

	if (nbl_mach.recovery_mode != NULL)
		nbl_mach.recovery_mode();
}

/* the platform's word in *value; 0, or -ENOSYS without it */
int
nbl_query(u_long *value)
{
	int ret;

	ret = -ENOSYS;
	if (nbl_mach.query != NULL) {
		*value = nbl_mach.query();
		ret = 0;
	}
	return (ret);
}

struct nbl_version *
nbl_get_version(void)
{

	return (&nbl_mach.version);
}

void
nbl_fatal(const char *msg)
{

	if (nbl_mach.fatal != NULL)
		nbl_mach.fatal();
	panic("# FATAL error: %s", msg);
}

void
nbl_invoke_user(void)
{

	if (nbl_mach.invoke_user != NULL)
		nbl_mach.invoke_user();
	else
		nbl_fatal("nbl_mach.invoke_user is NULL");
}

void
nbl_invoke_linux(u_long entry, char *cmdline)
{

	if (nbl_mach.invoke_linux != NULL)
		nbl_mach.invoke_linux(entry, cmdline);
	else
		nbl_fatal("nbl_mach.invoke_linux is NULL");
}

int
cngetc(void)
{

	if (nbl_mach.getchar != NULL)
		return (nbl_mach.getchar());
	nbl_fatal("nbl_mach.getchar is NULL");
	return (-ENOSYS);
}

int
cnischar(void)
{

	if (nbl_mach.getchar_nowait != NULL)
		return (nbl_mach.getchar_nowait());
	nbl_fatal("nbl_mach.getchar_nowait is NULL");
	return (-ENOSYS);
}

void
udelay(u_int usec)
{

	if (nbl_mach.udelay != NULL)
		nbl_mach.udelay(usec);
	else
		nbl_fatal("nbl_mach.udelay is NULL");
}

int
is_valid_addr(u_long addr)
{

	if (nbl_mach.is_valid_addr != NULL)
		return (nbl_mach.is_valid_addr(addr));
	nbl_fatal("nbl_mach.is_valid_addr is NULL");
	return (-1);
}

int
is_valid_range(u_long addr, u_long size)
{

	if (nbl_mach.is_valid_range != NULL)
		return (nbl_mach.is_valid_range(addr, size));
	nbl_fatal("nbl_mach.is_valid_range is NULL");
	return (-1);
}

u_long
virt_to_phys(u_long va)
{

	if (nbl_mach.virt_to_phys != NULL)
		return (nbl_mach.virt_to_phys(va));
	nbl_fatal("nbl_mach.virt_to_phys is NULL");
	return (0);
}

u_long
virt_to_bus(u_long va)
{

	if (nbl_mach.virt_to_bus != NULL)
		return (nbl_mach.virt_to_bus(va));
	nbl_fatal("nbl_mach.virt_to_bus is NULL");
	return (0);
}

void
get_timestamp(struct timestamp *ts)
{

	if (nbl_mach.get_timestamp != NULL)
		nbl_mach.get_timestamp(ts);
	else
		nbl_fatal("nbl_mach.get_timestamp is NULL");
}

int
timestamp_to_usec(struct timestamp *ts)
{

	if (nbl_mach.timestamp_to_usec != NULL)
		return (nbl_mach.timestamp_to_usec(ts));
	nbl_fatal("nbl_mach.timestamp_to_usec is NULL");
	return (-ENOSYS);
}

int
get_msec(void)
{

	if (nbl_mach.get_msec != NULL)
		return (nbl_mach.get_msec());
	nbl_fatal("nbl_mach.get_msec is NULL");
	return (-ENOSYS);
}

u_int
get_sec(void)
{

	if (nbl_mach.get_sec != NULL)
		return (nbl_mach.get_sec());
	nbl_fatal("nbl_mach.get_sec is NULL");
	return (-ENOSYS);
}
