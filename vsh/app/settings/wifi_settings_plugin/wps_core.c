/*
 * wps_core.c - WPS enrollee context, PBC/PIN state machine, EAPOL session,
 * WSC attribute framing, and PIN generator (0x811944a0..0x81197260).
 */

#include "wps_internal.h"
#include <kernel.h>
#include <net.h>
#include <stdarg.h>

static const SceUInt8 s_defaultUuid[16] = {
	0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
	0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F
};

static const SceUInt8 s_wfaOui[3] = { 0x00, 0x37, 0x2A };
static const SceUInt8 s_wpsIeOui[4] = { 0x00, 0x50, 0xF2, 0x04 };
static const SceUInt8 s_paeMulticastMac[6] = { 0x01, 0x80, 0xC2, 0x00, 0x00, 0x03 };

static void wpsFreeDeviceInfoStrings(WpsDeviceInfo *info)
{
	wpsFieldFree(&info->fields[2]);
	wpsFieldFree(&info->fields[8]);
	wpsFieldFree(&info->fields[9]);
	wpsFieldFree(&info->fields[10]);
	wpsFieldFree(&info->fields[11]);
	wpsFieldFree(&info->fields[14]);
}

SceInt32 wpsContextApplyOptions(WpsContext *ctx, WpsDeviceInfo *info, const SceUInt32 *args)
{
	SceInt32 err = 0;
	SceUInt32 opt = *args++;

	while (opt != 0) {
		SceUInt8 optByte = 0;
		SceUInt16 optHalf = 0;
		SceUInt32 optWord = 0;
		const char *vstr = NULL;

		switch (opt) {
		case 1: case 2: case 6: case 8: case 16: case 20: case 21: case 22:
			optByte = (SceUInt8)*args++;
			break;
		case 3: case 9: case 10: case 11: case 12: case 15:
			vstr = (const char *)(*args++);
			break;
		case 4: case 5: case 7: case 13: case 14: case 17: case 19:
			optHalf = (SceUInt16)*args++;
			break;
		case 18:
		case 24: case 25: case 26: case 27: case 28: case 29:
		case 30: case 31: case 32: case 33: case 34: case 35:
		case 36: case 37: case 38: case 39:
		case 100: case 101: case 102:
			optWord = *args++;
			break;
		default:
			err = 1;
			break;
		}

		switch (opt) {
		case 1:
			wpsFieldSetU8(&info->fields[0], optByte);
			break;
		case 3:
			info->fields[2].len = 16;
			wpsFieldSetBytes(&info->fields[2], vstr);
			break;
		case 4:
			wpsFieldSetU16(&info->fields[3], optHalf);
			break;
		case 5:
			wpsFieldSetU16(&info->fields[4], optHalf);
			break;
		case 6:
			wpsFieldSetU8(&info->fields[5], optByte);
			break;
		case 7:
			wpsFieldSetU16(&info->fields[6], optHalf);
			break;
		case 8:
			wpsFieldSetU8(&info->fields[7], optByte);
			break;
		case 9: {
			SceSize n = sceClibStrnlen(vstr, 64);
			info->fields[8].len = n;
			if (n <= 64)
				wpsFieldSetBytes(&info->fields[8], vstr);
			else
				err = 1;
			break;
		}
		case 10: {
			SceSize n = sceClibStrnlen(vstr, 32);
			info->fields[9].len = n;
			if (n <= 32)
				wpsFieldSetBytes(&info->fields[9], vstr);
			else
				err = 1;
			break;
		}
		case 11: {
			SceSize n = sceClibStrnlen(vstr, 32);
			info->fields[10].len = n;
			if (n <= 32)
				wpsFieldSetBytes(&info->fields[10], vstr);
			else
				err = 1;
			break;
		}
		case 12: {
			SceSize n = sceClibStrnlen(vstr, 32);
			info->fields[11].len = n;
			if (n <= 32)
				wpsFieldSetBytes(&info->fields[11], vstr);
			else
				err = 1;
			break;
		}
		case 13:
			wpsFieldSetU16(&info->fields[12], optHalf);
			break;
		case 14:
			wpsFieldSetU16(&info->fields[13], optHalf);
			break;
		case 15: {
			SceSize n = sceClibStrnlen(vstr, 32);
			info->fields[14].len = n;
			if (n <= 32)
				wpsFieldSetBytes(&info->fields[14], vstr);
			else
				err = 1;
			break;
		}
		case 16:
			wpsFieldSetU8(&info->fields[15], optByte);
			break;
		case 17:
			wpsFieldSetU16(&info->fields[16], optHalf);
			break;
		case 18:
			wpsFieldSetU32(&info->fields[17], optWord | 0x80000000U);
			break;
		case 19:
			wpsFieldSetU16(&info->fields[18], optHalf);
			break;
		case 20:
			wpsFieldSetU8(&info->fields[19], optByte);
			break;
		case 21:
			wpsFieldSetU8(&info->fields[20], optByte);
			break;
		case 22:
			wpsFieldSetU8(&info->fields[21], optByte);
			break;
		case 24:
			wpsFieldSetU32(&info->fields[23], optWord);
			break;
		case 25:
			wpsFieldSetU32(&info->fields[24], optWord);
			break;
		case 26:
			wpsFieldSetU32(&info->fields[25], optWord);
			break;
		case 27:
			wpsFieldSetU32(&info->fields[26], optWord);
			break;
		case 28:
			wpsFieldSetU32(&info->fields[27], optWord);
			break;
		case 29:
			wpsFieldSetU32(&info->fields[28], optWord);
			break;
		case 30:
			wpsFieldSetU32(&info->fields[29], optWord);
			break;
		case 31:
			wpsFieldSetU32(&info->fields[30], optWord);
			break;
		case 32:
			wpsFieldSetU32(&info->fields[31], optWord);
			break;
		case 33:
			wpsFieldSetU32(&info->fields[32], optWord);
			break;
		case 34:
			wpsFieldSetU32(&info->fields[33], optWord);
			break;
		case 35:
			wpsFieldSetU32(&info->fields[34], optWord);
			break;
		case 36:
			wpsFieldSetU32(&info->fields[36], optWord);
			break;
		case 37:
			wpsFieldSetU32(&info->fields[37], optWord);
			break;
		case 38:
			wpsFieldSetU32(&info->fields[35], optWord);
			break;
		case 39:
			wpsFieldSetU32(&info->fields[39], optWord);
			break;
		case 100:
			wpsWlanSetConfig(ctx->wlanIf, 100, optWord, 0);
			break;
		case 101:
			wpsWlanSetConfig(ctx->wlanIf, 101, optWord, 0);
			break;
		case 102:
			wpsFieldSetU32(&info->fields[38], optWord);
			wpsWlanSetConfig(ctx->wlanIf, 102, optWord, 0);
			break;
		default:
			err = 1;
			break;
		}
		opt = *args++;
	}
	return err;
}

SceInt32 wpsContextSetOptions(WpsContext *ctx, ...)
{
	va_list ap;
	SceInt32 res;

	va_start(ap, ctx);
	res = wpsContextApplyOptions(ctx, ctx->localInfo, (const SceUInt32 *)ap);
	va_end(ap);
	return res;
}

