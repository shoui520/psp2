/*
 * sw_wgn_ioctl.c: device open/close and ioctl entry, cdev ioctls, transfer start/stop.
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

struct SwDeviceSlot {
	struct SwWgnInfo *info;
	int openCount;
};

/* command block the start_transfer ioctl forwards to the driver */
struct SwWgnPreReq {
	uint8_t leadByte;	/* +0x00 */
	uint8_t streamId;	/* +0x01 */
	uint8_t modeByte;	/* +0x02 */
	uint8_t resultCode;	/* +0x03 */
	uint8_t paramBytes[8];	/* +0x04 */
	uint32_t route;		/* +0x0C */
	uint32_t syncLen;	/* +0x10 */
	uint8_t statusByte;	/* +0x14 */
} __attribute__((packed));

/* the callback adapter: the first word owns the WGN info at +4 */
struct SwWgnCallbackContext {
	void *owner;
	struct SwWgnInfo *info;
};

#define SW_IS_VALID_ROUTE(r) ( \
	(r) == 0x10010002u || (r) == 0x10040002u || (r) == 0x10080002u || \
	(r) == 0x10100002u || (r) == 0x10200002u || (r) == 0x10400002u || \
	(r) == 0x10800002u || (r) == 0x11000002u || (r) == 0x12000002u || \
	(r) == 0x50010001u || (r) == 0x50010004u || (r) == 0x50010008u || \
	(r) == 0x50010010u || (r) == 0x50010020u || (r) == 0x50010040u || \
	(r) == 0x50010080u || (r) == 0x50010100u || (r) == 0x50010200u || \
	(r) == 0x50040001u || (r) == 0x50080001u || (r) == 0x50100001u || \
	(r) == 0x50200001u || (r) == 0x50400001u || (r) == 0x50800001u || \
	(r) == 0x51000001u || (r) == 0x52000001u || (r) == 0x90020001u || \
	(r) == 0x90020004u || (r) == 0x90020008u || (r) == 0x90020010u || \
	(r) == 0x90020020u || (r) == 0x90020040u || (r) == 0x90020080u || \
	(r) == 0x90020100u || (r) == 0x90020200u)

uint32_t g_swWgnLogMask;

static struct SwDeviceSlot g_swDevices[1];

static struct SwFilePrivate *g_swOpenFds[4];

int swCheckFd(int fd)
{
	int valid = 0;

	if ((fd & ~0xFFF) == 0xA000 && (fd & 0xFFF) < 4)
		valid = 1;
	return valid;
}

int swIoctl(int fd, uint32_t cmd, void *arg, uint32_t argLen)
{
	struct SwFilePrivate *priv;

	if (!swCheckFd(fd)) {
		swMwTrace("sw: sw_ioctl invalid fd(%d)\n", fd);
		return 11;
	}
	priv = g_swOpenFds[fd & 0xFFF];
	if (priv == NULL) {
		swMwTrace("sw: sw_ioctl invalid pdata\n");
		return 11;
	}
	if (priv->wgnInfo == NULL) {
		swMwTrace("sw: sw_ioctl invalid fd(%d,%p)\n", fd, NULL);
		return 11;
	}
	if (priv->closing != 0) {
		swMwTrace("sw: sw_ioctl close in progress\n");
		return 11;
	}
	if (((cmd >> 8) & 0xFFu) != 'x') {
		swMwTrace("sw: sw_ioctl illegal ioctl magic: %02x -> %02x\n",
			  'x', (cmd >> 8) & 0xFFu);
		return 12;
	}
	return swDispatchIoctl(priv, cmd, (unsigned char *)arg, argLen);
}

