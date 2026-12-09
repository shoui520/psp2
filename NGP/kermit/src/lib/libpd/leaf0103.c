/*
 * NGP/kermit/src/lib/libpd/leaf0103.c
 *
 * IDStorage Leaf 0x0103 (Battery calibration words at offset 0xA8).
 */

#include "libpd.h"

#define PD_IDSTOR_ERR_PARAM   ((int)0x80EE7C01)
#define PD_IDSTOR_ERR_COMPARE ((int)0x80EE7C06)
#define LEAF_0103_ID          0x0103u
#define LEAF_0103_BATT_OFF    0xA8u

int pdLibIdStorageGetAreaData(SceUInt16 leaf, void *outBuf);
int pdLibIdStorageSetAreaData(SceUInt16 leaf, const void *inBuf);

int pdLibIdStorageSetBatteryCalibration(SceUInt16 cal0, SceUInt16 cal1)
{
	SceUInt8 buf[512];
	int ret;

	ret = pdLibIdStorageGetAreaData(LEAF_0103_ID, buf);
	if (ret < 0) {
		PD_LOG_ERR("leaf0103.c", 69, "pdLibIdStorageGetAreaData() : 0x%08x\n", ret);
		return ret;
	}

	memcpy(buf + LEAF_0103_BATT_OFF, &cal0, sizeof(cal0));
	memcpy(buf + LEAF_0103_BATT_OFF + 2, &cal1, sizeof(cal1));

	ret = pdLibIdStorageSetAreaData(LEAF_0103_ID, buf);
	if (ret < 0)
		PD_LOG_ERR("leaf0103.c", 80, "pdLibIdStorageSetAreaData() : 0x%08x\n", ret);
	return ret;
}

int pdLibIdStorageGetBatteryCalibration(SceUInt16 *cal0, SceUInt16 *cal1)
{
	SceUInt8 buf[512];
	int ret;

	if (cal0 == SCE_NULL || cal1 == SCE_NULL) {
		PD_LOG_ERR("leaf0103.c", 100, "Parameter Error : 0x%08x\n", PD_IDSTOR_ERR_PARAM);
		return PD_IDSTOR_ERR_PARAM;
	}

	ret = pdLibIdStorageGetAreaData(LEAF_0103_ID, buf);
	if (ret < 0) {
		PD_LOG_ERR("leaf0103.c", 110, "pdLibIdStorageGetAreaData() : 0x%08x\n", ret);
		return ret;
	}

	memcpy(cal0, buf + LEAF_0103_BATT_OFF, sizeof(*cal0));
	memcpy(cal1, buf + LEAF_0103_BATT_OFF + 2, sizeof(*cal1));
	return ret;
}

int pdLibIdStorageWriteBatteryCalibrationVerify(SceUInt16 cal0, SceUInt16 cal1)
{
	SceUInt16 rb0 = 0, rb1 = 0;
	int ret;

	ret = pdLibIdStorageSetBatteryCalibration(cal0, cal1);
	if (ret < 0) {
		PD_LOG_ERR("leaf0103.c", 31, "pdLibIdStorageSetBatteryCalibration() : 0x%08x\n", ret);
		return ret;
	}

	ret = pdLibIdStorageGetBatteryCalibration(&rb0, &rb1);
	if (ret < 0) {
		PD_LOG_ERR("leaf0103.c", 38, "pdLibIdStorageGetBatteryCalibration() : 0x%08x\n", ret);
		return ret;
	}

	if (rb0 != cal0 || rb1 != cal1) {
		PD_LOG_ERR("leaf0103.c", 44, "Compair Error\n");
		return PD_IDSTOR_ERR_COMPARE;
	}
	return SCE_OK;
}

int pdLibLeaf0103Read(void *buf, SceSize size)
{
	if (buf == SCE_NULL || size < 4)
		return PD_IDSTOR_ERR_PARAM;
	SceUInt16 *w = (SceUInt16 *)buf;
	return pdLibIdStorageGetBatteryCalibration(&w[0], &w[1]);
}

int pdLibLeaf0103Write(const void *buf, SceSize size)
{
	if (buf == SCE_NULL || size < 4)
		return PD_IDSTOR_ERR_PARAM;
	const SceUInt16 *w = (const SceUInt16 *)buf;
	return pdLibIdStorageWriteBatteryCalibrationVerify(w[0], w[1]);
}