WpsContext *wpsContextCreate(WpsWlanIf *iface, ...)
{
	va_list ap;
	WpsContext *ctx;

	va_start(ap, iface);
	ctx = (WpsContext *)wpsOsMalloc(sizeof(WpsContext));
	if (ctx != NULL) {
		sceClibMemset(ctx, 0, sizeof(WpsContext));
		ctx->localInfo = (WpsDeviceInfo *)wpsOsMalloc(sizeof(WpsDeviceInfo));
		if (ctx->localInfo != NULL) {
			sceClibMemset(ctx->localInfo, 0, sizeof(WpsDeviceInfo));
			ctx->peerInfo = (WpsDeviceInfo *)wpsOsMalloc(sizeof(WpsDeviceInfo));
			if (ctx->peerInfo != NULL) {
				sceClibMemset(ctx->peerInfo, 0, sizeof(WpsDeviceInfo));
				ctx->wlanIf = iface;
				if (iface != NULL)
					iface->ctx = ctx;
				ctx->eventLoop = wpsEventLoopCreate(0, 0, NULL, NULL);
				if (ctx->eventLoop != NULL) {
					ctx->eventLoop->ctx = ctx;
					ctx->pinLen = 0;
					ctx->status = 17;
					ctx->errorFlags = 0;
					ctx->apList = wpsApListCreate(128);
					if (ctx->apList != NULL) {
						wpsContextSetOptions(
							ctx,
							1, 0x10,
							9, "Sony Interactive Entertainment Inc.",
							3, s_defaultUuid,
							10, "PlayStation(R)Vita",
							15, "PlayStation(R)Vita",
							11, "0",
							12, "0",
							13, 1,
							14, 1,
							16, 1,
							4, 0x23,
							5, 0x0D,
							6, 1,
							7, 0x4288,
							8, 1,
							17, 1,
							18, 0,
							20, 1,
							21, 0x20,
							22, 0,
							0);
						wpsContextSetOptions(
							ctx,
							24, 120000,
							25, 120000,
							26, 5000,
							27, 2,
							28, 2,
							29, 2,
							32, 2,
							33, 45000,
							30, 2,
							31, 1,
							34, 5,
							35, 0,
							38, 0,
							36, 30,
							37, 12,
							101, 0,
							102, 0,
							39, 0,
							0);
						if (wpsContextApplyOptions(ctx, ctx->localInfo, (const SceUInt32 *)ap) == 0) {
							wpsWlanSetIe(ctx->wlanIf, 1, NULL, 0);
							wpsWlanSetIe(ctx->wlanIf, 2, NULL, 0);
							va_end(ap);
							return ctx;
						}
					}
					if (ctx->eventLoop != NULL)
						wpsEventLoopDestroy(ctx->eventLoop);
				}
			}
		}
	}
	va_end(ap);

	if (iface != NULL)
		iface->ctx = NULL;
	if (ctx != NULL) {
		if (ctx->localInfo != NULL) {
			wpsFreeDeviceInfoStrings(ctx->localInfo);
			wpsOsFree(ctx->localInfo);
		}
		if (ctx->peerInfo != NULL) {
			wpsFreeDeviceInfoStrings(ctx->peerInfo);
			wpsOsFree(ctx->peerInfo);
		}
		wpsOsFree(ctx);
	}
	return NULL;
}

SceInt32 wpsContextDestroy(WpsContext *ctx)
{
	wpsWlanSetIe(ctx->wlanIf, 1, NULL, 0);
	wpsWlanSetIe(ctx->wlanIf, 2, NULL, 0);
	if (ctx->eventLoop != NULL)
		wpsEventLoopDestroy(ctx->eventLoop);
	if (ctx->apList != NULL)
		wpsApListDestroy(ctx->apList);
	wpsFreeDeviceInfoStrings(ctx->localInfo);
	wpsOsFree(ctx->localInfo);
	wpsFreeDeviceInfoStrings(ctx->peerInfo);
	wpsOsFree(ctx->peerInfo);
	wpsOsFree(ctx);
	return 0;
}

SceUInt32 wpsScanVerifyCredentials(WpsContext *ctx, SceUInt32 maxAttempts)
{
	WpsEvent evt;
	SceUInt32 scanCount = 0;
	SceUInt32 verified = 0;
	SceUInt32 attempt = 0;
	SceUInt32 i;
	char tmp[128];

	wpsEventLoopSetMask(ctx->eventLoop, 0x7FF);
	while (attempt < maxAttempts) {
		wpsEventLoopWait(ctx->eventLoop, ctx->wlanIf, &evt);
		ctx->lastEvent = &evt;
		if (evt.type == 4) {
			ctx->errorFlags |= 1U;
			ctx->status = 3;
			ctx->errorFlags |= 0x800U;
			return 0;
		}
		for (i = 0; i < ctx->credentialCount; i++) {
			if (wpsApListFindBySsid(ctx->apList, ctx->credentials[i].ssid, ctx->credentials[i].ssidLen) != NULL) {
				if ((ctx->credentials[i].flags & 0x20U) == 0) {
					ctx->credentials[i].flags |= 0x20U;
					verified++;
				}
			}
		}
		if (verified == ctx->credentialCount)
			break;
		if (wpsWlanStartScan(ctx->wlanIf, 0) != 0)
			return 0;
		if (wpsWlanGetScanResults(ctx->wlanIf, ctx->apList, &scanCount) != 0)
			return 0;
		attempt++;
	}

	for (i = 0; i < ctx->credentialCount; i++) {
		if ((ctx->credentials[i].flags & 0x20U) == 0)
			sceClibSnprintf(tmp, sizeof(tmp), "%s", (const char *)ctx->credentials[i].ssid);
	}
	if (verified == 0)
		ctx->errorFlags |= 0x800U;
	return verified;
}

SceInt32 wpsUpdateProbeAssocIe(WpsContext *ctx, SceUInt32 mask)
{
	WpsDeviceInfo *info = ctx->localInfo;
	WpsTlvBuf probeTlv;
	WpsTlvBuf assocTlv;
	WpsTlvBuf wfaTlv;
	SceUInt8 priDev[8];
	SceUInt8 wfaBuf[64];
	SceUInt8 probeBuf[256];
	SceUInt8 assocBuf[256];

	if ((mask & 1U) != 0 && info->fields[20].val.byteVal != 0x10) {
		wpsTlvBufInitWrite(&probeTlv, g_wpsAttrDesc, probeBuf + 6, 250);
		wpsTlvBufWriteInt(&probeTlv, 0x104A, 0x10);
		wpsTlvBufWriteInt(&probeTlv, 0x103A, info->fields[19].val.byteVal);
		wpsTlvBufWriteInt(&probeTlv, 0x1008, info->fields[6].val.halfVal);
		wpsTlvBufWriteBytes(&probeTlv, 0x1047, info->fields[2].val.ptr, info->fields[2].len);
		wpsBuildPrimaryDevType(priDev, info->fields[12].val.halfVal, info->fields[13].val.halfVal);
		wpsTlvBufWriteBytes(&probeTlv, 0x1054, priDev, 8);
		wpsTlvBufWriteInt(&probeTlv, 0x103C, info->fields[15].val.byteVal);
		wpsTlvBufWriteInt(&probeTlv, 0x1002, info->fields[16].val.halfVal);
		wpsTlvBufWriteInt(&probeTlv, 0x1009, 0);
		wpsTlvBufWriteInt(&probeTlv, 0x1012, ctx->devPasswordId);
		wpsTlvBufWriteBytes(&probeTlv, 0x1021, info->fields[8].val.ptr, info->fields[8].len);
		wpsTlvBufWriteBytes(&probeTlv, 0x1023, info->fields[9].val.ptr, info->fields[9].len);
		wpsTlvBufWriteBytes(&probeTlv, 0x1024, info->fields[10].val.ptr, info->fields[10].len);
		wpsTlvBufWriteBytes(&probeTlv, 0x1011, info->fields[14].val.ptr, info->fields[14].len);

		wpsTlvBufInitWrite(&wfaTlv, g_wpsWfaExtDesc, wfaBuf + 3, 61);
		wpsTlvBufWriteInt(&wfaTlv, 0, 0x20);
		wpsTlvBufWriteInt(&wfaTlv, 3, 1);
		sceClibMemcpy_safe(wfaBuf, s_wfaOui, 3);
		wpsTlvBufWriteBytes(&probeTlv, 0x1049, wfaBuf, 9);

		probeBuf[0] = 0xDD;
		probeBuf[1] = (SceUInt8)(probeTlv.length + 4);
		sceClibMemcpy_safe(probeBuf + 2, s_wpsIeOui, 4);
		wpsWlanSetIe(ctx->wlanIf, 1, probeBuf, probeTlv.length + 6);
	}

	if ((mask & 2U) != 0) {
		wpsTlvBufInitWrite(&assocTlv, g_wpsAttrDesc, assocBuf + 6, 250);
		wpsTlvBufWriteInt(&assocTlv, 0x104A, 0x10);
		wpsTlvBufWriteInt(&assocTlv, 0x103A, info->fields[19].val.byteVal);

		wpsTlvBufInitWrite(&wfaTlv, g_wpsWfaExtDesc, wfaBuf + 3, 61);
		wpsTlvBufWriteInt(&wfaTlv, 0, 0x20);
		sceClibMemcpy_safe(wfaBuf, s_wfaOui, 3);
		wpsTlvBufWriteBytes(&assocTlv, 0x1049, wfaBuf, 6);

		assocBuf[0] = 0xDD;
		assocBuf[1] = (SceUInt8)(assocTlv.length + 4);
		sceClibMemcpy_safe(assocBuf + 2, s_wpsIeOui, 4);
		wpsWlanSetIe(ctx->wlanIf, 2, assocBuf, assocTlv.length + 6);
	}
	return 0;
}