int swOpen(const char *devName)
{
	int idx;
	int fd = -1;
	struct SwWgnInfo *info = NULL;
	struct SwFilePrivate *priv = NULL;
	unsigned char depInitArg[4];
	struct SwInfo *swInfo = NULL;

	for (idx = 0; idx < 1; ++idx) {
		info = g_swDevices[idx].info;
		if (info != NULL)
			break;
	}
	if (idx == 1) {
		int ret;

		for (idx = 0; idx < 1 && g_swDevices[idx].info != NULL; ++idx)
			;
		if (idx > 0) {
			swMwTrace("sw: sw_open: no space to load wagner device\n");
			return -1;
		}
		ret = swDepInitLib(depInitArg, &swInfo);
		if (ret != 0) {
			swMwTrace("sw: sw_open: sw_dep_init_lib error %d\n", ret);
			return -1;
		}
		info = swInfo->wgnInfo;
		info->devIndex = (unsigned char)idx;
		g_swDevices[idx].info = info;
		g_swDevices[idx].openCount = 0;
		swAllocPrivateData(info, &priv);
	} else {
		if (g_swDevices[idx].openCount >= 4) {
			swMwTrace("sw: sw_open: max open count exceeded %d\n",
				  g_swDevices[idx].openCount);
			return -1;
		}
		swAllocPrivateData(info, &priv);
	}

	if (priv != NULL) {
		int slot = 4 * idx + g_swDevices[idx].openCount;

		g_swOpenFds[slot] = priv;
		fd = slot | 0xA000;
		++g_swDevices[idx].openCount;
	} else {
		fd = -1;
		if (g_swDevices[idx].openCount == 0) {
			g_swDevices[idx].info = NULL;
			swDepFiniLib(info->swInfo->depCore);
		}
	}
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: sw_open: devname=%s retval=%d\n", devName, fd);
	return fd;
}

int swClose(int fd)
{
	struct SwFilePrivate *priv;
	struct SwWgnInfo *info;

	if (!swCheckFd(fd)) {
		swMwTrace("sw: sw_close invalid fd(%d)\n", fd);
		return -1;
	}
	priv = g_swOpenFds[fd & 0xFFF];
	g_swOpenFds[fd & 0xFFF] = NULL;
	if (priv == NULL) {
		swMwTrace("sw: sw_close invalid fd (pdata==NULL)\n");
		return -1;
	}
	info = priv->wgnInfo;
	if (info == NULL) {
		swMwTrace("sw: sw_close invalid fd(%d,%p)\n", fd, NULL);
		return -1;
	}
	if (info->devIndex != 0 || g_swDevices[0].info != info) {
		swMwTrace("sw: sw_close ioctl invalid fd(%d)\n", fd);
		return -1;
	}
	swDoRelease(priv);
	if (--g_swDevices[0].openCount == 0) {
		g_swDevices[0].info = NULL;
		swDepFiniLib(info->swInfo->depCore);
	}
	return 0;
}

/* unlink a node from its list */
static void swListUnlink(struct SwListNode *node)
{
	struct SwListNode *prev = node->prev;
	struct SwListNode *next = node->next;

	prev->next = next;
	next->prev = prev;
}

static void swCleanupResetState(struct SwWgnInfo *info, struct SwFilePrivate *priv)
{
	int s, p;
	struct SwListNode *node;
	struct SwListNode *next;

	for (s = 0; s < SW_MAX_STREAMS; ++s) {
		for (p = 0; p < 2; ++p) {
			struct SwDmaPort *port = &info->stream[s].port[p];

			if ((port->stateFlags & 2u) != 0)
				swUnmapDmaPort(info, port);
			swResetDmaPort(info, port);
		}
	}
	node = priv->cdevList.next;
	while (node != &priv->cdevList) {
		struct SwCdevRefNode *entry = (struct SwCdevRefNode *)node;

		next = node->next;
		info->cdevRefCnt[entry->cdevId] -= entry->refCount;
		if (info->cdevRefCnt[entry->cdevId] <= 0) {
			info->cdevRefCnt[entry->cdevId] = 0;
			swExecCommand(info, 0x80047833u, (void *)(uintptr_t)entry->cdevId, 0, NULL);
		}
		swListUnlink(node);
		swFreeMem(info, entry, sizeof(*entry));
		node = next;
	}
}

