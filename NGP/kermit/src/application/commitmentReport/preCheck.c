/*
 * NGP/kermit/src/application/commitmentReport/preCheck.c
 *
 * Pre-flight manufacturing/USB-det/safe-mode/update-mode verification
 * matching commitmentReport (0x81001A94..0x81001BF0).
 */

#include "commitmentReport.h"

/* 0x81001A94 */
int commitPreCheck(void)
{
	SceUInt8 buf[16];
	SceUInt32 len;
	int ret;

	memset(buf, 0, sizeof(buf));
	len = 0u;
	ret = pdLibJigCmdGetManufacturesStatus(buf, &len);
	if (ret < 0)
		goto out;

	if ((pdLibCommonGetHwType() & PD_HW_TYPE_DOLCE_MASK) != 0) {
		if ((SceInt8)buf[4] != 0x70 && (SceInt8)buf[4] != 0x20) {
			ret = COMMIT_ERR_MANU_STATUS_NG;
			goto out;
		}
	} else {
		if ((SceInt8)buf[4] != 0x70) {
			ret = COMMIT_ERR_MANU_STATUS_NG;
			goto out;
		}
	}

	if ((pdLibCommonGetHwType() & PD_HW_TYPE_DOLCE_MASK) != 0) {
		memset(buf, 0, sizeof(buf));
		len = 0u;
		ret = pdLibJigCmdUsbGetDetStatus(buf, &len);
		if (ret < 0)
			goto out;
		if ((SceInt8)buf[4] != 1) {
			ret = COMMIT_ERR_USB_DET_NG;
			goto out;
		}
	}

	memset(buf, 0, sizeof(buf));
	len = 0u;
	ret = pdLibJigCmdIsSafeMode(buf, &len);
	if (ret < 0)
		goto out;
	if ((SceInt8)buf[4] != -1) {
		ret = COMMIT_ERR_SAFE_MODE_NG;
		goto out;
	}

	memset(buf, 0, sizeof(buf));
	len = 0u;
	ret = pdLibJigCmdIsUpdateMode(buf, &len);
	if (ret < 0)
		goto out;
	if ((SceInt8)buf[4] != -1) {
		ret = COMMIT_ERR_UPDATE_MODE_NG;
		goto out;
	}

out:
	pdLibSetLedError(ret);
	return ret;
}
