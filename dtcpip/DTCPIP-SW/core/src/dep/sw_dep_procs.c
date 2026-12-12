/*
 * DTCPIP-SW "sw dep:" stream processors and AES crypto state machine
 *: the 12 pipeline processors (4 AES stages, 2 TS/PMT opt-parsers,
 * CCI tagger, input queue, output DMA sink, ringbuf source/sink, TS 188<->192 converter)
 * and the shared SwDepAesProc addreq/endreq engine.
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include "sw_dep_internal.h"

struct SwDepKeyInfoOut {
	int enableEncrypt;		/* 0x00 */
	unsigned char key[16];		/* 0x04 */
	unsigned char iv[16];		/* 0x14 */
	unsigned int pcpPayloadSize;	/* 0x24 */
};

/* ---- Forward declarations of shared SwDepAesProc helpers ---- */

static void swDepAesEngineInit(struct SwDepAesProc *eng, struct SwDepProc *proc,
			       int isEncrypt, int isPcp);
static int swDepAesEngineFini(struct SwDepAesProc *eng);
static int swDepAesEngineOpen(struct SwDepAesProc *eng, unsigned char dstQueueId, void *config);
static void swDepAesEngineSetKey(struct SwDepAesProc *eng, unsigned char enabled,
				 const void *key, const void *iv);
static void swDepAesEngineSetLen(struct SwDepAesProc *eng, unsigned int len);
static void swDepAesEngineResetChunk(struct SwDepAesProc *eng);
static unsigned char swDepAesEngineGetCci(const struct SwDepAesProc *eng);
static void swDepAesEngineSetCci(struct SwDepAesProc *eng, unsigned char cci);
static void swDepAesEngineResetIv(struct SwDepAesProc *eng);
static void swDepAesEnginePush(struct SwDepAesProc *eng, struct SwDepMsg *msg);
static unsigned int swDepAesEngineLastOutLen(const struct SwDepAesProc *eng);
static int swDepAesEngineState(const struct SwDepAesProc *eng);
static void swDepAesEngineStepIdle(struct SwDepAesProc *eng, int *cont);
static void swDepAesEngineStepWaitHdr(struct SwDepAesProc *eng, int *cont);
static void swDepAesEngineStepStart(struct SwDepAesProc *eng, const void *hdr, size_t hdrLen,
				    int *cont);
static void swDepAesEngineStepRun(struct SwDepAesProc *eng, int *cont);
static void swDepAesEngineStepFlush(struct SwDepAesProc *eng, int flushDst, int *cont);
static void swDepAesEngineStepEos(struct SwDepAesProc *eng, int *cont);
static void swDepAesEngineDump(struct SwDepAesProc *eng);
static int swDepAesHwCallNotify(struct SwDepAesHw *hw, int event);
static const char *swDepAesEngineStateName(const struct SwDepAesProc *eng);

/* ---- 1. AES Enc 1 processor ---- */

static const char *swDepProcAesEnc1Name(struct SwDepProc *proc)
{
	(void)proc;
	return "";
}

static int swDepProcAesEnc1Init(struct SwDepProc *proc)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;

	swDepAesEngineInit(&self->engine, proc, 0, 0);
	return 0;
}

static void swDepProcAesEnc1Fini(struct SwDepProc *proc)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;

	swDepAesEngineFini(&self->engine);
}

static int swDepProcAesEnc1Open(struct SwDepProc *proc, unsigned char dstQueueId, void *config)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;
	const unsigned char *cfg = (const unsigned char *)config;
	unsigned int enableFlag;
	unsigned int chunkLen;
	int status;

	status = swDepAesEngineOpen(&self->engine, dstQueueId, config);
	if (status != 0)
		return status;
	memcpy(&enableFlag, cfg + 36, sizeof(enableFlag));
	memcpy(&chunkLen, cfg + 72, sizeof(chunkLen));
	swDepAesEngineSetKey(&self->engine, enableFlag == 1u ? 1u : 0u, cfg + 40, cfg + 56);
	swDepAesEngineSetLen(&self->engine, chunkLen);
	return 0;
}

static void swDepProcAesEnc1Close(struct SwDepProc *proc)
{
	(void)proc;
}

static void swDepProcAesEnc1Push(struct SwDepProc *proc, struct SwDepMsg *msg)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;

	swDepAesEnginePush(&self->engine, msg);
}

static void swDepProcAesEnc1Run(struct SwDepProc *proc)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;
	int cont = 1;

	do {
		switch (swDepAesEngineState(&self->engine)) {
		case 0:
			swDepAesEngineStepIdle(&self->engine, &cont);
			break;
		case 1:
			swDepAesEngineStepWaitHdr(&self->engine, &cont);
			break;
		case 2:
			swDepAesEngineStepStart(&self->engine, NULL, 0, &cont);
			break;
		case 3:
			swDepAesEngineStepRun(&self->engine, &cont);
			break;
		case 4:
			swDepAesEngineStepFlush(&self->engine, 0, &cont);
			swDepAesEngineResetIv(&self->engine);
			break;
		case 5:
			swDepAesEngineStepEos(&self->engine, &cont);
			break;
		default:
			cont = 0;
			break;
		}
	} while (cont != 0);
}

static int swDepProcAesEnc1Ctrl(struct SwDepProc *proc, int cmd, void *arg)
{
	(void)proc;
	(void)cmd;
	(void)arg;
	return 0;
}

static void swDepProcAesEnc1Dump(struct SwDepProc *proc)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;

	swDepProcDumpHeader(proc);
	swDepAesEngineDump(&self->engine);
	swMwTrace("sw dep:<msgmgr mqueueid_dst>\n");
}

static const struct SwDepProcVtable g_swDepProcAesEnc1Vtable = {
	swDepProcAesEnc1Name, swDepProcAesEnc1Init, swDepProcAesEnc1Fini,
	swDepProcAesEnc1Open, swDepProcAesEnc1Close, swDepProcAesEnc1Push,
	swDepProcAesEnc1Run, swDepProcAesEnc1Ctrl, swDepProcAesEnc1Dump,
};

const struct SwDepProcVtable *swDepProcAesEnc1Vtable(void)
{
	return &g_swDepProcAesEnc1Vtable;
}

/* ---- 2. AES Enc 2 processor ---- */

static const char *swDepProcAesEnc2Name(struct SwDepProc *proc)
{
	(void)proc;
	return "";
}

static int swDepProcAesEnc2Init(struct SwDepProc *proc)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;

	swDepAesEngineInit(&self->engine, proc, 1, 0);
	return 0;
}

static void swDepProcAesEnc2Fini(struct SwDepProc *proc)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;

	swDepAesEngineFini(&self->engine);
}

static int swDepProcAesEnc2Open(struct SwDepProc *proc, unsigned char dstQueueId, void *config)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;
	const unsigned char *cfg = (const unsigned char *)config;
	unsigned int enableFlag;
	unsigned int chunkLen;
	int status;

	status = swDepAesEngineOpen(&self->engine, dstQueueId, config);
	if (status != 0)
		return status;
	memcpy(&enableFlag, cfg + 76, sizeof(enableFlag));
	memcpy(&chunkLen, cfg + 112, sizeof(chunkLen));
	swDepAesEngineSetKey(&self->engine, enableFlag == 1u ? 1u : 0u, cfg + 80, cfg + 96);
	swDepAesEngineSetLen(&self->engine, chunkLen);
	return 0;
}

static void swDepProcAesEnc2Close(struct SwDepProc *proc)
{
	(void)proc;
}

static void swDepProcAesEnc2Push(struct SwDepProc *proc, struct SwDepMsg *msg)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;

	swDepAesEnginePush(&self->engine, msg);
}

static void swDepProcAesEnc2Run(struct SwDepProc *proc)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;
	int cont = 1;

	do {
		switch (swDepAesEngineState(&self->engine)) {
		case 0:
			swDepAesEngineStepIdle(&self->engine, &cont);
			break;
		case 1:
			swDepAesEngineStepWaitHdr(&self->engine, &cont);
			break;
		case 2:
			swDepAesEngineStepStart(&self->engine, NULL, 0, &cont);
			break;
		case 3:
			swDepAesEngineStepRun(&self->engine, &cont);
			break;
		case 4:
			swDepAesEngineStepFlush(&self->engine, 0, &cont);
			swDepAesEngineResetIv(&self->engine);
			break;
		case 5:
			swDepAesEngineStepEos(&self->engine, &cont);
			break;
		default:
			cont = 0;
			break;
		}
	} while (cont != 0);
}

static int swDepProcAesEnc2Ctrl(struct SwDepProc *proc, int cmd, void *arg)
{
	(void)proc;
	(void)cmd;
	(void)arg;
	return 0;
}

static void swDepProcAesEnc2Dump(struct SwDepProc *proc)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;

	swDepProcDumpHeader(proc);
	swDepAesEngineDump(&self->engine);
	swMwTrace("sw dep:<msgmgr mqueueid_dst>\n");
}

static const struct SwDepProcVtable g_swDepProcAesEnc2Vtable = {
	swDepProcAesEnc2Name, swDepProcAesEnc2Init, swDepProcAesEnc2Fini,
	swDepProcAesEnc2Open, swDepProcAesEnc2Close, swDepProcAesEnc2Push,
	swDepProcAesEnc2Run, swDepProcAesEnc2Ctrl, swDepProcAesEnc2Dump,
};

const struct SwDepProcVtable *swDepProcAesEnc2Vtable(void)
{
	return &g_swDepProcAesEnc2Vtable;
}

/* ---- 3. AES Dec + PCP header processor ---- */

static const char *swDepProcAesDecHdrName(struct SwDepProc *proc)
{
	(void)proc;
	return "";
}

static int swDepProcAesDecHdrInit(struct SwDepProc *proc)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;

	swDepAesEngineInit(&self->engine, proc, 0, 1);
	return 0;
}

static void swDepProcAesDecHdrFini(struct SwDepProc *proc)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;

	swDepAesEngineFini(&self->engine);
}

static int swDepProcAesDecHdrOpen(struct SwDepProc *proc, unsigned char dstQueueId, void *config)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;
	int status;

	status = swDepAesEngineOpen(&self->engine, dstQueueId, config);
	return (status != 0) ? status : 0;
}

static void swDepProcAesDecHdrClose(struct SwDepProc *proc)
{
	(void)proc;
}

static void swDepProcAesDecHdrPush(struct SwDepProc *proc, struct SwDepMsg *msg)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;

	swDepAesEnginePush(&self->engine, msg);
}

static void swDepProcAesDecHdrPrepare(struct SwDepProcAesBase *self)
{
	const unsigned char *hdr = self->engine.hdrInfo;
	unsigned int enableFlag;
	unsigned int payloadLen;
	unsigned char emi;

	payloadLen = ((unsigned int)hdr[50] << 24) | ((unsigned int)hdr[51] << 16) |
		     ((unsigned int)hdr[52] << 8) | (unsigned int)hdr[53];
	emi = hdr[40] & 0x0Fu;
	memcpy(&enableFlag, hdr, sizeof(enableFlag));
	swDepAesEngineSetKey(&self->engine, enableFlag == 1u ? 1u : 0u, hdr + 4, hdr + 20);
	swDepAesEngineSetLen(&self->engine, payloadLen);
	swDepAesEngineSetCci(&self->engine, emi);
}

static void swDepProcAesDecHdrRun(struct SwDepProc *proc)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;
	int cont = 1;

	do {
		switch (swDepAesEngineState(&self->engine)) {
		case 0:
			swDepAesEngineStepIdle(&self->engine, &cont);
			break;
		case 1:
			swDepAesEngineStepWaitHdr(&self->engine, &cont);
			break;
		case 2:
			swDepProcAesDecHdrPrepare(self);
			swDepAesEngineStepStart(&self->engine, NULL, 0, &cont);
			break;
		case 3:
			swDepAesEngineStepRun(&self->engine, &cont);
			break;
		case 4:
			swDepAesEngineStepFlush(&self->engine, 0, &cont);
			swDepAesEngineResetChunk(&self->engine);
			break;
		case 5:
			swDepAesEngineStepEos(&self->engine, &cont);
			break;
		default:
			cont = 0;
			break;
		}
	} while (cont != 0);
}

