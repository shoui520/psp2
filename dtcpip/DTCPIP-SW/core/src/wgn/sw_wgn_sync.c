/*
 * sw_wgn_sync.c: sync, move-endpoint and set-last transfer ioctls.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"
#include "sw_wgn_ioctl.h"

#define SW_FINISH_SYNC_RESPONSE(info, st, port, portIdx, arg, priv, hasData) do { \
	struct SdiStreamSyncReq *_sync = (struct SdiStreamSyncReq *)(arg); \
	uint32_t _savedFlags; \
	if (hasData) { \
		_sync->addr = (uint32_t)(port)->doneHead->addr; \
		_sync->len = (port)->doneHead->length; \
		(port)->lastSyncPos = (port)->doneHead->pos; \
		if ((port)->doneHead == (port)->doneTail) { \
			(port)->doneHead->addr += (port)->doneHead->length; \
			(port)->doneHead->length = 0; \
		} else { \
			struct SwDmaDoneInfo *_old = (port)->doneHead; \
			(port)->doneHead = _old->next; \
			swRecycleDoneInfo((port), _old); \
		} \
	} else { \
		uint32_t _addr = ((port)->doneHead != NULL) ? (uint32_t)(port)->doneHead->addr : 0; \
		_sync->addr = _addr; \
		_sync->len = 0; \
	} \
	_savedFlags = (port)->stateFlags; \
	if ((_savedFlags & 0x113000u) != 0) \
		(port)->stateFlags &= ~0x113000u; \
	swDepMutexUnlockRaw(&(port)->dmaMutex); \
	if ((_savedFlags & 0x10u) != 0 && (_savedFlags & 0x200u) == 0) \
		swPostDoneDma((info), 0, (portIdx), (priv)); \
	if ((arg)[73] == 1) { \
		swMarkPortDone((info), 0, (portIdx), (priv)); \
		if ((portIdx) == 0 && ((port)->stateFlags & 8u) == 0) \
			swQueryStreamNc((info), 0, (arg) + 65); \
	} \
	(st)->nextSyncPort = ((portIdx) == 0) ? 1 : 0; \
	(port)->syncCalled = 1; \
	swDepMutexUnlockRaw(&(port)->opMutex); \
} while (0)

static void swBuildSyncStatus(struct SwDmaPort *port, uint32_t streamBits,
			      unsigned char *outCode, uint32_t *outDetail)
{
	*outCode = 0;
	*outDetail = 0;
	if ((port->stateFlags & 0x10u) != 0) {
		if ((port->stateFlags & 0x10000u) != 0) {
			*outCode = 3;
			*outDetail = 0x80000000u;
		} else if ((streamBits & 0x0FFFFFF0u) != 0) {
			*outCode = 2;
			*outDetail |= streamBits & 0x0FFFFFF0u;
		} else {
			*outCode = 1;
		}
	} else if ((port->stateFlags & 0x103000u) != 0 || (streamBits & 0x0FFFFFF0u) != 0) {
		*outCode = 2;
		if ((port->stateFlags & 0x1000u) != 0)
			*outDetail |= 0x10000000u;
		if ((port->stateFlags & 0x2000u) != 0)
			*outDetail |= 0x20000000u;
		if ((port->stateFlags & 0x100000u) != 0)
			*outDetail |= 0x40000000u;
		if ((streamBits & 0x0FFFFFF0u) != 0)
			*outDetail |= streamBits & 0x0FFFFFF0u;
	}
}

int swIoctlSyncTrans(struct SwWgnInfo *info, unsigned char *arg, struct SwFilePrivate *priv)
{
	struct SdiStreamSyncReq *sync = (struct SdiStreamSyncReq *)arg;
	unsigned char streamId = (unsigned char)sync->streamId;
	struct SwStreamState *st;
	int portIdx;
	struct SwDmaPort *port;
	int bothActive = 0;
	int firstTry = 1;
	int elapsed = 0;
	int timeoutMs = sync->timeoutMs;

	if (streamId != 0) {
		swMwTrace("sw: sync_trans illegal stream#%d\n", streamId);
		return 11;
	}
	arg[73] = 0;
	st = &info->stream[0];

	if (arg[16] == 0) {
		portIdx = 0;
		port = &st->port[0];
		if ((port->stateFlags & 1u) != 0)
			return 2;
	} else if (arg[16] == 1) {
		portIdx = 1;
		port = &st->port[1];
		if ((port->stateFlags & 1u) != 0)
			return 2;
	} else if (arg[16] == 0xFFu) {
		portIdx = st->nextSyncPort;
		port = &st->port[portIdx];
		if ((port->stateFlags & 1u) != 0) {
			portIdx = (portIdx == 0) ? 1 : 0;
			port = &st->port[portIdx];
			if ((port->stateFlags & 1u) != 0) {
				swMwTrace("sw: sync_trans#%d ERR NOENT\n", 0);
				return 2;
			}
		} else {
			bothActive = ((st->port[(portIdx == 0) ? 1 : 0].stateFlags & 1u) == 0);
		}
		arg[16] = (unsigned char)portIdx;
	} else {
		swMwTrace("sw: sync_trans#%d ERR buff type(%d)\n", 0, arg[16]);
		return 11;
	}

	if ((st->route & 0x20000u) != 0)
		swGetCciInfo(info->swInfo, 0, arg + 20);

	for (;;) {
		int waited;

		for (;;) {
			uint32_t streamBits;

			swDepMutexLockRaw(&port->opMutex);
			streamBits = swPollStreamStatus(info->swInfo, streamId, arg[16] == 0);
			swDepMutexLockRaw(&port->dmaMutex);
			swBuildSyncStatus(port, streamBits, &arg[73], (uint32_t *)(arg + 76));

			if (port->doneHead != NULL && port->doneHead->length != 0) {
				if (arg[73] == 1)
					arg[73] = 0;
				SW_FINISH_SYNC_RESPONSE(info, st, port, portIdx, arg, priv, 1);
				return 0;
			}
			if (arg[73] != 0) {
				if ((g_swWgnLogMask & 0x80u) != 0)
					swMwTrace("sw: stat_found#%d:%d %08x\n", 0, portIdx, arg[73]);
				SW_FINISH_SYNC_RESPONSE(info, st, port, portIdx, arg, priv, 0);
				return 0;
			}
			if (firstTry != 0)
				port->waiting = 1;
			swDepMutexUnlockRaw(&port->dmaMutex);
			if (port->doneHead == NULL) {
				if ((g_swWgnLogMask & 1u) != 0)
					swMwTrace("sw: sync_trans#%d:%d ERR no sync and status\n",
						  0, portIdx);
				swDepMutexUnlockRaw(&port->opMutex);
				return 2;
			}
			if (!bothActive)
				break;
			swDepMutexUnlockRaw(&port->opMutex);
			if (firstTry == 0) {
				firstTry = 1;
				portIdx = (portIdx == 0) ? 1 : 0;
				arg[16] = (unsigned char)portIdx;
				port = &st->port[portIdx];
				swDepMutexLockRaw(&port->opMutex);
				break;
			}
			firstTry = 0;
			portIdx = (portIdx == 0) ? 1 : 0;
			arg[16] = (unsigned char)portIdx;
			port = &st->port[portIdx];
		}

		if (timeoutMs == 0 || (timeoutMs > 0 && elapsed >= timeoutMs)) {
			if (elapsed < timeoutMs) {
				swDepMutexLockRaw(&port->dmaMutex);
				SW_FINISH_SYNC_RESPONSE(info, st, port, portIdx, arg, priv, 1);
				return 0;
			}
			if ((g_swWgnLogMask & 0x80u) != 0)
				swMwTrace("sw: sync_trans#%d:%d timeout\n", 0, portIdx);
			swDepMutexLockRaw(&port->dmaMutex);
			SW_FINISH_SYNC_RESPONSE(info, st, port, portIdx, arg, priv, 0);
			return 0;
		}

		swDepMutexUnlockRaw(&port->opMutex);
		waited = swWaitEventCond(&port->event, port->waiting == 0, 20);
		if (waited < 0) {
			if ((g_swWgnLogMask & 4u) != 0)
				swMwTrace("sw: event_wait error\n");
			return waited;
		}
		elapsed = elapsed - waited + 20;
	}
}

int swIoctlMovEndp(struct SwWgnInfo *info, const unsigned char *arg)
{
	const struct SdiStreamMovEndpReq *req = (const struct SdiStreamMovEndpReq *)arg;
	unsigned char streamId = (unsigned char)req->streamId;
	uint32_t portIdx = req->dirFlag;
	uint32_t offset = req->pos;
	struct SwStreamState *st;
	struct SwDmaPort *port;
	struct SwDmaSgl *wsgl;

	if (streamId != 0) {
		swMwTrace("sw: mov_endp illegal stream#%d\n", streamId);
		return 11;
	}
	if (portIdx >= 2u) {
		swMwTrace("sw: mov_endp#%d illegal dmap#%d\n", 0, portIdx);
		return 11;
	}
	if ((g_swWgnLogMask & 0x80u) != 0)
		swMwTrace("sw: mov_endp#%d:%d offset=%d\n", 0, portIdx, offset);

	st = &info->stream[0];
	port = &st->port[portIdx];
	wsgl = port->wsgl;
	swDepMutexLockRaw(&port->opMutex);

	if ((st->flags & 2u) != 0) {
		if (port->direction == 1) {
			swMwTrace("sw: mov_endp#%d WARN already stp trans\n", 0);
			swDepMutexUnlockRaw(&port->opMutex);
			return 0;
		}
		if ((port->stateFlags & 0x10u) != 0) {
			if ((port->stateFlags & 0x400u) != 0)
				swMwTrace("sw: mov_endp#%d:%d WARN already TRANS_DONE\n", 0, portIdx);
			swDepMutexUnlockRaw(&port->opMutex);
			return 0;
		}
	}
	if ((port->stateFlags & 2u) == 0) {
		if ((g_swWgnLogMask & 0x80u) != 0)
			swMwTrace("sw: mov_endp#%d:%d dmap not used\n", 0, portIdx);
		swDepMutexUnlockRaw(&port->opMutex);
		return 0;
	}
	if (offset > port->map.bufSize || offset == 0) {
		swMwTrace("sw: mov_endp#%d:%d ERR offset=%d > %d\n",
			  0, portIdx, offset, port->map.bufSize);
		swDepMutexUnlockRaw(&port->opMutex);
		return 0;
	}
	if (port->syncCalled == 0) {
		swMwTrace("sw: mov_endp#%d:%d ERR not call sync trans\n", 0, portIdx);
		swDepMutexUnlockRaw(&port->opMutex);
		return 0;
	}
	if (port->direction == 1 && (wsgl[port->endPos].flags & 0x20000000u) != 0) {
		swMwTrace("sw: mov_endp#%d:%d WARN already set last\n", 0, portIdx);
		swDepMutexUnlockRaw(&port->opMutex);
		return 0;
	}

	{
		uint32_t prevLastLen = port->lastLen;
		int pos = 0;
		uint32_t rem = 0;

		port->lastLen = 0;
		while (pos < port->nWsgl) {
			if (offset <= wsgl[pos].offset + wsgl[pos].length) {
				if (offset >= wsgl[pos].offset) {
					rem = offset - wsgl[pos].offset;
				} else {
					pos = (pos != 0) ? (pos - 1) : (port->nWsgl - 1);
					rem = wsgl[pos].length;
				}
				port->lastLen = rem;
				break;
			}
			++pos;
		}
		if (pos >= port->nWsgl) {
			if (offset > port->map.bufSize) {
				swMwTrace("sw: mov_endp#%d:%d ERR move pos=%d >= %d\n",
					  0, portIdx, pos, port->nWsgl);
				swDepMutexUnlockRaw(&port->opMutex);
				return 0;
			}
			pos = port->nWsgl - 1;
			rem = wsgl[pos].length;
			port->lastLen = rem;
		}

		if ((pos <= port->lastSyncPos &&
		     (port->lastSyncPos <= port->endPos || port->endPos < pos)) ||
		    (port->lastSyncPos <= port->endPos && port->endPos < pos)) {
			int targetPos;
			uint32_t flags;

			if (rem < wsgl[pos].length)
				pos = (pos != 0) ? (pos - 1) : (port->nWsgl - 1);
			else if (rem == wsgl[pos].length)
				port->lastLen = 0;

			port->syncCalled = 0;
			targetPos = pos;
			flags = wsgl[pos].flags;
			if (pos != port->endPos ||
			    ((flags & 0x80000000u) == 0 && port->lastLen <= prevLastLen)) {
				wsgl[pos].xferLen = wsgl[pos].length;
				wsgl[pos].flags = (flags & 0x7FEFFFFFu) | 0x80000000u;
				for (;;) {
					pos = (pos != 0) ? (pos - 1) : (port->nWsgl - 1);
					if (pos == port->endPos)
						break;
					wsgl[pos].xferLen = wsgl[pos].length;
					wsgl[pos].flags = (wsgl[pos].flags & 0x7FEFFFFFu) | 0x80000000u;
				}
				port->endPos = targetPos;
				if ((port->stateFlags & 0x10u) != 0)
					swMwTrace("sw: mov_endp#%d:#%d WARN already done\n",
						  0, portIdx);
				else
					swKickDmaPort(info, port, 0);
			}
		} else {
			swMwTrace("sw: mov_endp#%d:%d ERR move pos=%d is not between (%d-%d)\n",
				  0, portIdx, pos, port->endPos, port->lastSyncPos);
		}
	}
	swDepMutexUnlockRaw(&port->opMutex);
	return 0;
}

int swIoctlSetLast(struct SwWgnInfo *info, unsigned char streamId)
{
	struct SwStreamState *st;
	struct SwDmaPort *port;
	int nextPos;
	uint32_t flags;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: set_lastflag: %d\n", streamId);
	if (streamId != 0) {
		swMwTrace("sw: set_last illegal stream#%d\n", streamId);
		return 11;
	}
	st = &info->stream[0];
	if (st->lastCount != 0) {
		swMwTrace("sw: set_last%d already set last\n", 0);
		return 12;
	}
	if ((st->route & 0x20000u) != 0) {
		port = &st->port[0];
	} else if ((st->route & 0x10000u) != 0) {
		port = &st->port[1];
	} else if ((st->route & 0x03FC0000u) != 0) {
		swSetLastWrap(info->swInfo, 0);
		++st->lastCount;
		return 0;
	} else {
		swMwTrace("sw: set_last%d invalid route(%08x)\n", 0, st->route);
		return 11;
	}

	swDepMutexLockRaw(&port->opMutex);
	if (port->wsgl == NULL) {
		swMwTrace("sw: set_last%d already buf freed\n", 0);
		swDepMutexUnlockRaw(&port->opMutex);
		return 0;
	}
	nextPos = port->endPos + 1;
	if (nextPos >= port->nWsgl)
		nextPos = 0;
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: set_last%d winfop=%x headp=%x end_pos=%d nwsgl=%d\n",
			  0, (uint32_t)(uintptr_t)port, (uint32_t)(uintptr_t)port->wsgl,
			  port->endPos, port->nWsgl);
	flags = port->wsgl[nextPos].flags;
	if ((int32_t)flags < 0) {
		swDepMutexUnlockRaw(&port->opMutex);
		return 6;
	}
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: set_last%d last length=%d\n", 0, port->lastLen);
	port->wsgl[nextPos].xferLen = port->lastLen;
	port->wsgl[nextPos].flags = (flags & 0x5FEFFFFFu) | 0xA0000000u;
	port->endPos = nextPos;
	++st->lastCount;
	if (port->direction == 1)
		++info->stats.txStat[0].setLastCount;
	else
		++info->stats.rxStat[0].setLastCount;
	swKickDmaPort(info, port, 0);
	swDepMutexUnlockRaw(&port->opMutex);
	return 0;
}

void swForceStopStream(struct SwWgnInfo *info, int streamId, struct SwFilePrivate *priv)
{
	uint32_t route = info->stream[streamId].route;
	unsigned char arg[4];

	arg[0] = (unsigned char)streamId;
	swIoctlStopTransfer(info, arg, 1, priv);
	if ((route & 3u) != 0) {
		int portIdx = ((route & 2u) != 0 || (route & 0x10000u) != 0) ? 0 : 1;

		swMarkDmaDone(info, streamId, portIdx);
		swPostDoneDma(info, streamId, portIdx, priv);
	}
	if ((route & 0x30000u) != 0) {
		int portIdx = ((route & 0x20000u) != 0) ? 0 : 1;

		swMarkDmaDone(info, streamId, portIdx);
		swPostDoneDma(info, streamId, portIdx, priv);
	}
}

