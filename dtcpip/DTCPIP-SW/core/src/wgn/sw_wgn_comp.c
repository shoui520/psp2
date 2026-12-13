/*
 * sw_wgn_comp.c: DMA completion callbacks and the done-info pool.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

struct SwDmaDoneInfo *swAllocDoneInfo(struct SwWgnInfo *info, struct SwDmaPort *port, int unused)
{
	struct SwDmaDoneInfo *node;

	if (port->doneFree != NULL) {
		node = port->doneFree;
		port->doneFree = node->next;
	} else {
		node = (struct SwDmaDoneInfo *)swAllocMem(info, sizeof(*node), unused);
	}
	memset(node, 0, sizeof(*node));
	return node;
}

void swRecycleDoneInfo(struct SwDmaPort *port, struct SwDmaDoneInfo *node)
{
	node->next = port->doneFree;
	port->doneFree = node;
}

void swFreeDonePool(struct SwWgnInfo *info, struct SwDmaPort *port)
{
	while (port->doneFree != NULL) {
		struct SwDmaDoneInfo *node = port->doneFree;

		port->doneFree = node->next;
		swFreeMem(info, node, sizeof(*node));
	}
}

/* write the content length into the PCP header at the port's current position */
static void swWritePcpContentLength(struct SwWgnInfo *info, struct SwDmaPort *port,
				    uint32_t contentLen)
{
	struct SwDmaPort *p = port;
	unsigned char *hdr;

	(void)info;
	if (port->direction != 0 && (g_swWgnLogMask & 1u) != 0)
		swMwTrace("sw: write cl at not DMA read mode\n");
	hdr = (unsigned char *)p->wsgl[p->curPos].vaddr + 10;
	hdr[0] = (unsigned char)(contentLen >> 24);
	hdr[1] = (contentLen >> 16) & 0xFF;
	hdr[2] = (contentLen >> 8) & 0xFF;
	hdr[3] = contentLen & 0xFF;
}

static void swAppendDoneInfo(struct SwWgnInfo *info, struct SwDmaPort *port)
{
	struct SwDmaDoneInfo *node = swAllocDoneInfo(info, port, 0);
	int nextPos;

	if (node == NULL) {
		swMwTrace("sw: alloc last done info fail\n");
		port->stateFlags |= 0x100000u;
		return;
	}
	port->doneTail->next = node;
	port->doneTail = node;
	nextPos = (port->curPos + 1 < port->nWsgl) ? (port->curPos + 1) : 0;
	if (port->unitLen != 0 && port->unitHdrLen != 0)
		node->addr = (uintptr_t)port->userBase + port->wsgl[nextPos].offset - port->unitHdrLen;
	else
		node->addr = (uintptr_t)port->userBase + port->wsgl[nextPos].offset;
	node->length = 0;
}

static void swRxCompPcpSmall(struct SwWgnInfo *info, int streamId, uint32_t contentLen)
{
	struct SwStreamState *st = &info->stream[streamId];
	int portIdx = st->rxDmapNo & 1;
	struct SwDmaPort *port = &st->port[portIdx];
	struct SwDmaSgl *wsgl = port->wsgl;
	uint32_t flags;

	if ((port->stateFlags & 2u) == 0 || (port->stateFlags & 0x200u) != 0) {
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: ERROR DMA not in use %d\n", streamId);
		return;
	}

	swDepMutexLockRaw(&port->dmaMutex);
	flags = wsgl[port->curPos].flags;
	while ((int32_t)flags >= 0) {
		uint32_t xferLen;

		if ((flags & 0x100000u) != 0) {
			if ((g_swWgnLogMask & 1u) != 0)
				swMwTrace("sw: ERROR SGL_DONE %d cur_pos=%d\n", streamId, port->curPos);
			break;
		}
		xferLen = wsgl[port->curPos].xferLen;
		port->doneTail->length += xferLen;
		port->doneTail->pos = port->curPos;
		info->stats.rxStat[streamId].totalBytes += xferLen;
		if ((flags & 0x08000000u) != 0) {
			++info->stats.rxStat[streamId].clChgCount;
			if ((g_swWgnLogMask & 4u) != 0)
				swMwTrace("sw: CL_CHG#%d len=%04x cl=%04x\n",
					  streamId, xferLen, contentLen);
			swWritePcpContentLength(info, port, contentLen);
			swAppendDoneInfo(info, port);
		} else if (port->curPos + 1 >= port->nWsgl ||
			   (wsgl[port->curPos + 1].offset - wsgl[port->curPos].offset) > port->syncLen) {
			swAppendDoneInfo(info, port);
		}
		if (port->waiting != 0) {
			port->waiting = 0;
			swDepEventSignal(&port->event);
		}
		wsgl[port->curPos].flags = flags | 0x100000u;
		if (++port->curPos >= port->nWsgl)
			port->curPos = 0;
		if ((flags & 0x20000000u) != 0) {
			++info->stats.rxStat[streamId].lastDoneCount;
			swMarkDmaDone(info, streamId, portIdx);
			break;
		}
		flags = wsgl[port->curPos].flags;
	}
	swDepMutexUnlockRaw(&port->dmaMutex);
}