SceInt32 wpsMapErrorStatus(WpsContext *ctx)
{
	SceUInt32 flags = ctx->errorFlags;

	if (ctx->status == 0)
		return 0;
	if ((flags & 1U) != 0)
		return 3;
	if ((flags & 0x100000U) != 0)
		return 7;
	if ((flags & 0x40U) != 0)
		return (ctx->devPasswordId == 0) ? 6 : 1;
	if ((flags & 2U) != 0)
		return 4;
	if ((flags & 0x2020300U) != 0)
		return 2;
	if ((flags & 0xB5011C38U) != 0)
		return 1;
	return 17;
}

SceInt32 wpsRunEnrolleeOnAp(WpsContext *ctx, WpsApInfo *ap, SceUInt32 devPwId,
                            const char *pin, SceUInt32 pinLen)
{
	WpsEvent evt;
	SceUInt8 *v2Ptr;
	SceUInt32 m2dRetries = 0;
	SceUInt32 sessionRetries = 0;

	ctx->devPasswordId = devPwId;
	v2Ptr = (SceUInt8 *)wpsTlvNodeGetData(ap->version2);
	if (v2Ptr != NULL && *v2Ptr != 0x10)
		ctx->peerIsV2 = 1;
	wpsFieldSetU8(&ctx->localInfo->fields[1], ctx->localInfo->fields[20].val.byteVal);
	wpsUpdateProbeAssocIe(ctx, 2);

	if (ap->ieData == NULL) {
		ctx->status = 1;
		ctx->errorFlags |= 0x1000U;
		ctx->status = wpsMapErrorStatus(ctx);
		return ctx->status;
	}

	ctx->pinLen = pinLen;
	ctx->status = 17;
	ctx->errorFlags = 0;

	for (;;) {
		SceUInt32 assocAttempt = 0;
		SceInt32 res;
		SceInt32 connected = 0;

		for (;;) {
			wpsEventLoopSetMask(ctx->eventLoop, 0x7FF);
			wpsEventLoopWait(ctx->eventLoop, ctx->wlanIf, &evt);
			ctx->lastEvent = &evt;
			if (evt.type == 4) {
				ctx->status = 3;
				ctx->errorFlags |= 1U;
				break;
			}
			if (evt.type == 16) {
				ctx->status = 4;
				ctx->errorFlags |= 2U;
				break;
			}
			if (wpsWlanConnect(ctx->wlanIf, ap, 0) == 0) {
				connected = 1;
				break;
			}
			if (assocAttempt++ >= ctx->localInfo->fields[33].val.wordVal) {
				ctx->errorFlags |= 8U;
				break;
			}
			sceKernelDelayThread(1000000);
		}
		if (!connected)
			break;

		if (wpsWlanOpenEapol(ctx->wlanIf) != 0) {
			ctx->errorFlags |= 8U;
			break;
		}

		ctx->currentAp = ap;
		wpsEventLoopNotifyProgress(ctx->eventLoop, 0x8000000U);
		res = wpsEapolSession(ctx, ap->bssid, devPwId, pin);
		wpsWlanDisconnect(ctx->wlanIf, ap, 0);
		ctx->eventLoop->pendingBits &= 0xFFFFFC37U;
		ctx->status = (SceUInt32)res;

		if (res == 0) {
			SceUInt32 verifyAttempts = ctx->localInfo->fields[34].val.wordVal;
			if (verifyAttempts != 0) {
				if (ctx->currentAp != NULL) {
					if (sceClibStrncasecmp((const char *)ctx->currentAp->ssid, "ESSID-AOSS", 10) == 0)
						verifyAttempts = ctx->localInfo->fields[36].val.wordVal;
					if (ctx->currentAp != NULL && ctx->peerInfo->fields[8].isSet != 0 &&
					    sceClibStrncasecmp((const char *)ctx->peerInfo->fields[8].val.ptr, "D-Link", 6) == 0)
						verifyAttempts = ctx->localInfo->fields[37].val.wordVal;
				}
				wpsScanVerifyCredentials(ctx, verifyAttempts);
			}
			break;
		}
		if (res == 3 || res == 7)
			break;

		if ((ctx->errorFlags & 0x10000000U) != 0) {
			if (m2dRetries++ >= ctx->localInfo->fields[27].val.wordVal) {
				ctx->errorFlags |= 0x100U;
				break;
			}
			ctx->errorFlags &= ~0x10000000U;
			sceKernelDelayThread(ctx->localInfo->fields[28].val.wordVal * 1000000U);
		} else {
			if ((ctx->errorFlags & 0x100000U) != 0 || (pin != NULL && (ctx->errorFlags & 0x40U) != 0))
				break;
			if (sessionRetries++ >= ctx->localInfo->fields[29].val.wordVal) {
				ctx->errorFlags |= 0x200U;
				break;
			}
			sceKernelDelayThread(ctx->localInfo->fields[30].val.wordVal * 1000000U);
		}
	}

	ctx->status = (SceUInt32)wpsMapErrorStatus(ctx);
	return (SceInt32)ctx->status;
}