int swResetWagner(struct SwWgnInfo *info, struct SwFilePrivate *priv)
{
	int idle = 0;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: reset_wagner:\n");
	if (info->stream[0].route == 0 && swStreamDoneCheck(info, 0) == 0)
		idle = 1;
	if (!idle) {
		swMwTrace("sw: WAGNER_IOC_RST_WAGNER, device busy\n");
		return 9;
	}
	swCleanupResetState(info, priv);
	swWgnReset(info->wgnCtx);
	swDepCoreResetWrap(info->swInfo);
	swFiniWgnInfo(info);
	swInitWgnInfo(info);
	return 0;
}

int swDispatchIoctl(struct SwFilePrivate *priv, uint32_t cmd, unsigned char *arg, uint32_t argLen)
{
	struct SwWgnInfo *info = priv->wgnInfo;
	int cmdStatus = 0;

	switch (cmd) {
	case 0xC0017816u:
		return swIoctlStopTransfer(info, arg, 0, priv);
	case 0xC00878BCu:
		return swIoctlGenCdev(info, 0xC00878BCu, arg, argLen, priv);
	case 0xC00878D0u:
		return swIoctlGenCdev(info, 0xC00878D0u, arg, argLen, priv);
	case 0xC0507817u:
		return swIoctlSyncTrans(info, arg, priv);
	case 0xC4B07814u:
		return swIoctlStartTransfer(info, priv, arg);
	case 0x800C7818u:
		return swIoctlMovEndp(info, arg);
	case 0x80087888u:
		if (argLen < 0x14u || arg[0] != 0)
			return 11;
		info->tsifMode[arg[0]] = arg[15];
		return 0;
	case 0x80047833u:
		return swIoctlDelCdev(info, priv, *(uint32_t *)arg);
	case 0x8004781Au:
		return 0;
	case 0x80047819u:
		return swIoctlSetLast(info, (unsigned char)*(uint32_t *)arg);
	case 0x20007800u:
		return swResetWagner(info, priv);
	default:
		swExecCommand(info, cmd, arg, argLen, &cmdStatus);
		if (cmdStatus == 27) {
			swMwTrace("sw: command(%08x) return error(%08x)\n", cmd, 27);
			return 15;
		}
		if (cmdStatus != 0) {
			swMwTrace("sw: command(%08x) return error(%08x)\n", cmd, cmdStatus);
			return 4;
		}
		return 0;
	}
}

int swExecCommand(struct SwWgnInfo *info, uint32_t cmd, void *arg, uint32_t argLen, int *outStatus)
{
	int ret;

	swDepMutexLockRaw(&info->cmdMutex);
	ret = swWgnCommand(info->wgnCtx, cmd, arg, argLen);
	if (outStatus != NULL)
		*outStatus = ret;
	swDepMutexUnlockRaw(&info->cmdMutex);
	return 0;
}

static void swListAddTail(struct SwListNode *node, struct SwListNode *head)
{
	struct SwListNode *prev = head->prev;

	head->prev = node;
	node->next = head;
	node->prev = prev;
	prev->next = node;
}

