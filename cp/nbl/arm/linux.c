/*
 * linux.c - Linux's boot on ARM: the tags of its boot parameters, each set at the list's end
 * and returning the next, and the kernel's entry
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>
#include <arm/armreg.h>

#include "stand.h"
#include "nbl_mach.h"
#include "linux.h"

/*
 * Run at its physical address, from arm_invoke_linux(): the MMU off and the control register
 * set, the kernel entered
 */
static void
arm_start_linux(struct linux_boot *boot)
{
	u_int control;

	__asm volatile("mrc p15, 0, %0, c1, c0, 0" : "=r" (control));
	control = ((control & ~CPU_CONTROL_MMU_ENABLE) | boot->control_set) &
	    ~boot->control_clear;
	__asm volatile("mcr p15, 0, %0, c1, c0, 0" : : "r" (control));
	(*boot->entry)(0, boot->machine, boot->atags);
}

/* the list's first tag, without the core's parameters */
struct tag *
arm_set_atag_core(struct tag *tag)
{

	tag->hdr.tag = ATAG_CORE;
	tag->hdr.size = sizeof(struct tag_header) >> 2;
	return (tag_next(tag));
}

/* the list's end */
struct tag *
arm_set_atag_none(struct tag *tag)
{

	tag->hdr.tag = ATAG_NONE;
	tag->hdr.size = 0;
	return (tag);
}

struct tag *
arm_set_atag_mem(struct tag *tag, u_long start, u_long size)
{

	tag->hdr.tag = ATAG_MEM;
	tag->hdr.size = tag_size(tag_mem32);
	tag->u.mem.start = start;
	tag->u.mem.size = size;
	return (tag_next(tag));
}

struct tag *
arm_set_atag_initrd2(struct tag *tag, u_long start, u_long size)
{

	tag->hdr.tag = ATAG_INITRD2;
	tag->hdr.size = tag_size(tag_initrd);
	tag->u.initrd.start = start;
	tag->u.initrd.size = size;
	return (tag_next(tag));
}

struct tag *
arm_set_atag_revision(struct tag *tag, u_long rev)
{

	tag->hdr.tag = ATAG_REVISION;
	tag->hdr.size = tag_size(tag_revision);
	tag->u.revision.rev = rev;
	return (tag_next(tag));
}

/* the kernel entered at its physical address, its parameters' with it */
void
arm_invoke_linux(struct linux_boot *boot)
{
	void (*start) __P((struct linux_boot *));

	start = (void (*) __P((struct linux_boot *)))virt_to_phys((u_long)arm_start_linux);
	boot = (struct linux_boot *)virt_to_phys((u_long)boot);
	cache_disable();
	(*start)(boot);
}

/* none for an empty command line */
struct tag *
arm_set_atag_cmdline(struct tag *tag, const char *cmdline)
{
	size_t len;

	len = strlen(cmdline);
	if (len + 1 > COMMAND_LINE_SIZE) {
#line 133
		NBL_ERR("invalid command line length (%u)\n", len);
		return (tag);
	}
	if (len == 0)
		return (tag);
	tag->hdr.tag = ATAG_CMDLINE;
	tag->hdr.size = (sizeof(struct tag_header) + len + 1 + 3) >> 2;
	snprintf(tag->u.cmdline.cmdline, COMMAND_LINE_SIZE, "%s", cmdline);
	return (tag_next(tag));
}