static int swDepProcAesDecHdrCtrl(struct SwDepProc *proc, int cmd, void *arg)
{
	(void)proc;
	(void)cmd;
	(void)arg;
	return 0;
}

static void swDepProcAesDecHdrDump(struct SwDepProc *proc)
{
	struct SwDepProcAesBase *self = (struct SwDepProcAesBase *)proc;

	swDepProcDumpHeader(proc);
	swDepAesEngineDump(&self->engine);
	swMwTrace("sw dep:<msgmgr mqueueid_dst>\n");
}

static const struct SwDepProcVtable g_swDepProcAesDecHdrVtable = {
	swDepProcAesDecHdrName, swDepProcAesDecHdrInit, swDepProcAesDecHdrFini,
	swDepProcAesDecHdrOpen, swDepProcAesDecHdrClose, swDepProcAesDecHdrPush,
	swDepProcAesDecHdrRun, swDepProcAesDecHdrCtrl, swDepProcAesDecHdrDump,
};

const struct SwDepProcVtable *swDepProcAesDecHdrVtable(void)
{
	return &g_swDepProcAesDecHdrVtable;
}

/* ---- 4. AES Enc Key-Pool processor ---- */

static const char *swDepProcAesEncKeyName(struct SwDepProc *proc)
{
	(void)proc;
	return "";
}

static int swDepProcAesEncKeyInit(struct SwDepProc *proc)
{
	struct SwDepProcAesKey *self = (struct SwDepProcAesKey *)proc;

	swDepAesEngineInit(&self->engine, proc, 1, 1);
	return 0;
}

static void swDepProcAesEncKeyFini(struct SwDepProc *proc)
{
	struct SwDepProcAesKey *self = (struct SwDepProcAesKey *)proc;

	swDepAesEngineFini(&self->engine);
}

static int swDepProcAesEncKeyOpen(struct SwDepProc *proc, unsigned char dstQueueId, void *config)
{
	struct SwDepProcAesKey *self = (struct SwDepProcAesKey *)proc;
	const unsigned char *cfg = (const unsigned char *)config;
	int status;

	status = swDepAesEngineOpen(&self->engine, dstQueueId, config);
	if (status != 0)
		return status;
	self->keyState = 0;
	self->curEmi = cfg[8];
	self->bytesEncrypted = 0;
	self->pcpPayloadSize = 0;
	return 0;
}

static void swDepProcAesEncKeyClose(struct SwDepProc *proc)
{
	(void)proc;
}

static void swDepProcAesEncKeyPush(struct SwDepProc *proc, struct SwDepMsg *msg)
{
	struct SwDepProcAesKey *self = (struct SwDepProcAesKey *)proc;

	swDepAesEnginePush(&self->engine, msg);
}

static void swDepProcAesEncKeyPrepare(struct SwDepProcAesKey *self)
{
	unsigned char emi = swDepAesEngineGetCci(&self->engine);
	struct SwDepKeyInfoOut keyInfo;

	if (self->keyState == 1) {
		if (self->bytesEncrypted >= 0x08000000u) {
			self->keyState = 3;
			self->bytesEncrypted = 0;
		} else if (self->curEmi != emi) {
			self->keyState = 2;
		}
	}

	switch (self->keyState) {
	case 0:
		swDepStreamGetKey(self->base.stream, emi, 0, &keyInfo, self->pcpHeader);
		self->pcpPayloadSize = keyInfo.pcpPayloadSize;
		swDepAesEngineSetKey(&self->engine, keyInfo.enableEncrypt == 1 ? 1u : 0u,
				     keyInfo.key, keyInfo.iv);
		swDepAesEngineSetLen(&self->engine, self->pcpPayloadSize);
		self->keyState = 1;
		break;
	case 1:
		if (self->bytesEncrypted + self->pcpPayloadSize > 0x08000000u)
			swDepAesEngineSetLen(&self->engine, 0x08000000u - self->bytesEncrypted);
		else
			swDepAesEngineSetLen(&self->engine, self->pcpPayloadSize);
		swDepAesEngineResetIv(&self->engine);
		break;
	case 2:
		swDepStreamGetKey(self->base.stream, emi, 0, &keyInfo, self->pcpHeader);
		self->pcpPayloadSize = keyInfo.pcpPayloadSize;
		swDepAesEngineSetKey(&self->engine, keyInfo.enableEncrypt == 1 ? 1u : 0u,
				     keyInfo.key, keyInfo.iv);
		swDepAesEngineSetLen(&self->engine, self->pcpPayloadSize);
		self->curEmi = emi;
		self->keyState = 1;
		break;
	case 3:
		swDepStreamGetKey(self->base.stream, emi, 1, &keyInfo, self->pcpHeader);
		self->pcpPayloadSize = keyInfo.pcpPayloadSize;
		swDepAesEngineSetKey(&self->engine, keyInfo.enableEncrypt == 1 ? 1u : 0u,
				     keyInfo.key, keyInfo.iv);
		swDepAesEngineSetLen(&self->engine, self->pcpPayloadSize);
		self->keyState = 1;
		break;
	default:
		break;
	}
}

static void swDepProcAesEncKeyRun(struct SwDepProc *proc)
{
	struct SwDepProcAesKey *self = (struct SwDepProcAesKey *)proc;
	int cont = 1;

	do {
		switch (swDepAesEngineState(&self->engine)) {
		case 0:
			swDepAesEngineStepIdle(&self->engine, &cont);
			break;
		case 1:
			swDepAesEngineStepWaitHdr(&self->engine, &cont);
			break;
		case 2:
			swDepProcAesEncKeyPrepare(self);
			swDepAesEngineStepStart(&self->engine, self->pcpHeader, 14, &cont);
			break;
		case 3:
			swDepAesEngineStepRun(&self->engine, &cont);
			break;
		case 4:
			swDepAesEngineStepFlush(&self->engine, 1, &cont);
			self->bytesEncrypted += swDepAesEngineLastOutLen(&self->engine);
			swDepAesEngineResetChunk(&self->engine);
			break;
		case 5:
			swDepAesEngineStepEos(&self->engine, &cont);
			break;
		default:
			cont = 0;
			break;
		}
	} while (cont != 0);
}

static int swDepProcAesEncKeyCtrl(struct SwDepProc *proc, int cmd, void *arg)
{
	(void)proc;
	(void)cmd;
	(void)arg;
	return 0;
}

static void swDepProcAesEncKeyDump(struct SwDepProc *proc)
{
	struct SwDepProcAesKey *self = (struct SwDepProcAesKey *)proc;

	swDepProcDumpHeader(proc);
	swDepAesEngineDump(&self->engine);
	swMwTrace("sw dep:<msgmgr mqueueid_dst>\n");
}

static const struct SwDepProcVtable g_swDepProcAesEncKeyVtable = {
	swDepProcAesEncKeyName, swDepProcAesEncKeyInit, swDepProcAesEncKeyFini,
	swDepProcAesEncKeyOpen, swDepProcAesEncKeyClose, swDepProcAesEncKeyPush,
	swDepProcAesEncKeyRun, swDepProcAesEncKeyCtrl, swDepProcAesEncKeyDump,
};

const struct SwDepProcVtable *swDepProcAesEncKeyVtable(void)
{
	return &g_swDepProcAesEncKeyVtable;
}

/* ---- 5. Opt-parser RX processor ---- */

static const char *swDepProcOptParseRxName(struct SwDepProc *proc)
{
	(void)proc;
	return "";
}

static int swDepProcOptParseRxInit(struct SwDepProc *proc)
{
	(void)proc;
	return 0;
}

static void swDepProcOptParseRxFini(struct SwDepProc *proc)
{
	(void)proc;
}

static int swDepProcOptParseRxOpen(struct SwDepProc *proc, unsigned char dstQueueId, void *config)
{
	struct SwDepProcOptRx *self = (struct SwDepProcOptRx *)proc;
	const unsigned char *cfg = (const unsigned char *)config;
	unsigned int is192;

	(void)dstQueueId;
	swDepMsgQueueInit(&self->queue);
	self->pmtPid = 0xFFFFu;
	self->sawPmt = 0;
	self->emiMatched = 1;
	self->mismatchCount = 0;
	memcpy(&is192, cfg + 20, sizeof(is192));
	self->pktSize = (is192 != 0) ? 192u : 188u;
	self->tsOffset = (self->pktSize == 192u) ? 4u : 0u;
	self->curEmi = cfg[8];
	self->pmtEmi = cfg[8];
	self->partialLen = 0;
	self->heldMsg = NULL;
	swOptSectionInit(self->patSec);
	swOptSectionInit(self->pmtSec);
	swOptParseResultInit(self->parser);
	return 0;
}

static void swDepProcOptParseRxClose(struct SwDepProc *proc)
{
	struct SwDepProcOptRx *self = (struct SwDepProcOptRx *)proc;

	swOptParseResultFini(self->parser);
	swOptSectionFini(self->pmtSec);
	swOptSectionFini(self->patSec);
	swDepMsgQueueFini(&self->queue);
}

static void swDepProcOptParseRxPush(struct SwDepProc *proc, struct SwDepMsg *msg)
{
	struct SwDepProcOptRx *self = (struct SwDepProcOptRx *)proc;

	swDepMsgQueuePushTail(&self->queue, msg);
}

static void swDepProcOptParseRxCheckBoundary(struct SwDepProcOptRx *self)
{
	if (self->sawPmt != 0) {
		if (self->emiMatched != 0) {
			self->mismatchCount = 0;
		} else if (++self->mismatchCount > 2u) {
			swDepStreamNotifyError(self->base.stream, 0x08000000);
			self->mismatchCount = 0;
		}
	} else {
		if (self->mismatchCount != 0)
			++self->mismatchCount;
		if (self->mismatchCount > 2u) {
			swDepStreamNotifyError(self->base.stream, 0x08000000);
			self->mismatchCount = 0;
		}
	}
	self->emiMatched = 0;
	self->sawPmt = 0;
}

static void swDepProcOptParseRxHandleCci(struct SwDepProcOptRx *self, void *cciDesc,
					 unsigned char cci, unsigned char epn)
{
	self->pmtEmi = swOptCciToEemi(cci, epn);
	swDepStreamNotifyCci(self->base.stream, cciDesc, self->pmtEmi, self->curEmi);
	if (swOptCheckEemiCompatibility(self->curEmi, self->pmtEmi) != 0)
		self->emiMatched = 1;
	self->sawPmt = 1;
}

static void swDepProcOptParseRxPacket(struct SwDepProcOptRx *self, unsigned char *pkt)
{
	unsigned short pid = (unsigned short)(((pkt[1] & 0x1Fu) << 8) | pkt[2]);
	int complete = 0;
	unsigned char *secData = NULL;
	unsigned int secLen = 0;
	unsigned int errBits;

	if (pid == 0) {
		if (sw_opt_section_put(self->patSec, pkt, 188u, 0, &complete,
				       &secData, &secLen) != 0) {
			swOptSectionReset(self->patSec);
			return;
		}
		if (complete != 0) {
			unsigned short parsedPid;

			if (sw_opt_parser_parsepat(self->parser, secData, secLen) != 0) {
				memcpy(&errBits, self->parser + 16, sizeof(errBits));
				swDepStreamNotifyError(self->base.stream, (int)errBits);
				return;
			}
			memcpy(&parsedPid, self->parser, sizeof(parsedPid));
			if (parsedPid != 0xFFFFu)
				self->pmtPid = parsedPid;
		}
	} else if (pid == self->pmtPid) {
		if (sw_opt_section_put(self->pmtSec, pkt, 188u, 0, &complete,
				       &secData, &secLen) != 0) {
			swOptSectionReset(self->pmtSec);
			return;
		}
		if (complete != 0) {
			int hasCci;

			if (sw_opt_parser_parsepmt(self->parser, secData, secLen) != 0) {
				memcpy(&errBits, self->parser + 16, sizeof(errBits));
				swDepStreamNotifyError(self->base.stream, (int)errBits);
				return;
			}
			memcpy(&hasCci, self->parser + 4, sizeof(hasCci));
			if (hasCci != 0)
				swDepProcOptParseRxHandleCci(self, self->parser + 10,
							     self->parser[8], self->parser[9]);
		}
	}
}

