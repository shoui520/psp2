/*
 * sw_wgn_strm_stat.c: stream status, EEMI, key change and Nc.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

void swSetStreamStatus(struct SwInfo *swInfo, unsigned char streamId, uint32_t bits)
{
	struct SwDepStreamCtx *st = &swInfo->stream[streamId];

	swDepMutexLockRaw(&st->statMutex);
	st->statusBits |= bits;
	swDepMutexUnlockRaw(&st->statMutex);
}

void swSetStreamEemi(struct SwInfo *swInfo, unsigned char streamId, unsigned char eemi)
{
	swDepCoreSetCci(swInfo->depCore, streamId, eemi);
}

/* notify dep core of a PCP key/IV change */
void swSendKeyChange(struct SwInfo *swInfo, int streamId, uint32_t contentLen,
		     const void *key, const void *iv, const void *pcpHdr)
{
	struct {
		int hasKey;
		unsigned char key[16];
		unsigned char iv[16];
		uint32_t contentLen;
	} keyParam;

	keyParam.contentLen = contentLen;
	if (key != NULL) {
		keyParam.hasKey = 1;
		memcpy(keyParam.key, key, 16);
		memcpy(keyParam.iv, iv, 16);
	} else {
		keyParam.hasKey = 0;
	}
	if ((g_swWgnLogMask & 0x40u) != 0)
		swMwTrace("sw: key_chg: %d CA=%02x CL=%x\n", (unsigned char)streamId,
			  keyParam.hasKey, keyParam.contentLen);
	swDepCorePushHdr(swInfo->depCore, (unsigned char)streamId, &keyParam, pcpHdr);
}

/* increment 64-bit big-endian Nc by 1 */
void swIncrementNc(const unsigned char *inNc, unsigned char *outNc)
{
	int i;

	for (i = 8; i > 0 && inNc[i - 1] == 0xFFu; --i)
		;
	if (i > 0) {
		memcpy(outNc, inNc, (size_t)i);
		++outNc[i - 1];
	}
	if (8 - i > 0)
		memset(outNc + i, 0, (size_t)(8 - i));
}

/* stream trace hook, empty in release builds (no caller in this module) */
void swStreamTraceNoop(void *stream)
{
	(void)stream;
}
