/*
 * NGP/kermit/src/lib/libpd/libpdbluetooth.c
 *
 * Factory Bluetooth inquiry, device pairing/name readout, and callback
 * event monitor over SceBt.
 */

#include "libpd.h"

static SceUID s_btCallbackId = -1;
static int    s_btInitialized = 0;

static int bt_event_callback(int notifyId, int notifyCount, int notifyArg, void *common)
{
	SceUInt8 evBuf[64];
	(void)notifyId; (void)notifyCount; (void)notifyArg; (void)common;
	memset(evBuf, 0, sizeof(evBuf));
	sceBtReadEvent(evBuf, 1);
	return 0;
}

int pdLibBtInit(void)
{
	int ret;

	if (s_btInitialized)
		return SCE_OK;

	s_btCallbackId = sceKernelCreateCallback("pdLibBtCallback", 0, bt_event_callback, SCE_NULL);
	if (s_btCallbackId < 0)
		return s_btCallbackId;

	ret = sceBtRegisterCallback(s_btCallbackId, 0, 0xFFFFFFFF, 0xFFFFFFFF);
	if (ret < 0) {
		sceKernelDeleteCallback(s_btCallbackId);
		s_btCallbackId = -1;
		return ret;
	}

	s_btInitialized = 1;
	return SCE_OK;
}

int pdLibBtTerm(void)
{
	if (!s_btInitialized)
		return SCE_OK;
	if (s_btCallbackId >= 0) {
		sceBtUnregisterCallback(s_btCallbackId);
		sceKernelDeleteCallback(s_btCallbackId);
		s_btCallbackId = -1;
	}
	s_btInitialized = 0;
	return SCE_OK;
}

int pdLibBtInquiry(void *outResults, int maxCount, SceUInt32 timeoutSec)
{
	int ret;
	SceUInt32 i;

	if (outResults == SCE_NULL || maxCount <= 0)
		return SCE_PD_ERROR_INVALID_ARG;

	ret = sceBtStartInquiry();
	if (ret < 0)
		return ret;

	for (i = 0; i < timeoutSec * 10u; ++i) {
		sceKernelDelayThreadCB(100000);
	}

	sceBtStopInquiry();
	return sceBtGetRegisteredInfo(0, 0, outResults, (SceSize)maxCount * 64u);
}