static void swDepProcOptParseRxRun(struct SwDepProc *proc)
{
	struct SwDepProcOptRx *self = (struct SwDepProcOptRx *)proc;
	struct SwDepMsg *msg;

	while ((msg = swDepMsgQueuePop(&self->queue)) != NULL) {
		if ((msg->flags & 1u) != 0)
			swDepProcOptParseRxCheckBoundary(self);
		if (msg->type >= 2u && msg->type <= 6u) {
			unsigned char *cursor;
			unsigned int rem;

			self->curEmi = msg->cci;
			if (self->partialLen != 0) {
				unsigned int need = self->pktSize - self->partialLen;
				unsigned int take = (msg->len >= need) ? need : msg->len;

				memcpy(self->pktBuf + self->partialLen, msg->data, take);
				self->partialLen += take;
				if (self->partialLen == self->pktSize) {
					swDepProcOptParseRxPacket(self, self->pktBuf + self->tsOffset);
					if (self->heldMsg != NULL) {
						unsigned int prevLen = self->partialLen - take;
						unsigned char *heldTail =
							(unsigned char *)self->heldMsg->data +
							self->heldMsg->len - prevLen;

						memcpy(heldTail, self->pktBuf, prevLen);
						memcpy(msg->data, self->pktBuf + prevLen, take);
						swDepProcPush(self->base.nextProc, self->heldMsg);
						self->heldMsg = NULL;
					}
					self->partialLen = 0;
				}
				cursor = (unsigned char *)msg->data + take;
				rem = msg->len - take;
			} else {
				cursor = (unsigned char *)msg->data;
				rem = msg->len;
			}
			while (rem >= self->pktSize) {
				swDepProcOptParseRxPacket(self, cursor + self->tsOffset);
				cursor += self->pktSize;
				rem -= self->pktSize;
			}
			if (rem != 0) {
				memcpy(self->pktBuf, cursor, rem);
				self->partialLen = rem;
				self->heldMsg = msg;
				msg = NULL;
			}
		} else if (msg->type == 7u) {
			self->base.isEos = 1;
			self->partialLen = 0;
			if (self->heldMsg != NULL) {
				swDepProcPush(self->base.nextProc, self->heldMsg);
				self->heldMsg = NULL;
			}
		}
		if (msg != NULL)
			swDepProcPush(self->base.nextProc, msg);
	}
}

static int swDepProcOptParseRxCtrl(struct SwDepProc *proc, int cmd, void *arg)
{
	(void)proc;
	(void)cmd;
	(void)arg;
	return 0;
}

static void swDepProcOptParseRxDump(struct SwDepProc *proc)
{
	swDepProcDumpHeader(proc);
	swMwTrace("sw dep:<mqueue>\n");
}

static const struct SwDepProcVtable g_swDepProcOptParseRxVtable = {
	swDepProcOptParseRxName, swDepProcOptParseRxInit, swDepProcOptParseRxFini,
	swDepProcOptParseRxOpen, swDepProcOptParseRxClose, swDepProcOptParseRxPush,
	swDepProcOptParseRxRun, swDepProcOptParseRxCtrl, swDepProcOptParseRxDump,
};

const struct SwDepProcVtable *swDepProcOptParseRxVtable(void)
{
	return &g_swDepProcOptParseRxVtable;
}

/* ---- 6. Opt-parser TX processor ---- */

static const char *swDepProcOptParseTxName(struct SwDepProc *proc)
{
	(void)proc;
	return "";
}

static int swDepProcOptParseTxInit(struct SwDepProc *proc)
{
	(void)proc;
	return 0;
}

static void swDepProcOptParseTxFini(struct SwDepProc *proc)
{
	(void)proc;
}

static int swDepProcOptParseTxOpen(struct SwDepProc *proc, unsigned char dstQueueId, void *config)
{
	struct SwDepProcOptTx *self = (struct SwDepProcOptTx *)proc;
	const unsigned char *cfg = (const unsigned char *)config;
	unsigned int is192;

	(void)dstQueueId;
	swDepMsgQueueInit(&self->queue);
	self->pmtPid = 0xFFFFu;
	memcpy(&is192, cfg + 20, sizeof(is192));
	self->pktSize = (is192 != 0) ? 192u : 188u;
	self->tsOffset = (self->pktSize == 192u) ? 4u : 0u;
	self->curEmi = cfg[8];
	self->outEmi = cfg[8];
	memcpy(&self->rewriteFlag, cfg + 12, sizeof(self->rewriteFlag));
	self->partialLen = 0;
	self->heldMsg = NULL;
	swOptSectionInit(self->patSec);
	swOptSectionInit(self->pmtSec);
	swOptParseResultInit(self->parser);
	return 0;
}

static void swDepProcOptParseTxClose(struct SwDepProc *proc)
{
	struct SwDepProcOptTx *self = (struct SwDepProcOptTx *)proc;

	swOptParseResultFini(self->parser);
	swOptSectionFini(self->pmtSec);
	swOptSectionFini(self->patSec);
	swDepMsgQueueFini(&self->queue);
}

static void swDepProcOptParseTxPush(struct SwDepProc *proc, struct SwDepMsg *msg)
{
	struct SwDepProcOptTx *self = (struct SwDepProcOptTx *)proc;

	swDepMsgQueuePushTail(&self->queue, msg);
}

static void swDepProcOptParseTxHandleCci(struct SwDepProcOptTx *self, void *cciDesc,
					 unsigned char cci, unsigned char epn)
{
	self->outEmi = swOptCciToEemi(cci, epn);
	swDepStreamNotifyCci(self->base.stream, cciDesc, self->outEmi, self->curEmi);
}

static void swDepProcOptParseTxPacket(struct SwDepProcOptTx *self, unsigned char *pkt)
{
	unsigned short pid = (unsigned short)(((pkt[1] & 0x1Fu) << 8) | pkt[2]);
	int complete = 0;
	unsigned char *secData = NULL;
	unsigned int secLen = 0;
	unsigned int errBits;

	if (pid == 0) {
		if (sw_opt_section_put(self->patSec, pkt, 188u, 0, &complete,
				       &secData, &secLen) != 0) {
			swOptSectionReset(self->patSec);
			return;
		}
		if (complete != 0) {
			unsigned short parsedPid;

			if (sw_opt_parser_parsepat(self->parser, secData, secLen) != 0) {
				memcpy(&errBits, self->parser + 16, sizeof(errBits));
				swDepStreamNotifyError(self->base.stream, (int)errBits);
				return;
			}
			memcpy(&parsedPid, self->parser, sizeof(parsedPid));
			if (parsedPid != 0xFFFFu)
				self->pmtPid = parsedPid;
		}
	} else if (pid == self->pmtPid) {
		if (sw_opt_section_put(self->pmtSec, pkt, 188u, self->rewriteFlag, &complete,
				       &secData, &secLen) != 0) {
			swOptSectionReset(self->pmtSec);
			return;
		}
		if (complete != 0) {
			int hasCci;

			if (sw_opt_parser_parsepmt(self->parser, secData, secLen) != 0) {
				memcpy(&errBits, self->parser + 16, sizeof(errBits));
				swDepStreamNotifyError(self->base.stream, (int)errBits);
				return;
			}
			memcpy(&hasCci, self->parser + 4, sizeof(hasCci));
			if (hasCci != 0)
				swDepProcOptParseTxHandleCci(self, self->parser + 10,
							     self->parser[8], self->parser[9]);
		}
	}
}

static void swDepProcOptParseTxRun(struct SwDepProc *proc)
{
	struct SwDepProcOptTx *self = (struct SwDepProcOptTx *)proc;
	struct SwDepMsg *msg;

	while ((msg = swDepMsgQueuePop(&self->queue)) != NULL) {
		if (msg->type >= 2u && msg->type <= 6u) {
			unsigned char *cursor;
			unsigned int rem;

			self->curEmi = self->outEmi;
			if (self->partialLen != 0) {
				unsigned int need = self->pktSize - self->partialLen;
				unsigned int take = (msg->len >= need) ? need : msg->len;

				memcpy(self->pktBuf + self->partialLen, msg->data, take);
				self->partialLen += take;
				if (self->partialLen == self->pktSize) {
					swDepProcOptParseTxPacket(self, self->pktBuf + self->tsOffset);
					if (self->heldMsg != NULL) {
						unsigned int prevLen = self->partialLen - take;
						unsigned char *heldTail =
							(unsigned char *)self->heldMsg->data +
							self->heldMsg->len - prevLen;

						memcpy(heldTail, self->pktBuf, prevLen);
						memcpy(msg->data, self->pktBuf + prevLen, take);
						swDepProcPush(self->base.nextProc, self->heldMsg);
						self->heldMsg = NULL;
					}
					self->partialLen = 0;
				}
				cursor = (unsigned char *)msg->data + take;
				rem = msg->len - take;
			} else {
				cursor = (unsigned char *)msg->data;
				rem = msg->len;
			}
			while (rem >= self->pktSize) {
				swDepProcOptParseTxPacket(self, cursor + self->tsOffset);
				cursor += self->pktSize;
				rem -= self->pktSize;
			}
			msg->cci = self->outEmi;
			if (rem != 0) {
				memcpy(self->pktBuf, cursor, rem);
				self->partialLen = rem;
				self->heldMsg = msg;
				msg = NULL;
			}
		} else {
			if (msg->type == 7u)
				self->base.isEos = 1;
			self->partialLen = 0;
			if (self->heldMsg != NULL) {
				swDepProcPush(self->base.nextProc, self->heldMsg);
				self->heldMsg = NULL;
			}
		}
		if (msg != NULL)
			swDepProcPush(self->base.nextProc, msg);
	}
}

static int swDepProcOptParseTxCtrl(struct SwDepProc *proc, int cmd, void *arg)
{
	struct SwDepProcOptTx *self = (struct SwDepProcOptTx *)proc;

	if (cmd == 1)
		self->outEmi = *(const unsigned char *)arg;
	return 0;
}

static void swDepProcOptParseTxDump(struct SwDepProc *proc)
{
	swDepProcDumpHeader(proc);
	swMwTrace("sw dep:<mqueue>\n");
}

static const struct SwDepProcVtable g_swDepProcOptParseTxVtable = {
	swDepProcOptParseTxName, swDepProcOptParseTxInit, swDepProcOptParseTxFini,
	swDepProcOptParseTxOpen, swDepProcOptParseTxClose, swDepProcOptParseTxPush,
	swDepProcOptParseTxRun, swDepProcOptParseTxCtrl, swDepProcOptParseTxDump,
};

const struct SwDepProcVtable *swDepProcOptParseTxVtable(void)
{
	return &g_swDepProcOptParseTxVtable;
}

/* ---- 7. CCI tagger processor ---- */

static const char *swDepProcCciTagName(struct SwDepProc *proc)
{
	(void)proc;
	return "";
}

static int swDepProcCciTagInit(struct SwDepProc *proc)
{
	(void)proc;
	return 0;
}

static void swDepProcCciTagFini(struct SwDepProc *proc)
{
	(void)proc;
}

static int swDepProcCciTagOpen(struct SwDepProc *proc, unsigned char dstQueueId, void *config)
{
	struct SwDepProcCciTag *self = (struct SwDepProcCciTag *)proc;
	const unsigned char *cfg = (const unsigned char *)config;

	(void)dstQueueId;
	swDepMsgQueueInit(&self->queue);
	self->cci = cfg[8];
	return 0;
}

static void swDepProcCciTagClose(struct SwDepProc *proc)
{
	struct SwDepProcCciTag *self = (struct SwDepProcCciTag *)proc;

	swDepMsgQueueFini(&self->queue);
}

static void swDepProcCciTagPush(struct SwDepProc *proc, struct SwDepMsg *msg)
{
	struct SwDepProcCciTag *self = (struct SwDepProcCciTag *)proc;

	swDepMsgQueuePushTail(&self->queue, msg);
}

static void swDepProcCciTagRun(struct SwDepProc *proc)
{
	struct SwDepProcCciTag *self = (struct SwDepProcCciTag *)proc;
	struct SwDepMsg *msg;

	while ((msg = swDepMsgQueuePop(&self->queue)) != NULL) {
		if (msg->type >= 2u && msg->type <= 6u)
			msg->cci = self->cci;
		else if (msg->type == 7u)
			self->base.isEos = 1;
		swDepProcPush(self->base.nextProc, msg);
	}
}