static void swFlushPcpLargeDone(struct SwWgnInfo *info, struct SwDmaPort *port, int streamId)
{
	port->doneTail->length = port->recvLenLo;
	port->doneTail->pos = (port->recvLenHi != 0) ? (port->nWsgl - 1) : port->curPos;
	info->stats.rxStat[streamId].totalBytes += port->recvLenLo;
	swAppendDoneInfo(info, port);
	if (port->recvLenHi != 0) {
		port->doneTail->addr = (uintptr_t)port->userBase + port->wsgl[0].offset;
		port->doneTail->length = port->recvLenHi;
		port->doneTail->pos = port->curPos;
		info->stats.rxStat[streamId].totalBytes += port->recvLenHi;
		swAppendDoneInfo(info, port);
	}
	port->pcpStartPos = (port->curPos + 1 < port->nWsgl) ? (port->curPos + 1) : 0;
	port->recvLenHi = 0;
	port->recvLenLo = 0;
	port->recvLenPtr = &port->recvLenLo;
}

/* write the content length into the PCP header the transfer started at */
static void swWritePcpStartContentLength(struct SwWgnInfo *info, struct SwDmaPort *port,
					 uint32_t contentLen)
{
	struct SwDmaPort *p = port;
	unsigned char *hdr;

	(void)info;
	if (port->direction != 0 && (g_swWgnLogMask & 1u) != 0)
		swMwTrace("sw: write cl at not DMA read mode\n");
	hdr = (unsigned char *)p->wsgl[p->pcpStartPos].vaddr + 10;
	hdr[0] = (unsigned char)(contentLen >> 24);
	hdr[1] = (contentLen >> 16) & 0xFF;
	hdr[2] = (contentLen >> 8) & 0xFF;
	hdr[3] = contentLen & 0xFF;
}

static void swRxCompPcpLarge(struct SwWgnInfo *info, int streamId, uint32_t contentLen)
{
	struct SwStreamState *st = &info->stream[streamId];
	int portIdx = st->rxDmapNo & 1;
	struct SwDmaPort *port = &st->port[portIdx];
	struct SwDmaSgl *wsgl = port->wsgl;
	uint32_t flags;

	if ((port->stateFlags & 2u) == 0 || (port->stateFlags & 0x200u) != 0) {
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: ERROR DMA not in use %d\n", streamId);
		return;
	}

	swDepMutexLockRaw(&port->dmaMutex);
	flags = wsgl[port->curPos].flags;
	while ((int32_t)flags >= 0) {
		if ((flags & 0x100000u) != 0) {
			if ((g_swWgnLogMask & 1u) != 0)
				swMwTrace("sw: ERROR SGL_DONE %d cur_pos=%d\n", streamId, port->curPos);
			break;
		}
		*port->recvLenPtr += wsgl[port->curPos].xferLen;
		if (port->curPos + 1 >= port->nWsgl)
			port->recvLenPtr = &port->recvLenHi;
		if ((port->recvLenLo + port->recvLenHi) >= port->syncLen) {
			swFlushPcpLargeDone(info, port, streamId);
			if (port->waiting != 0) {
				port->waiting = 0;
				swDepEventSignal(&port->event);
			}
		} else if ((flags & 0x08000000u) != 0) {
			++info->stats.rxStat[streamId].clChgCount;
			if ((g_swWgnLogMask & 4u) != 0)
				swMwTrace("sw: CL_CHG %d, recvlen=%08x, cl=%08x\n",
					  streamId, port->recvLenLo + port->recvLenHi, contentLen);
			swWritePcpStartContentLength(info, port, contentLen);
			swFlushPcpLargeDone(info, port, streamId);
			if (port->waiting != 0) {
				port->waiting = 0;
				swDepEventSignal(&port->event);
			}
		}
		wsgl[port->curPos].flags = flags | 0x100000u;
		if (++port->curPos >= port->nWsgl)
			port->curPos = 0;
		if ((flags & 0x20000000u) != 0) {
			++info->stats.rxStat[streamId].lastDoneCount;
			swMarkDmaDone(info, streamId, portIdx);
			break;
		}
		flags = wsgl[port->curPos].flags;
	}
	swDepMutexUnlockRaw(&port->dmaMutex);
}

