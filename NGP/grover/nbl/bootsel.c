/*
 * bootsel.c - the boot selection: which profile NBL boots, and booting it
 *
 * The boot configuration (nblcfg_get, nblcfg_set) says which kernel booted last
 * (NBLCFG_KERNEL), whether it came up (NBLCFG_BOOT: booting, or bootdone once Linux is up)
 * and how often it was retried (NBLCFG_RETRY). boot_select() picks the normal profile
 * again while it boots, or retries it up to its retry count, and falls back to the
 * recovery profile otherwise; load_exec_linux() then runs the profile's preboot command,
 * loads its kernel, initrd and file system images and starts Linux.
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>
#include <lib/libsa/loadfile.h>

#include "stand.h"
#include "cmd.h"
#include "bootprof.h"
#include "nbl.h"

/* bootprof's retry count for no limit */
#define BOOT_RETRY_UNLIMITED	(-1)

static int bootmode = BOOTMODE_NONE;
static char *profile_name;	/* the profile of the bootmode */

int
get_bootmode(void)
{

	return (bootmode);
}

/* boot the recovery or the normal kernel: its profile, and the platform's hook for it */
static void
set_bootmode(int mode)
{

	bootmode = mode;
	if (mode == BOOTMODE_RECOVERY) {
		nbl_recovery_mode();
		if (bootprof_get_bootname(BOOTPROF_RECOVERY, &profile_name) < 0)
			nbl_fatal("no recovery profile name");
	} else if (mode == BOOTMODE_NORMAL) {
		nbl_normal_mode();
		if (bootprof_get_bootname(BOOTPROF_NORMAL, &profile_name) < 0)
			nbl_fatal("no normal profile name");
	}
}

/* the profile's preboot command, on the console if it is asked for */
static void
exec_preboot(void)
{
	char *preboot;

	if (bootprof_get_param(profile_name, BOOTPROF_PREBOOT, &preboot) < 0) {
#line 109
		NBL_ERR("cannot get preboot param for '%s'\n", profile_name);
		return;
	}
	if (*preboot != '\0') {
		if (console_requested())
			console_enable();
		cmd_exec(preboot);
	}
}

/* the profile's initrd, if it has one */
static int
load_initrd(void)
{
	char *path;

	if (bootprof_get_param(profile_name, BOOTPROF_INITRD, &path) < 0) {
#line 170
		NBL_ERR("cannot get initrd param for '%s'\n", profile_name);
		return (-1);
	}
	if (*path == '\0')
		return (0);
	return (initrd_load(path));
}

/* the profile's file system images, if it has any */
static int
load_fsimage(void)
{
	char *fsimage;

	if (bootprof_get_param(profile_name, BOOTPROF_FSIMAGE, &fsimage) < 0) {
#line 192
		NBL_ERR("cannot get fsimage param for '%s'\n", profile_name);
		return (-1);
	}
	if (*fsimage == '\0')
		return (0);
	return (fsimage_load(fsimage));
}

/*
 * boot the bootmode's profile, with its time limit if timeout is set; returns only when
 * the boot fails
 */
