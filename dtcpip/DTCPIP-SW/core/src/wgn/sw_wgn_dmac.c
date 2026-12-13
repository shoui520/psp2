/*
 * sw_wgn_dmac.c: transmit queue and DMA port setup/teardown.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

/* WSGL entry counters the port setups hand to swPrepareDmaPortBufs, one per transfer format */
static int swCountWsglPcpSmall(struct SwDmaPort *port);
static int swCountWsglLinear(struct SwDmaPort *port);
static int swCountWsglPcpLarge(struct SwDmaPort *port);
static int swCountWsglFramed(struct SwDmaPort *port);

void swTxQueuePush(struct SwDepStreamCtx *st, uintptr_t addr, uint32_t len, uint32_t flags)
{
	int idx = st->txW;
	struct SwTxItem *item = &st->txItems[idx];

	st->txW = (unsigned char)(idx + 1);
	item->addr = addr;
	item->length = len;
	item->flags = flags;
	if ((flags & 0x20000000u) != 0 && (flags & 0x00200000u) != 0)
		st->txLast = 1;
}

void swTxQueueFlush(struct SwInfo *swInfo, unsigned char streamId)
{
	struct SwDepStreamCtx *st = &swInfo->stream[streamId];
	unsigned int w = (unsigned int)st->txW;
	unsigned int p = (unsigned int)st->txP;

	if (p > w) {
		unsigned int sent;

		st->txP = 0;
		sent = swDepCorePushInput(swInfo->depCore, streamId, &st->txItems[p], 256u - p);
		if (256u - p > sent)
			st->txP = (int)(p + sent);
		p = (unsigned int)st->txP;
	}
	if (p < w) {
		unsigned int sent;

		st->txP = (int)w;
		sent = swDepCorePushInput(swInfo->depCore, streamId, &st->txItems[p], w - p);
		if (w - p > sent)
			st->txP = (int)(p + sent);
	}
	if (st->txLast != 0 && st->txP == st->txW)
		swSetLastWrap(swInfo, streamId);
	if ((g_swWgnLogMask & 0x80u) != 0)
		swMwTrace("sw: flush: r=%d:p=%d:w=%d\n", st->txR, st->txP, st->txW);
}

void swNotifyTxRp(struct SwInfo *swInfo, unsigned char streamId, int count)
{
	struct SwDepStreamCtx *st = &swInfo->stream[streamId];
	int rp = st->txRp;
	int needNotify = 0;

	if ((g_swWgnLogMask & 0x80u) != 0) {
		swMwTrace("sw: notify_txrp: %d cnt=%d rp=%d %p\n",
			  streamId, count, st->txRp, st->txPort->wsgl);
	}
	while (count > 0) {
		struct SwDmaSgl *sgl = &st->txPort->wsgl[rp];
		uint32_t flags = sgl->flags;

		sgl->flags = flags & 0x7FFFFFFFu;
		if ((flags & 0x30000000u) != 0)
			needNotify = 1;
		if (++rp == st->txPort->nWsgl)
			rp = 0;
		count--;
	}
	st->txRp = rp;
	if ((g_swWgnLogMask & 0x80u) != 0)
		swMwTrace("sw: notify_txrp:%d\n", rp);
	if (needNotify != 0)
		swTxCompCallback(swInfo->wgnInfo, streamId);
}

void swTxCompEvent(struct SwInfo *swInfo, unsigned char streamId, int count)
{
	struct SwDepStreamCtx *st = &swInfo->stream[streamId];
	int r;
	int completed = 0;

	swDepMutexLockRaw(&st->txMutex);
	if ((g_swWgnLogMask & 0x80u) != 0)
		swMwTrace("sw: sw_tx_comp#%d txrp=%d txpp=%d\n", streamId, st->txR, st->txP);
	r = st->txR;
	while (r != st->txP && count != 0) {
		if ((st->txItems[r].flags & 0x00200000u) != 0)
			completed++;
		r = (unsigned char)(r + 1);
		count--;
	}
	st->txR = r;
	if (completed > 0)
		swNotifyTxRp(swInfo, streamId, completed);
	swDepMutexUnlockRaw(&st->txMutex);
}