SceInt32 wpsRunPbc(WpsContext *ctx)
{
	WpsEvent evt;
	SceUInt8 drainBuf[0x800];
	SceUInt32 scanCount = 0;
	WpsApInfo *selectedAp = NULL;
	SceUInt32 overlapScansLeft = 0;
	SceInt32 aborted = 0;

	ctx->devPasswordId = 4;
	wpsEventLoopNotifyProgress(ctx->eventLoop, 0x1000000U);
	wpsEventLoopSetTimer(ctx->eventLoop, 1, ctx->localInfo->fields[23].val.wordVal);
	wpsUpdateProbeAssocIe(ctx, 1);

	while (!aborted && (selectedAp == NULL || overlapScansLeft != 0)) {
		if (wpsWlanStartScan(ctx->wlanIf, 1) != 0) {
			ctx->status = 1;
			ctx->errorFlags |= 0x2000U;
			aborted = 1;
			break;
		}
		wpsEventLoopNotifyProgress(ctx->eventLoop, 0x2000000U);
		wpsEventLoopSetMask(ctx->eventLoop, 0x7FF);

		for (;;) {
			wpsEventLoopWait(ctx->eventLoop, ctx->wlanIf, &evt);
			ctx->lastEvent = &evt;
			if (evt.type == 4) {
				ctx->status = 3;
				ctx->errorFlags |= 1U;
				aborted = 1;
				break;
			}
			if (evt.type == 16) {
				ctx->status = 4;
				ctx->errorFlags |= 2U;
				aborted = 1;
				break;
			}
			if (evt.type == 2) {
				wpsEventLoopSetTimer(ctx->eventLoop, 1, ctx->localInfo->fields[23].val.wordVal);
				continue;
			}
			if (evt.type == 0x40) {
				wpsWlanRecvEapol(ctx->wlanIf, drainBuf, sizeof(drainBuf));
				continue;
			}
			if (evt.type == 0x80) {
				WpsApInfo *ap;
				if (wpsWlanGetScanResults(ctx->wlanIf, ctx->apList, &scanCount) != 0) {
					ctx->status = 1;
					aborted = 1;
					break;
				}
				if (overlapScansLeft != 0)
					overlapScansLeft--;

				for (ap = ctx->apList->head; ap != NULL; ap = ap->next) {
					void *selUuid = (selectedAp != NULL) ? wpsTlvNodeGetData(selectedAp->uuidE) : NULL;
					void *curUuid = wpsTlvNodeGetData(ap->uuidE);
					SceUInt16 *dpw = (SceUInt16 *)wpsTlvNodeGetData(ap->devPasswordId);

					if (ap->wpsIe != NULL && ap->selectedRegistrar != NULL &&
					    *(SceUInt8 *)wpsTlvNodeGetData(ap->selectedRegistrar) != 0 &&
					    dpw != NULL && *dpw == 4) {
						if (selectedAp != NULL && curUuid != NULL && selUuid != NULL &&
						    sceClibMemcmp(selUuid, curUuid, 16) != 0) {
							ctx->status = 5;
							ctx->errorFlags |= 4U;
							aborted = 1;
							break;
						}
						if (selectedAp == NULL) {
							if (ctx->localInfo->fields[31].isSet != 0)
								overlapScansLeft = ctx->localInfo->fields[31].val.wordVal;
							selectedAp = ap;
						}
					}
				}
				break;
			}
		}
	}

	if (!aborted) {
		WpsApInfo *ap;
		wpsEventLoopNotifyProgress(ctx->eventLoop, 0x4000000U);
		for (ap = ctx->apList->head; ap != NULL; ap = ap->next) {
			SceUInt16 *dpw = (SceUInt16 *)wpsTlvNodeGetData(ap->devPasswordId);
			if (ap->wpsIe != NULL && ap->selectedRegistrar != NULL &&
			    *(SceUInt8 *)wpsTlvNodeGetData(ap->selectedRegistrar) != 0 &&
			    dpw != NULL && *dpw == 4) {
				selectedAp = ap;
				break;
			}
		}
		wpsRunEnrolleeOnAp(ctx, selectedAp, 4, NULL, 8);
	}

	wpsEventLoopSetTimer(ctx->eventLoop, 1, 0);
	wpsWlanSetIe(ctx->wlanIf, 1, NULL, 0);
	wpsWlanSetIe(ctx->wlanIf, 2, NULL, 0);
	wpsEventLoopNotifyProgress(ctx->eventLoop, 0x10000000U);
	return (SceInt32)ctx->status;
}

SceInt32 wpsRunPin(WpsContext *ctx, const char *pin, SceUInt32 pinLen)
{
	WpsEvent evt;
	SceUInt8 drainBuf[0x800];
	SceUInt32 scanCount = 0;
	SceUInt32 accumErr = 0;
	SceUInt32 fallbackMode = 0;
	SceInt32 finished = 0;

	ctx->devPasswordId = 0;
	wpsEventLoopNotifyProgress(ctx->eventLoop, 0x1000000U);
	if (pinLen != 4 && pinLen != 8) {
		ctx->status = 1;
		finished = 1;
	} else {
		wpsEventLoopSetTimer(ctx->eventLoop, 1, ctx->localInfo->fields[23].val.wordVal);
		wpsUpdateProbeAssocIe(ctx, 1);
	}

	while (!finished) {
		if (fallbackMode == 0) {
			SceUInt32 elapsed = ctx->localInfo->fields[23].val.wordVal - wpsEventLoopGetTimerRemain(ctx->eventLoop, 1);
			if (elapsed > ctx->localInfo->fields[32].val.wordVal)
				fallbackMode = 1;
		}
		if (wpsWlanStartScan(ctx->wlanIf, 1) != 0) {
			ctx->status = 1;
			break;
		}
		wpsEventLoopNotifyProgress(ctx->eventLoop, 0x2000000U);
		wpsEventLoopSetMask(ctx->eventLoop, 0x7FF);

		for (;;) {
			wpsEventLoopWait(ctx->eventLoop, ctx->wlanIf, &evt);
			ctx->lastEvent = &evt;
			if (evt.type == 4) {
				ctx->status = 3;
				ctx->errorFlags |= 1U;
				finished = 1;
				break;
			}
			if (evt.type == 16) {
				ctx->status = 4;
				ctx->errorFlags |= 2U;
				finished = 1;
				break;
			}
			if (evt.type == 2) {
				wpsEventLoopSetTimer(ctx->eventLoop, 1, ctx->localInfo->fields[23].val.wordVal);
				continue;
			}
			if (evt.type == 0x40) {
				wpsWlanRecvEapol(ctx->wlanIf, drainBuf, sizeof(drainBuf));
				continue;
			}
			if (evt.type == 0x80) {
				WpsApInfo *ap;
				WpsApInfo *preferred = NULL;
				SceUInt32 triedCount = 0;

				if (wpsWlanGetScanResults(ctx->wlanIf, ctx->apList, &scanCount) != 0) {
					ctx->status = 1;
					finished = 1;
					break;
				}

				for (ap = ctx->apList->head; ap != NULL; ap = ap->next) {
					SceUInt8 *sr = (SceUInt8 *)wpsTlvNodeGetData(ap->selectedRegistrar);
					SceUInt16 *dpw = (SceUInt16 *)wpsTlvNodeGetData(ap->devPasswordId);
					if ((SceInt32)ap->flags >= 0 && ap->wpsIe != NULL &&
					    sr != NULL && *sr != 0 && dpw != NULL && *dpw == 0) {
						preferred = ap;
						if (ctx->localInfo->fields[21].val.byteVal == 0) {
							SceUInt8 *macs = (SceUInt8 *)wpsTlvNodeGetData(ap->authorizedMacs);
							if (macs != NULL) {
								SceUInt32 mlen = ap->authorizedMacs->length;
								if (mlen >= 6 && (mlen % 6) == 0 &&
								    wpsFindMacInList(macs, mlen, ctx->wlanIf->macAddr) != -1)
									break;
							}
						}
					}
				}

				for (ap = ctx->apList->head; ap != NULL; ap = ap->next) {
					SceUInt8 *sr = (SceUInt8 *)wpsTlvNodeGetData(ap->selectedRegistrar);
					SceUInt16 *dpw = (SceUInt16 *)wpsTlvNodeGetData(ap->devPasswordId);
					if (ap->wpsIe == NULL)
						continue;
					if (sr == NULL || dpw == NULL || *sr == 0 || *dpw != 0) {
						if (fallbackMode == 0)
							continue;
						if (preferred != NULL)
							ap = preferred;
					} else if (fallbackMode != 0 && preferred != NULL) {
						ap = preferred;
					}

					if ((SceInt32)ap->flags >= 0) {
						SceInt32 res;
						wpsEventLoopNotifyProgress(ctx->eventLoop, 0x4000000U);
						res = wpsRunEnrolleeOnAp(ctx, ap, 0, pin, pinLen);
						ap->flags |= 0x80000000U;
						triedCount++;
						if (res == 0) {
							accumErr = 0;
							finished = 1;
							break;
						}
						if (res == 3 || res == 4 || res == 7) {
							finished = 1;
							break;
						}
						accumErr |= ctx->errorFlags;
						if (fallbackMode != 0)
							break;
					}
				}

				if (!finished && triedCount == 0) {
					for (ap = ctx->apList->head; ap != NULL; ap = ap->next)
						ap->flags &= ~0x80000000U;
				}
				break;
			}
		}
	}

	wpsEventLoopSetTimer(ctx->eventLoop, 1, 0);
	wpsWlanSetIe(ctx->wlanIf, 1, NULL, 0);
	wpsWlanSetIe(ctx->wlanIf, 2, NULL, 0);
	wpsEventLoopNotifyProgress(ctx->eventLoop, 0x10000000U);
	accumErr |= ctx->errorFlags;
	if (accumErr != 0) {
		ctx->errorFlags = accumErr;
		ctx->status = (SceUInt32)wpsMapErrorStatus(ctx);
	}
	return (SceInt32)ctx->status;
}

