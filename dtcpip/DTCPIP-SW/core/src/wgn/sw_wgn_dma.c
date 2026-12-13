/*
 * sw_wgn_dma.c: stream status and DMA port glue to the dep layer.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

struct SwDepTransConfig {
	uint32_t route;
	int cognizant;
	unsigned char eemi;
	unsigned char eemiAlign[3];
	int changeCci;
	int inTts;
	int outTts;
	int tstmp;
	int tsResync;
	int atsCount;
	int decEnable;
	unsigned char decKey[16];
	unsigned char decIv[16];
	uint32_t decOffset;
	int encEnable;
	unsigned char encKey[16];
	unsigned char encIv[16];
	uint32_t encOffset;
	unsigned char extraCfg[1024];
};

void swGetCciInfo(struct SwInfo *swInfo, int streamId, unsigned char *outCci)
{
	struct SwDepStreamCtx *st = &swInfo->stream[(unsigned char)streamId];
	unsigned char cciCopy[8];

	swDepMutexLockRaw(&st->statMutex);
	memcpy(cciCopy, st->cci, sizeof(cciCopy));
	swDepMutexUnlockRaw(&st->statMutex);
	outCci[0] = cciCopy[0];
	outCci[1] = cciCopy[1];
	outCci[2] = cciCopy[2];
}

uint32_t swPollStreamStatus(struct SwInfo *swInfo, unsigned char streamId, int clearAll)
{
	struct SwDepStreamCtx *st = &swInfo->stream[streamId];
	uint32_t bits;

	if (clearAll != 0)
		swWgnCheckKxAlarm(swInfo->wgnCtx, streamId);

	swDepMutexLockRaw(&st->statMutex);
	if (clearAll != 0) {
		bits = st->statusBits;
		st->statusBits = 0;
	} else {
		bits = st->statusBits & 0x00081FF0u;
		st->statusBits &= 0x0FF7E000u;
	}
	swDepMutexUnlockRaw(&st->statMutex);

	if ((bits & 0x00000010u) != 0)
		swMwTrace("sw: stream#%d: TS in FIFO overflow\n", streamId);
	if ((bits & 0x00000020u) != 0)
		swMwTrace("sw: stream#%d: bit sync lost\n", streamId);
	if ((bits & 0x00000040u) != 0)
		swMwTrace("sw: stream#%d: sync lost\n", streamId);
	if ((bits & 0x00000080u) != 0)
		swMwTrace("sw: stream#%d: TS transport error\n", streamId);
	if ((bits & 0x00000100u) != 0)
		swMwTrace("sw: stream#%d: packet header error\n", streamId);
	if ((bits & 0x00000200u) != 0)
		swMwTrace("sw: stream#%d: ATS counter a round\n", streamId);
	if ((bits & 0x00000400u) != 0)
		swMwTrace("sw: stream#%d: transfer FIFO0 overflow\n", streamId);
	if ((bits & 0x00000800u) != 0)
		swMwTrace("sw: stream#%d: transfer FIFO1 overflow\n", streamId);
	if ((bits & 0x00001000u) != 0)
		swMwTrace("sw: stream#%d: ZERO time stamp consecutive detection\n", streamId);
	if ((bits & 0x00002000u) != 0)
		swMwTrace("sw: stream#%d: invalid E-EMI\n", streamId);
	if ((bits & 0x00004000u) != 0)
		swMwTrace("sw: stream#%d: unsupported cipher algorithm\n", streamId);
	if ((bits & 0x00008000u) != 0)
		swMwTrace("sw: stream#%d: unknown KX LABEL\n", streamId);
	if ((bits & 0x00010000u) != 0)
		swMwTrace("sw: stream#%d: invalid content length\n", streamId);
	if ((bits & 0x00040000u) != 0)
		swMwTrace("sw: stream#%d: Kx was expired\n", streamId);
	if ((bits & 0x00100000u) != 0)
		swMwTrace("sw: stream#%d: Nc not one increment\n", streamId);
	if ((bits & 0x00400000u) != 0)
		swMwTrace("sw: stream#%d: Kx will be expired soon\n", streamId);
	if ((bits & 0x00800000u) != 0)
		swMwTrace("sw: stream#%d: common key is expired\n", streamId);
	if ((bits & 0x01000000u) != 0)
		swMwTrace("sw: stream#%d: invalid TS header or PAT/PMT\n", streamId);
	if ((bits & 0x02000000u) != 0)
		swMwTrace("sw: stream#%d: PAT/PMT CRC32 error\n", streamId);
	if ((bits & 0x04000000u) != 0)
		swMwTrace("sw: stream#%d: forbided TS out by Embedded-CCI\n", streamId);
	if ((bits & 0x08000000u) != 0)
		swMwTrace("sw: stream#%d: E-EMI and DTCP descriptor are mismatched in sink\n", streamId);
	return bits;
}

int swSetStreamStatusWrap(struct SwInfo *swInfo, unsigned char streamId, uint32_t bits)
{
	swSetStreamStatus(swInfo, streamId, bits);
	return 0;
}

void swDispatchTxWsgl(struct SwInfo *swInfo, unsigned char streamId)
{
	struct SwDepStreamCtx *st = &swInfo->stream[streamId];
	int isPcp = (st->route & 0x20000u) != 0;
	int pp;

	if ((g_swWgnLogMask & 0x80u) != 0)
		swMwTrace("sw: wsgl:rp=%d pp=%d wp=%d\n", st->txRp, st->txPp, st->txWp);

	pp = st->txPp;
	for (;;) {
		struct SwDmaSgl *sgl = &st->txPort->wsgl[pp];
		uint32_t len = sgl->xferLen;
		uint32_t flags = sgl->flags;

		if ((flags & 0x80000000u) == 0) {
			if ((g_swWgnLogMask & 4u) != 0)
				swMwTrace("sw: setwp: SGL_VALID not set!!!\n");
			break;
		}
		if (len != 0) {
			if (isPcp) {
				if (swPcpProcessTxSgl(swInfo, streamId, sgl, len, flags) < 0)
					break;
			} else {
				swTxQueuePush(st, (uintptr_t)sgl->vaddr, len, flags | 0x200000u);
			}
		} else {
			if (st->txR == st->txW) {
				swNotifyTxRp(swInfo, streamId, 1);
			} else {
				int prev = (pp != 0) ? (pp - 1) : (st->txPort->nWsgl - 1);

				st->txPort->wsgl[prev].flags |= 0x20000000u;
			}
			st->txLast = 1;
		}

		if (++pp == st->txPort->nWsgl)
			pp = 0;
		st->txPp = pp;
		if (pp == st->txWp) {
			st->txEmpty = 1;
			break;
		}
		if ((unsigned char)(st->txW + 1) == (unsigned char)st->txR)
			break;
	}

	if (st->txP != st->txW)
		swTxQueueFlush(swInfo, streamId);
	else if (st->txLast != 0)
		swSetLastWrap(swInfo, streamId);
}

int swSetTxWp(struct SwInfo *swInfo, unsigned char streamId, int wp)
{
	struct SwDepStreamCtx *st = &swInfo->stream[streamId];

	swDepMutexLockRaw(&st->txMutex);
	st->txWp = wp;
	st->txEmpty = 0;
	if ((unsigned char)(st->txW + 1) != (unsigned char)st->txR)
		swDispatchTxWsgl(swInfo, streamId);
	swDepMutexUnlockRaw(&st->txMutex);
	return 0;
}

int swSetRxRp(struct SwInfo *swInfo, unsigned char streamId, int rp)
{
	struct SwDepStreamCtx *st = &swInfo->stream[streamId];
	int wasFull;

	st->rx.rp = rp;
	wasFull = st->rx.full;
	st->rx.full = 0;
	if ((g_swWgnLogMask & 0x80u) != 0)
		swMwTrace("sw: set_rxrp %d, rp=%d\n", streamId, rp);
	if (wasFull != 0) {
		if ((g_swWgnLogMask & 0x10u) != 0)
			swMwTrace("sw: set_rxrp: %d buffavail %d\n", streamId, rp);
		swDepCoreKickRx(swInfo->depCore, streamId);
	}
	return wasFull;
}

int swKickDmaPort(struct SwWgnInfo *info, struct SwDmaPort *port, unsigned char streamId)
{
	if (port->direction == 1) {
		int next = port->endPos + 1;

		if (next >= port->nWsgl)
			next = 0;
		return swSetTxWp(info->swInfo, streamId, next);
	}
	return swSetRxRp(info->swInfo, streamId, port->endPos);
}

void swClearDepStream(struct SwInfo *swInfo, unsigned char streamId)
{
	memset(&swInfo->stream[streamId], 0, sizeof(struct SwDepStreamCtx));
}

static int swInitDepStream(struct SwInfo *swInfo, unsigned char streamId, uint32_t rxSyncLen)
{
	struct SwDepStreamCtx *st = &swInfo->stream[streamId];
	struct SwWgnInfo *info = swInfo->wgnInfo;
	struct SwStreamState *strm = &info->stream[streamId];

	st->cci[0] = 0xFFu;
	st->cci[1] = 0xFFu;
	st->route = strm->route;
	swDepMutexCreateRaw(&st->statMutex);
	st->txEmpty = 1;

	if ((strm->txDmapNo & 0x80) != 0) {
		st->txPort = &strm->port[strm->txDmapNo & 1];
		swDepMutexCreateRaw(&st->txMutex);
		st->txItems = (struct SwTxItem *)swAllocMem(info, 256u * sizeof(struct SwTxItem), 0);
		if (st->txItems == NULL) {
			if ((g_swWgnLogMask & 4u) != 0)
				swMwTrace("sw: init_stream %d: malloc fail\n", streamId);
			swDepMutexDeleteRaw(&st->txMutex);
			swDepMutexDeleteRaw(&st->statMutex);
			st->route = 0;
			return 7;
		}
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: init_stream %d: tx nwsgl=%d\n", streamId, st->txPort->nWsgl);
	}

	if ((strm->rxDmapNo & 0x80) != 0) {
		st->rx.port = &strm->port[strm->rxDmapNo & 1];
		st->rx.full = 0;
		st->rx.syncLen = rxSyncLen;
		swSetRxRp(info->swInfo, streamId, st->rx.port->nWsgl - 1);
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: init_stream %d: rx nwsgl=%d\n", streamId, st->rx.port->nWsgl);
	}
	return 0;
}

static void swFiniDepStream(struct SwInfo *swInfo, struct SwDepStreamCtx *st)
{
	st->route = 0;
	swDepMutexDeleteRaw(&st->statMutex);
	if (st->txItems != NULL) {
		swFreeMem(swInfo->wgnInfo, st->txItems, (int)(256u * sizeof(struct SwTxItem)));
		st->txItems = NULL;
		swDepMutexDeleteRaw(&st->txMutex);
	}
}

int swDepPrepareTrans(struct SwInfo *swInfo, const unsigned char *param, int tsifMode,
		      int streamId)
{
	unsigned char sid = (unsigned char)streamId;
	struct SwDepTransConfig cfg;
	uint32_t route;
	uint32_t rxSyncLen;
	uint32_t atsCount;
	uint32_t offsetBlocks;
	int encEnable = 0;
	int decEnable = 0;
	int tsMode;
	int ret;

	memcpy(&rxSyncLen, param + 24, sizeof(rxSyncLen));
	ret = swInitDepStream(swInfo, sid, rxSyncLen);
	if (ret != 0)
		return ret;

	memset(&cfg, 0, sizeof(cfg));
	swInfo->stream[sid].formatMode = param[91];

	memcpy(&route, param + 64, sizeof(route));
	if ((route & 0x10001u) != 0) {
		unsigned char mode = param[93];

		if (mode != 'W') {
			switch (mode) {
			case 'L':
				decEnable = 1;
				break;
			case 'E':
				encEnable = 1;
				break;
			case 'D':
				break;
			default:
				if (mode != 0) {
					if ((route & 0x10000u) != 0)
						decEnable = 0;
					else
						encEnable = 1;
				} else if ((route & 0x10000u) != 0) {
					decEnable = 1;
				} else {
					encEnable = 1;
				}
				break;
			}
		}

		memcpy(&offsetBlocks, param + 172, sizeof(offsetBlocks));
		if (decEnable != 0) {
			cfg.decEnable = 1;
			cfg.decOffset = 16u * offsetBlocks;
			memcpy(cfg.decKey, param + 140, 16);
			memcpy(cfg.decIv, param + 156, 16);
		} else {
			cfg.decEnable = 0;
		}
		if (encEnable != 0) {
			cfg.encEnable = 1;
			cfg.encOffset = 16u * offsetBlocks;
			memcpy(cfg.encKey, param + 140, 16);
			memcpy(cfg.encIv, param + 156, 16);
		} else {
			cfg.encEnable = 0;
		}
	}

	cfg.changeCci = (param[95] != 0) ? 1 : 0;
	cfg.eemi = param[92];
	tsMode = ((route & 0x03FC03FCu) != 0) ? (unsigned char)tsifMode : 0;
	if (param[73] != 0) {
		cfg.inTts = 1;
		if (tsMode == 0) {
			cfg.outTts = 1;
			if (param[74] != 0)
				cfg.tstmp = 1;
		}
	} else if (tsMode == 0 && param[74] != 0) {
		cfg.outTts = 1;
		cfg.tstmp = 1;
	}

	cfg.cognizant = swGetCdevCognizant(swInfo->wgnCtx, param[0]);
	cfg.route = route;
	memcpy(&atsCount, param + 76, sizeof(atsCount));
	cfg.atsCount = (atsCount != 0) ? 1 : 0;
	cfg.tsResync = (param[88] != 0) ? 1 : 0;
	memcpy(cfg.extraCfg, param + 176, sizeof(cfg.extraCfg));

	if ((g_swWgnLogMask & 4u) != 0) {
		swMwTrace("sw: dep_prepare_trans: %d route=%08x cognizant=%d e_emi=%02x change_cci=%d\n",
			  sid, cfg.route, cfg.cognizant, cfg.eemi, cfg.changeCci);
		swMwTrace("sw: dep_prepare_trans: out_tts=%d in_tts=%d tstmp=%d ts_resync=%d atscount=%08x\n",
			  cfg.outTts, cfg.inTts, cfg.tstmp, cfg.tsResync, cfg.atsCount);
	}

	ret = swDepCoreConfigureStream(swInfo->depCore, sid, &cfg);
	if (ret == 0) {
		ret = swDepCoreStartStream(swInfo->depCore, sid);
		if (ret == 0)
			return 0;
	}
	swFiniDepStream(swInfo, &swInfo->stream[sid]);
	return ret;
}

int swSetLastWrap(struct SwInfo *swInfo, unsigned char streamId)
{
	struct SwDepStreamCtx *st = &swInfo->stream[streamId];

	if (st->setLast == 0) {
		st->setLast = 1;
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: sw_set_last: %d\n", streamId);
		if (st->stopTrans == 0)
			return swDepCoreStopStreamGraceful(swInfo->depCore, streamId);
	}
	return 0;
}

int swStopStreamWrap(struct SwInfo *swInfo, unsigned char streamId)
{
	struct SwDepStreamCtx *st = &swInfo->stream[streamId];

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: sw_stop_stream: %d set_last=%d stop_trans=%d\n",
			  streamId, st->setLast, st->stopTrans);
	if (st->setLast == 0) {
		st->setLast = 1;
		if (st->stopTrans == 0) {
			st->stopTrans = 1;
			return swDepCoreStopStreamForce(swInfo->depCore, streamId);
		}
	}
	return 0;
}

int swFreeStreamWrap(struct SwInfo *swInfo, unsigned char streamId)
{
	struct SwDepStreamCtx *st = &swInfo->stream[streamId];

	if (st->route != 0) {
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: sw_free_stream: %d\n", streamId);
		if (st->stopTrans == 0) {
			st->stopTrans = 1;
			swDepCoreStopStreamForce(swInfo->depCore, streamId);
		}
		swFiniDepStream(swInfo, st);
	}
	return 0;
}

void swStopCompCallback(struct SwInfo *swInfo, unsigned char streamId)
{
	struct SwWgnInfo *info = swInfo->wgnInfo;
	struct SwStreamState *strm = &info->stream[streamId];
	int rxDmapNo = strm->rxDmapNo;
	int txDmapNo = strm->txDmapNo;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: stop_comp: %d rxdmapno%x txdmapno%x\n", streamId, rxDmapNo, txDmapNo);

	if ((rxDmapNo & 0x80) != 0 && (strm->port[rxDmapNo & 1].stateFlags & 0x10u) == 0) {
		if ((g_swWgnLogMask & 2u) != 0)
			swMwTrace("sw: stop_comp: rx dma still in use\n");
		swRxCompCallback(info, streamId, 0);
		swMarkDmaDone(info, streamId, rxDmapNo & 1);
	}
	if ((txDmapNo & 0x80) != 0 && (strm->port[txDmapNo & 1].stateFlags & 0x10u) == 0) {
		if ((g_swWgnLogMask & 2u) != 0)
			swMwTrace("sw: stop_comp: tx dma still in use\n");
		swTxCompCallback(info, streamId);
		swMarkDmaDone(info, streamId, txDmapNo & 1);
	}
	if ((g_swWgnLogMask & 4u) != 0) {
		swMwTrace("sw: rx.total=%lld tx.total=%lld\n",
			  (long long)info->stats.rxStat[streamId].totalBytes,
			  (long long)info->stats.txStat[streamId].totalBytes);
	}
}

void swSetCciBasic(struct SwInfo *swInfo, unsigned char streamId, unsigned char cci,
		   unsigned char eemi)
{
	struct SwDepStreamCtx *st = &swInfo->stream[streamId];

	if ((st->route & 0x20000u) == 0)
		return;
	swDepMutexLockRaw(&st->statMutex);
	st->cci[0] = cci;
	st->cci[1] = eemi;
	if (cci == 4u)
		st->cci[2] = 1u;
	swDepMutexUnlockRaw(&st->statMutex);
}

void swSetCciExt(struct SwInfo *swInfo, unsigned char streamId, const unsigned char *ext,
		 unsigned char cci, unsigned char eemi)
{
	struct SwDepStreamCtx *st = &swInfo->stream[streamId];

	if ((st->route & 0x20000u) == 0)
		return;
	swDepMutexLockRaw(&st->statMutex);
	st->cci[0] = cci;
	st->cci[1] = eemi;
	if (cci == 4u)
		st->cci[2] = 1u;
	st->cci[3] = ext[0];
	st->cci[4] = ext[1];
	swDepMutexUnlockRaw(&st->statMutex);
}

void swGetEncParamWrap(struct SwInfo *swInfo, int streamId, int eemi, int changeNc,
		       uint32_t *outEncParam, unsigned char *outPcpHdr)
{
	unsigned char sid = (unsigned char)streamId;
	unsigned char em = (unsigned char)eemi;
	uint32_t pcpCl = 0;

	swWgnGetEncParam(swInfo->wgnCtx, sid, em, changeNc,
			 outEncParam + 1, outEncParam + 5,
			 outPcpHdr + 2, outPcpHdr + 1, &pcpCl);
	if ((g_swWgnLogMask & 0x40u) != 0) {
		swMwTrace("sw: get_encparam: %d, E-EMI=0x%x, cl=%08x, chg_nc=%d(%02x%02x....%02x%02x)\n",
			  sid, em, pcpCl, changeNc,
			  outPcpHdr[2], outPcpHdr[3], outPcpHdr[8], outPcpHdr[9]);
	}
	outEncParam[0] = (em != 0) ? 1u : 0u;
	outEncParam[9] = pcpCl;
	outPcpHdr[0] = em;
	outPcpHdr[10] = (unsigned char)(pcpCl >> 24);
	outPcpHdr[11] = (unsigned char)(pcpCl >> 16);
	outPcpHdr[12] = (unsigned char)(pcpCl >> 8);
	outPcpHdr[13] = (unsigned char)pcpCl;
}