static int swDepProcCciTagCtrl(struct SwDepProc *proc, int cmd, void *arg)
{
	struct SwDepProcCciTag *self = (struct SwDepProcCciTag *)proc;

	if (cmd == 1)
		self->cci = *(const unsigned char *)arg;
	return 0;
}

static void swDepProcCciTagDump(struct SwDepProc *proc)
{
	swDepProcDumpHeader(proc);
	swMwTrace("sw dep:<mqueue>\n");
}

static const struct SwDepProcVtable g_swDepProcCciTagVtable = {
	swDepProcCciTagName, swDepProcCciTagInit, swDepProcCciTagFini,
	swDepProcCciTagOpen, swDepProcCciTagClose, swDepProcCciTagPush,
	swDepProcCciTagRun, swDepProcCciTagCtrl, swDepProcCciTagDump,
};

const struct SwDepProcVtable *swDepProcCciTagVtable(void)
{
	return &g_swDepProcCciTagVtable;
}

/* ---- 8. Input queue processor ---- */

static const char *swDepProcInputName(struct SwDepProc *proc)
{
	(void)proc;
	return "";
}

static int swDepProcInputInit(struct SwDepProc *proc)
{
	struct SwDepProcInput *self = (struct SwDepProcInput *)proc;

	swDepMsgQueueInit(&self->queue);
	return 0;
}

static void swDepProcInputFini(struct SwDepProc *proc)
{
	struct SwDepProcInput *self = (struct SwDepProcInput *)proc;

	swDepMsgQueueFini(&self->queue);
}

static int swDepProcInputOpen(struct SwDepProc *proc, unsigned char dstQueueId, void *config)
{
	struct SwDepProcInput *self = (struct SwDepProcInput *)proc;

	(void)dstQueueId;
	(void)config;
	swDepMsgQueueInit(&self->queue);
	return 0;
}

static void swDepProcInputClose(struct SwDepProc *proc)
{
	struct SwDepProcInput *self = (struct SwDepProcInput *)proc;

	swDepMsgQueueFini(&self->queue);
}

static void swDepProcInputPush(struct SwDepProc *proc, struct SwDepMsg *msg)
{
	struct SwDepProcInput *self = (struct SwDepProcInput *)proc;

	swDepMutexLock(&self->base.stream->mutex);
	swDepMsgQueuePushTail(&self->queue, msg);
	swDepMutexUnlock(&self->base.stream->mutex);
}

static void swDepProcInputRun(struct SwDepProc *proc)
{
	struct SwDepProcInput *self = (struct SwDepProcInput *)proc;
	struct SwDepMsg *msg;

	swDepMutexLock(&self->base.stream->mutex);
	while ((msg = swDepMsgQueuePop(&self->queue)) != NULL) {
		swDepProcPush(self->base.nextProc, msg);
		if (msg->type == 7u)
			self->base.isEos = 1;
	}
	swDepMutexUnlock(&self->base.stream->mutex);
}

static int swDepProcInputCtrl(struct SwDepProc *proc, int cmd, void *arg)
{
	(void)proc;
	(void)cmd;
	(void)arg;
	return 0;
}

static void swDepProcInputDump(struct SwDepProc *proc)
{
	swDepProcDumpHeader(proc);
	swMwTrace("sw dep:<mqueue>\n");
}

static const struct SwDepProcVtable g_swDepProcInputVtable = {
	swDepProcInputName, swDepProcInputInit, swDepProcInputFini,
	swDepProcInputOpen, swDepProcInputClose, swDepProcInputPush,
	swDepProcInputRun, swDepProcInputCtrl, swDepProcInputDump,
};

const struct SwDepProcVtable *swDepProcInputVtable(void)
{
	return &g_swDepProcInputVtable;
}

/* ---- 9. Output DMA sink processor ---- */

static const char *swDepProcOutputDmaName(struct SwDepProc *proc)
{
	(void)proc;
	return "";
}

static int swDepProcOutputDmaInit(struct SwDepProc *proc)
{
	(void)proc;
	return 0;
}

static void swDepProcOutputDmaFini(struct SwDepProc *proc)
{
	(void)proc;
}

static int swDepProcOutputDmaOpen(struct SwDepProc *proc, unsigned char dstQueueId, void *config)
{
	struct SwDepProcOutputDma *self = (struct SwDepProcOutputDma *)proc;
	unsigned int mode;

	(void)dstQueueId;
	self->isFirstChunk = 1;
	mode = *(const unsigned int *)config & 0x03FF03FFu;
	switch (mode) {
	case 0x00010002u: case 0x00040002u: case 0x00080002u: case 0x00100002u:
	case 0x00200002u: case 0x00400002u: case 0x00800002u: case 0x01000002u:
	case 0x02000002u:
		self->emitBoundary = 1;
		break;
	default:
		self->emitBoundary = 0;
		break;
	}
	self->base.isReady = 0;
	return 0;
}

static void swDepProcOutputDmaClose(struct SwDepProc *proc)
{
	(void)proc;
}

static void swDepProcOutputDmaPush(struct SwDepProc *proc, struct SwDepMsg *msg)
{
	struct SwDepProcOutputDma *self = (struct SwDepProcOutputDma *)proc;

	if (msg->type == 7u) {
		swDepStreamRxOne(self->base.stream, NULL, 0, 0x20000000, 0);
		swDepMsgMgrFree(&self->base.stream->msgMgr, msg);
		self->base.isEos = 1;
		swDepStreamSetDone(self->base.stream);
	} else if (msg->type == 5u) {
		int flags = 0;

		if (self->emitBoundary != 0) {
			if (self->isFirstChunk != 0) {
				flags = 0x00800000;
				self->isFirstChunk = 0;
			}
			if (msg->pktInfo != 0) {
				flags |= 0x08000000;
				self->isFirstChunk = 1;
			}
		}
		swDepStreamRxOne(self->base.stream, msg->data, msg->len, flags, (int)msg->pktInfo);
		swDepMsgMgrFree(&self->base.stream->msgMgr, msg);
	}
}

static void swDepProcOutputDmaRun(struct SwDepProc *proc)
{
	(void)proc;
}

static int swDepProcOutputDmaCtrl(struct SwDepProc *proc, int cmd, void *arg)
{
	(void)proc;
	(void)cmd;
	(void)arg;
	return 0;
}

static void swDepProcOutputDmaDump(struct SwDepProc *proc)
{
	swDepProcDumpHeader(proc);
}

static const struct SwDepProcVtable g_swDepProcOutputDmaVtable = {
	swDepProcOutputDmaName, swDepProcOutputDmaInit, swDepProcOutputDmaFini,
	swDepProcOutputDmaOpen, swDepProcOutputDmaClose, swDepProcOutputDmaPush,
	swDepProcOutputDmaRun, swDepProcOutputDmaCtrl, swDepProcOutputDmaDump,
};

const struct SwDepProcVtable *swDepProcOutputDmaVtable(void)
{
	return &g_swDepProcOutputDmaVtable;
}

/* ---- 10. RingBuf source processor ---- */

static const char *swDepProcRingSrcName(struct SwDepProc *proc)
{
	(void)proc;
	return "";
}

static int swDepProcRingSrcInit(struct SwDepProc *proc)
{
	(void)proc;
	return 0;
}

static void swDepProcRingSrcFini(struct SwDepProc *proc)
{
	(void)proc;
}

static int swDepProcRingSrcOpen(struct SwDepProc *proc, unsigned char dstQueueId, void *config)
{
	struct SwDepProcRingSrc *self = (struct SwDepProcRingSrc *)proc;
	int status;

	self->poolId = dstQueueId;
	status = swDepStreamAcquireRing(self->base.stream, *(const unsigned int *)config,
					0, &self->ring);
	return (status != 0) ? status : 0;
}

static void swDepProcRingSrcClose(struct SwDepProc *proc)
{
	struct SwDepProcRingSrc *self = (struct SwDepProcRingSrc *)proc;

	swDepStreamReleaseRing(self->base.stream, 0, self->ring);
}

static void swDepProcRingSrcPush(struct SwDepProc *proc, struct SwDepMsg *msg)
{
	(void)proc;
	(void)msg;
}

static void swDepProcRingSrcRun(struct SwDepProc *proc)
{
	struct SwDepProcRingSrc *self = (struct SwDepProcRingSrc *)proc;
	void *ptr = NULL;
	unsigned int avail = 0;
	int eos = 0;
	struct SwDepMsg *msg = NULL;

	swDepRingPeekRead(self->ring, &ptr, &avail, &eos);
	if (avail != 0) {
		unsigned char *cursor = (unsigned char *)ptr;
		unsigned int rem = avail;

		while (rem >= 9024u) {
			msg = swDepMsgMgrAlloc(&self->base.stream->msgMgr, self->poolId);
			if (msg == NULL)
				break;
			msg->data = cursor;
			msg->bufLen = 9024u;
			msg->len = 9024u;
			msg->cci = 255u;
			msg->pktInfo = 0;
			swDepProcPush(self->base.nextProc, msg);
			cursor += 9024u;
			rem -= 9024u;
		}
		if (msg != NULL && rem < 9024u && eos != 0) {
			struct SwDepMsg *tail =
				swDepMsgMgrAlloc(&self->base.stream->msgMgr, self->poolId);

			if (tail != NULL) {
				tail->data = cursor;
				tail->bufLen = 9024u;
				tail->len = rem;
				tail->cci = 255u;
				tail->pktInfo = 0;
				swDepProcPush(self->base.nextProc, tail);
				rem = 0;
			}
			swDepProcPushEos(proc);
		}
		if (avail != rem)
			swDepRingConsume(self->ring, avail - rem);
	}
}

static int swDepProcRingSrcCtrl(struct SwDepProc *proc, int cmd, void *arg)
{
	(void)proc;
	(void)cmd;
	(void)arg;
	return 0;
}

static void swDepProcRingSrcDump(struct SwDepProc *proc)
{
	swDepProcDumpHeader(proc);
}

static const struct SwDepProcVtable g_swDepProcRingSrcVtable = {
	swDepProcRingSrcName, swDepProcRingSrcInit, swDepProcRingSrcFini,
	swDepProcRingSrcOpen, swDepProcRingSrcClose, swDepProcRingSrcPush,
	swDepProcRingSrcRun, swDepProcRingSrcCtrl, swDepProcRingSrcDump,
};

const struct SwDepProcVtable *swDepProcRingSrcVtable(void)
{
	return &g_swDepProcRingSrcVtable;
}

/* ---- 11. RingBuf sink processor ---- */

static const char *swDepProcRingSinkName(struct SwDepProc *proc)
{
	(void)proc;
	return "";
}

static int swDepProcRingSinkInit(struct SwDepProc *proc)
{
	(void)proc;
	return 0;
}

static void swDepProcRingSinkFini(struct SwDepProc *proc)
{
	(void)proc;
}

static int swDepProcRingSinkOpen(struct SwDepProc *proc, unsigned char dstQueueId, void *config)
{
	struct SwDepProcRingSink *self = (struct SwDepProcRingSink *)proc;
	int status;

	(void)dstQueueId;
	swDepMsgQueueInit(&self->queue);
	status = swDepStreamAcquireRing(self->base.stream, *(const unsigned int *)config,
					1, &self->ring);
	if (status != 0)
		return status;
	self->curMsg = NULL;
	self->curPtr = NULL;
	self->curRem = 0;
	self->curCci = 255u;
	self->eosPending = 0;
	return 0;
}

static void swDepProcRingSinkClose(struct SwDepProc *proc)
{
	struct SwDepProcRingSink *self = (struct SwDepProcRingSink *)proc;

	swDepStreamReleaseRing(self->base.stream, 1, self->ring);
	swDepMsgQueueFini(&self->queue);
}

static void swDepProcRingSinkPush(struct SwDepProc *proc, struct SwDepMsg *msg)
{
	struct SwDepProcRingSink *self = (struct SwDepProcRingSink *)proc;

	swDepMsgQueuePushTail(&self->queue, msg);
}