void swTxAvailEvent(struct SwInfo *swInfo, unsigned char streamId)
{
	struct SwDepStreamCtx *st = &swInfo->stream[streamId];

	if ((g_swWgnLogMask & 0x80u) != 0)
		swMwTrace("sw: sw_tx_avail\n");
	swDepMutexLockRaw(&st->txMutex);
	if (st->setLast != 0) {
		if (st->txP != st->txW && (g_swWgnLogMask & 2u) != 0)
			swMwTrace("sw: sw_tx_comp: warn TXLIST not empty\n");
		if (st->txEmpty == 0 && (g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: sw_tx_comp: sglist not empty\n");
	} else {
		if (st->txP != st->txW)
			swTxQueueFlush(swInfo, streamId);
		if (st->txEmpty == 0 && (unsigned char)(st->txW + 1) != (unsigned char)st->txR)
			swDispatchTxWsgl(swInfo, streamId);
	}
	swDepMutexUnlockRaw(&st->txMutex);
}

int swTxErrEvent(struct SwInfo *swInfo, unsigned char streamId)
{
	return swTxErrCallback(swInfo->wgnInfo, streamId);
}

void swResetDmaPort(struct SwWgnInfo *info, struct SwDmaPort *port)
{
	while (port->doneHead != NULL) {
		struct SwDmaDoneInfo *node = port->doneHead;

		port->doneHead = node->next;
		swRecycleDoneInfo(port, node);
	}
	swFreeDonePool(info, port);
	if ((port->stateFlags & 0x200u) != 0) {
		swDepMutexDeleteRaw(&port->dmaMutex);
		swDepMutexDeleteRaw(&port->opMutex);
		swDepEventFini(&port->event);
	}
	memset(port, 0, sizeof(*port));
	port->stateFlags = 1u;
}

static void swFreeSgList(struct SwWgnInfo *info, struct SwDmaMapInfo *map, int dir)
{
	swDmaUnmapSg(map->sgList, map->sgCount, dir);
	swFreeMem(info, map->sgList, (int)(sizeof(struct SwScatterEntry) * (size_t)map->pageMap.numPages));
	map->sgList = NULL;
}

static void swTeardownDmaPortBufs(struct SwWgnInfo *info, struct SwDmaPort *port)
{
	swDmaFreeZero(info, port->wsgl, (int)(sizeof(struct SwDmaSgl) * (size_t)port->nWsgl));
	port->wsgl = NULL;
	swFreeSgList(info, &port->map, port->direction);
	swDmaUnpinUserPages(info, &port->map.pageMap);
}

void swUnmapDmaPort(struct SwWgnInfo *info, struct SwDmaPort *port)
{
	port->stateFlags |= 0x200u;
	swTeardownDmaPortBufs(info, port);
}

static int swBuildSgList(struct SwWgnInfo *info, struct SwDmaMapInfo *map, int dir)
{
	struct SwDmaPageMap *pm = &map->pageMap;
	struct SwScatterEntry *sg;
	uint32_t firstAvail;
	uint32_t remain;
	int sgIdx;
	int pageIdx;

	sg = (struct SwScatterEntry *)swAllocMem(info, sizeof(struct SwScatterEntry) * (size_t)pm->numPages, 0);
	map->sgList = sg;
	if (sg == NULL) {
		swMwTrace("sw: alloc scatter/gather list fail\n");
		return 7;
	}

	firstAvail = SW_PAGE_CHUNK_SIZE - pm->firstOffset;
	remain = pm->totalLen;
	sg[0].page = pm->pages[0];
	sg[0].offset = pm->firstOffset;
	if (firstAvail >= remain) {
		sg[0].length = remain;
		sgIdx = 1;
	} else {
		sg[0].length = firstAvail;
		remain -= firstAvail;
		sgIdx = 1;
		for (pageIdx = 1; pageIdx < pm->numPages; pageIdx++) {
			uint32_t chunk;

			if (remain == 0) {
				swMwTrace("sw: wagner%d: buffer size and pages missmatch\n", info->devIndex);
				swFreeMem(info, sg, (int)(sizeof(struct SwScatterEntry) * (size_t)pm->numPages));
				map->sgList = NULL;
				return 12;
			}
			chunk = (remain <= SW_PAGE_CHUNK_SIZE) ? remain : SW_PAGE_CHUNK_SIZE;
			sg[sgIdx].page = pm->pages[pageIdx];
			sg[sgIdx].offset = 0;
			sg[sgIdx].length = chunk;
			remain -= chunk;
			sgIdx++;
		}
	}

	map->sgCount = sgIdx;
	map->mappedCount = swDmaMapSg(sg, sgIdx, dir);
	return 0;
}

static int swPrepareDmaPortBufs(struct SwWgnInfo *info, struct SwFilePrivate *priv,
				struct SwDmaPort *port, const uint32_t *iov,
				int (*countFn)(struct SwDmaPort *))
{
	int ret;
	int nWsgl;
	struct SwDmaDoneInfo *done;
	struct SwDmaSgl *wsgl;

	(void)priv;
	port->map.bufSize = iov[1];
	if (iov[0] == 0)
		return 11;

	ret = swDmaPinUserPages(info, &port->map.pageMap, iov, port->direction);
	if (ret != 0)
		return ret;
	ret = swBuildSgList(info, &port->map, port->direction);
	if (ret != 0) {
		swDmaUnpinUserPages(info, &port->map.pageMap);
		return ret;
	}

	nWsgl = countFn(port);
	port->nWsgl = nWsgl;
	if (nWsgl == 0) {
		swMwTrace("sw: no buffer space\n");
		swFreeSgList(info, &port->map, port->direction);
		swDmaUnpinUserPages(info, &port->map.pageMap);
		return 7;
	}

	done = swAllocDoneInfo(info, port, 0);
	port->doneTail = done;
	port->doneHead = done;
	if (done == NULL) {
		swMwTrace("sw: alloc done info fail\n");
		swFreeSgList(info, &port->map, port->direction);
		swDmaUnpinUserPages(info, &port->map.pageMap);
		return 7;
	}

	wsgl = (struct SwDmaSgl *)swDmaAllocZero(info, sizeof(struct SwDmaSgl) * (size_t)nWsgl);
	port->wsgl = wsgl;
	if (wsgl != NULL)
		return 0;

	swMwTrace("sw: alloc position(size: %d) fail\n", (int)(sizeof(struct SwDmaSgl) * (size_t)nWsgl));
	swRecycleDoneInfo(port, port->doneHead);
	port->doneTail = NULL;
	port->doneHead = NULL;
	swFreeSgList(info, &port->map, port->direction);
	swDmaUnpinUserPages(info, &port->map.pageMap);
	return 7;
}

static void swCleanupDmaPortSetup(struct SwWgnInfo *info, struct SwDmaPort *port)
{
	swTeardownDmaPortBufs(info, port);
	while (port->doneHead != NULL) {
		struct SwDmaDoneInfo *node = port->doneHead;

		port->doneHead = node->next;
		swRecycleDoneInfo(port, node);
	}
	port->doneTail = NULL;
	port->doneHead = NULL;
}

static int swBuildFramedWsgl(struct SwWgnInfo *info, struct SwFilePrivate *priv,
			     struct SwDmaPort *port, const uint32_t *iov)
{
	int ret;
	struct SwScatterEntry *sg;
	struct SwDmaSgl *sgl;
	int sgRemain;
	int inPayload = 0;
	uint32_t hdrRemain;
	uint32_t payRemain;
	uint32_t unitAccum = 0;
	uint32_t bufOff = 0;
	int syncUnits = 0;
	uint32_t pageOff;
	int pageIdx = 0;

	ret = swPrepareDmaPortBufs(info, priv, port, iov, swCountWsglFramed);
	if (ret != 0)
		return ret;

	sg = port->map.sgList;
	if (port->direction == 1) {
		struct SwDmaDoneInfo *lastDone = swAllocDoneInfo(info, port, 0);

		port->doneTail = lastDone;
		port->doneHead->next = lastDone;
		if (lastDone == NULL) {
			swMwTrace("sw: alloc last done info fail\n");
			swCleanupDmaPortSetup(info, port);
			return 7;
		}
		if ((sg->dmaAddr & 3u) != 0) {
			swMwTrace("sw: start address(%08x) of TX?DMAC is not a word alignment\n",
				  (uint32_t)sg->dmaAddr);
			swCleanupDmaPortSetup(info, port);
			return 8;
		}
	}

	sgl = port->wsgl;
	sgRemain = port->map.mappedCount;
	hdrRemain = port->unitHdrLen;
	payRemain = port->unitLen - hdrRemain;
	pageOff = port->map.pageMap.firstOffset;

	while (sgRemain != 0 && sg->dmaLen != 0) {
		uintptr_t dmaAddr = sg->dmaAddr;
		uint32_t avail = sg->dmaLen;

		while (avail != 0) {
			if (inPayload != 0) {
				if (avail < payRemain) {
					sgl->xferLen = avail;
					sgl->flags = (port->direction == 0) ? 0x80000000u : 0x00100000u;
					sgl->offset = bufOff;
					sgl->length = avail;
					sgl->vaddr = (void *)(port->map.pageMap.pages[pageIdx] + pageOff);
					sgl->paddr = dmaAddr;
					sgl++;
					bufOff += avail;
					payRemain -= avail;
					pageOff += avail;
					while (pageOff >= SW_PAGE_CHUNK_SIZE) {
						pageOff -= SW_PAGE_CHUNK_SIZE;
						pageIdx++;
					}
					break;
				}
				sgl->xferLen = payRemain;
				unitAccum += port->unitLen;
				if (unitAccum < port->syncLen) {
					sgl->flags = (port->direction == 0) ? 0x80000000u : 0x00100000u;
				} else {
					sgl->flags = (port->direction == 0) ? 0x90000000u : 0x10100000u;
					unitAccum = 0;
				}
				sgl->offset = bufOff;
				sgl->length = payRemain;
				sgl->vaddr = (void *)(port->map.pageMap.pages[pageIdx] + pageOff);
				sgl->paddr = dmaAddr;
				sgl++;
				syncUnits++;
				bufOff += payRemain;
				dmaAddr += payRemain;
				avail -= payRemain;
				pageOff += payRemain;
				while (pageOff >= SW_PAGE_CHUNK_SIZE) {
					pageOff -= SW_PAGE_CHUNK_SIZE;
					pageIdx++;
				}
				payRemain = port->unitLen - port->unitHdrLen;
				inPayload = 0;
			} else {
				if (avail < hdrRemain) {
					bufOff += avail;
					hdrRemain -= avail;
					pageOff += avail;
					while (pageOff >= SW_PAGE_CHUNK_SIZE) {
						pageOff -= SW_PAGE_CHUNK_SIZE;
						pageIdx++;
					}
					break;
				}
				dmaAddr += hdrRemain;
				avail -= hdrRemain;
				bufOff += hdrRemain;
				hdrRemain = port->unitHdrLen;
				inPayload = 1;
				pageOff += hdrRemain;
				while (pageOff >= SW_PAGE_CHUNK_SIZE) {
					pageOff -= SW_PAGE_CHUNK_SIZE;
					pageIdx++;
				}
			}
		}
		sgRemain--;
		sg++;
	}

	sgl[-1].flags = (port->direction == 0) ? 0x90000000u : 0x10100000u;
	port->curPos = 0;
	port->endPos = port->nWsgl - 1;
	if (syncUnits >= 2)
		return 0;
	swMwTrace("sw: can't make sure of more than 2 buffers of sync len\n");
	swCleanupDmaPortSetup(info, port);
	return 11;
}

static int swBuildLinearWsgl(struct SwWgnInfo *info, struct SwFilePrivate *priv,
			     struct SwDmaPort *port, const uint32_t *iov)
{
	int ret;
	struct SwScatterEntry *sg;
	struct SwDmaSgl *sgl;
	int sgRemain;
	uintptr_t dmaAddr;
	uint32_t avail;
	uint32_t bufOff = 0;
	uint32_t pageOff;
	int pageIdx = 0;
	uint32_t need;
	int syncUnits = 0;

	ret = swPrepareDmaPortBufs(info, priv, port, iov, swCountWsglLinear);
	if (ret != 0)
		return ret;

	sg = port->map.sgList;
	sgRemain = port->map.mappedCount;
	dmaAddr = sg->dmaAddr;
	avail = sg->dmaLen;
	pageOff = port->map.pageMap.firstOffset;

	if (port->direction == 1) {
		struct SwDmaDoneInfo *lastDone = swAllocDoneInfo(info, port, 0);

		port->doneTail = lastDone;
		port->doneHead->next = lastDone;
		if (lastDone == NULL) {
			swMwTrace("sw: alloc last done info fail\n");
			swCleanupDmaPortSetup(info, port);
			return 7;
		}
		if ((dmaAddr & 3u) != 0) {
			uint32_t skip = 4u - (uint32_t)(dmaAddr & 3u);

			swMwTrace("sw: start address(%08x) of TX?DMAC is not a word alignment\n",
				  (uint32_t)dmaAddr);
			bufOff = skip;
			if (skip < avail) {
				dmaAddr += skip;
				avail -= skip;
				pageOff += skip;
			} else {
				sg++;
				sgRemain--;
				pageIdx = 1;
				pageOff = 0;
				dmaAddr = sg->dmaAddr;
				avail = sg->dmaLen;
			}
		}
	}

	sgl = port->wsgl;
	need = port->syncLen;
	while (sgRemain > 0 && sg->dmaLen != 0) {
		if (avail != 0) {
			while (avail >= need) {
				sgl->xferLen = need;
				sgl->flags = (port->direction == 0) ? 0x90000000u : 0x10100000u;
				sgl->offset = bufOff;
				sgl->length = need;
				sgl->vaddr = (void *)(port->map.pageMap.pages[pageIdx] + pageOff);
				sgl->paddr = dmaAddr;
				sgl++;
				syncUnits++;
				bufOff += need;
				dmaAddr += need;
				avail -= need;
				pageOff += need;
				while (pageOff >= SW_PAGE_CHUNK_SIZE) {
					pageOff -= SW_PAGE_CHUNK_SIZE;
					pageIdx++;
				}
				need = port->syncLen;
			}
			if (avail != 0) {
				sgl->xferLen = avail;
				sgl->flags = (port->direction == 0) ? 0x80000000u : 0x00100000u;
				sgl->offset = bufOff;
				sgl->length = avail;
				sgl->vaddr = (void *)(port->map.pageMap.pages[pageIdx] + pageOff);
				sgl->paddr = dmaAddr;
				sgl++;
				bufOff += avail;
				need -= avail;
				pageOff += avail;
				while (pageOff >= SW_PAGE_CHUNK_SIZE) {
					pageOff -= SW_PAGE_CHUNK_SIZE;
					pageIdx++;
				}
			}
		}
		if (--sgRemain > 0) {
			sg++;
			dmaAddr = sg->dmaAddr;
			avail = sg->dmaLen;
		}
	}

	sgl[-1].flags = (port->direction == 0) ? 0x90000000u : 0x10100000u;
	port->curPos = 0;
	port->endPos = port->nWsgl - 1;
	if (syncUnits >= 2)
		return 0;
	swMwTrace("sw: can't make sure of more than 2 buffers of sync len\n");
	swCleanupDmaPortSetup(info, port);
	return 11;
}

static int swSetupTxDmac(struct SwWgnInfo *info, struct SwFilePrivate *priv,
			 int streamId, int portIdx, const uint32_t *iov)
{
	struct SwStreamState *strm = &info->stream[streamId];
	struct SwDmaPort *port = &strm->port[portIdx];
	uint32_t firstOff;
	uintptr_t startAddr;
	int ret;

	if (iov[1] == 0 || port->syncLen == 0) {
		swMwTrace("sw: setup txdmac error, iov_base: %p, iov_len: %d, sync_len: %d\n",
			  (void *)(uintptr_t)iov[0], (int)iov[1], (int)port->syncLen);
		return 11;
	}
	if ((port->syncLen & 3u) != 0) {
		swMwTrace("sw: sync_len(%d) of TX?DMAC is not a multiple of word\n", (int)port->syncLen);
		return 11;
	}
	if ((port->stateFlags & 2u) != 0) {
		swMwTrace("sw: wagner%d: setup txdmac error, already use DMAC %d\n", info->devIndex, streamId);
		return 12;
	}

	if (port->unitLen != 0 && port->unitHdrLen != 0)
		ret = swBuildFramedWsgl(info, priv, port, iov);
	else
		ret = swBuildLinearWsgl(info, priv, port, iov);
	if (ret != 0)
		return ret;

	strm->txDmapNo = portIdx | 0x80;
	port->lastSyncPos = port->endPos;
	port->stateFlags = (port->stateFlags & ~1u) | 2u;
	port->userBase = (void *)(uintptr_t)iov[0];

	if (port->unitLen != 0 && port->unitHdrLen != 0)
		firstOff = port->wsgl[0].offset - port->unitHdrLen;
	else
		firstOff = port->wsgl[0].offset;
	startAddr = (uintptr_t)iov[0] + firstOff;
	port->doneTail->addr = startAddr;
	port->doneHead->addr = startAddr;
	port->doneHead->length = iov[1] - firstOff;
	port->doneHead->pos = port->endPos;
	port->doneTail->length = 0;

	swDepEventInit(&port->event);
	swDepMutexCreateRaw(&port->opMutex);
	swDepMutexCreateRaw(&port->dmaMutex);
	return 0;
}

static int swBuildPcpSmallWsgl(struct SwWgnInfo *info, struct SwFilePrivate *priv,
			       struct SwDmaPort *port, const uint32_t *iov)
{
	int ret;
	struct SwScatterEntry *sg;
	struct SwDmaSgl *sgl;
	int sgRemain;
	uint32_t pageOff;
	int pageIdx = 0;
	uint32_t bufOff = 0;
	int syncUnits = 0;

	ret = swPrepareDmaPortBufs(info, priv, port, iov, swCountWsglPcpSmall);
	if (ret != 0)
		return ret;

	sg = port->map.sgList;
	sgRemain = port->map.mappedCount;
	sgl = port->wsgl;
	pageOff = port->map.pageMap.firstOffset;

	while (sgRemain != 0 && sg->dmaLen != 0) {
		uintptr_t dmaAddr = sg->dmaAddr;
		uint32_t avail = sg->dmaLen;

		if (avail != 0) {
			while (avail >= port->syncLen) {
				if (pageOff >= SW_PAGE_CHUNK_SIZE) {
					pageIdx++;
					pageOff -= SW_PAGE_CHUNK_SIZE;
				}
				sgl->xferLen = port->syncLen;
				sgl->flags = 0x80000000u;
				sgl->offset = bufOff;
				sgl->length = port->syncLen;
				sgl->vaddr = (void *)(port->map.pageMap.pages[pageIdx] + pageOff);
				sgl->paddr = dmaAddr;
				syncUnits++;
				avail -= port->syncLen;
				sgl++;
				dmaAddr += port->syncLen;
				bufOff += port->syncLen;
				pageOff += port->syncLen;
			}
			if (avail != 0) {
				pageIdx++;
				pageOff = 0;
				bufOff += avail;
			}
		}
		sg++;
		sgRemain--;
	}

	sgl[-1].flags = 0x80000000u;
	port->curPos = 0;
	port->endPos = port->nWsgl - 1;
	if (syncUnits >= 2)
		return 0;
	swMwTrace("sw: can't make sure of more than 2 buffers of sync len\n");
	swCleanupDmaPortSetup(info, port);
	return 11;
}

static int swBuildPcpLargeWsgl(struct SwWgnInfo *info, struct SwFilePrivate *priv,
			       struct SwDmaPort *port, const uint32_t *iov)
{
	int ret;
	struct SwScatterEntry *sg;
	struct SwDmaSgl *sgl;
	int sgRemain;
	uint32_t pageOff;
	uint32_t pageRem;
	int pageIdx = 0;
	uint32_t bufOff = 0;
	uint32_t accum = 0;
	int syncUnits = 0;

	ret = swPrepareDmaPortBufs(info, priv, port, iov, swCountWsglPcpLarge);
	if (ret != 0)
		return ret;
	if (port->nWsgl < 3) {
		swMwTrace("sw: alloc last done info fail\n");
		swCleanupDmaPortSetup(info, port);
		return 7;
	}

	sg = port->map.sgList;
	sgRemain = port->map.mappedCount;
	sgl = port->wsgl;
	pageOff = port->map.pageMap.firstOffset;
	pageRem = SW_PAGE_CHUNK_SIZE - pageOff;

	while (sgRemain != 0 && sg->dmaLen != 0) {
		uintptr_t dmaAddr = sg->dmaAddr;
		uint32_t avail = sg->dmaLen;

		if (pageRem < 14u) {
			avail -= pageRem;
			dmaAddr += pageRem;
			bufOff += pageRem;
			pageRem = SW_PAGE_CHUNK_SIZE;
			pageIdx++;
			pageOff = 0;
		}
		if (avail != 0) {
			while (avail >= 14u) {
				uint32_t chunk = (avail <= pageRem) ? avail : pageRem;

				accum += chunk;
				sgl->xferLen = chunk;
				sgl->flags = 0x80000000u;
				if (accum >= port->syncLen) {
					accum = 0;
					syncUnits++;
				}
				sgl->offset = bufOff;
				sgl->length = chunk;
				sgl->vaddr = (void *)(port->map.pageMap.pages[pageIdx] + pageOff);
				sgl->paddr = dmaAddr;
				dmaAddr += chunk;
				avail -= chunk;
				bufOff += chunk;
				sgl++;
				pageIdx++;
				pageOff = 0;
				pageRem = SW_PAGE_CHUNK_SIZE;
			}
			if (avail != 0) {
				bufOff += avail;
				pageRem = SW_PAGE_CHUNK_SIZE;
				pageIdx++;
				pageOff = 0;
			}
		}
		sg++;
		sgRemain--;
	}

	sgl[-1].flags = 0x80000000u;
	port->curPos = 0;
	port->endPos = port->nWsgl - 1;
	port->pcpStartPos = 0;
	port->recvLenHi = 0;
	port->recvLenLo = 0;
	port->recvLenPtr = &port->recvLenLo;
	if (syncUnits >= 2)
		return 0;
	swMwTrace("sw: can't make sure of more than 2 buffers of sync len\n");
	swCleanupDmaPortSetup(info, port);
	return 11;
}

static int swSetupRxDmac(struct SwWgnInfo *info, struct SwFilePrivate *priv,
			 int streamId, int portIdx, const uint32_t *iov, int isPcpOut)
{
	struct SwStreamState *strm = &info->stream[streamId];
	struct SwDmaPort *port = &strm->port[portIdx];
	uint32_t firstOff;
	int ret;

	if (iov[1] == 0 || port->syncLen == 0) {
		swMwTrace("sw: wagner%d: setup rxdmac, iov_base: %p, iov_len: %d, sync_len: %d\n",
			  info->devIndex, (void *)(uintptr_t)iov[0], (int)iov[1], (int)port->syncLen);
		return 11;
	}
	if ((port->stateFlags & 2u) != 0) {
		swMwTrace("sw: wagner%d: setup rxdmac, already use DMAC %d\n", info->devIndex, streamId);
		return 12;
	}

	if (isPcpOut != 0) {
		if ((port->syncLen & 3u) != 0) {
			swMwTrace("sw: wagner%d: setup rxdmac, content length(%d) is not word alignment\n",
				  info->devIndex, (int)port->syncLen);
			return 11;
		}
		port->syncLen = 16u * ((port->syncLen - 1u) / 16u) + 30u;
		if (port->syncLen <= SW_PAGE_CHUNK_SIZE)
			ret = swBuildPcpSmallWsgl(info, priv, port, iov);
		else
			ret = swBuildPcpLargeWsgl(info, priv, port, iov);
	} else if (port->unitLen != 0 && port->unitHdrLen != 0) {
		ret = swBuildFramedWsgl(info, priv, port, iov);
	} else {
		ret = swBuildLinearWsgl(info, priv, port, iov);
	}
	if (ret != 0)
		return ret;

	strm->rxDmapNo = portIdx | 0x80;
	port->lastSyncPos = port->endPos;
	port->stateFlags = (port->stateFlags & ~1u) | 2u;
	port->userBase = (void *)(uintptr_t)iov[0];

	if (port->unitLen != 0 && port->unitHdrLen != 0)
		firstOff = port->wsgl[0].offset - port->unitHdrLen;
	else
		firstOff = port->wsgl[0].offset;
	port->doneHead->addr = (uintptr_t)iov[0] + firstOff;

	swDepEventInit(&port->event);
	swDepMutexCreateRaw(&port->opMutex);
	swDepMutexCreateRaw(&port->dmaMutex);
	return 0;
}

void swMarkDmaDone(struct SwWgnInfo *info, int streamId, int portIdx)
{
	struct SwDmaPort *port = &info->stream[streamId].port[portIdx];

	if ((port->stateFlags & 2u) == 0)
		return;
	if (streamId > 0) {
		swMwTrace("sw: wagner%d: Unknown DMAC\n", info->devIndex);
		port->stateFlags |= 0x10000u;
	}
	port->stateFlags = (port->stateFlags & ~2u) | 0x10u;
	if (port->direction == 1) {
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: strmno#%d: tx DMA%d Done\n", streamId, portIdx);
		info->stats.txStat[streamId].state = 16u;
	} else {
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: strmno#%d: rx DMA%d Done\n", streamId, portIdx);
		info->stats.rxStat[streamId].state = 16u;
	}
}

void swPostDoneDma(struct SwWgnInfo *info, int streamId, int portIdx, struct SwFilePrivate *priv)
{
	struct SwStreamState *strm = &info->stream[streamId];
	struct SwDmaPort *port = &strm->port[portIdx];
	struct SwDmaPort *other;

	if ((port->stateFlags & 0x10u) == 0 || (port->stateFlags & 0x200u) != 0)
		return;

	other = &strm->port[(portIdx & 1) == 0 ? 1 : 0];
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: post_done_dma: %d DMA%d\n", streamId, portIdx);
	swUnmapDmaPort(info, port);
	if (port->direction == 1)
		strm->txDmapNo = 0;
	else
		strm->rxDmapNo = 0;

	if ((other->stateFlags & 1u) != 0 || (other->stateFlags & 0x200u) != 0) {
		strm->flags |= 4u;
		if ((strm->flags & 3u) != 1u) {
			if ((g_swWgnLogMask & 4u) != 0)
				swMwTrace("sw: post_done: Free Stream #%d\n", streamId);
			strm->route = 0;
			priv->started[streamId] = 0;
			info->stats.route[streamId] = 0;
			if (swStreamDoneCheck(info, (unsigned char)streamId) == 0)
				swFreeStreamResource(info, streamId);
		}
	}
}

static int swCheckUnitLen(struct SwWgnInfo *info, uint32_t bufLen, uint32_t syncLen,
			  uint32_t unitLen, uint32_t unitHdrLen)
{
	if (unitHdrLen >= unitLen) {
		swMwTrace("sw: wagner%d: unit length(%d) <= unit header length(%d)\n",
			  info->devIndex, (int)unitLen, (int)unitHdrLen);
		return 11;
	}
	if ((bufLen % unitLen) != 0) {
		swMwTrace("sw: wagner%d: buffer length(%d) %% unit length(%d) != 0\n",
			  info->devIndex, (int)bufLen, (int)unitLen);
		return 11;
	}
	if ((syncLen % unitLen) != 0) {
		swMwTrace("sw: wagner%d: sync length(%d) %% unit length(%d) != 0\n",
			  info->devIndex, (int)syncLen, (int)unitLen);
		return 11;
	}
	return 0;
}

int swSetupAllDmacs(struct SwWgnInfo *info, struct SwFilePrivate *priv, unsigned char streamId,
		    uint32_t route, const uint32_t *param)
{
	struct SwStreamState *strm = &info->stream[streamId];
	int txStarted = 0;
	int txPortIdx = 0;
	int rxPortIdx;
	struct SwDmaPort *port;
	const uint32_t *iov;
	int ret;

	if ((route & 0x30000u) != 0) {
		if ((route & 0x20000u) != 0) {
			txPortIdx = 0;
			port = &strm->port[0];
			port->syncLen = param[6];
			iov = param + 4;
		} else {
			txPortIdx = 1;
			port = &strm->port[1];
			port->syncLen = param[12];
			iov = param + 10;
			if (param[13] != 0 && param[14] != 0) {
				ret = swCheckUnitLen(info, param[11], port->syncLen, param[13], param[14]);
				if (ret < 0)
					return ret;
				port->unitLen = param[13];
				port->unitHdrLen = param[14];
			}
		}
		if ((port->stateFlags & 2u) != 0) {
			swMwTrace("sw: wagner%d: setup all dmacs error, already use dmap#%d\n",
				  info->devIndex, txPortIdx);
			return 12;
		}
		port->direction = 1;
		ret = swSetupTxDmac(info, priv, streamId, txPortIdx, iov);
		if (ret != 0)
			return ret;
		txStarted = 1;
	}

	if ((route & 3u) == 0)
		return 0;

	if ((route & 2u) != 0 || (route & 0x10000u) != 0) {
		rxPortIdx = 0;
		port = &strm->port[0];
		port->syncLen = param[6];
		iov = param + 4;
		if ((route & 0x10000u) != 0 && (route & 1u) != 0) {
			port->stateFlags |= 8u;
			if (param[7] != 0 && param[8] != 0) {
				ret = swCheckUnitLen(info, param[5], port->syncLen, param[7], param[8]);
				if (ret < 0)
					return ret;
				port->unitLen = param[7];
				port->unitHdrLen = param[8];
			}
		}
	} else {
		rxPortIdx = 1;
		port = &strm->port[1];
		port->syncLen = param[12];
		iov = param + 10;
		if (param[13] != 0 && param[14] != 0) {
			ret = swCheckUnitLen(info, param[11], port->syncLen, param[13], param[14]);
			if (ret < 0)
				return ret;
			port->unitLen = param[13];
			port->unitHdrLen = param[14];
		}
	}

	if ((port->stateFlags & 2u) != 0) {
		swMwTrace("sw: wagner%d: setup all dmacs error, already use dmap#%d\n",
			  info->devIndex, rxPortIdx);
		ret = 12;
	} else {
		port->direction = 0;
		ret = swSetupRxDmac(info, priv, streamId, rxPortIdx, iov, (int)(route & 2u));
		if (ret == 0)
			return 0;
	}

	if (txStarted != 0) {
		swMarkDmaDone(info, streamId, txPortIdx);
		swPostDoneDma(info, streamId, txPortIdx, priv);
		swMarkPortDone(info, streamId, txPortIdx, priv);
	}
	return ret;
}

static int swCountWsglPcpSmall(struct SwDmaPort *port)
{
	struct SwScatterEntry *sg = port->map.sgList;
	int count = port->map.mappedCount;
	int total = 0;

	while (count != 0 && sg->dmaLen != 0) {
		total += (int)(sg->dmaLen / port->syncLen);
		sg++;
		count--;
	}
	return total;
}

static int swCountWsglLinear(struct SwDmaPort *port)
{
	struct SwScatterEntry *sg = port->map.sgList;
	int count = port->map.mappedCount;
	uint32_t need = port->syncLen;
	int total = 0;

	while (count != 0 && sg->dmaLen != 0) {
		uint32_t avail = sg->dmaLen;

		while (avail != 0) {
			total++;
			if (avail < need) {
				need -= avail;
				break;
			}
			avail -= need;
			need = port->syncLen;
		}
		sg++;
		count--;
	}
	return total;
}

static int swCountWsglPcpLarge(struct SwDmaPort *port)
{
	uint32_t firstAvail = SW_PAGE_CHUNK_SIZE - port->map.pageMap.firstOffset;
	int numPages = port->map.pageMap.numPages;

	if (numPages == 1)
		return ((int)port->map.pageMap.totalLen < 14) ? 0 : numPages;
	if (firstAvail < 14u)
		numPages--;
	if (port->map.pageMap.totalLen - firstAvail - ((uint32_t)(port->map.pageMap.numPages - 2) << 18) < 14u)
		numPages--;
	return numPages;
}

static int swCountWsglFramed(struct SwDmaPort *port)
{
	struct SwScatterEntry *sg = port->map.sgList;
	int count = port->map.mappedCount;
	uint32_t hdrNeed = port->unitHdrLen;
	uint32_t payNeed = port->unitLen - hdrNeed;
	int inPayload = 0;
	int total = 0;

	while (count != 0 && sg->dmaLen != 0) {
		uint32_t avail = sg->dmaLen;

		while (avail != 0) {
			if (inPayload == 0) {
				if (avail < hdrNeed) {
					hdrNeed -= avail;
					break;
				}
				avail -= hdrNeed;
				hdrNeed = port->unitHdrLen;
				inPayload = 1;
			} else {
				total++;
				if (avail >= payNeed) {
					avail -= payNeed;
					payNeed = port->unitLen - port->unitHdrLen;
					inPayload = 0;
				} else {
					payNeed -= avail;
					break;
				}
			}
		}
		sg++;
		count--;
	}
	return total;
}