SceInt32 wpsCancel(WpsContext *ctx)
{
	wpsEventLoopSignal(ctx->eventLoop, 4);
	return 0;
}

SceInt32 wpsSetProgressCallback(WpsContext *ctx, SceUInt32 mask, SceInt32 (*cb)(WpsEventNotify *), void *arg)
{
	return wpsEventLoopSetProgressCb(ctx->eventLoop, mask, cb, arg);
}

void wpsSetTimeouts(WpsContext *ctx, SceInt32 walkMs, SceInt32 msgMs, SceInt32 eapolMs, SceInt32 retries)
{
	if (walkMs >= 0)
		ctx->localInfo->fields[23].val.wordVal = (SceUInt32)walkMs;
	if (msgMs >= 0)
		ctx->localInfo->fields[24].val.wordVal = (SceUInt32)msgMs;
	if (eapolMs >= 0)
		ctx->localInfo->fields[25].val.wordVal = (SceUInt32)eapolMs;
	if (retries >= 0)
		ctx->localInfo->fields[26].val.wordVal = (SceUInt32)retries;
}

SceInt32 wpsProcessRxMsg(WpsContext *ctx, WpsSessionBuf *sess, SceInt32 msgType,
                         const SceUInt8 *rxBuf, SceUInt32 rxLen,
                         const SceUInt8 *lastTxBuf, SceUInt32 lastTxLen, SceInt32 *outNextTx)
{
	SceInt32 res = 0;

	if (ctx == NULL || sess == NULL || rxBuf == NULL || lastTxBuf == NULL)
		return 1;

	sess->eapId = rxBuf[5];
	switch (msgType) {
	case 1:
		*outNextTx = 2;
		break;
	case 3:
		*outNextTx = 4;
		break;
	case 5: {
		WpsM2Params p;
		sceClibMemset(&p, 0, sizeof(p));
		p.enrolleeNonce = sess->enrolleeNonce;
		p.macAddr = sess->macAddr;
		p.enrolleePrivKey = sess->enrolleePrivKey;
		p.enrolleePubKey = sess->enrolleePubKey;
		p.peerInfo = ctx->peerInfo;
		p.registrarNonce = sess->registrarNonce;
		p.registrarPubKey = sess->registrarPubKey;
		p.authKey = sess->authKey;
		p.keyWrapKey = sess->keyWrapKey;
		p.emsk = sess->emsk;
		p.ctx = ctx;
		res = wpsParseM2(rxBuf, rxLen, lastTxBuf, lastTxLen, &p);
		if (res != 0)
			ctx->errorFlags |= 0x4000U;
		else if (ctx->status == 7)
			*outNextTx = 15;
		else
			*outNextTx = 7;
		break;
	}
	case 6: {
		WpsM2DParams p;
		sceClibMemset(&p, 0, sizeof(p));
		p.enrolleeNonce = sess->enrolleeNonce;
		p.registrarNonce = sess->registrarNonce;
		res = wpsParseM2D(rxBuf, rxLen, &p);
		if (res == 0)
			*outNextTx = 13;
		break;
	}
	case 8: {
		WpsM4Params p;
		sceClibMemset(&p, 0, sizeof(p));
		p.enrolleeNonce = sess->enrolleeNonce;
		p.keyWrapKey = sess->keyWrapKey;
		p.authKey = sess->authKey;
		p.pin = sess->pin;
		p.pinLen = sess->pinLen;
		p.enrolleePubKey = sess->enrolleePubKey;
		p.registrarPubKey = sess->registrarPubKey;
		p.rHash2 = sess->rHash2;
		p.ctx = ctx;
		res = wpsParseM4(rxBuf, rxLen, lastTxBuf, lastTxLen, &p);
		if (res == 0)
			*outNextTx = 9;
		break;
	}
	case 10: {
		WpsM6Params p;
		sceClibMemset(&p, 0, sizeof(p));
		p.enrolleeNonce = sess->enrolleeNonce;
		p.rHash2 = sess->rHash2;
		p.keyWrapKey = sess->keyWrapKey;
		p.authKey = sess->authKey;
		p.pin = sess->pin;
		p.pinLen = sess->pinLen;
		p.enrolleePubKey = sess->enrolleePubKey;
		p.registrarPubKey = sess->registrarPubKey;
		p.ctx = ctx;
		res = wpsParseM6(rxBuf, rxLen, lastTxBuf, lastTxLen, &p);
		if (res == 0)
			*outNextTx = 11;
		break;
	}
	case 12: {
		WpsM8Params p;
		sceClibMemset(&p, 0, sizeof(p));
		p.enrolleeNonce = sess->enrolleeNonce;
		p.keyWrapKey = sess->keyWrapKey;
		p.authKey = sess->authKey;
		p.credentials = sess->credentials;
		p.ctx = ctx;
		res = wpsParseM8(rxBuf, rxLen, lastTxBuf, lastTxLen, &p);
		if (res == 0) {
			sess->credentialCount = p.credentialCount;
			if (p.credentialCount == 0) {
				*outNextTx = 15;
				ctx->status = 7;
				ctx->errorFlags |= 0x100000U;
			} else {
				sess->hasCreds = 1;
				*outNextTx = 16;
			}
		}
		break;
	}
	case 15: {
		WpsNackParams p;
		sceClibMemset(&p, 0, sizeof(p));
		res = wpsParseWscNack(rxBuf, rxLen, &p);
		if (res == 0) {
			if (p.configError == 18)
				ctx->errorFlags |= 4U;
			*outNextTx = 15;
		}
		break;
	}
	case 17:
		ctx->errorFlags |= 0x80000000U;
		break;
	case 14:
		ctx->errorFlags |= 0x20000000U;
		res = 1;
		break;
	case 0: case 2: case 4: case 7: case 9: case 11: case 13: case 16: case 18:
		res = 1;
		break;
	default:
		break;
	}
	return res;
}