static void swDepProcRingSinkRun(struct SwDepProc *proc)
{
	struct SwDepProcRingSink *self = (struct SwDepProcRingSink *)proc;
	struct SwDepMsg *msg;
	void *dstPtr = NULL;
	unsigned int dstAvail = 0;

	if (self->curMsg == NULL) {
		msg = swDepMsgQueuePop(&self->queue);
		if (msg == NULL)
			return;
		if (msg->type == 7u) {
			self->eosPending = 1;
			swDepMsgMgrFree(&self->base.stream->msgMgr, msg);
		} else if (msg->type >= 2u && msg->type <= 4u) {
			self->curMsg = msg;
			self->curPtr = (unsigned char *)msg->data;
			self->curRem = msg->len;
			self->curCci = msg->cci;
		} else {
			swDepMsgMgrFree(&self->base.stream->msgMgr, msg);
		}
	}

	if (self->curRem != 0) {
		unsigned int copyLen;

		swDepRingPeekWrite(self->ring, &dstPtr, &dstAvail);
		copyLen = (self->curRem >= dstAvail) ? dstAvail : self->curRem;
		if (copyLen != 0) {
			memcpy(dstPtr, self->curPtr, copyLen);
			self->curPtr += copyLen;
			self->curRem -= copyLen;
			swDepRingCommit(self->ring, copyLen);
		}
	}

	if (self->eosPending != 0 && self->curRem == 0)
		swDepProcPushEos(proc);
}

static int swDepProcRingSinkCtrl(struct SwDepProc *proc, int cmd, void *arg)
{
	(void)proc;
	(void)cmd;
	(void)arg;
	return 0;
}

static void swDepProcRingSinkDump(struct SwDepProc *proc)
{
	swDepProcDumpHeader(proc);
}

static const struct SwDepProcVtable g_swDepProcRingSinkVtable = {
	swDepProcRingSinkName, swDepProcRingSinkInit, swDepProcRingSinkFini,
	swDepProcRingSinkOpen, swDepProcRingSinkClose, swDepProcRingSinkPush,
	swDepProcRingSinkRun, swDepProcRingSinkCtrl, swDepProcRingSinkDump,
};

const struct SwDepProcVtable *swDepProcRingSinkVtable(void)
{
	return &g_swDepProcRingSinkVtable;
}

/* ---- 12. TS 188<->192 packetizer / sync processor ---- */

static const char *swDepProcTsConvName(struct SwDepProc *proc)
{
	(void)proc;
	return "";
}

static int swDepProcTsConvInit(struct SwDepProc *proc)
{
	(void)proc;
	return 0;
}

static void swDepProcTsConvFini(struct SwDepProc *proc)
{
	(void)proc;
}

static int swDepProcTsConvOpen(struct SwDepProc *proc, unsigned char dstQueueId, void *config)
{
	struct SwDepProcTsConv *self = (struct SwDepProcTsConv *)proc;
	const unsigned int *cfg = (const unsigned int *)config;
	const unsigned char *cfgBytes = (const unsigned char *)config;

	swDepMsgQueueInit(&self->queue);
	self->dstPoolId = dstQueueId;
	if (cfg[4] != 0) {
		if (cfg[5] != 0) {
			self->mode = 1;
			self->inPktSize = 192u;
			self->inTsOff = 4u;
			self->outPktSize = 192u;
			self->outTsOff = 4u;
		} else {
			self->mode = 2;
			self->inPktSize = 192u;
			self->inTsOff = 4u;
			self->outPktSize = 188u;
			self->outTsOff = 0u;
		}
	} else if (cfg[5] != 0) {
		self->mode = 3;
		self->inPktSize = 188u;
		self->inTsOff = 0u;
		self->outPktSize = 192u;
		self->outTsOff = 4u;
	} else {
		self->mode = 0;
		self->inPktSize = 188u;
		self->inTsOff = 0u;
		self->outPktSize = 188u;
		self->outTsOff = 0u;
	}
	self->enableSync = (int)cfg[7];
	self->inMsg = NULL;
	self->inPtr = NULL;
	self->inRem = 0;
	self->inCci = cfgBytes[8];
	self->eosSeen = 0;
	self->inScratchPtr = NULL;
	self->inScratchLen = 0;
	self->outMsg = NULL;
	self->outPtr = NULL;
	self->outRem = 0;
	self->outScratchLen = 0;
	self->unsynced = 0;
	self->syncHits = 0;
	self->syncSkip = 0;
	return 0;
}

static void swDepProcTsConvClose(struct SwDepProc *proc)
{
	struct SwDepProcTsConv *self = (struct SwDepProcTsConv *)proc;

	swDepMsgQueueFini(&self->queue);
}

static void swDepProcTsConvPush(struct SwDepProc *proc, struct SwDepMsg *msg)
{
	struct SwDepProcTsConv *self = (struct SwDepProcTsConv *)proc;

	swDepMsgQueuePushTail(&self->queue, msg);
}

static void swDepTsConvFlushOut(struct SwDepProcTsConv *self)
{
	struct SwDepMsg *msg = self->outMsg;

	msg->len = msg->bufLen - self->outRem;
	msg->cci = self->inCci;
	swDepProcPush(self->base.nextProc, msg);
	self->outMsg = NULL;
	self->outRem = 0;
}

static int swDepTsConvResync(struct SwDepProcTsConv *self, unsigned char **ptrIO,
			     unsigned int *remIO)
{
	unsigned char *cursor = *ptrIO;
	unsigned char *end = cursor + *remIO;

	if (self->syncHits != 0 && self->syncSkip != 0)
		cursor += (int)self->inPktSize - self->syncSkip;
	while (cursor < end) {
		if (self->syncHits != 0) {
			unsigned char *probe = cursor;

			if (cursor + self->inTsOff < end) {
				while (probe[self->inTsOff] == 0x47u) {
					if (++self->syncHits >= 2u) {
						self->unsynced = 0;
						self->syncSkip = 0;
						*ptrIO = probe;
						*remIO = (unsigned int)(end - probe);
						return 1;
					}
					probe += self->inPktSize;
					if (probe + self->inTsOff >= end)
						break;
				}
				if (probe + self->inTsOff < end) {
					self->syncHits = 0;
					++cursor;
				}
			}
			if (self->syncHits != 0) {
				self->syncSkip = (int)(probe - end);
				*ptrIO = end;
				*remIO = 0;
				return 1;
			}
		} else if (*cursor == 0x47u) {
			++self->syncHits;
			cursor += self->inPktSize - self->inTsOff;
		} else {
			++cursor;
		}
	}
	*ptrIO = end;
	*remIO = 0;
	return 1;
}

static struct SwDepMsg *swDepTsConvAllocOut(struct SwDepProcTsConv *self)
{
	struct SwDepMsg *msg = swDepMsgMgrAlloc(&self->base.stream->msgMgr, self->dstPoolId);

	if (msg != NULL) {
		self->outMsg = msg;
		self->outPtr = (unsigned char *)msg->data;
		self->outRem = msg->bufLen;
	}
	return msg;
}

static void swDepTsConvDrainScratch(struct SwDepProcTsConv *self)
{
	unsigned int take =
		(self->outScratchLen >= self->outRem) ? self->outRem : self->outScratchLen;

	memcpy(self->outPtr, self->outScratchPtr, take);
	self->outScratchLen -= take;
	self->outScratchPtr += take;
	self->outRem -= take;
	self->outPtr += take;
}

static int swDepTsConvEmitPacket(struct SwDepProcTsConv *self, const unsigned char *pkt)
{
	if (self->outMsg == NULL) {
		while (swDepTsConvAllocOut(self) != NULL) {
			if (self->outScratchLen != 0) {
				unsigned int take =
					(self->outScratchLen >= self->outRem) ?
						self->outRem : self->outScratchLen;

				memcpy(self->outPtr, self->outScratchPtr, take);
				self->outScratchLen -= take;
				self->outRem -= take;
				self->outPtr += take;
			}
			if (self->outRem == 0)
				swDepTsConvFlushOut(self);
			if (self->outRem != 0)
				break;
		}
		if (self->outMsg == NULL)
			return 0;
	}

	if (self->outRem < self->outPktSize) {
		if (self->mode == 3) {
			memset(self->outScratch, 0, 4);
			memcpy(self->outScratch + 4, pkt, 188);
		} else if (self->mode == 2) {
			memcpy(self->outScratch, pkt + 4, self->outPktSize);
		} else {
			memcpy(self->outScratch, pkt, self->outPktSize);
		}
		self->outScratchPtr = self->outScratch;
		self->outScratchLen = self->outPktSize;
		if (self->outRem != 0)
			swDepTsConvDrainScratch(self);
	} else {
		if (self->mode == 3) {
			memset(self->outPtr, 0, 4);
			memcpy(self->outPtr + 4, pkt, 188);
		} else if (self->mode == 2) {
			memcpy(self->outPtr, pkt + 4, self->outPktSize);
		} else {
			memcpy(self->outPtr, pkt, self->outPktSize);
		}
		self->outPtr += self->outPktSize;
		self->outRem -= self->outPktSize;
	}
	if (self->outRem == 0)
		swDepTsConvFlushOut(self);
	return 0;
}

static int swDepTsConvProcessSynced(struct SwDepProcTsConv *self, unsigned char **ptrIO,
				    unsigned int *remIO)
{
	unsigned char *cursor = *ptrIO;
	unsigned char *end = cursor + *remIO;
	int status;

	while (cursor + self->inPktSize <= end) {
		if (cursor[self->inTsOff] != 0x47u) {
			self->unsynced = 1;
			self->syncHits = 0;
			*ptrIO = cursor;
			*remIO = (unsigned int)(end - cursor);
			return 0;
		}
		status = swDepTsConvEmitPacket(self, cursor);
		if (status != 0) {
			*ptrIO = cursor;
			*remIO = (unsigned int)(end - cursor);
			return status;
		}
		cursor += self->inPktSize;
	}
	*ptrIO = cursor;
	*remIO = (unsigned int)(end - cursor);
	return 0;
}

static int swDepTsConvProcessRaw(struct SwDepProcTsConv *self, unsigned char **ptrIO,
				 unsigned int *remIO)
{
	unsigned char *cursor = *ptrIO;
	unsigned char *end = cursor + *remIO;
	int status;

	while (cursor + self->inPktSize <= end) {
		status = swDepTsConvEmitPacket(self, cursor);
		if (status != 0) {
			*ptrIO = cursor;
			*remIO = (unsigned int)(end - cursor);
			return status;
		}
		cursor += self->inPktSize;
	}
	*ptrIO = cursor;
	*remIO = (unsigned int)(end - cursor);
	return 0;
}

static int swDepTsConvProcessSpan(struct SwDepProcTsConv *self, unsigned char **ptrIO,
				  unsigned int *remIO)
{
	if (self->enableSync == 0)
		return swDepTsConvProcessRaw(self, ptrIO, remIO);
	for (;;) {
		int status = (self->unsynced != 0) ?
			swDepTsConvResync(self, ptrIO, remIO) :
			swDepTsConvProcessSynced(self, ptrIO, remIO);

		if (status != 0)
			return status;
		if (*remIO < self->inPktSize)
			return 0;
	}
}

static void swDepProcTsConvRun(struct SwDepProc *proc)
{
	struct SwDepProcTsConv *self = (struct SwDepProcTsConv *)proc;
	struct SwDepMsg *msg;

	for (;;) {
		if (self->inMsg == NULL) {
			msg = swDepMsgQueuePop(&self->queue);
			if (msg != NULL) {
				if (msg->type == 7u) {
					self->eosSeen = 1;
					swDepMsgMgrFree(&self->base.stream->msgMgr, msg);
				} else if (msg->type >= 2u && msg->type <= 4u) {
					self->inMsg = msg;
					self->inPtr = (unsigned char *)msg->data;
					self->inRem = msg->len;
					self->inCci = msg->cci;
				} else {
					swDepMsgMgrFree(&self->base.stream->msgMgr, msg);
				}
			}
		}
		if (self->inMsg == NULL)
			break;
		if (self->inScratchLen != 0) {
			unsigned int need = self->inPktSize - self->inScratchLen;
			unsigned int take = (self->inRem >= need) ? need : self->inRem;

			memcpy(self->inScratchPtr, self->inPtr, take);
			self->inScratchPtr += take;
			self->inScratchLen += take;
			self->inPtr += take;
			self->inRem -= take;
			if (self->inScratchLen == self->inPktSize)
				swDepTsConvProcessSpan(self, &self->inScratchPtr,
						       &self->inScratchLen);
		}
		if (self->inRem != 0) {
			swDepTsConvProcessSpan(self, &self->inPtr, &self->inRem);
			if (self->inRem != 0 && self->inRem < self->inPktSize) {
				memcpy(self->inScratch, self->inPtr, self->inRem);
				self->inScratchPtr = self->inScratch;
				self->inScratchLen = self->inRem;
				self->inRem = 0;
			}
		}
		if (self->inRem == 0) {
			swDepMsgMgrFree(&self->base.stream->msgMgr, self->inMsg);
			self->inMsg = NULL;
		}
	}

	if (self->eosSeen != 0 && self->base.isEos == 0) {
		if (self->inScratchLen != 0)
			self->inScratchLen = 0;
		if (self->outMsg != NULL)
			swDepTsConvFlushOut(self);
		swDepProcPushEos(self->base.nextProc);
	}
}

