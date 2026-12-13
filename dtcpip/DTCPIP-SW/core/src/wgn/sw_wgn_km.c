/*
 * sw_wgn_km.c: content key manager.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

/* two big-endian words of a content nonce (Nc) */
struct SwNonce {
	uint32_t low;
	uint32_t high;
};

/* 32-byte AES key followed by its 16-byte IV (J-AES output) */
struct SwWgnKeyIv {
	unsigned char key[16];
	unsigned char iv[16];
};

/* J-AES IV derivation constant (first 8 bytes used) */
static const unsigned char g_swJaesIvConst[8] = {
	0x95, 0xdc, 0x3a, 0x44, 0x90, 0x28, 0xeb, 0x3c,
};

/* J-AES per-E-EMI Kc derivation constants (6 entries of 16 bytes; first 12 bytes used) */
static const unsigned char g_swJaesKcConst[6][16] = {
	{ 0xa3, 0x80, 0x6f, 0x97, 0x16, 0x35, 0xc1, 0x79, 0x6d, 0xea, 0xed, 0x24, 0x73, 0xcb, 0x04, 0xf3 },
	{ 0x28, 0xb5, 0x22, 0xc7, 0xcd, 0xb2, 0x2d, 0x49, 0x0e, 0xf8, 0xe3, 0xd4, 0x0c, 0x14, 0x57, 0x84 },
	{ 0x7c, 0x0d, 0x87, 0xc7, 0x6c, 0x19, 0x56, 0x62, 0xf9, 0x8c, 0x14, 0xe6, 0x89, 0xad, 0xf2, 0x3f },
	{ 0xe6, 0xed, 0x3e, 0x30, 0x78, 0xff, 0x0e, 0x5b, 0x3a, 0x27, 0x3c, 0xcb, 0x60, 0xfd, 0x37, 0x6c },
	{ 0x45, 0xb1, 0x46, 0xa0, 0x61, 0x1a, 0x50, 0x1a, 0xc3, 0x2b, 0xfa, 0xd4, 0x1e, 0xcd, 0x33, 0x42 },
	{ 0xde, 0x66, 0x5a, 0xde, 0xc0, 0x15, 0x61, 0x12, 0xcf, 0x26, 0x28, 0xeb, 0x51, 0x72, 0x90, 0x50 },
};

void swKmGetKx(struct SwKeyPool *pool, void *outKx)
{
	if (pool == NULL)
		return;
	swDepMutexLockRaw(&pool->mutex);
	memcpy(outKx, pool->kx, 12);
	swDepMutexUnlockRaw(&pool->mutex);
}

/* J-AES content key Kc and IV derivation for E-EMI index 0..5 */
void swDeriveContentKeyIv(int eemiIdx, const unsigned char *kx, const unsigned char *nc,
			  unsigned char *outKeyIv)
{
	unsigned char aesKey[16];
	unsigned char input[16];
	unsigned char enc[16];
	int i;

	memcpy(aesKey, kx, 12);
	memcpy(aesKey + 12, g_swJaesKcConst[eemiIdx], 4);
	memcpy(input, g_swJaesKcConst[eemiIdx] + 4, 8);
	memcpy(input + 8, nc, 8);
	swDepAes128Ecb(input, 16, enc, 16, aesKey, 0);
	for (i = 0; i < 16; ++i)
		outKeyIv[i] = (unsigned char)(enc[i] ^ input[i]);

	struct SwWgnKeyIv *keyIv = (struct SwWgnKeyIv *)outKeyIv;

	memcpy(enc, g_swJaesIvConst, 8);
	memcpy(enc + 8, nc, 8);
	swDepAes128Ecb(enc, 16, keyIv->iv, 16, keyIv->key, 0);
	if ((g_swWgnLogMask & 0x200u) != 0)
		swMwTrace("sw: J-AES: 0x%x, 0x%x\n",
			  ((const struct SwNonce *)keyIv->key)->low,
			  ((const struct SwNonce *)keyIv->iv)->low);
}