SceInt32 wpsClassifyEapolFrame(SceUInt32 eapolType, SceUInt32 eapCode, SceUInt32 eapType,
                               SceInt32 wscOpCode, SceInt32 wscMsgType)
{
	if (eapolType != 0)
		return (eapolType == 1) ? 0 : 18;

	if (eapCode == 1) {
		if (eapType == 1)
			return 1;
		if (eapType == 0xFE) {
			switch (wscOpCode) {
			case 1: return 3;
			case 3: return 14;
			case 4:
				switch (wscMsgType) {
				case 5: return 5;
				case 6: return 6;
				case 8: return 8;
				case 10: return 10;
				case 12: return 12;
				default: return 18;
				}
			default: return 18;
			}
		}
		return 18;
	}
	if (eapCode == 2) {
		if (eapType == 1)
			return 2;
		if (eapType == 0xFE) {
			switch (wscOpCode) {
			case 2: return 13;
			case 3: return 15;
			case 4:
				switch (wscMsgType) {
				case 4: return 4;
				case 7: return 7;
				case 9: return 9;
				case 11: return 11;
				default: return 18;
				}
			case 5: return 16;
			default: return 18;
			}
		}
		return 18;
	}
	if (eapCode == 4)
		return 17;
	return 18;
}

SceInt32 wpsBuildTxMsg(WpsContext *ctx, WpsSessionBuf *sess, SceInt32 msgType,
                       SceUInt8 *txBuf, SceUInt32 txCap, SceUInt32 *outTxLen,
                       const SceUInt8 *lastRxBuf, SceUInt32 lastRxLen)
{
	if (ctx == NULL || sess == NULL || txBuf == NULL || outTxLen == NULL || lastRxBuf == NULL)
		return 1;

	switch (msgType) {
	case 0:
		return wpsBuildEapolStart(txBuf, txCap, outTxLen);
	case 2:
		return wpsBuildEapIdentityResp(txBuf, txCap, outTxLen, sess->eapId);
	case 4: {
		WpsM1Params p;
		sceClibMemset(&p, 0, sizeof(p));
		p.ctx = ctx;
		p.localInfo = ctx->localInfo;
		p.macAddr = sess->macAddr;
		p.enrolleeNonce = sess->enrolleeNonce;
		p.enrolleePubKey = sess->enrolleePubKey;
		p.eapId = sess->eapId;
		p.devPasswordId = sess->devPasswordId;
		return wpsBuildM1(txBuf, txCap, outTxLen, &p);
	}
	case 7: {
		WpsM3Params p;
		sceClibMemset(&p, 0, sizeof(p));
		p.ctx = ctx;
		p.localInfo = ctx->localInfo;
		p.registrarNonce = sess->registrarNonce;
		p.authKey = sess->authKey;
		p.eS1 = sess->eS1;
		p.eS2 = sess->eS2;
		p.pin = sess->pin;
		p.pinLen = sess->pinLen;
		p.enrolleePubKey = sess->enrolleePubKey;
		p.registrarPubKey = sess->registrarPubKey;
		p.eapId = sess->eapId;
		return wpsBuildM3(lastRxBuf, lastRxLen, txBuf, txCap, outTxLen, &p);
	}
	case 9: {
		WpsM5M7Params p;
		sceClibMemset(&p, 0, sizeof(p));
		p.ctx = ctx;
		p.localInfo = ctx->localInfo;
		p.registrarNonce = sess->registrarNonce;
		p.authKey = sess->authKey;
		p.keyWrapKey = sess->keyWrapKey;
		p.secretNonce = sess->eS1;
		p.eapId = sess->eapId;
		p.encrSettingsLen = &sess->encrSettingsLen;
		return wpsBuildM5(lastRxBuf, lastRxLen, txBuf, txCap, outTxLen, &p);
	}
	case 11: {
		WpsM5M7Params p;
		sceClibMemset(&p, 0, sizeof(p));
		p.ctx = ctx;
		p.localInfo = ctx->localInfo;
		p.registrarNonce = sess->registrarNonce;
		p.authKey = sess->authKey;
		p.keyWrapKey = sess->keyWrapKey;
		p.secretNonce = sess->eS2;
		p.eapId = sess->eapId;
		p.encrSettingsLen = &sess->encrSettingsLen;
		return wpsBuildM7(lastRxBuf, lastRxLen, txBuf, txCap, outTxLen, &p);
	}
	case 13: {
		WpsSimpleMsgParams p;
		sceClibMemset(&p, 0, sizeof(p));
		p.ctx = ctx;
		p.localInfo = ctx->localInfo;
		p.registrarNonce = sess->registrarNonce;
		p.enrolleeNonce = sess->enrolleeNonce;
		p.eapId = sess->eapId;
		return wpsBuildWscAck(txBuf, txCap, outTxLen, &p);
	}
	case 15: {
		WpsSimpleMsgParams p;
		sceClibMemset(&p, 0, sizeof(p));
		p.ctx = ctx;
		p.localInfo = ctx->localInfo;
		p.registrarNonce = sess->registrarNonce;
		p.enrolleeNonce = sess->enrolleeNonce;
		p.eapId = sess->eapId;
		return wpsBuildWscNack(txBuf, txCap, outTxLen, &p);
	}
	case 16: {
		WpsSimpleMsgParams p;
		sceClibMemset(&p, 0, sizeof(p));
		p.ctx = ctx;
		p.localInfo = ctx->localInfo;
		p.registrarNonce = sess->registrarNonce;
		p.enrolleeNonce = sess->enrolleeNonce;
		p.eapId = sess->eapId;
		return wpsBuildWscDone(txBuf, txCap, outTxLen, &p);
	}
	case 1: case 3: case 5: case 6: case 8: case 10: case 12: case 14: case 17: case 18:
		return 1;
	default:
		return 0;
	}
}

static SceInt32 wpsExtractMsgTypeCb(SceUInt32 type, SceUInt32 len, const SceUInt8 *val, void *arg)
{
	if (val == NULL || arg == NULL)
		return 1;
	if (type != 0x1022)
		return 0;
	if (len != 1)
		return 1;
	*(SceInt32 *)arg = *val;
	return 0;
}

SceInt32 wpsParseEapHeader(const SceUInt8 *buf, SceUInt32 *ioLen,
                           SceUInt32 *outEapCode, SceUInt32 *outEapType,
                           SceInt32 *outOpCode, SceInt32 *outMsgType)
{
	SceUInt32 eapLen;
	SceUInt32 eapCode;
	SceUInt32 eapType;

	if (buf == NULL || ioLen == NULL || outEapCode == NULL || outOpCode == NULL)
		return 1;
	if (*ioLen < 4)
		return 1;

	eapCode = buf[0];
	*outEapCode = eapCode;
	eapLen = ((SceUInt32)buf[2] << 8) | buf[3];
	if (eapLen != *ioLen)
		*ioLen = eapLen;

	if (eapCode == 3 || eapCode == 4)
		return 0;
	if (eapCode != 1 && eapCode != 2)
		return 1;
	if (eapLen < 5)
		return 1;

	eapType = buf[4];
	*outEapType = eapType;
	if (eapType == 1)
		return 0;
	if (eapType != 0xFE)
		return 1;

	if (outMsgType == NULL)
		return 1;
	{
		SceUInt32 rem = eapLen - 5;
		SceUInt32 hdrOff;
		SceUInt32 expectedRem;
		SceInt32 op;

		if (rem < 9)
			return 1;
		op = buf[12];
		*outOpCode = op;
		if ((buf[13] & 2) != 0) {
			if (rem < 11)
				return 1;
			hdrOff = 11;
			expectedRem = (((SceUInt32)buf[14] << 8) | buf[15]) + 11;
		} else {
			hdrOff = 9;
			expectedRem = rem;
		}
		if (expectedRem != rem)
			return 1;

		switch (op) {
		case 1: case 2: case 3: case 5:
			return 0;
		case 4:
			*outMsgType = 0;
			return wpsIterWscAttrs(buf + 5 + hdrOff, rem - hdrOff, wpsExtractMsgTypeCb, outMsgType);
		default:
			return 1;
		}
	}
}