static int swDepProcTsConvCtrl(struct SwDepProc *proc, int cmd, void *arg)
{
	(void)proc;
	(void)cmd;
	(void)arg;
	return 0;
}

static void swDepProcTsConvDump(struct SwDepProc *proc)
{
	swDepProcDumpHeader(proc);
}

static const struct SwDepProcVtable g_swDepProcTsConvVtable = {
	swDepProcTsConvName, swDepProcTsConvInit, swDepProcTsConvFini,
	swDepProcTsConvOpen, swDepProcTsConvClose, swDepProcTsConvPush,
	swDepProcTsConvRun, swDepProcTsConvCtrl, swDepProcTsConvDump,
};

const struct SwDepProcVtable *swDepProcTsConvVtable(void)
{
	return &g_swDepProcTsConvVtable;
}

/* ---- Shared AES engine (SwDepAesProc / addreq / endreq / hw) ---- */

static void swDepAesAddReqDump(const struct SwDepAesAddReq *add)
{
	swMwTrace("sw dep:  <addreq>\n");
	swMwTrace("sw dep:    is_eosmsg    = %d\n", add->isEosMsg);
	swMwTrace("sw dep:    is_eos       = %d\n", add->isEos);
	swMwTrace("sw dep:    is_hdr_active= %d\n", add->isHdrActive);
	swMwTrace("sw dep:    hdr_src      = %p\n", add->hdrSrc);
	swMwTrace("sw dep:    hdr_srclen   = %d\n", add->hdrSrcLen);
	swMwTrace("sw dep:    src          = %p\n", add->src);
	swMwTrace("sw dep:    srclen       = %d\n", add->srcLen);
	swMwTrace("sw dep:    dst          = %p\n", add->dst);
	swMwTrace("sw dep:    dstlen       = %d\n", add->dstLen);
	swMwTrace("sw dep:    tmpsrc       = %p\n", add->tmpSrc);
	swMwTrace("sw dep:    tmpsrclen    = %d\n", add->tmpSrcLen);
	swMwTrace("sw dep:    tmpdst       = %p\n", add->tmpDst);
	swMwTrace("sw dep:    tmpdstlen    = %d\n", add->tmpDstLen);
	swMwTrace("sw dep:    maxlen       = %d\n", add->maxLen);
	swMwTrace("sw dep:    chunklen     = %d\n", add->chunkLen);
}

static void swDepAesEndReqDump(const struct SwDepAesEndReq *end)
{
	swMwTrace("sw dep:  <endreq>\n");
	swMwTrace("sw dep:    srclen       = %d\n", end->srcLen);
	swMwTrace("sw dep:    dst          = %p\n", end->dst);
	swMwTrace("sw dep:    dstlen       = %d\n", end->dstLen);
	swMwTrace("sw dep:    req          = %p\n", end->req);
	swMwTrace("sw dep:    reqdst       = %p\n", end->reqDst);
	swMwTrace("sw dep:    reqlen       = %d\n", end->reqLen);
	swMwTrace("sw dep:    reqpadding   = %d\n", end->reqPadding);
	swMwTrace("sw dep:    to_tmpdst    = %d\n", end->toTmpDst);
}

static int swDepAesHwNotify(struct SwDepAesHw *hw, int count, void *ctx)
{
	struct SwDepAesProc *eng = (struct SwDepAesProc *)ctx;

	(void)hw;
	swDepMutexLock(&eng->mutex);
	eng->notifyCount += (unsigned int)count;
	swDepMutexUnlock(&eng->mutex);
	return swDepStreamWake(eng->proc->stream);
}

static void swDepAesHwInit(struct SwDepAesHw *hw, int isEncrypt,
			   int (*notify)(struct SwDepAesHw *, int, void *), void *ctx)
{
	memset(hw, 0, sizeof(*hw));
	hw->isEncrypt = isEncrypt;
	hw->notify = notify;
	hw->notifyCtx = ctx;
}

static void swDepAesHwFini(struct SwDepAesHw *hw)
{
	(void)hw;
}

static int swDepAesHwOpen(struct SwDepAesHw *hw)
{
	(void)hw;
	return 0;
}

static void swDepAesHwClose(struct SwDepAesHw *hw)
{
	(void)hw;
}

static void swDepAesHwSetKey(struct SwDepAesHw *hw, unsigned char enabled,
			     const void *key, const void *iv)
{
	hw->enabled = enabled;
	memcpy(hw->key, key, 16);
	memcpy(hw->baseIv, iv, 16);
	memcpy(hw->curIv, iv, 16);
}

static void swDepAesHwResetIv(struct SwDepAesHw *hw)
{
	memcpy(hw->curIv, hw->baseIv, 16);
}

static int swDepAesHwSubmit(struct SwDepAesHw *hw, struct SwDepAesReq *req)
{
	int status = 0;

	if (hw->enabled == 1u) {
		if (hw->isEncrypt != 0) {
			status = swDepAes128CbcEncrypt(req->src, req->dst, req->len,
						       hw->key, hw->curIv);
			memcpy(hw->curIv, req->dst + req->len - 16u, 16);
		} else {
			status = swDepAes128CbcDecrypt(req->src, req->dst, req->len,
						       hw->key, hw->curIv);
			memcpy(hw->curIv, req->src + req->len - 16u, 16);
		}
	} else {
		memcpy(req->dst, req->src, req->len);
	}
	swDepAesHwCallNotify(hw, 1);
	return status;
}

static int swDepAesHwCallNotify(struct SwDepAesHw *hw, int event)
{
	return hw->notify(hw, event, hw->notifyCtx);
}

void swDepAesHwDump(struct SwDepAesHw *hw)
{
	(void)hw;
}

static void swDepAesReqRingInit(struct SwDepAesReqRing *ring)
{
	ring->head = ring->items;
	ring->tail = ring->head;
	ring->end = ring->items + 16;
	ring->count = 0;
}

static void swDepAesAddReqInit(struct SwDepAesAddReq *add, struct SwDepAesProc *owner)
{
	memset(add, 0, sizeof(*add));
	add->owner = owner;
}

static void swDepAesEndReqInit(struct SwDepAesEndReq *end, struct SwDepAesProc *owner)
{
	memset(end, 0, sizeof(*end));
	end->owner = owner;
}

static void swDepAesEngineInit(struct SwDepAesProc *eng, struct SwDepProc *proc,
			       int isEncrypt, int isPcp)
{
	memset(eng, 0, sizeof(*eng));
	swDepMutexCreate(&eng->mutex);
	swDepAesHwInit(&eng->hw, isEncrypt, swDepAesHwNotify, eng);
	swDepAesReqRingInit(&eng->ring);
	swDepAesAddReqInit(&eng->addReq, eng);
	swDepAesEndReqInit(&eng->endReq, eng);
	eng->state = 0;
	eng->isEncrypt = isEncrypt;
	eng->isPcp = isPcp;
	eng->proc = proc;
}

static void swDepAesEndReqFini(struct SwDepAesEndReq *end)
{
	(void)(end);
}

static void swDepAesAddReqFini(struct SwDepAesAddReq *add)
{
	(void)(add);
}

static void swDepAesReqRingFini(struct SwDepAesReqRing *ring)
{
	(void)(ring);
}

static int swDepAesEngineFini(struct SwDepAesProc *eng)
{
	swDepAesEndReqFini(&eng->endReq);
	swDepAesAddReqFini(&eng->addReq);
	swDepAesReqRingFini(&eng->ring);
	swDepAesHwFini(&eng->hw);
	return swDepMutexDelete(&eng->mutex);
}

static void swDepAesReqRingOpen(struct SwDepAesReqRing *ring)
{
	ring->head = ring->items;
	ring->tail = ring->head;
	ring->end = ring->items + 16;
	ring->count = 0;
}

static void swDepAesAddReqOpen(struct SwDepAesAddReq *add, void *config)
{
	const unsigned char *cfg = (const unsigned char *)config;

	add->cci = cfg[8];
	add->isEos = 0;
	add->isEosMsg = 0;
	add->isHdrActive = 0;
	add->hdrSrc = NULL;
	add->hdrSrcLen = 0;
	add->curReq = NULL;
	add->srcMsg = NULL;
	add->src = NULL;
	add->srcLen = 0;
	add->dstMsg = NULL;
	add->dst = NULL;
	add->dstLen = 0;
	add->nextDstMsg = NULL;
	add->tmpSrc = NULL;
	add->tmpSrcLen = 0;
	add->tmpDst = NULL;
	add->tmpDstLen = 0;
	add->maxLen = 0;
	add->srcLimit = 0;
	add->dstLimit = 0;
	add->chunkLen = 0;
}

static void swDepAesEndReqOpen(struct SwDepAesEndReq *end, void *config)
{
	(void)config;
	end->srcMsg = NULL;
	end->srcLen = 0;
	end->dstMsg = NULL;
	end->dst = NULL;
	end->dstLen = 0;
	end->totalOut = 0;
	end->req = NULL;
	end->reqDst = NULL;
	end->reqLen = 0;
	end->reqPadding = 0;
	end->toTmpDst = 0;
	end->markFirst = 1;
}

static int swDepAesEngineOpen(struct SwDepAesProc *eng, unsigned char dstQueueId, void *config)
{
	int status;

	eng->dstQueueId = dstQueueId;
	eng->state = 0;
	eng->reqCount = 0;
	eng->notifyCount = 0;
	swDepMsgQueueInit(&eng->srcQueue);
	swDepMsgQueueInit(&eng->reqSrcQ);
	swDepMsgQueueInit(&eng->reqDstQ);
	status = swDepAesHwOpen(&eng->hw);
	if (status != 0)
		return status;
	swDepAesReqRingOpen(&eng->ring);
	swDepAesAddReqOpen(&eng->addReq, config);
	swDepAesEndReqOpen(&eng->endReq, config);
	return 0;
}

static void swDepAesEndReqClose(struct SwDepAesEndReq *end)
{
	(void)(end);
}

static void swDepAesAddReqClose(struct SwDepAesAddReq *add)
{
	(void)(add);
}

static void swDepAesReqRingClose(struct SwDepAesReqRing *ring)
{
	(void)(ring);
}

int swDepAesEngineTeardown(struct SwDepAesProc *eng)
{
	swDepAesEndReqClose(&eng->endReq);
	swDepAesAddReqClose(&eng->addReq);
	swDepAesReqRingClose(&eng->ring);
	swDepAesHwClose(&eng->hw);
	swDepMsgQueueFini(&eng->srcQueue);
	swDepMsgQueueFini(&eng->reqSrcQ);
	return swDepMsgQueueFini(&eng->reqDstQ);
}

static void swDepAesEngineSetKey(struct SwDepAesProc *eng, unsigned char enabled,
				 const void *key, const void *iv)
{
	swDepAesHwSetKey(&eng->hw, enabled, key, iv);
	eng->addReq.chunkLen = 0;
}

static void swDepAesEngineSetLen(struct SwDepAesProc *eng, unsigned int len)
{
	eng->addReq.maxLen = len;
	eng->addReq.srcLimit = len;
	eng->addReq.dstLimit = len;
	if (eng->isPcp != 0) {
		unsigned int rem = len & 0xFu;

		if (rem != 0) {
			if (eng->isEncrypt != 0)
				eng->addReq.dstLimit = eng->addReq.dstLimit - rem + 16u;
			else
				eng->addReq.srcLimit = eng->addReq.srcLimit - rem + 16u;
		}
	}
	eng->addReq.chunkLen = 0;
}

