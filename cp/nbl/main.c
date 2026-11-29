/*
 * main.c - NBL after the platform's start: the boot, and starting Linux
 *
 * loader() sets the machine up and boots as the target says: the SD card's program, the
 * target's user program, or Linux by the boot selection (bootsel.c). invoke_linux() fixes
 * up the kernel's command line (the console, the root file system and the file system
 * images NBL loaded), adds NBL's entries to NBLArgs and starts the kernel.
 */
#include <sys/param.h>
#include <sys/socket.h>
#include <lib/libkern/libkern.h>
#include <lib/libsa/loadfile.h>
#include <machine/stdarg.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/in_systm.h>

#include "stand.h"
#include "net.h"
#include "netif.h"
#include "cmd.h"
#include "bootprof.h"
#include "nblargs.h"
#include "sdmlog.h"
#include "nbl.h"

#define NBL_BUILD_VERSION	"Build #4"
#define NBL_BASE_VERSION	"5.0-GROVER_20100930"
#define NBL_BUILD_DATE		"16:22:57, 06/10/11 JST"
#define NBL_CPU			"em1"
#define NBL_BOARD		"grover"

/* what the loader is booting (nbl_get_bootmode) */
#define NBL_BOOT_NONE		0	/* not decided yet */
#define NBL_BOOT_LINUX		1
#define NBL_BOOT_USER		2	/* the target's user program */
#define NBL_BOOT_SDCARD		4	/* the SD card's program */

#define CONSOLE_DEM_SP		0x20	/* console=sp: the kernel's dem=0x20 */

/* the parameters of the kernel's command line NBL sets */
#define CMDLINE_CONSOLE		"console="
#define CMDLINE_ROOT		"root="
#define CMDLINE_ROOTFLAGS	"rootflags="
#define CMDLINE_ROOTFSTYPE	"rootfstype="
#define CMDLINE_PARAM_LEN	32
#define CMDLINE_IMAGE_LEN	64

static int nbl_bootmode;
static int console_dem;	/* the kernel's dem= for console=sp, or 0 */

void
show_version(void)
{

	printf("NBL %s (base: %s) <built %s>\n", NBL_BUILD_VERSION, NBL_BASE_VERSION,
	    NBL_BUILD_DATE);
	printf("Machine: %s", nbl_mach.name);
	printf(" (%s/%s/%s)\n", MACHINE_ARCH, NBL_CPU, NBL_BOARD);
	if (nbl_mach.ram_end != 0)
		printf("RAM: 0x%08x-0x%08x available\n", nbl_mach.ram_start, nbl_mach.ram_end);
}

/* param after the command line of len characters; its new length, or -1 */
static int
append_cmdline_parameter(char *cmdline, int len, char *param)
{

	len += strlen(param);
	if (len > BOOTPROF_PATH_MAX - 1) {
#line 120
		NBL_ERR("Too long parameter: cannot add %s to parameter\n", param);
		return (-1);
	}
	strcat(cmdline, param);
	return (len);
}

/* blank every word of the command line (len characters) that starts with param */
static void
remove_cmdline_parameter(char *cmdline, int len, char *param)
{
	char *p, *end;
	int n;

	n = strlen(param);
	end = cmdline + len;
	p = cmdline;
	while (p < end - n) {
		if (*p == ' ') {
			p++;
			continue;
		}
		if (strncmp(p, param, n) == 0) {
			memset(p, ' ', n);
			for (p += n; p < end && *p != ' '; p++)
				*p = ' ';
		} else {
			while (p < end && *p != ' ')
				p++;
		}
	}
}

/*
 * the console, the root file system image and the file system images on the command
 * line; its length, or -1
 */