void swKmPrepareKeys(struct SwKeyPool *pool, uint32_t count, const unsigned char *initNc)
{
	struct SwKeySlot *prev = NULL;
	int slotIdx;
	uint32_t i;

	if (count == 0) {
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: km_prepare_keys: FATAL ERROR, init_key_num must be gt 0\n");
		return;
	}
	slotIdx = pool->rear;
	for (i = 0; i < count; ++i) {
		struct SwKeySlot *slot = &pool->slot[slotIdx];
		int j;

		memset(slot, 0, sizeof(*slot));
		if (i != 0)
			swIncrementNc(prev->nc, slot->nc);
		else
			memcpy(slot->nc, initNc, 8);
		slot->flags |= 0x4000u;
		for (j = 0; j < 6; ++j) {
			swDeriveContentKeyIv(j, pool->kx, slot->nc, slot->keyIv[j]);
			slot->flags |= (1u << j);
		}
		pool->rear = (unsigned char)slotIdx;
		slotIdx = (slotIdx + 1) % 3;
		if (slotIdx == pool->front)
			break;
		prev = slot;
	}
}

struct SwKeyPool *swKmAllocPool(struct SwWgnCtx *ctx, const unsigned char *kx)
{
	struct SwKeyPool *pool = (struct SwKeyPool *)swWgnAllocTbl(ctx->swInfo, 0x31313131u,
								   sizeof(*pool));

	if (pool != NULL) {
		memset(pool, 0, sizeof(*pool));
		swDepMutexCreateRaw(&pool->mutex);
		memcpy(pool->kx, kx, 12);
		pool->lastEemi = 0xFFu;
	}
	return pool;
}

void swKmSetStreamId(struct SwKeyPool *pool, unsigned char streamId)
{
	pool->streamId = streamId;
}

void swKmFreePool(struct SwWgnCtx *ctx, struct SwKeyPool *pool)
{
	if (pool == NULL) {
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: km_free_pool: ERROR, pool is null\n");
		return;
	}
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: km_free_pool\n");
	swDepMutexDeleteRaw(&pool->mutex);
	swWgnFreeTbl(ctx->swInfo, pool, sizeof(*pool));
}

/* background scheduler tick: pre-derive next Kc/IV or next Nc slot */
void swKmSched(struct SwWgnCtx *ctx)
{
	int i;

	for (i = 0; i < SW_MAX_STREAMS; ++i) {
		struct SwKeyPool *pool;

		if (ctx->strmTbl[i].active == 0)
			continue;
		pool = ctx->strmTbl[i].keyPool;
		if (pool == NULL)
			continue;

		swDepMutexLockRaw(&pool->mutex);
		{
			struct SwKeySlot *slot = &pool->slot[pool->rear];

			if ((slot->flags & 0x4000u) != 0) {
				if ((slot->flags & 0x3Fu) == 0x3Fu) {
					unsigned char nextRear = (unsigned char)((pool->rear + 1u) % 3u);

					if (nextRear != pool->front) {
						struct SwKeySlot *nextSlot = &pool->slot[nextRear];

						pool->rear = nextRear;
						memset(nextSlot, 0, sizeof(*nextSlot));
						swIncrementNc(slot->nc, nextSlot->nc);
						nextSlot->flags |= 0x4000u;
						if ((g_swWgnLogMask & 0x200u) != 0)
							swMwTrace("sw: km_sched: Nc created, %d, f=%d, r=%d, nc=0x%x,%x\n",
								  pool->streamId, pool->front, pool->rear,
								  ((const struct SwNonce *)nextSlot->nc)->low,
								  ((const struct SwNonce *)nextSlot->nc)->high);
					}
				} else {
					int j;

					for (j = 0; j < 6 && (slot->flags & (1u << j)) != 0; ++j)
						;
					swDeriveContentKeyIv(j, pool->kx, slot->nc, slot->keyIv[j]);
					slot->flags |= (1u << j);
					if ((g_swWgnLogMask & 0x200u) != 0)
						swMwTrace("sw: km_sched: Kc created, %d, f=%d, r=%d, stat=0x%x\n",
							  pool->streamId, pool->front, pool->rear,
							  slot->flags);
				}
			}
		}
		swDepMutexUnlockRaw(&pool->mutex);
	}
}

