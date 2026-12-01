/*
 * bigmac.c: Bigmac DMA and SHA-256 hash helpers for mgkm_sm.self
 * (0x80bdaa..0x80bf40).
 *
 * Internal function names are ours.
 */

#include "mgkm_sm.h"

/* 0x80bdaa (name ours) */
int bigmacInitChannel0(uint32_t *ctrl)
{
	ctrl[0] = 0u;
	ctrl[1] = 0x2080u;
	return 0;
}

/* 0x80bdba (name ours) */
int bigmacGetChannelStatus(const uint32_t *ctrl, uint32_t *outStatus)
{
	*outStatus = BIGMAC->ch[ctrl[0] & 1u].status;
	return 0;
}

/* 0x80bdd4 (name ours) */
int bigmacWaitChannelDone(const uint32_t *ctrl)
{
	volatile uint32_t *statusReg = &BIGMAC->ch[ctrl[0] & 1u].status;
	uint32_t status;

	do {
		status = *statusReg;
	} while ((status & 1u) != 0u);
	if (status != 0u)
		return SCE_SBL_ERROR_IO;
	return 0;
}

/* 0x80be02 (name ours) */
int bigmacSha256(void *outDigest, const void *src, uint32_t size)
{
	uint32_t bmCtrl[2];
	int status;

	bigmacInitChannel0(bmCtrl);
	status = bigmacStartHash(outDigest, src, size, 2u, bmCtrl);
	if (status == 0)
		return bigmacWaitChannelDone(bmCtrl);
	return status;
}

/* 0x80be3c (name ours) */
int bigmacStartMemcpy(void *dst, const void *src, uint32_t size,
		const uint32_t *bmCtrl)
{
	uint32_t ch = bmCtrl[0];
	uint32_t flags = bmCtrl[1];
	BigmacChannelRegs *regs;

	if (size - 1u > 0xfffffeu)
		return SCE_SBL_ERROR_INVALID_VALUE;

	regs = &BIGMAC->ch[ch & 1u];
	regs->src = (uint32_t)(uintptr_t)src;
	regs->dst = (uint32_t)(uintptr_t)dst;
	regs->length = size;
	regs->func = flags & ~7u;
	regs->trigger = 1u;
	return 0;
}

/* 0x80be9e (name ours) */
int bigmacMemcpy(void *dst, const void *src, uint32_t size)
{
	uint32_t bmCtrl[2];
	int status;

	bigmacInitChannel0(bmCtrl);
	status = bigmacStartMemcpy(dst, src, size, bmCtrl);
	if (status == 0)
		return bigmacWaitChannelDone(bmCtrl);
	return status;
}

/* 0x80bed6 (name ours) */
int bigmacStartHash(void *outDigest, const void *src, uint32_t size,
		uint32_t hashAlgo, const uint32_t *bmCtrl)
{
	uint32_t ch = bmCtrl[0];
	uint32_t flags = bmCtrl[1];
	BigmacChannelRegs *regs;

	if (((uintptr_t)src & 3u) != 0u)
		return SCE_SBL_ERROR_INVALID_VALUE;

	regs = &BIGMAC->ch[ch & 1u];
	regs->src = (uint32_t)(uintptr_t)src;
	regs->dst = (uint32_t)(uintptr_t)outDigest;
	regs->length = size;
	regs->func = (((flags & ~0x3fu) | 3u) | ((hashAlgo << 3) & 0x38u)) & ~0xc00u;
	regs->trigger = 1u;
	return 0;
}