SceInt32 wpsCopySessionCredentials(WpsContext *ctx, WpsSessionBuf *sess,
                                   WpsCredential *dst, SceUInt32 *outCount)
{
	SceInt32 i;

	if (ctx == NULL || sess == NULL || dst == NULL || outCount == NULL)
		return 1;
	if ((SceInt32)sess->credentialCount <= 0 || sess->credentialCount > 16) {
		ctx->errorFlags |= 0x400U;
		return 1;
	}
	for (i = 0; i < (SceInt32)sess->credentialCount; i++) {
		sess->credentials[i].flags |= 0x10U;
		sceClibMemcpy_safe(&dst[i], &sess->credentials[i], sizeof(WpsCredential));
	}
	*outCount = (SceUInt32)i;
	return 0;
}

SceInt32 wpsEapolSession(WpsContext *ctx, const SceUInt8 *bssid, SceUInt32 devPwId, const char *pin)
{
	WpsSessionBuf sess;
	SceUInt8 rxBuf[4096];
	SceUInt8 txFrame[4112];
	SceUInt8 lastTxCopy[4096];
	SceUInt8 *txPayload = txFrame + 14;
	SceUInt32 state = 0;
	SceInt32 nextTx = 0;
	SceInt32 prevTx = 18;
	SceInt32 prevRx = 18;
	SceUInt32 txLen = 0;
	SceUInt32 lastTxCopyLen = 0;
	SceUInt32 rxLen = 0;
	SceUInt32 authErrCount = 0;
	SceUInt32 round = 0;
	SceInt32 res = 0;
	SceInt32 sessionAbort = 0;

	if (ctx == NULL || bssid == NULL)
		return 1;

	sceClibMemset(lastTxCopy, 0, sizeof(lastTxCopy));
	if (pin != NULL && devPwId == 0)
		sceClibMemcpy_safe(sess.pin, pin, 8);
	else
		sceClibMemset(sess.pin, '0', 8);
	sess.pinLen = 8;
	sceClibMemcpy_safe(sess.macAddr, ctx->wlanIf->macAddr, 6);
	sess.devPasswordId = devPwId;
	sess.credentialCount = 0;
	sess.hasCreds = 0;
	sceClibMemset(sess.credentials, 0, sizeof(sess.credentials));
	wpsFillRandomBytes(sess.enrolleeNonce, 16);
	wpsFillRandomBytes(sess.eS1, 16);
	wpsFillRandomBytes(sess.eS2, 16);
	if (wpsDhGenerateKeyPair(sess.enrolleePubKey, 192, sess.enrolleePrivKey, 192) == 0)
		return 1;

	wpsSetTimeouts(ctx, -1, -1, 5000, -1);

	for (;;) {
		const SceUInt8 *dstMac;

		if (nextTx != 18) {
			if (res == 16 || prevTx == nextTx) {
				txPayload[5] = sess.eapId;
			} else {
				res = wpsBuildTxMsg(ctx, &sess, nextTx, txPayload, 4096, &txLen, rxBuf, rxLen);
				if (res != 0) {
					sessionAbort = 1;
					break;
				}
			}
			if (prevTx != nextTx) {
				res = wpsAdvanceState(nextTx, &state);
				if (res != 0) {
					ctx->errorFlags |= 0x80U;
					sessionAbort = 1;
					break;
				}
				prevTx = nextTx;
			}
		}

		switch (nextTx) {
		case 0: ctx->eventLoop->txProgressBit = 0x1U; break;
		case 2: ctx->eventLoop->txProgressBit = 0x4U; break;
		case 4: ctx->eventLoop->txProgressBit = 0x4000U; break;
		case 7: ctx->eventLoop->txProgressBit = 0x20000U; break;
		case 9: ctx->eventLoop->txProgressBit = 0x80000U; break;
		case 11: ctx->eventLoop->txProgressBit = 0x200000U; break;
		case 13: ctx->eventLoop->txProgressBit = 0x2000U; break;
		case 15: ctx->eventLoop->txProgressBit = 0x200U; break;
		case 16: ctx->eventLoop->txProgressBit = 0x800U; break;
		default: ctx->eventLoop->txProgressBit = 0x80000000U; break;
		}

		dstMac = (nextTx == 0 && ctx->localInfo->fields[39].val.wordVal != 0) ? s_paeMulticastMac : bssid;
		if (ctx->localInfo->fields[35].val.wordVal != 0 && nextTx == 0) {
			wpsSendEapolWithRetry(ctx->wlanIf, dstMac, txPayload, txLen, 0);
			wpsSendEapolWithRetry(ctx->wlanIf, dstMac, txPayload, txLen, 0);
		}

		res = wpsSendEapolWithRetry(ctx->wlanIf, dstMac, txFrame, txLen + 14, 1);
		if (res != 0) {
			sessionAbort = 1;
			break;
		}

		if (nextTx == 4 || nextTx == 7 || nextTx == 9 || nextTx == 11) {
			if (txLen < sizeof(lastTxCopy)) {
				sceClibMemcpy_safe(lastTxCopy, txPayload, txLen);
				lastTxCopyLen = txLen;
			}
		}

		rxLen = sizeof(rxBuf);
		res = wpsRecvEapolReassembled(ctx->wlanIf, bssid, rxBuf, (SceInt32 *)&rxLen);
		if (res != 0) {
			sessionAbort = 1;
			break;
		}

		{
			SceInt32 rem = (SceInt32)rxLen;
			SceUInt8 *cur = rxBuf;
			while (rem > 0) {
				SceUInt32 eapCode = 0;
				SceUInt32 eapType = 0;
				SceInt32 opCode = 0;
				SceInt32 wscMsg = 0;
				SceUInt32 frameLen;
				SceInt32 rxType = 18;
				SceUInt32 consumed;

				if (rem < 4) {
					res = 1;
					break;
				}
				frameLen = ((SceUInt32)cur[2] << 8) | cur[3];
				if (frameLen + 4 > (SceUInt32)rem) {
					res = 1;
					break;
				}
				if (cur[1] == 0) {
					res = wpsParseEapHeader(cur + 4, &frameLen, &eapCode, &eapType, &opCode, &wscMsg);
					if (res != 0)
						break;
				} else if (cur[1] != 1) {
					res = 1;
					break;
				}
				rxType = wpsClassifyEapolFrame(cur[1], eapCode, eapType, opCode, wscMsg);
				consumed = frameLen + 4;

				if (rxType == 5)
					ctx->errorFlags |= 0x8000000U;
				if (rxType == 6) {
					ctx->errorFlags |= 0x10000000U;
					wpsSetTimeouts(ctx, -1, -1, 1000, -1);
				} else {
					wpsSetTimeouts(ctx, -1, -1, 5000, -1);
				}
				if (rxType == 12) {
					ctx->errorFlags |= 0x40000000U;
					wpsSetTimeouts(ctx, -1, -1, 1000, -1);
				}

				switch (rxType) {
				case 1: wpsEventLoopNotifyProgress(ctx->eventLoop, 0x2U); break;
				case 3: wpsEventLoopNotifyProgress(ctx->eventLoop, 0x100U); break;
				case 5: wpsEventLoopNotifyProgress(ctx->eventLoop, 0x8000U); break;
				case 6: wpsEventLoopNotifyProgress(ctx->eventLoop, 0x10000U); break;
				case 8: wpsEventLoopNotifyProgress(ctx->eventLoop, 0x40000U); break;
				case 10: wpsEventLoopNotifyProgress(ctx->eventLoop, 0x100000U); break;
				case 12: wpsEventLoopNotifyProgress(ctx->eventLoop, 0x400000U); break;
				case 14: wpsEventLoopNotifyProgress(ctx->eventLoop, 0x20U); break;
				case 17: wpsEventLoopNotifyProgress(ctx->eventLoop, 0x1000U); break;
				default: wpsEventLoopNotifyProgress(ctx->eventLoop, 0x80000000U); break;
				}

				if (rxType != prevRx) {
					res = wpsProcessRxMsg(ctx, &sess, rxType, cur, consumed,
					                      lastTxCopy, lastTxCopyLen, &nextTx);
					if (res != 0) {
						if (res == 16) {
							authErrCount++;
							if (authErrCount > 2) {
								ctx->errorFlags |= 0x20000U;
								sessionAbort = 1;
							}
							break;
						}
						sessionAbort = 1;
						break;
					}
					authErrCount = 0;
					prevRx = rxType;
					res = wpsAdvanceState(rxType, &state);
					if (res != 0) {
						ctx->errorFlags |= 0x80U;
						sessionAbort = 1;
						break;
					}
				} else {
					sess.eapId = rxBuf[5];
				}
				rem -= (SceInt32)consumed;
				cur += consumed;
			}
			if (sessionAbort)
				break;
		}

		if (round++ > 36 || (state == 1 && prevRx != 1))
			break;
	}

	if (sess.hasCreds != 0) {
		res = wpsCopySessionCredentials(ctx, &sess, ctx->credentials, &ctx->credentialCount);
		if (res == 0)
			return 0;
		return res;
	}
	return sessionAbort ? res : 1;
}

