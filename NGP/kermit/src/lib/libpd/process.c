/*
 * NGP/kermit/src/lib/libpd/process.c
 *
 * Manufacturing process command router dispatching jig commands to
 * prodPower, prodMotion, prodSdif, prodWlanBt, prodCom, prodMsif,
 * prodMulti, prodCtrl, prodHdmi, prodEther, prodUsb, prodUpdate, prodTouch.
 */

#include "libpd.h"

int pdProdPowerDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen, SceUInt8 *res, SceUInt32 *resLen);
int pdProdMotionDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen, SceUInt8 *res, SceUInt32 *resLen);
int pdProdSdifDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen, SceUInt8 *res, SceUInt32 *resLen);
int pdProdWlanBtDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen, SceUInt8 *res, SceUInt32 *resLen);
int pdProdComDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen, SceUInt8 *res, SceUInt32 *resLen);
int pdProdMsifDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen, SceUInt8 *res, SceUInt32 *resLen);
int pdProdMultiDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen, SceUInt8 *res, SceUInt32 *resLen);
int pdProdCtrlDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen, SceUInt8 *res, SceUInt32 *resLen);
int pdProdHdmiDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen, SceUInt8 *res, SceUInt32 *resLen);
int pdProdEtherDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen, SceUInt8 *res, SceUInt32 *resLen);
int pdProdUsbDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen, SceUInt8 *res, SceUInt32 *resLen);
int pdProdUpdateDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen, SceUInt8 *res, SceUInt32 *resLen);
int pdProdTouchDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen, SceUInt8 *res, SceUInt32 *resLen);

int pdLibJigProcessDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                            SceUInt8 *res, SceUInt32 *resLen)
{
	SceUInt8 group = (SceUInt8)((cmdId >> 8) & 0xFFu);

	switch (group) {
	case 0x10: return pdProdPowerDispatch(cmdId, req, reqLen, res, resLen);
	case 0x11: return pdProdMotionDispatch(cmdId, req, reqLen, res, resLen);
	case 0x12: return pdProdSdifDispatch(cmdId, req, reqLen, res, resLen);
	case 0x13: return pdProdWlanBtDispatch(cmdId, req, reqLen, res, resLen);
	case 0x14: return pdProdComDispatch(cmdId, req, reqLen, res, resLen);
	case 0x15: return pdProdMsifDispatch(cmdId, req, reqLen, res, resLen);
	case 0x16: return pdProdMultiDispatch(cmdId, req, reqLen, res, resLen);
	case 0x17: return pdProdCtrlDispatch(cmdId, req, reqLen, res, resLen);
	case 0x18: return pdProdHdmiDispatch(cmdId, req, reqLen, res, resLen);
	case 0x19: return pdProdEtherDispatch(cmdId, req, reqLen, res, resLen);
	case 0x1A: return pdProdUsbDispatch(cmdId, req, reqLen, res, resLen);
	case 0x1B: return pdProdUpdateDispatch(cmdId, req, reqLen, res, resLen);
	case 0x1C: return pdProdTouchDispatch(cmdId, req, reqLen, res, resLen);
	default:
		PD_LOG_ERR("process.c", 1200, "unknown process group cmd=0x%04x\n", cmdId);
		return SCE_PD_ERROR_INVALID_ARG;
	}
}
