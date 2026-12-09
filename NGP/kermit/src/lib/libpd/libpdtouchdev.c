/*
 * NGP/kermit/src/lib/libpd/libpdtouchdev.c
 *
 * Factory Atmel maXTouch & ScePdTouch low-level diagnostics:
 *   - Object table (T-descriptor) discovery & caching
 *   - Register R/W, power config, hard reset, reference/delta scan
 *   - Touch IC firmware update & device info query
 */

#include "libpd.h"

#define PD_TOUCH_MAX_OBJECTS 29

typedef struct TouchObjDesc {
	SceUInt32 size;
	SceUInt16 offset;
	SceUInt8  type;
	SceUInt8  pad;
} TouchObjDesc;

typedef struct TouchObjTable {
	int          count;
	TouchObjDesc entries[PD_TOUCH_MAX_OBJECTS];
} TouchObjTable;

static TouchObjTable s_objTables[2];

static int build_object_table(SceUInt32 port)
{
	SceUInt8 hdr[8];
	SceUInt8 desc[12];
	int i, count, ret;
	SceUInt16 addr = 7;

	PD_LOG_DBG("libpdtouchdev.c", 847, "%s() called\n", "_objectTable_make");
	if (port > 1) {
		PD_LOG_ERR("libpdtouchdev.c", 851, "ret=0x%x\n", SCE_PD_ERROR_INVALID_ARG);
		return SCE_PD_ERROR_INVALID_ARG;
	}

	if (s_objTables[port].count != 0)
		return (int)0x80010010;

	ret = ScePdTouch_56BB8EB5((SceUInt8)port, 6, hdr);
	if (ret < 0) {
		PD_LOG_ERR("libpdtouchdev.c", 865, "ret=0x%08x\n", ret);
		return ret;
	}

	count = hdr[0];
	PD_LOG_DBG("libpdtouchdev.c", 868, "elem_num=%d\n", count);
	if (count > PD_TOUCH_MAX_OBJECTS) {
		PD_LOG_ERR("libpdtouchdev.c", 873, "ret=0x%x\n", (int)0x8001000C);
		return (int)0x8001000C;
	}

	for (i = 0; i < count; ++i) {
		ret = ScePdTouch_68F44DB5((SceUInt8)port, addr, desc, 4);
		if (ret < 0) {
			PD_LOG_ERR("libpdtouchdev.c", 889, "ret=0x%08x\n", ret);
			return ret;
		}
		s_objTables[port].entries[i].type   = desc[0];
		s_objTables[port].entries[i].offset = (SceUInt16)((SceUInt16)desc[1] | ((SceUInt16)desc[2] << 8));
		s_objTables[port].entries[i].size   = (SceUInt32)desc[3] + 1u;
		PD_LOG_DBG("libpdtouchdev.c", 902, "(%02d) T%d offset=%d(0x%04x) size=%d\n",
		           i + 1, desc[0], s_objTables[port].entries[i].offset,
		           s_objTables[port].entries[i].offset, (int)s_objTables[port].entries[i].size);
		addr = (SceUInt16)(addr + 6);
	}

	s_objTables[port].count = count;
	return SCE_OK;
}

int pdLibTouchDevFindObject(SceUInt32 port, SceUInt8 objType, SceUInt16 *outOffset, SceUInt32 *outSize)
{
	int i, ret;

	if (port > 1 || outOffset == SCE_NULL || outSize == SCE_NULL) {
		PD_LOG_ERR("libpdtouchdev.c", 723, "ret=0x%08x\n", SCE_PD_ERROR_INVALID_ARG);
		return SCE_PD_ERROR_INVALID_ARG;
	}

	if (s_objTables[port].count == 0) {
		ret = build_object_table(port);
		if (ret < 0) {
			PD_LOG_ERR("libpdtouchdev.c", 734, "ret=0x%08x\n", ret);
			return ret;
		}
	}

	for (i = 0; i < s_objTables[port].count; ++i) {
		if (s_objTables[port].entries[i].type == objType) {
			*outOffset = s_objTables[port].entries[i].offset;
			*outSize   = s_objTables[port].entries[i].size;
			PD_LOG_DBG("libpdtouchdev.c", 750, "T%d offset=%d(0x%04x) size = %d\n",
			           objType, *outOffset, *outOffset, (int)*outSize);
			return SCE_OK;
		}
	}
	return SCE_PD_ERROR_INVALID_ARG;
}

int pdLibTouchSetPowerConfig(int idleAcq, int activeAcq)
{
	SceUInt8 cfg[3];
	SceUInt16 off = 0;
	SceUInt32 sz = 0;
	int ret;

	ret = pdLibTouchDevFindObject(0, 7, &off, &sz);
	if (ret < 0)
		return ret;
	cfg[0] = (SceUInt8)idleAcq;
	cfg[1] = (SceUInt8)activeAcq;
	cfg[2] = 0;
	return ScePdTouch_7C0C1FF2(0, off, cfg, 3);
}

int pdLibTouchHardReset(SceUInt32 port)
{
	int ret = ScePdTouch_F1753EA7(port);
	if (ret < 0)
		PD_LOG_ERR("libpdtouchdev.c", 1100, "scePdTouchHardReset(), ret=0x%08x\n", ret);
	sceKernelDelayThread(100000);
	return ret;
}

int pdLibTouchGetDeviceInfo(int port, void *info)
{
	if (info == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;
	return ScePdTouch_4D51BE0A(port, info);
}

int pdLibTouchUpdateFirmware(int port, const void *fwData, SceSize fwSize)
{
	int ret;
	if (fwData == SCE_NULL || fwSize == 0)
		return SCE_PD_ERROR_INVALID_ARG;
	ret = ScePdTouch_4CA60A34(port);
	if (ret < 0)
		return ret;
	ret = ScePdTouch_D2617D40(port, fwData, fwSize);
	ScePdTouch_0F5848A6(port);
	return ret;
}