static int
fixup_cmdline(char *cmdline)
{
	char image[CMDLINE_IMAGE_LEN];
	char param[CMDLINE_PARAM_LEN];
	char name[CMDLINE_PARAM_LEN];
	char addr[CMDLINE_PARAM_LEN];
	char *console;
	int len, i, n;

	len = strlen(cmdline);
	if (cons_direct() == 0) {
		if (console_dem != 0)
			console = " dem=0x20";
		else {
			remove_cmdline_parameter(cmdline, len, CMDLINE_CONSOLE);
			console = " console=ttynull";
		}
		if ((len = append_cmdline_parameter(cmdline, len, console)) < 0)
			return (-1);
	}
	if (marks[MARK_ROOTFS_START] != -1 && marks[MARK_ROOTFS_SIZE] != -1) {
		remove_cmdline_parameter(cmdline, len, CMDLINE_ROOT);
		remove_cmdline_parameter(cmdline, len, CMDLINE_ROOTFLAGS);
		remove_cmdline_parameter(cmdline, len, CMDLINE_ROOTFSTYPE);
		snprintf(param, sizeof(param), " %s/dev/null", CMDLINE_ROOT);
		if ((len = append_cmdline_parameter(cmdline, len, param)) < 0)
			return (-1);
		snprintf(param, sizeof(param), " %sphysaddr=%p", CMDLINE_ROOTFLAGS,
		    (void *)marks[MARK_ROOTFS_START]);
		if ((len = append_cmdline_parameter(cmdline, len, param)) < 0)
			return (-1);
		snprintf(param, sizeof(param), " %saxfs", CMDLINE_ROOTFSTYPE);
		if ((len = append_cmdline_parameter(cmdline, len, param)) < 0)
			return (-1);
	}
	n = fsimage_get_image_num();
	for (i = 0; i < n; i++) {
		snprintf(name, sizeof(name), "fsimage%d=", i);
		remove_cmdline_parameter(cmdline, len, name);
		if (fsimage_get_image_param(i, addr, sizeof(addr)) < 0)
			return (-1);
		snprintf(image, sizeof(image), " %s%s", name, addr);
		if ((len = append_cmdline_parameter(cmdline, len, image)) < 0)
			return (-1);
	}
	return (len);
}

/*
 * start the kernel loaded, with cmdline, in timeout seconds if it is set; returns only
 * when it cannot
 */
int
invoke_linux(char *cmdline, int timeout)
{
	u_long entry;
	int ret;

	if (!exec_enabled())
		return (-1);
	entry = marks[MARK_ENTRY];
	if (fixup_cmdline(cmdline) < 0)
		return (-1);
	boot_time_add("NBL: fixup_cmdline() end");
	nblargs_add("boottime", (u_int32_t)nbl_mach.boottime_addr, nbl_mach.boottime_size,
	    NULL);
	nblver_nblargs_add();
	ret = sdm_nblargs_add();
	boot_time_add("NBL: setup nblargs end");
	if (ret < 0) {
#line 369
		NBL_ERR("Cannot add NBLArgs entries\n");
		return (-1);
	}
	if (timeout > 0)
		nbl_set_boot_timeout(timeout);
	boot_time_add("NBL: load_exec_linux()");
	nbl_invoke_linux(entry, cmdline);
	return (0);
}

/* the last error, or 0 */
int
nbl_shutdown(void)
{
	int ret, err;

	ret = 0;
	if ((err = env_close()) < 0)
		ret = err;
	if ((err = sdmlog_close()) < 0)
		ret = err;
	if ((err = netif_shutdown_all()) < 0)
		ret = err;
	if ((err = sdm_unregister_flash()) < 0)
		ret = err;
	return (ret);
}

void
console_enable(void)
{

	if (cons_direct() != 0)
		return;
	cons_release();
	show_version();
	cons_flush();
}

/* the console is asked for (console=on), where the target allows one; console=sp is dem= */
int
console_requested(void)
{
	char console[3];

	if (target_info(TARGET_CONSOLE) == 0 ||
	    getenv("console", console, sizeof(console)) < 0)
		return (0);
	if (strcasecmp(console, "sp") == 0) {
		console_dem = CONSOLE_DEM_SP;
		return (0);
	}
	return (strcasecmp(console, "on") == 0);
}

int
nbl_get_bootmode(void)
{

	if (nbl_bootmode == NBL_BOOT_NONE)
		printf("bootmode hasn't been decided yet.");
	return (nbl_bootmode);
}

void
loader(void)
{
	int boot, sdcard;

	boot_time_add("NBL: loader()");
	nbl_mach.version.base = NBL_BASE_VERSION;
	nbl_mach.version.build = NBL_BUILD_VERSION;
	nbl_hw_setup();
	boot_time_add("NBL: H/W setup done");
	env_getnetparams();
	bootprof_setup();
	for (;;) {
		nbl_bootmode = NBL_BOOT_NONE;
		boot = target_info(TARGET_BOOT);
		sdcard = target_info(TARGET_SD_PROGRAM);
		if (sdcard == 1) {
			nbl_bootmode = NBL_BOOT_SDCARD;
			if (exec_sd_program())
				boot = TARGET_BOOT_USER;
		}
		if (boot == TARGET_BOOT_USER) {
			nbl_bootmode = NBL_BOOT_USER;
			nbl_invoke_user();
			nbl_fatal("no user program");
		}
		nbl_bootmode = NBL_BOOT_LINUX;
		bootsel(boot);
		exec_failed();
		nbl_reset();
	}
}
