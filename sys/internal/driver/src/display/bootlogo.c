/*
 * SceDisplay: the boot logo shown until a process sets a frame buffer.
 * File name unknown; the module links its parts in this order.
 */
#include <scetypes.h>
#include <kernel/sysmem/memblock_driver.h>
#include <kernel/sysmem/cpu.h>
#include <kernel/sysmem/sysclib.h>
#include <kernel/sysmem/sysmem.h>
#include <kernel/processmgr_driver.h>
#include <kernel/threadmgr_driver.h>
#include <kernel/intrmgr.h>
#include <kernel/systimer.h>
#include <driver/iftu.h>
#include <driver/display_driver.h>
#include <kernel/syscall.h>
#include <kernel/error.h>
#include "display_internal.h"

#include "boot_logo.h"
#include <driver/compat_regs.h>

static SceUID bootLogoBlock;

/* Show the boot logo on a head and fade it in. */
int showBootLogo(SceUInt32 head) /* name unknown */
{
	SceKernelAllocMemBlockKernelOpt opt;
	SceDisplayFrameBuf frameBuf;
	void *base;
	SceUID block;
	int alpha, ret;

	memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.attr = 2;
	opt.paddr = COMPAT_SRAM_BASE;
	block = sceKernelAllocMemBlockForKernel("SceDisplay", SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_TMP_RW,
				       COMPAT_SRAM_SIZE, &opt);
	if (block < 0)
		return block;
	bootLogoBlock = block;
	sceKernelGetMemBlockBase(block, &base);
	if (sceGzipDecompress(base, 960 * 544 * 4, bootLogo, NULL) < 0) {
		sceKernelFreeMemBlock(block);
		return -1;
	}
	sceKernelDcacheCleanInvalidateRange(base, 960 * 544 * 4);
	frameBuf.size = sizeof(frameBuf);
	frameBuf.base = base;
	frameBuf.pitch = 960;
	frameBuf.pixelformat = 0;
	frameBuf.width = 960;
	frameBuf.height = 544;
	ret = sceDisplaySetFrameBufInternal(head, 0, &frameBuf, 1);
	if (ret < 0)
		return ret;
	for (alpha = 0; alpha != 0x102; alpha += 3) {
		SceDisplayForDriver_6B198052(head, 4, alpha);
		sceDisplayWaitVblankStart();
	}
	return 0;
}

int freeBootLogo(SceUInt32 head) /* name unknown */
{
	SceUID block;

	block = sceKernelAtomicGetAndAnd32(&bootLogoBlock, 0);
	if (block > 0) {
		sceDisplaySetFrameBufInternal(head, 0, NULL, 1);
		SceDisplayForDriver_B54962A1(head, 0, -1);
		sceKernelFreeMemBlock(block);
	}
	return 0;
}