static void swDmaCompGeneric(struct SwWgnInfo *info, int streamId, int isTx)
{
	struct SwStreamState *st = &info->stream[streamId];
	int dmapNo = (isTx == 1) ? st->txDmapNo : st->rxDmapNo;
	int portIdx = dmapNo & 1;
	struct SwDmaPort *port = &st->port[portIdx];
	struct SwDmaSgl *wsgl = port->wsgl;
	struct SwDmaStat *stat = (isTx == 1) ? &info->stats.txStat[streamId] :
					       &info->stats.rxStat[streamId];
	uint32_t flags;

	if ((port->stateFlags & 2u) == 0 || (port->stateFlags & 0x200u) != 0)
		return;

	swDepMutexLockRaw(&port->dmaMutex);
	flags = wsgl[port->curPos].flags;
	while ((int32_t)flags >= 0 && (flags & 0x100000u) == 0) {
		uint32_t xferLen = wsgl[port->curPos].xferLen;

		if (port->unitLen != 0 && port->unitHdrLen != 0 && xferLen != 0) {
			if (port->unitAccum == 0)
				xferLen += port->unitHdrLen;
			port->unitAccum += wsgl[port->curPos].xferLen;
			if (port->unitAccum >= port->unitLen - port->unitHdrLen)
				port->unitAccum = 0;
		}
		port->doneTail->length += xferLen;
		port->doneTail->pos = port->curPos;
		stat->totalBytes += xferLen;
		if (port->curPos + 1 >= port->nWsgl)
			swAppendDoneInfo(info, port);
		if (port->waiting != 0) {
			port->waiting = 0;
			swDepEventSignal(&port->event);
		}
		wsgl[port->curPos].flags = flags | 0x100000u;
		if (++port->curPos >= port->nWsgl)
			port->curPos = 0;
		if ((flags & 0x20000000u) != 0) {
			++stat->lastDoneCount;
			swMarkDmaDone(info, streamId, portIdx);
			break;
		}
		flags = wsgl[port->curPos].flags;
	}
	swDepMutexUnlockRaw(&port->dmaMutex);
}

int swTxCompCallback(struct SwWgnInfo *info, unsigned char streamId)
{
	swDmaCompGeneric(info, streamId, 1);
	return 1;
}

int swTxErrCallback(struct SwWgnInfo *info, unsigned char streamId)
{
	struct SwStreamState *st = &info->stream[streamId];

	if ((st->txDmapNo & 0x80) != 0) {
		int portIdx = st->txDmapNo & 1;

		swMarkDmaDone(info, streamId, portIdx);
		st->port[portIdx].stateFlags |= 0x10000u;
	}
	return 1;
}

int swRxCompCallback(struct SwWgnInfo *info, unsigned char streamId, uint32_t contentLen)
{
	struct SwStreamState *st = &info->stream[streamId];

	if ((st->route & 2u) != 0) {
		int portIdx = st->rxDmapNo & 1;

		if (st->port[portIdx].syncLen <= SW_PAGE_CHUNK_SIZE)
			swRxCompPcpSmall(info, streamId, contentLen);
		else
			swRxCompPcpLarge(info, streamId, contentLen);
	} else {
		swDmaCompGeneric(info, streamId, 0);
	}
	return 1;
}

int swRxErrCallback(struct SwWgnInfo *info, unsigned char streamId)
{
	struct SwStreamState *st = &info->stream[streamId];

	if ((st->rxDmapNo & 0x80) != 0) {
		int portIdx = st->rxDmapNo & 1;

		swMarkDmaDone(info, streamId, portIdx);
		st->port[portIdx].stateFlags |= 0x10000u;
	}
	return 1;
}