SceInt32 wpsFindWscPayload(const SceUInt8 *frame, SceUInt32 frameLen, const SceUInt8 **outPayload)
{
	static const SceUInt8 kVersionAttr[4] = { 0x10, 0x4A, 0x00, 0x01 };
	const SceUInt8 *p;

	if (frame == NULL || outPayload == NULL || frameLen <= 21)
		return 1;
	p = ((frame[17] & 2) != 0) ? (frame + 20) : (frame + 18);
	*outPayload = p;
	return (sceClibMemcmp(p, kVersionAttr, 4) == 0) ? 0 : 1;
}

SceInt32 wpsAdvanceState(SceInt32 msgType, SceUInt32 *ioState)
{
	switch (msgType) {
	case 0:
		return 0;
	case 1:
		*ioState = 1;
		return 0;
	case 2:
		if (*ioState != 1) return 1;
		*ioState = 2;
		return 0;
	case 3:
		if (*ioState != 2) return 1;
		*ioState = 3;
		return 0;
	case 4:
		if (*ioState != 3) return 1;
		*ioState = 4;
		return 0;
	case 5: case 6:
		if (*ioState != 4) return 1;
		*ioState = 5;
		return 0;
	case 7: case 9: case 11:
		if (*ioState != 5) return 1;
		*ioState = 6;
		return 0;
	case 8: case 10: case 12:
		if (*ioState != 6) return 1;
		*ioState = 5;
		return 0;
	case 13:
		if (*ioState != 5) return 1;
		*ioState = 4;
		return 0;
	case 14:
		if (*ioState != 6) return 1;
		*ioState = 9;
		return 0;
	case 15:
		if (*ioState != 5 && *ioState != 9) return 1;
		*ioState = 7;
		return 0;
	case 16:
		if (*ioState != 5) return 1;
		*ioState = 8;
		return 0;
	case 17:
		if (*ioState != 4 && *ioState != 7 && *ioState != 8) return 1;
		*ioState = 1;
		return 0;
	default:
		return 1;
	}
}

SceInt32 wpsIterWscAttrs(const SceUInt8 *buf, SceUInt32 len,
                         SceInt32 (*cb)(SceUInt32 type, SceUInt32 len, const SceUInt8 *val, void *arg),
                         void *arg)
{
	while (len != 0) {
		SceUInt16 rawType, rawLen;
		SceUInt32 attrType, attrLen;
		SceInt32 res;

		if (len < 4)
			return 1;
		sceClibMemcpy_safe(&rawType, buf, 2);
		attrType = sceNetNtohs(rawType);
		sceClibMemcpy_safe(&rawLen, buf + 2, 2);
		attrLen = sceNetNtohs(rawLen);
		if (len < attrLen + 4)
			return 1;
		res = cb(attrType, attrLen, buf + 4, arg);
		if (res != 0)
			return res;
		len -= attrLen + 4;
		buf += attrLen + 4;
	}
	return 0;
}

SceInt32 wpsIterWfaSubElems(const SceUInt8 *buf, SceUInt32 len,
                            SceInt32 (*cb)(SceUInt32 id, SceUInt32 len, const SceUInt8 *val, void *arg),
                            void *arg)
{
	while (len != 0) {
		SceUInt32 subId = 0;
		SceUInt32 subLen = 0;
		SceInt32 res;

		if (len < 2)
			return 1;
		sceClibMemcpy_safe(&subId, buf, 1);
		sceClibMemcpy_safe(&subLen, buf + 1, 1);
		if (len < subLen + 2)
			return 1;
		res = cb(subId, subLen, buf + 2, arg);
		if (res != 0)
			return res;
		len -= subLen + 2;
		buf += subLen + 2;
	}
	return 0;
}

SceInt32 wpsWriteWscAttr(SceUInt8 **ioPtr, SceUInt16 type, SceSize len, const void *val)
{
	SceUInt8 *p = *ioPtr;
	SceUInt16 tmp;

	if (len == 0)
		return 1;
	tmp = sceNetHtons(type);
	sceClibMemcpy_safe(p, &tmp, 2);
	tmp = sceNetHtons((SceUInt16)len);
	sceClibMemcpy_safe(p + 2, &tmp, 2);
	sceClibMemcpy_safe(p + 4, val, len);
	*ioPtr = p + 4 + len;
	return 0;
}

SceInt32 wpsGeneratePin(SceSize pinLen, void *outPin)
{
	char buf[12];

	if (pinLen == 4) {
		SceUInt32 v;
		do {
			v = (SceUInt32)((SceInt32)wpsOsRand() % 10000);
		} while (v < 1000);
		sceClibSnprintf(buf, 9, "%04lu", (unsigned long)v);
	} else if (pinLen == 8) {
		SceUInt32 r;
		SceUInt32 pin;
		SceUInt32 accum;
		SceInt32 check;

		do {
			r = (SceUInt32)((SceInt32)wpsOsRand() % 10000000);
		} while (r < 1000000);
		pin = r * 10U;
		accum = 3U * ((pin / 10000000U) % 10U)
		      + 1U * ((pin / 1000000U) % 10U)
		      + 3U * ((pin / 100000U) % 10U)
		      + 1U * ((pin / 10000U) % 10U)
		      + 3U * ((pin / 1000U) % 10U)
		      + 1U * ((pin / 100U) % 10U)
		      + 3U * ((pin / 10U) % 10U);
		check = (10 - (SceInt32)(accum % 10U)) % 10;
		sceClibSnprintf(buf, 9, "%08lu", (unsigned long)(pin + (SceUInt32)check));
	} else {
		return 1;
	}
	sceClibMemcpy_safe(outPin, buf, pinLen);
	return 0;
}