static void swDepAesEngineResetChunk(struct SwDepAesProc *eng)
{
	eng->addReq.chunkLen = 0;
}

static unsigned char swDepAesEngineGetCci(const struct SwDepAesProc *eng)
{
	return eng->addReq.cci;
}

static void swDepAesEngineSetCci(struct SwDepAesProc *eng, unsigned char cci)
{
	eng->addReq.cci = cci;
}

static void swDepAesEngineResetIv(struct SwDepAesProc *eng)
{
	swDepAesHwResetIv(&eng->hw);
	eng->addReq.chunkLen = 0;
}

static void swDepAesEnginePush(struct SwDepAesProc *eng, struct SwDepMsg *msg)
{
	swDepMsgQueuePushTail(&eng->srcQueue, msg);
}

static unsigned int swDepAesEngineLastOutLen(const struct SwDepAesProc *eng)
{
	if (eng->addReq.chunkLen != 0)
		return eng->addReq.maxLen;
	return eng->addReq.chunkLen;
}

static int swDepAesEngineState(const struct SwDepAesProc *eng)
{
	return eng->state;
}

static void swDepAesEngineStepIdle(struct SwDepAesProc *eng, int *cont)
{
	if (swDepMsgQueuePeek(&eng->srcQueue) != NULL) {
		eng->state = 1;
		*cont = 1;
	} else {
		*cont = 0;
	}
}

static struct SwDepMsg *swDepAesAddReqSrcMsg(const struct SwDepAesAddReq *add)
{
	return add->srcMsg;
}

static int swDepAesAddReqIsEos(const struct SwDepAesAddReq *add)
{
	return add->isEos;
}

static void swDepAesEngineStepWaitHdr(struct SwDepAesProc *eng, int *cont)
{
	struct SwDepStream *stream = eng->proc->stream;
	struct SwDepAesAddReq *add = &eng->addReq;
	struct SwDepMsg *msg;

	if (swDepAesAddReqSrcMsg(add) != NULL && (eng->isPcp == 0 || eng->isEncrypt != 0)) {
		eng->state = 2;
		return;
	}
	msg = swDepMsgQueuePeek(&eng->srcQueue);
	if (msg == NULL) {
		if (swDepAesAddReqIsEos(add) != 0)
			eng->state = 5;
		else
			*cont = 0;
		return;
	}
	if (msg->type == 7u) {
		msg = swDepMsgQueuePop(&eng->srcQueue);
		add->isEosMsg = 1;
		swDepMsgMgrFree(&stream->msgMgr, msg);
		eng->state = 2;
	} else if (msg->type == 1u) {
		msg = swDepMsgQueuePop(&eng->srcQueue);
		memcpy(eng->hdrInfo, msg->data, 56);
		swDepMsgMgrFree(&stream->msgMgr, msg);
	} else {
		eng->state = 2;
	}
}

static int swDepAesAddReqSetHdr(struct SwDepAesAddReq *add, const void *hdr, size_t hdrLen)
{
	memcpy(add->hdrBuf, hdr, hdrLen);
	add->hdrSrc = add->hdrBuf;
	add->hdrSrcLen = (unsigned int)hdrLen;
	add->isHdrActive = 1;
	return 1;
}

static int swDepAesEndReqMarkFirst(struct SwDepAesEndReq *end)
{
	end->markFirst = 1;
	return 1;
}

static void swDepAesEngineStepStart(struct SwDepAesProc *eng, const void *hdr, size_t hdrLen,
				    int *cont)
{
	(void)cont;
	eng->state = 3;
	if (hdrLen != 0)
		swDepAesAddReqSetHdr(&eng->addReq, hdr, hdrLen);
	swDepAesEndReqMarkFirst(&eng->endReq);
}

static int swDepAesAddReqIsHdrActive(const struct SwDepAesAddReq *add)
{
	return add->isHdrActive;
}

static void swDepAesAddReqSetDst(struct SwDepAesAddReq *add, struct SwDepMsg *msg)
{
	if (msg != NULL) {
		add->dstMsg = msg;
		add->dst = (unsigned char *)msg->data;
		add->dstLen = msg->bufLen;
		msg->cci = add->cci;
	} else {
		add->dstMsg = NULL;
		add->dst = NULL;
		add->dstLen = 0;
	}
}

static int swDepAesAddReqEnsureDst(struct SwDepAesAddReq *add)
{
	struct SwDepAesProc *eng = add->owner;
	struct SwDepStream *stream = eng->proc->stream;
	int allocated = 0;
	struct SwDepMsg *msg;

	if (add->dstMsg == NULL) {
		if (add->nextDstMsg != NULL) {
			swDepAesAddReqSetDst(add, add->nextDstMsg);
			add->nextDstMsg = NULL;
			allocated = 1;
		} else {
			msg = swDepMsgMgrAlloc(&stream->msgMgr, eng->dstQueueId);
			if (msg != NULL) {
				swDepAesAddReqSetDst(add, msg);
				swDepMsgQueuePushTail(&eng->reqDstQ, msg);
				allocated = 1;
			}
		}
	}
	if (add->nextDstMsg == NULL) {
		msg = swDepMsgMgrAlloc(&stream->msgMgr, eng->dstQueueId);
		if (msg != NULL) {
			add->nextDstMsg = msg;
			swDepMsgQueuePushTail(&eng->reqDstQ, msg);
			return 1;
		}
	}
	return allocated;
}

static int swDepAesAddReqCopyHdr(struct SwDepAesAddReq *add, int *cont)
{
	do {
		unsigned int take;

		if (add->dstMsg == NULL) {
			swDepAesAddReqEnsureDst(add);
			if (add->dstMsg == NULL) {
				*cont = 0;
				return 0;
			}
		}
		take = (add->hdrSrcLen >= add->dstLen) ? add->dstLen : add->hdrSrcLen;
		memcpy(add->dst, add->hdrSrc, take);
		add->hdrSrc += take;
		add->hdrSrcLen -= take;
		add->dst += take;
		add->dstLen -= take;
		if (add->dstLen == 0) {
			add->dstMsg->len = add->dstMsg->bufLen;
			swDepAesAddReqSetDst(add, NULL);
		}
	} while (add->hdrSrcLen != 0);

	add->dstMsg->len = add->dstMsg->bufLen - add->dstLen;
	add->isHdrActive = 0;
	*cont = 1;
	return 1;
}

static struct SwDepAesReq *swDepAesReqRingFront(struct SwDepAesReqRing *ring)
{
	if (ring->count != 0)
		return ring->head;
	return NULL;
}

static void swDepAesEndReqEmitMsg(struct SwDepAesEndReq *end, struct SwDepMsg *msg)
{
	if (end->markFirst != 0) {
		msg->flags |= 1u;
		end->markFirst = 0;
	}
	swDepProcPush(end->owner->proc->nextProc, msg);
}

static void swDepAesReqRingPop(struct SwDepAesReqRing *ring)
{
	ring->count -= 1;
	ring->head += 1;
	if (ring->head == ring->end)
		ring->head = ring->items;
}

static void swDepAesEndReqDrain(struct SwDepAesEndReq *end)
{
	struct SwDepAesProc *eng = end->owner;
	struct SwDepAesReqRing *ring = &eng->ring;
	struct SwDepStream *stream = eng->proc->stream;

	for (;;) {
		while (end->reqLen + end->reqPadding != 0) {
			unsigned int avail;

			if (end->srcMsg == NULL) {
				struct SwDepMsg *s = swDepMsgQueuePop(&eng->reqSrcQ);

				if (s != NULL) {
					end->srcMsg = s;
					end->srcLen = s->len;
				}
			}
			if (end->dstMsg == NULL) {
				struct SwDepMsg *d = swDepMsgQueuePop(&eng->reqDstQ);

				if (d != NULL) {
					end->dstMsg = d;
					end->dst = (unsigned char *)d->data + d->len;
					end->dstLen = d->bufLen - d->len;
				}
			}
			if (end->srcLen != 0)
				avail = (end->srcLen >= end->dstLen) ? end->dstLen : end->srcLen;
			else
				avail = end->dstLen;

			if (end->reqLen != 0) {
				unsigned int take = (avail >= end->reqLen) ? end->reqLen : avail;

				if (end->toTmpDst != 0)
					memcpy(end->dst, end->reqDst, take);
				if (end->srcLen != 0)
					end->srcLen -= take;
				end->dstLen -= take;
				end->dst += take;
				end->reqLen -= take;
				end->reqDst += take;
			} else if (end->reqPadding != 0) {
				unsigned int take = (avail >= end->reqPadding) ?
					end->reqPadding : avail;

				if (eng->isEncrypt != 0) {
					if (end->toTmpDst != 0)
						memcpy(end->dst, end->reqDst, take);
					end->dstLen -= take;
					end->dst += take;
				} else if (end->srcLen != 0) {
					end->srcLen -= take;
				}
				end->reqPadding = (unsigned char)(end->reqPadding - take);
			}

			if (end->srcLen == 0 && end->srcMsg != NULL) {
				swDepMsgMgrFree(&stream->msgMgr, end->srcMsg);
				end->srcMsg = NULL;
			}
			if (end->dstLen == 0 && end->dstMsg != NULL) {
				struct SwDepMsg *doneMsg = end->dstMsg;

				doneMsg->len = doneMsg->bufLen;
				swDepAesEndReqEmitMsg(end, doneMsg);
				end->dstMsg = NULL;
			}
			if (end->reqLen + end->reqPadding == 0) {
				--eng->reqCount;
				swDepAesReqRingPop(ring);
			}
		}

		swDepMutexLock(&eng->mutex);
		if (eng->notifyCount != 0) {
			struct SwDepAesReq *req;

			--eng->notifyCount;
			swDepMutexUnlock(&eng->mutex);
			req = swDepAesReqRingFront(ring);
			end->req = req;
			end->reqLen = req->len - req->padding;
			end->reqDst = req->dst;
			end->reqPadding = req->padding;
			end->toTmpDst = (req->dst == req->tmpDstBuf) ? 1 : 0;
			end->totalOut += end->reqLen;
		} else {
			swDepMutexUnlock(&eng->mutex);
			break;
		}
	}
}

static int swDepAesAddReqIsOpen(const struct SwDepAesAddReq *add)
{
	int open = 0;

	if (swDepAesAddReqIsEos(add) == 0)
		open = 1;
	return open;
}

static void swDepAesAddReqSetSrc(struct SwDepAesAddReq *add, struct SwDepMsg *msg)
{
	if (msg != NULL) {
		add->srcMsg = msg;
		add->src = (unsigned char *)msg->data;
		add->srcLen = msg->len;
		if (msg->cci != 255u)
			add->cci = msg->cci;
	} else {
		add->srcMsg = NULL;
		add->src = NULL;
		add->srcLen = 0;
	}
}

/* encrypt the full 16-byte temporary source block straight into the destination */
static struct SwDepAesReq *swDepAesReqRingNextFree(struct SwDepAesReqRing *ring)
{
	if (ring->count == 16)
		return NULL;
	return ring->tail;
}

static void swDepAesAddReqFillDst(struct SwDepAesAddReq *add)
{
	struct SwDepAesReq *slot = add->curReq;
	unsigned int count = 0x10;
	unsigned int n;

	slot->src = slot->tmpSrcBuf;
	slot->dst = add->dst;
	slot->len = count;
	if (slot->padding != 0) {
		n = count - slot->padding;
	} else {
		n = count;
		if (add->chunkLen + n > add->maxLen)
			n = add->maxLen - add->chunkLen;
		slot->padding = (unsigned char)(count - n);
	}
	add->chunkLen += n;
	add->dst += n;
	add->dstLen -= n;
	add->tmpSrcLen = 0;
}

/* encrypt the full 16-byte temporary source block into the temporary destination */
static void swDepAesAddReqFillTmpDst(struct SwDepAesAddReq *add)
{
	struct SwDepAesReq *slot = add->curReq;
	unsigned int count = 0x10;
	unsigned int n;

	slot->src = slot->tmpSrcBuf;
	slot->dst = slot->tmpDstBuf;
	slot->len = count;
	if (slot->padding != 0) {
		n = count - slot->padding;
	} else {
		n = count;
		if (add->chunkLen + n > add->maxLen) {
			n = add->maxLen - add->chunkLen;
			slot->padding = (unsigned char)(count - n);
		}
	}
	add->chunkLen += n;
	add->tmpSrcLen = 0;
	add->tmpDstLen = n;
}