static int swIoctlGenCdev(struct SwWgnInfo *info, uint32_t cmd, unsigned char *arg,
			  uint32_t argLen, struct SwFilePrivate *priv)
{
	int cmdStatus = 0;
	int ret;
	uint32_t cdevId;
	struct SwListNode *node;
	struct SwCdevRefNode *found = NULL;

	ret = swExecCommand(info, cmd, arg, argLen, &cmdStatus);
	if (ret != 0)
		return ret;
	if (cmdStatus != 0) {
		swMwTrace("sw: WAGNER_IOC_GEN_[SRC/SINK]CDEV(%08x) return error(%08x)\n",
			  cmd, cmdStatus);
		return 4;
	}
	if (arg[2] != 0)
		return 0;
	cdevId = arg[0];
	if (cdevId >= SW_MAX_CDEVS) {
		swMwTrace("sw: WAGNER_IOC_GEN_[SRC/SINK]CDEV content device ID(%d) >= %d\n",
			  cdevId, SW_MAX_CDEVS);
		swExecCommand(info, 0x80047833u, (void *)(uintptr_t)cdevId, 0, NULL);
		return 2;
	}
	for (node = priv->cdevList.next; node != &priv->cdevList; node = node->next) {
		struct SwCdevRefNode *entry = (struct SwCdevRefNode *)node;

		if (entry->cdevId == cdevId) {
			found = entry;
			break;
		}
	}
	if (found == NULL) {
		struct SwCdevRefNode *entry = (struct SwCdevRefNode *)swAllocMem(info, sizeof(*entry), 0);

		if (entry == NULL) {
			swMwTrace("sw: WAGNER_IOC_GEN_[SRC/SINK]CDEV alloc list fail\n");
			swExecCommand(info, 0x80047833u, (void *)(uintptr_t)cdevId, 0, NULL);
			return 7;
		}
		entry->cdevId = cdevId;
		entry->refCount = 1;
		swListAddTail(&entry->link, &priv->cdevList);
	} else {
		++found->refCount;
	}
	++info->cdevRefCnt[cdevId];
	return 0;
}

static void swListRemoveNode(struct SwListNode *node)
{
	struct SwListNode *prev = node->prev;
	struct SwListNode *next = node->next;

	prev->next = next;
	next->prev = prev;
}

static int swIoctlDelCdev(struct SwWgnInfo *info, struct SwFilePrivate *priv, uint32_t cdevId)
{
	struct SwListNode *node;
	struct SwCdevRefNode *found = NULL;
	int cmdStatus = 0;

	if (cdevId >= SW_MAX_CDEVS) {
		swMwTrace("sw: WAGNER_IOC_DEL_CDEV content device ID(%d) < 0(or >= %d)\n",
			  cdevId, SW_MAX_CDEVS);
		return 13;
	}
	for (node = priv->cdevList.next; node != &priv->cdevList; node = node->next) {
		struct SwCdevRefNode *entry = (struct SwCdevRefNode *)node;

		if (entry->cdevId == cdevId) {
			found = entry;
			break;
		}
	}
	if (found == NULL) {
		swMwTrace("sw: WAGNER_IOC_DEL_CDEV No such content device ID(%d)\n", cdevId);
		return 11;
	}
	if (info->cdevRefCnt[cdevId] - 1 > 0) {
		--info->cdevRefCnt[cdevId];
	} else {
		int ret = swExecCommand(info, 0x80047833u, (void *)(uintptr_t)cdevId, 0, &cmdStatus);

		if (ret != 0)
			return ret;
		if (cmdStatus != 0) {
			swMwTrace("sw: WAGNER_IOC_DEL_CDEV return  error(%08x)\n", cmdStatus);
			return 4;
		}
		info->cdevRefCnt[cdevId] = 0;
	}
	if (found->refCount - 1 > 0) {
		--found->refCount;
	} else {
		swListRemoveNode(&found->link);
		swFreeMem(info, found, sizeof(*found));
	}
	return 0;
}

int swStreamDoneCheck(struct SwWgnInfo *info, unsigned char streamId)
{
	int p;

	for (p = 0; p < 2; ++p) {
		struct SwDmaPort *port = &info->stream[streamId].port[p];

		if (port->doneHead != NULL && (port->stateFlags & 0x400u) == 0)
			return -1;
	}
	return 0;
}