void swKmGetCurrentNc(struct SwKeyPool *pool, unsigned char *outNc)
{
	struct SwKeySlot *slot;

	swDepMutexLockRaw(&pool->mutex);
	slot = &pool->slot[pool->front];
	if ((slot->flags & 0x4000u) == 0)
		swMwTrace("sw: km_get_current_nc: WARN, Nc does not exist yet\n");
	memcpy(outNc, slot->nc, 8);
	swDepMutexUnlockRaw(&pool->mutex);
}

void swKmGetNextNc(struct SwKeyPool *pool, unsigned char *outNc)
{
	swDepMutexLockRaw(&pool->mutex);
	if (pool->rear == pool->front) {
		struct SwKeySlot *prev = &pool->slot[pool->front];
		unsigned char nextIdx = (unsigned char)((pool->front + 1u) % 3u);
		struct SwKeySlot *nextSlot = &pool->slot[nextIdx];

		pool->front = nextIdx;
		pool->rear = nextIdx;
		memset(nextSlot, 0, sizeof(*nextSlot));
		swIncrementNc(prev->nc, nextSlot->nc);
		nextSlot->flags |= 0x4000u;
		memcpy(outNc, nextSlot->nc, 8);
	} else {
		struct SwKeySlot *slot;

		pool->front = (unsigned char)((pool->front + 1u) % 3u);
		slot = &pool->slot[pool->front];
		if ((slot->flags & 0x4000u) == 0 && (g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: km_get_next_nc: FATAL ERROR, no Nc exists\n");
		memcpy(outNc, slot->nc, 8);
	}
	swDepMutexUnlockRaw(&pool->mutex);
}

void swKmGetCurrentKey(struct SwKeyPool *pool, unsigned char eemi,
		       void **outNc, void **outKey, void **outIv)
{
	int keyIdx = swEemiToKeyIdx(eemi);
	struct SwKeySlot *slot;

	if (keyIdx < 0) {
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: km_get_current_nc_key2: ERROR unknown E-EMI=0x%x\n", eemi);
		return;
	}

	swDepMutexLockRaw(&pool->mutex);
	slot = &pool->slot[pool->front];
	if ((slot->flags & 0x4000u) == 0 && (g_swWgnLogMask & 1u) != 0)
		swMwTrace("sw: km_get_current_nc_key: FATAL ERROR, no Nc exists\n");
	if ((slot->flags & (1u << keyIdx)) == 0) {
		swDeriveContentKeyIv(keyIdx, pool->kx, slot->nc, slot->keyIv[keyIdx]);
		slot->flags |= (1u << keyIdx);
		if ((g_swWgnLogMask & 0x200u) != 0)
			swMwTrace("sw: km_get_current: key created, %d, f=%d, r=%d, E-EMI=%d, stat=0x%x\n",
				  pool->streamId, pool->front, pool->rear,
				  pool->lastEemi, slot->flags);
	}
	*outKey = slot->keyIv[keyIdx];
	*outIv = slot->keyIv[keyIdx] + 16;
	*outNc = slot->nc;
	swDepMutexUnlockRaw(&pool->mutex);
}

void swKmGetNextKey(struct SwKeyPool *pool, unsigned char eemi,
		    void **outNc, void **outKey, void **outIv)
{
	int keyIdx = swEemiToKeyIdx(eemi);
	struct SwKeySlot *slot;

	if (keyIdx < 0) {
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: km_get_next_nc_key: FATAL ERROR, unknown E-EMI=0x%x\n", eemi);
		return;
	}

	swDepMutexLockRaw(&pool->mutex);
	if (pool->rear != pool->front) {
		unsigned char nextIdx = (unsigned char)((pool->front + 1u) % 3u);

		pool->front = nextIdx;
		slot = &pool->slot[nextIdx];
		if ((slot->flags & 0x4000u) == 0 && (g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: km_get_next_nc_key2: FATAL ERROR, no Nc exists\n");
		if ((slot->flags & (1u << keyIdx)) != 0) {
			*outKey = slot->keyIv[keyIdx];
			*outIv = slot->keyIv[keyIdx] + 16;
			*outNc = slot->nc;
			if ((g_swWgnLogMask & 0x200u) != 0)
				swMwTrace("sw: km_get_next: key stock ok, %d, f=%d, r=%d, E-EMI=%d, stat=0x%x\n",
					  pool->streamId, pool->front, pool->rear,
					  eemi, slot->flags);
			swDepMutexUnlockRaw(&pool->mutex);
			return;
		}
	} else {
		struct SwKeySlot *prev = &pool->slot[pool->front];
		unsigned char nextIdx = (unsigned char)((pool->front + 1u) % 3u);

		slot = &pool->slot[nextIdx];
		memset(slot, 0, sizeof(*slot));
		swIncrementNc(prev->nc, slot->nc);
		slot->flags |= 0x4000u;
		pool->rear = nextIdx;
		pool->front = nextIdx;
	}

	swDeriveContentKeyIv(keyIdx, pool->kx, slot->nc, slot->keyIv[keyIdx]);
	slot->flags |= (1u << keyIdx);
	*outKey = slot->keyIv[keyIdx];
	*outIv = slot->keyIv[keyIdx] + 16;
	*outNc = slot->nc;
	if ((g_swWgnLogMask & 0x200u) != 0)
		swMwTrace("sw: km_get_next: key created, %d, f=%d, r=%d, E-EMI=%d, stat=0x%x\n",
			  pool->streamId, pool->front, pool->rear, eemi, slot->flags);
	swDepMutexUnlockRaw(&pool->mutex);
}

int swKmGetThisKey(struct SwKeyPool *pool, unsigned char eemi, const unsigned char *nc,
		   void **outKey, void **outIv)
{
	int keyIdx;
	struct SwKeySlot *slot;
	uint32_t hasNc;
	int status;

	if (eemi == 0) {
		keyIdx = -1;
	} else {
		keyIdx = swEemiToKeyIdx(eemi);
		if (keyIdx < 0)
			return -1;
	}

	swDepMutexLockRaw(&pool->mutex);
	slot = &pool->slot[pool->front];
	hasNc = slot->flags & 0x4000u;
	if (hasNc != 0 && memcmp(slot->nc, nc, 8) == 0) {
		if (eemi == 0) {
			swDepMutexUnlockRaw(&pool->mutex);
			return 0;
		}
		if (pool->lastEemi == eemi)
			status = 0;
		else if (pool->lastEemi == 0xFFu)
			status = 4;
		else
			status = 1;
		pool->lastEemi = eemi;
		if ((slot->flags & (1u << keyIdx)) == 0) {
			swDeriveContentKeyIv(keyIdx, pool->kx, nc, slot->keyIv[keyIdx]);
			slot->flags |= (1u << keyIdx);
		}
		*outKey = slot->keyIv[keyIdx];
		*outIv = slot->keyIv[keyIdx] + 16;
		swDepMutexUnlockRaw(&pool->mutex);
		return status;
	}

	status = 2;
	if (pool->lastEemi == 0xFFu) {
		if (eemi != 0) {
			pool->lastEemi = eemi;
			status = 4;
		}
	} else {
		pool->lastEemi = eemi;
	}

	if (hasNc != 0) {
		if (pool->rear == pool->front) {
			unsigned char expectedNc[8];

			swIncrementNc(slot->nc, expectedNc);
			if (memcmp(expectedNc, nc, 8) != 0) {
				status = 3;
				swMwTrace("sw: km_get_this: WARN, Nc gap occurred\n");
				if ((g_swWgnLogMask & 4u) != 0)
					swWgnDumpHex(" detected nc ", nc, 8u);
				if ((g_swWgnLogMask & 4u) != 0)
					swWgnDumpHex(" expected nc ", expectedNc, 8u);
			}
		} else {
			unsigned char nextIdx = (unsigned char)((pool->front + 1u) % 3u);
			struct SwKeySlot *nextSlot = &pool->slot[nextIdx];

			pool->front = nextIdx;
			if (memcmp(nextSlot->nc, nc, 8) == 0) {
				if (eemi != 0) {
					if ((nextSlot->flags & (1u << keyIdx)) != 0) {
						*outKey = nextSlot->keyIv[keyIdx];
						*outIv = nextSlot->keyIv[keyIdx] + 16;
						if ((g_swWgnLogMask & 0x200u) != 0)
							swMwTrace("sw: km_get_this: key stock ok, %d, f=%d, r=%d, E-EMI=%d, stat=0x%x\n",
								  pool->streamId, pool->front, pool->rear,
								  eemi, nextSlot->flags);
					} else {
						swDeriveContentKeyIv(keyIdx, pool->kx, nc,
								     nextSlot->keyIv[keyIdx]);
						nextSlot->flags |= (1u << keyIdx);
						*outKey = nextSlot->keyIv[keyIdx];
						*outIv = nextSlot->keyIv[keyIdx] + 16;
						if ((g_swWgnLogMask & 0x200u) != 0)
							swMwTrace("sw: km_get_this: key created, %d, f=%d, r=%d, E-EMI=%d, stat=0x%x\n",
								  pool->streamId, pool->front, pool->rear,
								  pool->lastEemi, nextSlot->flags);
					}
				}
				swDepMutexUnlockRaw(&pool->mutex);
				return status;
			}
			status = 3;
			swMwTrace("sw: km_get_this: WARN, Nc gap occurr\n");
			if ((g_swWgnLogMask & 4u) != 0)
				swWgnDumpHex(" detected nc ", nc, 8u);
			if ((g_swWgnLogMask & 4u) != 0)
				swWgnDumpHex(" expected nc ", nextSlot->nc, 8u);
		}
	} else {
		status = 5;
	}

	pool->rear = 0;
	pool->front = 0;
	slot = &pool->slot[0];
	memcpy(slot->nc, nc, 8);
	slot->flags = 0x4000u;
	if (eemi != 0) {
		swDeriveContentKeyIv(keyIdx, pool->kx, nc, slot->keyIv[keyIdx]);
		slot->flags |= (1u << keyIdx);
		*outKey = slot->keyIv[keyIdx];
		*outIv = slot->keyIv[keyIdx] + 16;
		if ((g_swWgnLogMask & 0x200u) != 0)
			swMwTrace("sw: km_get_this: key created2, %d, f=%d, r=%d, E-EMI=%d, stat=0x%x\n",
				  pool->streamId, pool->front, pool->rear,
				  pool->lastEemi, slot->flags);
	}
	swDepMutexUnlockRaw(&pool->mutex);
	return status;
}

void swKmResetKx(struct SwKeyPool *pool, const unsigned char *newKx)
{
	if (pool == NULL)
		return;
	swDepMutexLockRaw(&pool->mutex);
	if (newKx != NULL)
		memcpy(pool->kx, newKx, 12);
	else
		memset(pool->kx, 0, 12);
	pool->rear = pool->front;
	pool->slot[pool->front].flags = 0x4000u;
	swDepMutexUnlockRaw(&pool->mutex);
}