static void swDepAesAddReqClearDst(struct SwDepAesAddReq *add)
{
	if (add->dstMsg != NULL) {
		add->dstMsg = NULL;
		add->dst = NULL;
		add->dstLen = 0;
	}
}

/* the out-of-line forwarding copy of the ADD request clear helper */
void swDepAesAddReqClearDstEntry(struct SwDepAesAddReq *add)
{
	swDepAesAddReqClearDst(add);
}

static void swDepAesAddReqConsumeTmpDst(struct SwDepAesAddReq *add)
{
	unsigned int take = (add->tmpDstLen >= add->dstLen) ? add->dstLen : add->tmpDstLen;

	add->dst += take;
	add->dstLen -= take;
	add->tmpDstLen -= take;
}

/* gather source bytes into the temporary 16-byte source block */
static unsigned int swDepAesAddReqCopyToTmpSrc(struct SwDepAesAddReq *add, unsigned int amount)
{
	unsigned int space = 16 - add->tmpSrcLen;
	unsigned int n = amount;
	unsigned int result;

	if (space < amount)
		n = space;
	memcpy(add->tmpSrc, add->src, n);
	add->src += n;
	add->srcLen -= n;
	add->tmpSrc += n;
	result = add->tmpSrcLen + n;
	add->tmpSrcLen = result;
	return result;
}

/* zero-pad the rest of the temporary source block */
static int swDepAesAddReqPadTmpSrc(struct SwDepAesAddReq *add)
{
	struct SwDepAesReq *slot = add->curReq;
	unsigned int amount = 16 - add->tmpSrcLen;

	memset(add->tmpSrc, 0, amount);
	add->tmpSrc += amount;
	add->tmpSrcLen += amount;
	slot->padding = (unsigned char)amount;
	return (int)amount;
}

/* encrypt whole blocks straight from the source into the destination */
static void swDepAesAddReqSetDirect(struct SwDepAesAddReq *add, unsigned int amount)
{
	struct SwDepAesReq *req = add->curReq;

	req->src = add->src;
	req->dst = add->dst;
	req->len = amount;
	add->chunkLen += amount;
	add->src += amount;
	add->srcLen -= amount;
	add->dst += amount;
	add->dstLen -= amount;
}

/* encrypt one 16-byte source block into the temporary destination */
static void swDepAesAddReqFillFromSrc(struct SwDepAesAddReq *add)
{
	struct SwDepAesReq *slot = add->curReq;
	unsigned int count = 0x10;
	unsigned int n = count;

	slot->src = add->src;
	slot->dst = slot->tmpDstBuf;
	slot->len = count;
	add->src += count;
	add->srcLen -= count;
	if (add->chunkLen + n > add->maxLen) {
		n = add->maxLen - add->chunkLen;
		slot->padding = (unsigned char)(count - n);
	}
	add->chunkLen += n;
	add->tmpDstLen = n;
}

static int swDepAesAddReqBuildOne(struct SwDepAesAddReq *add)
{
	struct SwDepAesProc *eng = add->owner;
	int result = 1;
	unsigned int srcSpace = add->srcLimit - add->chunkLen - add->tmpSrcLen;
	unsigned int dstSpace = add->dstLimit - add->chunkLen;
	unsigned int srcAvail = srcSpace >= add->srcLen ? add->srcLen : srcSpace;
	unsigned int dstAvail = dstSpace >= add->dstLen ? add->dstLen : dstSpace;
	int eosPending = add->srcLen == 0 && add->isEosMsg != 0;
	int needPad = eosPending || (eng->isEncrypt != 0 && eng->isPcp != 0 && srcSpace == 0);
	unsigned int blocks;

	if (add->tmpSrcLen == 16) {
		if (dstAvail < 16) {
			if (dstAvail == 0)
				return 0;
			if (dstAvail == dstSpace) {
				swDepAesAddReqFillTmpDst(add);
				swDepAesAddReqConsumeTmpDst(add);
			} else if (add->nextDstMsg != NULL) {
				swDepAesAddReqFillTmpDst(add);
				swDepAesAddReqConsumeTmpDst(add);
				swDepAesAddReqClearDst(add);
				swDepAesAddReqEnsureDst(add);
				swDepAesAddReqConsumeTmpDst(add);
			} else {
				return 0;
			}
		} else {
			swDepAesAddReqFillDst(add);
		}
		return result;
	}
	if (add->tmpSrcLen != 0) {
		if (srcAvail != 0) {
			swDepAesAddReqCopyToTmpSrc(add, srcAvail);
			return result;
		}
		if (needPad != 0)
			swDepAesAddReqPadTmpSrc(add);
		else
			return 0;
	} else {
		if (srcAvail < 16) {
			if (srcAvail == 0)
				return 0;
			swDepAesAddReqCopyToTmpSrc(add, srcAvail);
			return result;
		}
		if (dstAvail < 16) {
			if (dstAvail == dstSpace) {
				swDepAesAddReqFillFromSrc(add);
				swDepAesAddReqConsumeTmpDst(add);
			} else if (add->nextDstMsg != NULL) {
				swDepAesAddReqFillFromSrc(add);
				swDepAesAddReqConsumeTmpDst(add);
				swDepAesAddReqClearDst(add);
				swDepAesAddReqEnsureDst(add);
				swDepAesAddReqConsumeTmpDst(add);
			} else {
				return 0;
			}
		} else {
			if (16 * (dstAvail >> 4) <= 16 * (srcAvail >> 4))
				blocks = 16 * (dstAvail >> 4);
			else
				blocks = 16 * (srcAvail >> 4);
			swDepAesAddReqSetDirect(add, blocks);
		}
	}
	return result;
}

static void swDepAesReqRingPush(struct SwDepAesReqRing *ring)
{
	ring->count += 1;
	ring->tail += 1;
	if (ring->tail == ring->end)
		ring->tail = ring->items;
}

static void swDepAesAddReqPump(struct SwDepAesAddReq *add, int *cont)
{
	struct SwDepAesProc *eng = add->owner;
	struct SwDepAesReqRing *ring = &eng->ring;
	struct SwDepStream *stream = eng->proc->stream;

	if (*cont == 0)
		return;
	for (;;) {
		int gotSrc = 0;
		int gotDst;
		int built;
		int chunkDone;
		int eosDone;

		if (add->chunkLen != 0 && add->chunkLen >= add->maxLen) {
			*cont = 0;
			return;
		}
		if (add->srcMsg == NULL) {
			struct SwDepMsg *msg = swDepMsgQueuePop(&eng->srcQueue);

			if (msg != NULL) {
				if (msg->type == 7u) {
					add->isEosMsg = 1;
					swDepMsgMgrFree(&stream->msgMgr, msg);
					gotSrc = 1;
				} else if (msg->type >= 2u && msg->type <= 4u) {
					swDepAesAddReqSetSrc(add, msg);
					swDepMsgQueuePushTail(&eng->reqSrcQ, msg);
					gotSrc = 1;
				} else {
					swDepMsgMgrFree(&stream->msgMgr, msg);
				}
			}
		}
		gotDst = swDepAesAddReqEnsureDst(add);
		if (add->tmpDstLen == 0 && add->curReq == NULL) {
			struct SwDepAesReq *slot = swDepAesReqRingNextFree(ring);

			if (slot == NULL) {
				*cont = 0;
				return;
			}
			add->curReq = slot;
			slot->len = 0;
			slot->padding = 0;
			slot->src = NULL;
			slot->dst = NULL;
			add->tmpSrc = slot->tmpSrcBuf;
			add->tmpDst = slot->tmpDstBuf;
			add->tmpSrcLen = 0;
			add->tmpDstLen = 0;
		}
		built = swDepAesAddReqBuildOne(add);
		if (add->srcMsg != NULL && add->srcLen == 0)
			swDepAesAddReqSetSrc(add, NULL);
		chunkDone = (add->chunkLen >= add->maxLen);
		eosDone = (add->isEosMsg != 0 && add->srcMsg == NULL &&
			   add->tmpSrcLen == 0 && add->tmpDstLen == 0);
		if (add->dstMsg != NULL) {
			if ((eng->isPcp != 0 && eng->isEncrypt != 0 && chunkDone) || eosDone) {
				add->dstMsg->pktInfo = (add->chunkLen < add->maxLen) ?
					add->chunkLen : add->maxLen;
				swDepAesAddReqClearDst(add);
			} else if (add->dstLen == 0) {
				swDepAesAddReqClearDst(add);
			}
		}
		if (add->curReq != NULL && add->curReq->len != 0) {
			struct SwDepAesReq *submitted = add->curReq;

			swDepAesReqRingPush(ring);
			swDepAesHwSubmit(&eng->hw, submitted);
			++eng->reqCount;
			add->curReq = NULL;
		}
		if (eosDone) {
			add->isEos = 1;
			return;
		}
		if (chunkDone)
			return;
		if ((gotDst | gotSrc | built) == 0)
			break;
		if (*cont == 0)
			return;
	}
	*cont = 0;
}

static int swDepAesAddReqIsFull(const struct SwDepAesAddReq *add)
{
	int full = 0;

	if (add->chunkLen >= add->maxLen)
		full = 1;
	return full;
}

static void swDepAesEngineStepRun(struct SwDepAesProc *eng, int *cont)
{
	struct SwDepAesAddReq *add = &eng->addReq;
	struct SwDepAesEndReq *end = &eng->endReq;

	do {
		if (swDepAesAddReqIsHdrActive(add) != 0) {
			swDepAesAddReqCopyHdr(add, cont);
		} else {
			if (eng->notifyCount != 0)
				swDepAesEndReqDrain(end);
			if (swDepAesAddReqIsOpen(add) != 0) {
				swDepAesAddReqPump(add, cont);
				if (eng->notifyCount != 0)
					*cont = 1;
			} else {
				*cont = 0;
			}
		}
	} while (*cont != 0);

	if (eng->reqCount == 0) {
		if (swDepAesAddReqIsEos(add) != 0) {
			eng->state = 5;
			*cont = 1;
		} else if (swDepAesAddReqIsFull(add) != 0) {
			eng->state = 4;
			*cont = 1;
		}
	}
}

static void swDepAesEndReqFlushPartial(struct SwDepAesEndReq *end)
{
	if (end->dstMsg != NULL) {
		struct SwDepMsg *msg = end->dstMsg;

		msg->len = msg->bufLen - end->dstLen;
		swDepAesEndReqEmitMsg(end, msg);
		end->dstLen = 0;
		end->dstMsg = NULL;
	}
}

static void swDepAesEngineStepFlush(struct SwDepAesProc *eng, int flushDst, int *cont)
{
	if (flushDst != 0) {
		swDepAesAddReqClearDst(&eng->addReq);
		swDepAesEndReqFlushPartial(&eng->endReq);
	}
	eng->state = (eng->addReq.isEos != 0) ? 5 : 1;
	*cont = 1;
}

static void swDepAesEngineStepEos(struct SwDepAesProc *eng, int *cont)
{
	swDepAesAddReqClearDst(&eng->addReq);
	swDepAesEndReqFlushPartial(&eng->endReq);
	swDepProcPushEos(eng->proc->nextProc);
	eng->proc->isEos = 1;
	eng->state = 6;
	*cont = 1;
}

static void swDepAesEngineDump(struct SwDepAesProc *eng)
{
	swMwTrace("sw dep:<aesproc>\n");
	swMwTrace("sw dep:  state          = %s\n", swDepAesEngineStateName(eng));
	swMwTrace("sw dep:  req_count      = %d\n", eng->reqCount);
	swMwTrace("sw dep:  notify_count   = %d\n", eng->notifyCount);
	swMwTrace("sw dep:  <mqueue_src>\n");
	swMwTrace("sw dep:  <mqueue_reqsrc>\n");
	swMwTrace("sw dep:  <mqueue_reqdst>\n");
	swDepAesAddReqDump(&eng->addReq);
	swDepAesEndReqDump(&eng->endReq);
}

static const char *swDepAesEngineStateName(const struct SwDepAesProc *eng)
{
	(void)eng;
	return "";
}