void swFreeStreamResource(struct SwWgnInfo *info, int streamId)
{
	unsigned char param[4];

	swFreeStreamWrap(info->swInfo, (unsigned char)streamId);
	memset(param, 0, sizeof(param));
	param[0] = (unsigned char)streamId;
	swExecCommand(info, 0xC0017816u, param, sizeof(param), NULL);
}

void swMarkPortDone(struct SwWgnInfo *info, unsigned char streamId, int portIdx,
		    struct SwFilePrivate *priv)
{
	struct SwStreamState *st = &info->stream[streamId];
	struct SwDmaPort *port = &st->port[portIdx];

	port->stateFlags |= 0x400u;
	if (port->direction == 1)
		info->stats.txStat[streamId].state = 0;
	else
		info->stats.rxStat[streamId].state = 0;

	while (port->doneHead != NULL) {
		struct SwDmaDoneInfo *node = port->doneHead;

		port->doneHead = node->next;
		swRecycleDoneInfo(port, node);
	}
	swFreeDonePool(info, port);
	if (swStreamDoneCheck(info, streamId) == 0) {
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: reports done #%d\n", streamId);
		priv->active[streamId] = 0;
		info->stats.active[streamId] = 0;
		if (st->route == 0)
			swFreeStreamResource(info, streamId);
	}
}

static int swCheckStartTransParam(struct SwWgnInfo *info, unsigned char *param)
{
	struct SdiStreamStartReq *req = (struct SdiStreamStartReq *)param;
	uint32_t route = req->streamType;
	int tsif = 0;

	if ((route & 0x10000000u) == 0) {
		switch (route) {
		case 0x00020400u:
			route = 0x10010002u;
			break;
		case 0x00080400u:
			route = 0x10040002u;
			break;
		case 0x00110400u:
			route = 0x10080002u;
			break;
		case 0x40020200u:
			route = 0x50010001u;
			break;
		case 0x40020800u:
		case 0x40021100u:
			route = 0x50010004u;
			break;
		case 0x40080200u:
			route = 0x50040001u;
			break;
		case 0x40110200u:
			route = 0x50080001u;
			break;
		case 0x80040200u:
			route = 0x90020001u;
			break;
		case 0x80040800u:
			route = 0x90020004u;
			break;
		case 0x80041100u:
			route = 0x90020008u;
			break;
		default:
			swMwTrace("sw: WAGNER_IOC_STT_TRANS illegal route(0x%08x)\n", route);
			return 11;
		}
		req->streamType = route;
	} else if (!SW_IS_VALID_ROUTE(route)) {
		swMwTrace("sw: WAGNER_IOC_STT_TRANS illegal route(0x%08x)\n", route);
		return 11;
	}

	if ((route & 0x03FC0000u) != 0) {
		uint32_t inBits = route & 0x03FC0000u;

		switch (inBits) {
		case 0x02000000u:
			tsif = 7;
			break;
		case 0x01000000u:
			tsif = 6;
			break;
		case 0x00800000u:
			tsif = 5;
			break;
		case 0x00400000u:
			tsif = 4;
			break;
		case 0x00200000u:
			tsif = 3;
			break;
		case 0x00100000u:
			tsif = 2;
			break;
		default:
			tsif = (inBits == 0x00080000u) ? 1 : 0;
			break;
		}
	} else if ((route & 0x03FCu) != 0) {
		uint32_t outBits = route & 0x03FCu;
		int s;

		switch (outBits) {
		case 0x200u:
			tsif = 7;
			break;
		case 0x100u:
			tsif = 6;
			break;
		case 0x80u:
			tsif = 5;
			break;
		case 0x40u:
			tsif = 4;
			break;
		case 0x20u:
			tsif = 3;
			break;
		case 0x10u:
			tsif = 2;
			break;
		default:
			tsif = (outBits == 8u) ? 1 : 0;
			break;
		}
		for (s = 0; s < SW_MAX_STREAMS; ++s) {
			if ((info->stream[s].route & 0x03FCu) == outBits) {
				swMwTrace("sw: WAGNER_IOC_STT_TRANS, out TS/IF(%d) conflicts\n",
					  tsif);
				return 11;
			}
		}
	}

	if (tsif > 0) {
		swMwTrace("sw: WAGNER_IOC_STT_TRANS, max tsif exceeded\n");
		return 11;
	}
	if ((route & 2u) != 0) {
		unsigned char encMode = param[92];

		switch (encMode) {
		case 0:
		case 2:
		case 4:
		case 6:
		case 8:
		case 0x0A:
		case 0x0C:
		case 0xFF:
			if ((int)req->port[0].syncLen > 0x08000000) {
				swMwTrace("sw: WAGNER_IOC_STT_TRANS, illegal sync_len(0x%08x)\n",
					  req->port[0].syncLen);
				return 11;
			}
			break;
		default:
			swMwTrace("sw: WAGNER_IOC_STT_TRANS, illegal enc_mode(0x%02x)\n", encMode);
			return 11;
		}
	}
	if (param[89] == 1) {
		swMwTrace("sw: WAGNER_IOC_STT_TRANS, PS not supported\n");
		return 11;
	}
	return tsif;
}