static void
load_exec_linux(int timeout)
{
	char cmdline[BOOTPROF_PATH_MAX];
	char *param, *kernel;
	int limit;

	boot_time_add("NBL: load_exec_linux()");
	if (bootmode == BOOTMODE_RECOVERY)
		nblcfg_set(NBLCFG_KERNEL, NBLCFG_RECOVERY);
	else if (bootmode == BOOTMODE_NORMAL)
		nblcfg_set(NBLCFG_KERNEL, NBLCFG_NORMAL);
	else {
#line 233
		NBL_ERR("boot mode is not specified\n");
		return;
	}
	if (profile_name == NULL) {
#line 239
		NBL_ERR("profile name is not specified\n");
		return;
	}
	/* a profile whose signature does not check out may load, but not run */
	if (bootprof_auth(profile_name) < 0)
		exec_disable();
	exec_preboot();

	nblcfg_set(NBLCFG_BOOT, NBLCFG_BOOTING);
	if (bootprof_get_param(profile_name, BOOTPROF_KERNEL, &kernel) < 0) {
#line 270
		NBL_ERR("cannot get kernel param for '%s'\n", profile_name);
		return;
	}
	if (*kernel == '\0') {
		NBL_ERR("kernel image is not specified\n");
		return;
	}
	load_decompress = 1;
	marks[MARK_ENTRY] = -1;
	marks[MARK_START] = -1;
	if (load(kernel, 0, marks) < 0) {
#line 288
		NBL_ERR("cannot load kernel image\n");
		return;
	}
	boot_time_add("NBL: kernel load done");
	if (load_initrd() < 0) {
#line 299
		NBL_ERR("cannot load initrd image\n");
		return;
	}
	boot_time_add("NBL: initrd load done");
	if (load_fsimage() < 0) {
#line 311
		NBL_ERR("cannot load file system image\n");
		return;
	}
	boot_time_add("NBL: file system image load done");

	if (bootprof_get_param(profile_name, BOOTPROF_CMDLINE, &param) < 0) {
#line 334
		NBL_ERR("cannot get cmdline param for '%s'\n", profile_name);
		return;
	}
	strcpy(cmdline, param);
	if (timeout == 0)
		limit = 0;
	else if (bootprof_get_param(profile_name, BOOTPROF_TIMEOUT, &limit) < 0) {
#line 344
		NBL_ERR("cannot get timeout param for '%s'\n", profile_name);
		limit = 0;
	}
	invoke_linux(cmdline, limit);
}

/*
 * boot by the boot configuration: the normal kernel while it is booting and has retries
 * left (or is up), the recovery kernel otherwise, and the recovery kernel at once when
 * force is set and the normal kernel booted last
 */
int
boot_select(int force)
{
	int boot, kernel, normal, retry, max;

	boot = nblcfg_get(NBLCFG_BOOT);
	kernel = nblcfg_get(NBLCFG_KERNEL);
	normal = (kernel == NBLCFG_NORMAL);
	if ((force && normal) ||
	    (kernel == NBLCFG_RECOVERY && boot == NBLCFG_BOOTDONE)) {
		set_bootmode(BOOTMODE_RECOVERY);
		retry = 0;
	} else if (normal && boot == NBLCFG_BOOTDONE) {
		set_bootmode(BOOTMODE_NORMAL);
		retry = 0;
	} else {
		retry = nblcfg_get(NBLCFG_RETRY);
		if (normal) {
			set_bootmode(BOOTMODE_NORMAL);
			if (bootprof_get_param(profile_name, BOOTPROF_RETRY, &max) < 0) {
				set_bootmode(BOOTMODE_RECOVERY);
#line 429
				NBL_ERR("Attempt to boot Normal kernel but cannot read retry "
				    "value([A])\n");
				retry = 0;
			} else if (max == BOOT_RETRY_UNLIMITED)
				retry = 0;
			else if (retry < max)
				retry++;
			else {
				set_bootmode(BOOTMODE_RECOVERY);
				retry = 0;
			}
		} else {
			set_bootmode(BOOTMODE_RECOVERY);
			if (bootprof_get_param(profile_name, BOOTPROF_RETRY, &max) < 0)
				nbl_fatal("cannot read retry value of recovery kernel");
			if (max == BOOT_RETRY_UNLIMITED)
				retry = 0;
			else if (retry < max)
				retry++;
			else
				nbl_fatal("Recovery kernel is wrong\n");
		}
	}
	nblcfg_set(NBLCFG_RETRY, retry);
	load_exec_linux(1);
	return (-1);
}

int
boot_recovery(void)
{

	nblcfg_set(NBLCFG_RETRY, 0);
	set_bootmode(BOOTMODE_RECOVERY);
	load_exec_linux(0);
	return (-1);
}

int
boot_normal(void)
{

	nblcfg_set(NBLCFG_RETRY, 0);
	set_bootmode(BOOTMODE_NORMAL);
	load_exec_linux(0);
	return (-1);
}

/* boot as the target says: the normal or the recovery kernel, or by boot_select() */
void
bootsel(int mode)
{

	if (console_requested())
		console_enable();
	if (mode == TARGET_BOOT_NORMAL) {
		boot_normal();
		nbl_fatal("cannot exec normal kernel in force mode");
	} else if (mode == TARGET_BOOT_RECOVERY) {
		boot_recovery();
		nbl_fatal("cannot exec recovery kernel in force mode");
	} else
		boot_select(mode == TARGET_BOOT_SELECT);
}
