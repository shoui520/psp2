/*
 * sw_wgn_sg.c: DMA mapping, zeroed DMA memory, user page pinning, PCP headers.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

/* DMA virtual-address scatter-gather mapping (identity mapping in user mode) */
int swDmaMapSg(struct SwScatterEntry *sgList, int count, int dir)
{
	int i;

	(void)dir;
	for (i = 0; i < count; ++i) {
		sgList[i].dmaAddr = sgList[i].page + sgList[i].offset;
		sgList[i].dmaLen = sgList[i].length;
	}
	return count;
}

void swDmaUnmapSg(struct SwScatterEntry *sgList, int count, int dir)
{
	(void)sgList;
	(void)count;
	(void)dir;
}

void *swDmaAllocZero(struct SwWgnInfo *info, size_t size)
{
	void *ptr = malloc(size);

	if (ptr != NULL) {
		memset(ptr, 0, size);
		swMutexCounterAdd(info, (int)size);
	}
	return ptr;
}

void swDmaFreeZero(struct SwWgnInfo *info, void *ptr, int size)
{
	swMutexCounterSub(info, size);
	free(ptr);
}

static int swFillChunkTable(uintptr_t baseAddr, int numChunks, uintptr_t *outPages)
{
	int i;

	for (i = 0; i < numChunks; ++i) {
		if (outPages != NULL)
			outPages[i] = baseAddr;
		baseAddr += SW_PAGE_CHUNK_SIZE;
	}
	return i;
}

int swDmaPinUserPages(struct SwWgnInfo *info, struct SwDmaPageMap *map,
		      const uint32_t *iov, int dir)
{
	int got;

	map->firstOffset = 0;
	map->totalLen = iov[1];
	map->direction = dir;
	map->numPages = (int)(((map->totalLen + (SW_PAGE_CHUNK_SIZE - 1u)) &
			       ~(SW_PAGE_CHUNK_SIZE - 1u)) >> 18);
	map->pages = (uintptr_t *)swAllocMem(info, (size_t)(4 * map->numPages), 0);
	if (map->pages == NULL) {
		swMwTrace("sw: alloc maplist fail\n");
		return 7;
	}
	got = swFillChunkTable(iov[0], map->numPages, map->pages);
	if (got == map->numPages)
		return 0;
	swMwTrace("sw: can't get user pages\n");
	swFreeMem(info, map->pages, 4 * map->numPages);
	return (got < 0) ? got : 11;
}

void swDmaUnpinUserPages(struct SwWgnInfo *info, struct SwDmaPageMap *map)
{
	swFreeMem(info, map->pages, 4 * map->numPages);
	map->pages = NULL;
}

/* parse incoming 14-byte DTCP PCP headers from TX buffer for sink decryption */
static size_t swPcpConsumeHeader(struct SwInfo *swInfo, unsigned char streamId,
				 const unsigned char *src, size_t len)
{
	struct SwPcpParser *pcp = &swInfo->stream[streamId].pcp;
	size_t remain = len;

	while (remain != 0) {
		uint32_t need = 14u - pcp->hdrPos;

		if (remain < need) {
			memcpy(pcp->hdr + pcp->hdrPos, src, remain);
			pcp->hdrPos += (uint32_t)remain;
			remain = 0;
		} else {
			uint32_t contentLen;

			memcpy(pcp->hdr + pcp->hdrPos, src, need);
			src += need;
			remain -= need;
			pcp->curOffset += need;
			pcp->hdrPos = 0;
			contentLen = readBe32(pcp->hdr + 10);
			pcp->payloadRemain = (contentLen + 15u) & ~15u;
			swSnkPcpDetect(swInfo->wgnCtx, streamId, pcp->hdr, contentLen);
			if (pcp->payloadRemain != 0) {
				pcp->inPayload = 1;
				return remain;
			}
		}
	}
	return remain;
}

int swPcpProcessTxSgl(struct SwInfo *swInfo, unsigned char streamId,
		      const struct SwDmaSgl *sgl, uint32_t len, uint32_t flags)
{
	struct SwDepStreamCtx *st = &swInfo->stream[streamId];
	struct SwPcpParser *pcp = &st->pcp;
	size_t avail = len - pcp->curOffset;
	size_t chunk;
	size_t leftover;

	if (pcp->inPayload == 0) {
		if (st->txP != st->txR)
			return -1;
		avail = swPcpConsumeHeader(swInfo, streamId,
					   (const unsigned char *)sgl->vaddr + pcp->curOffset,
					   avail);
		if (avail == 0) {
			pcp->curOffset = 0;
			swNotifyTxRp(swInfo, streamId, 1);
			if ((flags & 0x20000000u) != 0)
				st->txLast = 1;
			return 0;
		}
	}

	chunk = (pcp->payloadRemain <= avail) ? pcp->payloadRemain : avail;
	leftover = avail - chunk;
	if (leftover == 0)
		flags |= 0x200000u;
	swTxQueuePush(st, (uintptr_t)sgl->vaddr + pcp->curOffset, (uint32_t)chunk, flags);
	pcp->payloadRemain -= (uint32_t)chunk;
	if (pcp->payloadRemain == 0)
		pcp->inPayload = 0;
	if (leftover != 0) {
		pcp->curOffset += (uint32_t)chunk;
		return -1;
	}
	pcp->curOffset = 0;
	return 0;
}