static int swIoctlStartTransfer(struct SwWgnInfo *info, struct SwFilePrivate *priv,
				unsigned char *param)
{
	int tsif;
	unsigned char preReq[24];
	struct SdiStreamStartReq *req = (struct SdiStreamStartReq *)param;
	struct SwWgnPreReq *pre = (struct SwWgnPreReq *)preReq;
	int cmdStatus = 0;
	unsigned char streamId;
	struct SwStreamState *st;
	int p, ret;

	tsif = swCheckStartTransParam(info, param);
	if (tsif < 0)
		return tsif;

	memset(preReq, 0, sizeof(preReq));
	pre->leadByte = req->sessionId;
	pre->modeByte = req->hasIv;
	if (pre->modeByte != 0)
		memcpy(pre->paramBytes, req->iv, 8);
	pre->route = req->streamType;
	pre->syncLen = req->port[0].syncLen;
	pre->statusByte = req->cciInfo[1];

	swExecCommand(info, 0xC4B07814u, preReq, sizeof(preReq), &cmdStatus);
	if (cmdStatus != 0) {
		if (cmdStatus == 4)
			return 7;
		if (cmdStatus == 3)
			return 6;
		return 11;
	}

	req->lifetimeMin = pre->resultCode;
	streamId = pre->streamId;
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: start_transfer %d\n", streamId);

	st = &info->stream[streamId];
	st->route = req->streamType;
	st->lastCount = 0;
	st->flags = 0;
	for (p = 0; p < 2; ++p)
		swResetDmaPort(info, &st->port[p]);
	swClearDepStream(info->swInfo, streamId);

	ret = swSetupAllDmacs(info, priv, streamId, st->route, (const uint32_t *)param);
	if (ret != 0) {
		st->route = 0;
		return ret;
	}

	ret = swDepPrepareTrans(info->swInfo, param, info->tsifMode[tsif], streamId);
	if (ret != 0) {
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: dep_prepare/start_trans: error %d\n", ret);
		for (p = 0; p < 2; ++p) {
			if ((st->port[p].stateFlags & 2u) != 0) {
				swMarkDmaDone(info, streamId, p);
				swPostDoneDma(info, streamId, p, priv);
				swMarkPortDone(info, streamId, p, priv);
			}
		}
		st->route = 0;
		return ret;
	}

	info->stats.route[streamId] = st->route;
	info->stats.active[streamId] = 1;
	memset(&info->stats.rxStat[streamId], 0, sizeof(info->stats.rxStat[streamId]));
	memset(&info->stats.txStat[streamId], 0, sizeof(info->stats.txStat[streamId]));
	if ((st->txDmapNo & 0x80) != 0) {
		info->stats.txStat[streamId].state = 2;
		++info->stats.txStat[streamId].startCount;
	}
	if ((st->rxDmapNo & 0x80) != 0) {
		info->stats.rxStat[streamId].state = 2;
		++info->stats.rxStat[streamId].startCount;
	}
	param[1] = streamId;
	priv->active[streamId] = 1;
	priv->started[streamId] = 1;
	st->flags |= 1u;
	return 0;
}

