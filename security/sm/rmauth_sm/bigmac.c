/*
 * bigmac.c: Bigmac DMA and AES-128-CBC crypto helpers for rmauth_sm.self
 * (0x80b764..0x80b9b6).
 *
 * Internal function and table names are ours.
 */

#include "rmauth_sm.h"

/* 0x80bca8: AES key byte sizes by keySizeIndex (0..3) */
static const uint32_t s_bigmacAesKeySizes[4] = {
	0x00u, 0x10u, 0x18u, 0x20u
};

/* 0x80b764 (name ours) */
int bigmacInitChannel0(uint32_t *ctrl)
{
	ctrl[0] = 0u;
	ctrl[1] = 0x2080u;
	return 0;
}

/* 0x80b774 (name ours) */
int bigmacGetChannelStatus(const uint32_t *ctrl, uint32_t *outStatus)
{
	*outStatus = BIGMAC->ch[ctrl[0] & 1u].status;
	return 0;
}

/* 0x80b78e (name ours) */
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

/* 0x80b7bc (name ours) */
int bigmacStartAes128CbcEncrypt(void *dst, const void *src, uint32_t size,
		const void *keyOrSlot, const void *iv, const uint32_t *bmCtrl)
{
	return bigmacStartAesCipher(dst, src, size, keyOrSlot, iv, 1u, 1u, 1u, bmCtrl);
}

/* 0x80b7de (name ours) */
int bigmacStartAes128CbcDecrypt(void *dst, const void *src, uint32_t size,
		const void *keyOrSlot, const void *iv, const uint32_t *bmCtrl)
{
	return bigmacStartAesCipher(dst, src, size, keyOrSlot, iv, 2u, 1u, 1u, bmCtrl);
}

/* 0x80b802 (name ours) */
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

/* 0x80b864 (name ours) */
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

/* 0x80b89c (name ours) */
int bigmacStartAesCipher(void *dst, const void *src, uint32_t size,
		const void *keyOrSlot, const void *iv, uint32_t dir,
		uint32_t chainMode, uint32_t keySizeIdx, const uint32_t *bmCtrl)
{
	uint32_t keySizes[4];
	uint32_t ch = bmCtrl[0];
	uint32_t flags = bmCtrl[1];
	uint32_t chIdx;
	uint32_t funcCmd;

	memcpy(keySizes, s_bigmacAesKeySizes, sizeof(keySizes));
	if (((uintptr_t)dst & 3u) != 0u || (((uintptr_t)iv | (uintptr_t)src) & 3u) != 0u)
		return SCE_SBL_ERROR_INVALID_VALUE;

	chIdx = ch & 1u;
	BIGMAC->ch[chIdx].src = (uint32_t)(uintptr_t)src;
	BIGMAC->ch[chIdx].dst = (uint32_t)(uintptr_t)dst;
	BIGMAC->ch[chIdx].length = size;
	funcCmd = (((flags & ~0x3fu) | (dir & 7u) | ((chainMode << 3) & 0x38u)) & ~0x300u) |
		  ((keySizeIdx << 8) & 0x300u);
	BIGMAC->ch[chIdx].func = funcCmd;
	if (iv != NULL)
		BIGMAC->ch[chIdx].iv = (uint32_t)(uintptr_t)iv;

	if ((funcCmd & 0x80u) == 0u) {
		BIGMAC->ch[chIdx].keySlot = *(const uint32_t *)keyOrSlot;
	} else {
		uint32_t keyBytes = keySizes[keySizeIdx];
		volatile uint32_t *extKeyDst = &BIGMAC->externalKey[chIdx << 5];
		const uint32_t *keySrc;

		for (keySrc = (const uint32_t *)keyOrSlot;
		     (uint32_t)((uintptr_t)keySrc - (uintptr_t)keyOrSlot) < keyBytes;
		     keySrc++) {
			*extKeyDst++ = *keySrc;
		}
	}

	BIGMAC->ch[chIdx].trigger = 1u;
	return 0;
}