int swIoctlStopTransfer(struct SwWgnInfo *info, const unsigned char *arg, int force,
			       struct SwFilePrivate *priv)
{
	unsigned char streamId = arg[0];
	struct SwStreamState *st;
	struct SwDmaPort *locked0;
	struct SwDmaPort *locked1;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: stop_transfer: %d force=%d\n", streamId, force);
	if (streamId != 0) {
		swMwTrace("sw: WAGNER_IOC_STP_TRANS, illegal stream#%d\n", streamId);
		return 11;
	}
	if (priv->started[0] == 0)
		swMwTrace("sw: WAGNER_IOC_STP_TRANS, stream#%d isn't started with this file descriptor: pdata = %p\n",
			  0, priv);

	st = &info->stream[0];
	if ((st->flags & 2u) != 0) {
		swMwTrace("sw: WAGNER_IOC_STP_TRANS, stream#%d: already call WAGNER_IOC_STP_TRANS ioctl\n",
			  0);
		return 12;
	}

	locked0 = ((st->port[0].stateFlags & 1u) == 0) ? &st->port[0] : NULL;
	if (locked0 != NULL)
		swDepMutexLockRaw(&locked0->opMutex);
	locked1 = ((st->port[1].stateFlags & 1u) == 0) ? &st->port[1] : NULL;
	if (locked1 != NULL)
		swDepMutexLockRaw(&locked1->opMutex);

	swStopStreamWrap(info->swInfo, 0);
	if ((st->route & 0x30000u) != 0) {
		int txPortIdx = ((st->route & 0x20000u) == 0) ? 1 : 0;
		struct SwDmaPort *txPort = &st->port[txPortIdx];

		if ((txPort->stateFlags & 0x10u) != 0) {
			if ((txPort->stateFlags & 0x200u) == 0)
				swPostDoneDma(info, 0, txPortIdx, priv);
		} else if (st->lastCount != 0 && (g_swWgnLogMask & 1u) != 0) {
			swMwTrace("sw: WAGNER_IOC_STP_TRANS #%d not DMA_DONE yet after set last\n", 0);
		}
	}

	st->flags |= 2u;
	if ((st->flags & 4u) != 0) {
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: Free Stream #%d\n", 0);
		st->route = 0;
		priv->started[0] = 0;
		info->stats.route[0] = 0;
		if (swStreamDoneCheck(info, 0) == 0)
			swFreeStreamResource(info, 0);
	}

	if (locked0 != NULL)
		swDepMutexUnlockRaw(&locked0->opMutex);
	if (locked1 != NULL)
		swDepMutexUnlockRaw(&locked1->opMutex);
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: stop_transfer: done\n");
	return 0;
}

int swQueryStreamNc(struct SwWgnInfo *info, unsigned char streamId, void *outNc)
{
	unsigned char req[12];
	int cmdStatus = 0;
	int ret;

	memset(req, 0, sizeof(req));
	req[0] = streamId;
	ret = swExecCommand(info, 0xC0507817u, req, sizeof(req), &cmdStatus);
	if (ret != 0)
		return ret;
	if (cmdStatus != 0) {
		swMwTrace("sw: SYC_TRANS command(%08x) return error(%08x)\n",
			  0xC0507817u, cmdStatus);
		return 4;
	}
	memcpy(outNc, req + 4, 8);
	return 0;
}

int swRxErrCallbackEntry(struct SwWgnCallbackContext *context,
	unsigned char streamId)
{
	return swRxErrCallback(context->info, streamId);
}
