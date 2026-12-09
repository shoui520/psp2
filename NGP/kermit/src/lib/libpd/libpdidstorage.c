/*
 * NGP/kermit/src/lib/libpd/libpdidstorage.c
 *
 * Complete factory IDStorage leaf reader/writer/accessor library over
 * SceVshBridge (vshIdStorage*) & ScePdIdStorage for Sony's SDK 4.00 libpd.
 *
 * Leaf map (from factTest_3.50_sdk400_base.elf):
 *   0x0102 (258): PartsNo, IMEI, WLAN region, device-num table (0x88..0x99),
 *                 NetConfig (0xC8), Target BDAddr/AP (0x100), Audio/Color/Temp,
 *                 LaunchOption (0x188/0x190)
 *   0x0103 (259): Ernie/eMMC/Elmo/Cookie/Barkley/Abby/Touch/COM FW & lot info,
 *                 WLAN/BT info (0xE0), WLAN RSSI (0xEF)
 *   0x0104 (260): ProcessId, TestResult, ExecCnt, ErrorCode, Updater logs/errors
 *   0x0110 (272): CustomThemeVersion / ConfigProcessJumpFlag
 *   0x0111 (273): WLAN MAC & BD Addr
 *   0x0112 (274): MTP Serial & Kiban ID
 *   0x0116 (278): Battery Calibration (vCal, cCal)
 *   0x0117 (279): Analog Device (Anadev) Calibration Data
 *   0x0119 (281): Ethernet MAC Address
 */

#include "libpd.h"

#define PD_IDS_ERR_PARAM          ((int)0x80EE6601)
#define PD_IDS_ERR_SIZE           ((int)0x80EE6602)
#define PD_IDS_ERR_LEAF_NOT_FOUND ((int)0x80210002)

#define LEAF_HW_CFG        0x0102u /* 258 */
#define LEAF_FW_LOT        0x0103u /* 259 */
#define LEAF_PROC_LOG      0x0104u /* 260 */
#define LEAF_THEME_JUMP    0x0110u /* 272 */
#define LEAF_WLAN_BT_MAC   0x0111u /* 273 */
#define LEAF_MTP_KIBAN     0x0112u /* 274 */
#define LEAF_BATT_CAL      0x0116u /* 278 */
#define LEAF_ANADEV_CAL    0x0117u /* 279 */
#define LEAF_ETHER_MAC     0x0119u /* 281 */

static SceUInt8 s_leafBuf[512];

/* =========================================================================
 * Core Leaf I/O Primitives
 * ========================================================================= */
static int idstorage_update_leaf_buf(SceUInt16 leaf)
{
	int ret = vshIdStorageUpdate(leaf, 0u, s_leafBuf, sizeof(s_leafBuf));
	if (ret == PD_IDS_ERR_LEAF_NOT_FOUND) {
		ret = vshIdStorageCreateLeaf(leaf);
		if (ret < 0) {
			PD_LOG_ERR("libpdidstorage.c", 112, "vshIdStorageCreateLeaf(0x%04x) ret=0x%08x\n", leaf, ret);
			return ret;
		}
		ret = vshIdStorageUpdate(leaf, 0u, s_leafBuf, sizeof(s_leafBuf));
	}
	if (ret < 0) {
		PD_LOG_ERR("libpdidstorage.c", 120, "vshIdStorageUpdate(0x%04x) ret=0x%08x\n", leaf, ret);
		return ret;
	}
	ret = vshIdStorageFlush();
	if (ret < 0)
		PD_LOG_ERR("libpdidstorage.c", 126, "vshIdStorageFlush() ret=0x%08x\n", ret);
	return ret;
}

static int idstorage_load_leaf_or_zero(SceUInt16 leaf)
{
	int ret = vshIdStorageLookup(leaf, 0u, s_leafBuf, sizeof(s_leafBuf));
	if (ret == PD_IDS_ERR_LEAF_NOT_FOUND) {
		memset(s_leafBuf, 0, sizeof(s_leafBuf));
		return SCE_OK;
	}
	return ret;
}

static int idstorage_read_slice(SceUInt16 leaf, SceUInt32 offset, void *outBuf, SceSize size)
{
	int ret;
	if (outBuf == SCE_NULL || offset + size > sizeof(s_leafBuf))
		return PD_IDS_ERR_PARAM;
	ret = vshIdStorageLookup(leaf, 0u, s_leafBuf, sizeof(s_leafBuf));
	if (ret < 0)
		return ret;
	memcpy(outBuf, &s_leafBuf[offset], size);
	return SCE_OK;
}

static int idstorage_write_slice(SceUInt16 leaf, SceUInt32 offset, const void *buf, SceSize size)
{
	int ret;
	if (buf == SCE_NULL || offset + size > sizeof(s_leafBuf))
		return PD_IDS_ERR_PARAM;
	ret = idstorage_load_leaf_or_zero(leaf);
	if (ret < 0)
		return ret;
	memcpy(&s_leafBuf[offset], buf, size);
	return idstorage_update_leaf_buf(leaf);
}

int pdLibIdStorageReadLeaf(SceUInt16 leaf, void *buf)
{
	if (buf == SCE_NULL)
		return PD_IDS_ERR_PARAM;
	return vshIdStorageLookup(leaf, 0u, buf, 512u);
}

int pdLibIdStorageWriteLeaf(SceUInt16 leaf, const void *buf)
{
	if (buf == SCE_NULL)
		return PD_IDS_ERR_PARAM;
	memcpy(s_leafBuf, buf, sizeof(s_leafBuf));
	return idstorage_update_leaf_buf(leaf);
}

int pdLibIdStorageCreateLeaf(SceUInt16 leaf)
{
	int ret = vshIdStorageLookup(leaf, 0u, s_leafBuf, sizeof(s_leafBuf));
	if (ret >= 0)
		return SCE_OK;
	memset(s_leafBuf, 0, sizeof(s_leafBuf));
	ret = vshIdStorageCreateLeaf(leaf);
	if (ret < 0)
		return ret;
	return idstorage_update_leaf_buf(leaf);
}

int pdLibIdStorageGetAreaData(SceUInt16 leaf, void *buf)
{
	return pdLibIdStorageReadLeaf(leaf, buf);
}

int pdLibIdStorageSetAreaData(SceUInt16 leaf, const void *buf)
{
	return pdLibIdStorageWriteLeaf(leaf, buf);
}

int pdLibIdStorageReadData(SceUInt16 leaf, SceUInt32 offset, void *buf, SceSize size)
{
	if (buf == SCE_NULL)
		return PD_IDS_ERR_PARAM;
	return vshIdStorageLookup(leaf, offset, buf, size);
}

int pdLibIdStorageWriteData(SceUInt16 leaf, SceUInt32 offset, const void *buf, SceSize size)
{
	int ret;
	if (buf == SCE_NULL)
		return PD_IDS_ERR_PARAM;
	ret = vshIdStorageUpdate(leaf, offset, buf, size);
	if (ret < 0)
		return ret;
	return vshIdStorageFlush();
}

int pdLibIdStorageIsInitial(SceUInt16 leaf, SceUInt32 offset, SceUInt32 size)
{
	SceUInt32 i;
	int ret;
	if (offset + size > sizeof(s_leafBuf))
		return PD_IDS_ERR_PARAM;
	ret = vshIdStorageLookup(leaf, 0u, s_leafBuf, sizeof(s_leafBuf));
	if (ret < 0)
		return ret;
	for (i = 0; i < size; ++i) {
		if (s_leafBuf[offset + i] != 0xFFu && s_leafBuf[offset + i] != 0x00u)
			return 0;
	}
	return 1;
}

int pdLibIdStorageConfigRead(SceUInt32 offset, void *buf, SceSize size)
{
	return pdLibIdStorageReadData(LEAF_HW_CFG, offset, buf, size);
}

int pdLibIdStorageConfigWrite(SceUInt32 offset, const void *buf, SceSize size)
{
	return pdLibIdStorageWriteData(LEAF_HW_CFG, offset, buf, size);
}

int pdLibIdStorageNvsRead(SceUInt32 offset, void *buf, SceSize size)
{
	if (buf == SCE_NULL)
		return PD_IDS_ERR_PARAM;
	return vshSblSsGetNvsDataWrapper(offset, buf, size);
}

/* =========================================================================
 * MAC / BD Address / WLAN & BT Info / PartsNo / IMEI / Kiban / MTP
 * ========================================================================= */
int pdLibIdStorageReadMacAddress(SceUInt8 mac[6])
{
	return idstorage_read_slice(LEAF_WLAN_BT_MAC, 0x00u, mac, 6u);
}

int pdLibIdStorageWriteMacAddress(const SceUInt8 mac[6])
{
	int ret;
	if (mac == SCE_NULL) return PD_IDS_ERR_PARAM;
	ret = idstorage_write_slice(LEAF_WLAN_BT_MAC, 0x00u, mac, 6u);
	if (ret >= 0)
		ret = idstorage_write_slice(LEAF_FW_LOT, 0xE8u, mac, 6u);
	return ret;
}

int pdLibIdStorageReadEtherMacAddress(SceUInt8 mac[6])
{
	return idstorage_read_slice(LEAF_ETHER_MAC, 0x00u, mac, 6u);
}

int pdLibIdStorageWriteEtherMacAddress(const SceUInt8 mac[6])
{
	return idstorage_write_slice(LEAF_ETHER_MAC, 0x00u, mac, 6u);
}

int pdLibIdStorageSetBdAddr(const SceUInt8 bdaddr[6])
{
	return idstorage_write_slice(LEAF_WLAN_BT_MAC, 0x08u, bdaddr, 6u);
}

int pdLibIdStorageGetBdAddr(SceUInt8 bdaddr[6])
{
	return idstorage_read_slice(LEAF_WLAN_BT_MAC, 0x08u, bdaddr, 6u);
}

int pdLibIdStorageWriteWlanBtInfo(const SceUInt8 wlanMac[6], const SceUInt8 btMac[6], SceUInt32 hwRev)
{
	int ret;
	if (wlanMac == SCE_NULL || btMac == SCE_NULL)
		return PD_IDS_ERR_PARAM;
	ret = idstorage_load_leaf_or_zero(LEAF_WLAN_BT_MAC);
	if (ret < 0) return ret;
	memcpy(&s_leafBuf[0x00], wlanMac, 6u);
	memcpy(&s_leafBuf[0x08], btMac, 6u);
	ret = idstorage_update_leaf_buf(LEAF_WLAN_BT_MAC);
	if (ret < 0) return ret;

	ret = idstorage_load_leaf_or_zero(LEAF_FW_LOT);
	if (ret < 0) return ret;
	memcpy(&s_leafBuf[0xE0], &hwRev, 4u);
	memcpy(&s_leafBuf[0xE8], wlanMac, 6u);
	memcpy(&s_leafBuf[0xF0], btMac, 6u);
	return idstorage_update_leaf_buf(LEAF_FW_LOT);
}

int pdLibIdStorageReadWlanBtInfo(SceUInt8 wlanMac[6], SceUInt8 btMac[6], SceUInt32 *outHwRev)
{
	int ret;
	if (wlanMac == SCE_NULL || btMac == SCE_NULL || outHwRev == SCE_NULL)
		return PD_IDS_ERR_PARAM;
	ret = vshIdStorageLookup(LEAF_FW_LOT, 0u, s_leafBuf, sizeof(s_leafBuf));
	if (ret < 0) return ret;
	memcpy(outHwRev, &s_leafBuf[0xE0], 4u);
	memcpy(wlanMac,  &s_leafBuf[0xE8], 6u);
	memcpy(btMac,    &s_leafBuf[0xF0], 6u);
	return SCE_OK;
}

int pdLibIdStorageSetTargetBdAddr(const SceUInt8 bdaddr[6])
{
	return idstorage_write_slice(LEAF_HW_CFG, 0x100u, bdaddr, 6u);
}

int pdLibIdStorageGetTargetBdAddr(SceUInt8 bdaddr[6])
{
	return idstorage_read_slice(LEAF_HW_CFG, 0x100u, bdaddr, 6u);
}

int pdLibIdStorageSetWlanTestApInfo(const SceUInt8 *essid, SceUInt8 ch)
{
	int ret;
	if (essid == SCE_NULL) return PD_IDS_ERR_PARAM;
	ret = idstorage_load_leaf_or_zero(LEAF_HW_CFG);
	if (ret < 0) return ret;
	memcpy(&s_leafBuf[0x110], essid, 32u);
	s_leafBuf[0x130] = ch;
	return idstorage_update_leaf_buf(LEAF_HW_CFG);
}

int pdLibIdStorageGetWlanTestApInfo(void *outEssid, SceUInt8 *outCh)
{
	int ret;
	if (outEssid == SCE_NULL || outCh == SCE_NULL) return PD_IDS_ERR_PARAM;
	ret = vshIdStorageLookup(LEAF_HW_CFG, 0u, s_leafBuf, sizeof(s_leafBuf));
	if (ret < 0) return ret;
	memcpy(outEssid, &s_leafBuf[0x110], 32u);
	*outCh = s_leafBuf[0x130];
	return SCE_OK;
}

int pdLibIdStorageSetWlanRssi(SceUInt16 avgRssi)
{
	return idstorage_write_slice(LEAF_FW_LOT, 0xEEu, &avgRssi, 2u);
}

int pdLibIdStorageGetWlanRssi(SceUInt16 *outRssi)
{
	return idstorage_read_slice(LEAF_FW_LOT, 0xEEu, outRssi, 2u);
}

int pdLibIdStorageGetWlanRegion(SceUInt8 *outRegion)
{
	return idstorage_read_slice(LEAF_HW_CFG, 0x67u, outRegion, 1u);
}

int pdLibIdStorageGetNetConfig(int idx, void *outBuf)
{
	SceUInt32 off = (idx == 3) ? 0xE8u : 0xC8u;
	return idstorage_read_slice(LEAF_HW_CFG, off, outBuf, 32u);
}

int pdLibIdStorageSetPartsNoBarcode(const SceUInt8 *buf, SceSize size)
{
	if (buf == SCE_NULL || size > 32u) return PD_IDS_ERR_PARAM;
	return idstorage_write_slice(LEAF_HW_CFG, 0x00u, buf, size);
}

int pdLibIdStorageGetPartsNoBarcode(SceUInt8 *outBuf, SceUInt8 *inOutLen)
{
	SceSize len;
	int ret;
	if (outBuf == SCE_NULL || inOutLen == SCE_NULL) return PD_IDS_ERR_PARAM;
	len = (*inOutLen > 0u && *inOutLen <= 32u) ? (SceSize)*inOutLen : 32u;
	ret = idstorage_read_slice(LEAF_HW_CFG, 0x00u, outBuf, len);
	if (ret >= 0) *inOutLen = (SceUInt8)len;
	return ret;
}

int pdLibIdStorageSetImeiBarcode(const SceUInt8 *buf)
{
	return idstorage_write_slice(LEAF_HW_CFG, 0x20u, buf, 16u);
}

int pdLibIdStorageGetImeiBarcode(SceUInt8 *outBuf)
{
	return idstorage_read_slice(LEAF_HW_CFG, 0x20u, outBuf, 16u);
}

int pdLibIdStorageSetMtpSerial(const void *buf, SceSize size)
{
	if (buf == SCE_NULL || size > 64u) return PD_IDS_ERR_PARAM;
	return idstorage_write_slice(LEAF_MTP_KIBAN, 0x00u, buf, size);
}

int pdLibIdStorageGetMtpSerial(void *outBuf, SceSize size)
{
	if (outBuf == SCE_NULL || size > 64u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_MTP_KIBAN, 0x00u, outBuf, size);
}

int pdLibIdStorageGetKibanId(SceUInt8 *outBuf, SceSize size)
{
	if (outBuf == SCE_NULL || size > 64u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_MTP_KIBAN, 0x40u, outBuf, size);
}

int pdLibIdStorageWriteLoadedDeviceData(const SceUInt8 *buf, SceSize size)
{
	if (buf == SCE_NULL || size > 64u) return PD_IDS_ERR_PARAM;
	return idstorage_write_slice(LEAF_HW_CFG, 0x40u, buf, size);
}

/* =========================================================================
 * Hardware Component Counts (Leaf 0x0102 offsets 0x88..0x99)
 * ========================================================================= */
#define DEFINE_DEVNUM_U8(Name, Offset) \
int pdLibIdStorageSet##Name(SceUInt8 val) { \
	return idstorage_write_slice(LEAF_HW_CFG, (Offset), &val, 1u); \
} \
int pdLibIdStorageGet##Name(SceUInt8 *outVal) { \
	return idstorage_read_slice(LEAF_HW_CFG, (Offset), outVal, 1u); \
}

DEFINE_DEVNUM_U8(ComNum,      0x88u)
DEFINE_DEVNUM_U8(WlanNum,     0x89u)
DEFINE_DEVNUM_U8(BtNum,       0x8Au)
DEFINE_DEVNUM_U8(BatteryNum,  0x8Bu)
DEFINE_DEVNUM_U8(HdmiNum,     0x8Cu)
DEFINE_DEVNUM_U8(CpNum,       0x8Du)
DEFINE_DEVNUM_U8(SixSenseNum, 0x92u)
DEFINE_DEVNUM_U8(EmagNum,     0x93u)
DEFINE_DEVNUM_U8(GpsNum,      0x94u)
DEFINE_DEVNUM_U8(AnadevNum,   0x95u)
DEFINE_DEVNUM_U8(DisplayNum,  0x96u)
DEFINE_DEVNUM_U8(SimNum,      0x97u)
DEFINE_DEVNUM_U8(SimPackNum,  0x98u)
DEFINE_DEVNUM_U8(ComType,     0x99u)

int pdLibIdStorageSetCameraNum(SceUInt8 side, SceUInt8 val)
{
	if (side > 1u) return PD_IDS_ERR_PARAM;
	return idstorage_write_slice(LEAF_HW_CFG, 0x8Eu + side, &val, 1u);
}

int pdLibIdStorageGetCameraNum(SceUInt8 side, SceUInt8 *outVal)
{
	if (side > 1u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_HW_CFG, 0x8Eu + side, outVal, 1u);
}

int pdLibIdStorageSetTouchNum(SceUInt8 side, SceUInt8 val)
{
	if (side > 1u) return PD_IDS_ERR_PARAM;
	return idstorage_write_slice(LEAF_HW_CFG, 0x90u + side, &val, 1u);
}

int pdLibIdStorageGetTouchNum(SceUInt8 side, SceUInt8 *outVal)
{
	if (side > 1u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_HW_CFG, 0x90u + side, outVal, 1u);
}

int pdLibIdStorageGetDeviceNum(SceUInt8 *outBuf)
{
	return idstorage_read_slice(LEAF_HW_CFG, 0x88u, outBuf, 17u);
}

int pdLibIdStorageSetDeviceNum(const SceUInt8 *buf)
{
	return idstorage_write_slice(LEAF_HW_CFG, 0x88u, buf, 17u);
}

/* =========================================================================
 * Audio / Color / Temperature / Battery Lot / Misc Config Params
 * ========================================================================= */
int pdLibIdStorageGetAudioParam(SceUInt8 *outBuf, SceSize size)
{
	if (outBuf == SCE_NULL || size == 0u || size > 4u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_HW_CFG, 0xA0u, outBuf, size);
}

int pdLibIdStorageSetAudioParam(SceUInt8 val, SceSize size)
{
	if (size == 0u || size > 4u) return PD_IDS_ERR_PARAM;
	return idstorage_write_slice(LEAF_HW_CFG, 0xA0u, &val, 1u);
}

int pdLibIdStorageGetColorVariation(SceUInt8 *outBuf)
{
	return idstorage_read_slice(LEAF_HW_CFG, 0xA4u, outBuf, 4u);
}

int pdLibIdStorageSetColorVariation(const SceUInt8 *buf)
{
	return idstorage_write_slice(LEAF_HW_CFG, 0xA4u, buf, 4u);
}

int pdLibIdStorageGetTemperatureThreshold(SceUInt8 *outBuf)
{
	return idstorage_read_slice(LEAF_HW_CFG, 0xA8u, outBuf, 4u);
}

int pdLibIdStorageSetTemperatureThreshold(const SceUInt8 *buf)
{
	return idstorage_write_slice(LEAF_HW_CFG, 0xA8u, buf, 4u);
}

int pdLibIdStorageGetBatteryLotInfo(SceUInt8 *outBuf, SceSize size)
{
	if (outBuf == SCE_NULL || size > 32u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_HW_CFG, 0xB0u, outBuf, size);
}

int pdLibIdStorageSetBatteryLotInfo(const SceUInt8 *buf, SceSize size)
{
	if (buf == SCE_NULL || size > 32u) return PD_IDS_ERR_PARAM;
	return idstorage_write_slice(LEAF_HW_CFG, 0xB0u, buf, size);
}

int pdLibIdStorageGetWebBrowserParam(SceUInt8 *outBuf, SceSize size)
{
	if (outBuf == SCE_NULL || size == 0u || size > 4u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_HW_CFG, 0xACu, outBuf, size);
}

int pdLibIdStorageGetShutterParam(SceUInt8 *outBuf, SceSize size)
{
	if (outBuf == SCE_NULL || size == 0u || size > 4u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_HW_CFG, 0xADu, outBuf, size);
}

int pdLibIdStorageGetLedInfoParam(SceUInt8 *outBuf, SceSize size)
{
	if (outBuf == SCE_NULL || size == 0u || size > 4u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_HW_CFG, 0xAEu, outBuf, size);
}

int pdLibIdStorageWriteLaunchOptionData(const void *buf, SceSize size)
{
	if (buf == SCE_NULL || size > 8u) return PD_IDS_ERR_PARAM;
	return idstorage_write_slice(LEAF_HW_CFG, 0x188u, buf, size);
}

int pdLibIdStorageReadLaunchOptionData(void *outBuf, SceSize size)
{
	if (outBuf == SCE_NULL || size > 8u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_HW_CFG, 0x188u, outBuf, size);
}

int pdLibIdStorageReadLaunchOptionFlag(SceUInt8 *outFlag, SceSize size)
{
	if (outFlag == SCE_NULL || size == 0u || size > 4u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_HW_CFG, 0x190u, outFlag, size);
}

/* =========================================================================
 * Component Firmware Versions & Lot Info (Leaf 0x0103)
 * ========================================================================= */
int pdLibIdStorageSetErnieHwInfo(SceUInt32 hwInfo)
{
	return idstorage_write_slice(LEAF_FW_LOT, 0x00u, &hwInfo, 4u);
}

int pdLibIdStorageGetErnieHwInfo(void *outBuf)
{
	return idstorage_read_slice(LEAF_FW_LOT, 0x00u, outBuf, 4u);
}

int pdLibIdStorageSetErnieFwVersion(SceUInt32 fwVer)
{
	return idstorage_write_slice(LEAF_FW_LOT, 0x04u, &fwVer, 4u);
}

int pdLibIdStorageGetErnieFwVersion(void *outBuf)
{
	return idstorage_read_slice(LEAF_FW_LOT, 0x04u, outBuf, 4u);
}

int pdLibIdStorageSetErnieDlVersion(SceUInt32 dlVer)
{
	return idstorage_write_slice(LEAF_FW_LOT, 0x08u, &dlVer, 4u);
}

int pdLibIdStorageGetErnieDlVersion(void *outBuf)
{
	return idstorage_read_slice(LEAF_FW_LOT, 0x08u, outBuf, 4u);
}

int pdLibIdStorageSetErnieCfgVersion(SceUInt16 cfgVer)
{
	return idstorage_write_slice(LEAF_FW_LOT, 0x0Cu, &cfgVer, 2u);
}

int pdLibIdStorageGetErnieCfgVersion(void *outBuf)
{
	return idstorage_read_slice(LEAF_FW_LOT, 0x0Cu, outBuf, 2u);
}

int pdLibIdStorageSetEmmcFwVersion(SceUInt8 vid, const void *fwVer, SceSize size)
{
	int ret;
	if (fwVer == SCE_NULL || size > 8u) return PD_IDS_ERR_PARAM;
	ret = idstorage_load_leaf_or_zero(LEAF_FW_LOT);
	if (ret < 0) return ret;
	s_leafBuf[0x20] = vid;
	memcpy(&s_leafBuf[0x22], fwVer, size);
	return idstorage_update_leaf_buf(LEAF_FW_LOT);
}

int pdLibIdStorageGetEmmcFwVersion(SceUInt8 *outVid, void *outFwVer)
{
	int ret;
	if (outVid == SCE_NULL || outFwVer == SCE_NULL) return PD_IDS_ERR_PARAM;
	ret = vshIdStorageLookup(LEAF_FW_LOT, 0u, s_leafBuf, sizeof(s_leafBuf));
	if (ret < 0) return ret;
	*outVid = s_leafBuf[0x20];
	memcpy(outFwVer, &s_leafBuf[0x22], 6u);
	return SCE_OK;
}

int pdLibIdStorageSetEmmcFwVersion2(SceUInt8 vid, const void *fwVer, SceSize size, SceUInt8 rev)
{
	int ret;
	if (fwVer == SCE_NULL || size > 8u) return PD_IDS_ERR_PARAM;
	ret = idstorage_load_leaf_or_zero(LEAF_FW_LOT);
	if (ret < 0) return ret;
	s_leafBuf[0x30] = vid;
	memcpy(&s_leafBuf[0x31], fwVer, size);
	s_leafBuf[0x37] = rev;
	return idstorage_update_leaf_buf(LEAF_FW_LOT);
}

int pdLibIdStorageGetEmmcFwVersion2(SceUInt8 *outVid, void *outFwVer, SceUInt8 *outRev)
{
	int ret;
	if (outVid == SCE_NULL || outFwVer == SCE_NULL || outRev == SCE_NULL) return PD_IDS_ERR_PARAM;
	ret = vshIdStorageLookup(LEAF_FW_LOT, 0u, s_leafBuf, sizeof(s_leafBuf));
	if (ret < 0) return ret;
	*outVid = s_leafBuf[0x30];
	memcpy(outFwVer, &s_leafBuf[0x31], 6u);
	*outRev = s_leafBuf[0x37];
	return SCE_OK;
}

int pdLibIdStorageSetElmoFwVersion(SceUInt16 ver)
{
	return idstorage_write_slice(LEAF_FW_LOT, 0x40u, &ver, 2u);
}

int pdLibIdStorageGetElmoFwVersion(void *outBuf)
{
	return idstorage_read_slice(LEAF_FW_LOT, 0x40u, outBuf, 2u);
}

int pdLibIdStorageSetCookieFwVersion(SceUInt16 ver)
{
	return idstorage_write_slice(LEAF_FW_LOT, 0x60u, &ver, 2u);
}

int pdLibIdStorageGetCookieFwVersion(void *outBuf)
{
	return idstorage_read_slice(LEAF_FW_LOT, 0x60u, outBuf, 2u);
}

int pdLibIdStorageSetBarkleyFwVersion(SceUInt16 fwVer, SceUInt16 hwInfo)
{
	SceUInt16 v[2] = { fwVer, hwInfo };
	return idstorage_write_slice(LEAF_FW_LOT, 0x80u, v, sizeof(v));
}

int pdLibIdStorageGetBarkleyFwVersion(void *outFwVer, void *outHwInfo)
{
	SceUInt16 v[2];
	int ret = idstorage_read_slice(LEAF_FW_LOT, 0x80u, v, sizeof(v));
	if (ret >= 0) {
		if (outFwVer)  memcpy(outFwVer,  &v[0], 2u);
		if (outHwInfo) memcpy(outHwInfo, &v[1], 2u);
	}
	return ret;
}

int pdLibIdStorageSetAbbyFwVersion(SceUInt16 hwVer, SceUInt16 fwVer, SceUInt16 dfVer)
{
	SceUInt16 v[3] = { hwVer, fwVer, dfVer };
	return idstorage_write_slice(LEAF_FW_LOT, 0xA0u, v, sizeof(v));
}

int pdLibIdStorageGetAbbyFwVersion(void *outHwVer, void *outFwVer, void *outDfVer)
{
	SceUInt16 v[3];
	int ret = idstorage_read_slice(LEAF_FW_LOT, 0xA0u, v, sizeof(v));
	if (ret >= 0) {
		if (outHwVer) memcpy(outHwVer, &v[0], 2u);
		if (outFwVer) memcpy(outFwVer, &v[1], 2u);
		if (outDfVer) memcpy(outDfVer, &v[2], 2u);
	}
	return ret;
}

int pdLibIdStorageSetTouchpanelFwVersion(SceUInt16 fVid, SceUInt16 fFw, SceUInt16 bVid, SceUInt16 bFw)
{
	SceUInt16 v[4] = { fVid, fFw, bVid, bFw };
	return idstorage_write_slice(LEAF_FW_LOT, 0xC0u, v, sizeof(v));
}

int pdLibIdStorageGetTouchpanelFwVersion(SceUInt16 *fVid, SceUInt16 *fFw, SceUInt16 *bVid, SceUInt16 *bFw)
{
	SceUInt16 v[4];
	int ret = idstorage_read_slice(LEAF_FW_LOT, 0xC0u, v, sizeof(v));
	if (ret >= 0) {
		if (fVid) *fVid = v[0];
		if (fFw)  *fFw  = v[1];
		if (bVid) *bVid = v[2];
		if (bFw)  *bFw  = v[3];
	}
	return ret;
}

int pdLibIdStorageSetTouchpanelConfigVersion(SceUInt16 fCfg, SceUInt16 bCfg)
{
	SceUInt16 v[2] = { fCfg, bCfg };
	return idstorage_write_slice(LEAF_FW_LOT, 0xC8u, v, sizeof(v));
}

int pdLibIdStorageGetTouchpanelConfigVersion(SceUInt16 *fCfg, SceUInt16 *bCfg)
{
	SceUInt16 v[2];
	int ret = idstorage_read_slice(LEAF_FW_LOT, 0xC8u, v, sizeof(v));
	if (ret >= 0) {
		if (fCfg) *fCfg = v[0];
		if (bCfg) *bCfg = v[1];
	}
	return ret;
}

int pdLibIdStorageSetTouchpanelLotInfo(const void *fLot, SceSize fSize, const void *bLot, SceSize bSize)
{
	int ret;
	if (fSize > 16u || bSize > 16u) return PD_IDS_ERR_PARAM;
	ret = idstorage_load_leaf_or_zero(LEAF_FW_LOT);
	if (ret < 0) return ret;
	if (fLot != SCE_NULL && fSize > 0u) memcpy(&s_leafBuf[0xD0], fLot, fSize);
	if (bLot != SCE_NULL && bSize > 0u) memcpy(&s_leafBuf[0xD8], bLot, bSize);
	return idstorage_update_leaf_buf(LEAF_FW_LOT);
}

int pdLibIdStorageGetTouchpanelLotInfo(void *fLot, SceSize fSize, void *bLot, SceSize bSize)
{
	int ret;
	if (fSize > 16u || bSize > 16u) return PD_IDS_ERR_PARAM;
	ret = vshIdStorageLookup(LEAF_FW_LOT, 0u, s_leafBuf, sizeof(s_leafBuf));
	if (ret < 0) return ret;
	if (fLot != SCE_NULL && fSize > 0u) memcpy(fLot, &s_leafBuf[0xD0], fSize);
	if (bLot != SCE_NULL && bSize > 0u) memcpy(bLot, &s_leafBuf[0xD8], bSize);
	return SCE_OK;
}

int pdLibIdStorageSetComHwInfo(SceUInt32 hwInfo)
{
	return idstorage_write_slice(LEAF_FW_LOT, 0xE0u, &hwInfo, 4u);
}

int pdLibIdStorageSetComFwVersion(const void *buf, SceSize size)
{
	if (buf == SCE_NULL || size > 64u) return PD_IDS_ERR_PARAM;
	return idstorage_write_slice(LEAF_FW_LOT, 0x100u, buf, size);
}

int pdLibIdStorageSetOledLotInfo(const void *buf, SceSize size)
{
	if (buf == SCE_NULL || size > 16u) return PD_IDS_ERR_PARAM;
	return idstorage_write_slice(LEAF_FW_LOT, 0x184u, buf, size);
}

int pdLibIdStorageGetOledLotInfo(void *outBuf, SceSize size)
{
	if (outBuf == SCE_NULL || size > 16u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_FW_LOT, 0x184u, outBuf, size);
}

int pdLibIdStorageSetSubLotInfo(const void *buf, SceSize size)
{
	if (buf == SCE_NULL || size > 16u) return PD_IDS_ERR_PARAM;
	return idstorage_write_slice(LEAF_FW_LOT, 0x194u, buf, size);
}

int pdLibIdStorageGetSubLotInfo(void *outBuf, SceSize size)
{
	if (outBuf == SCE_NULL || size > 16u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_FW_LOT, 0x194u, outBuf, size);
}

int pdLibIdStorageSetLcdModLotInfo(const void *buf, SceSize size)
{
	if (buf == SCE_NULL || size > 24u) return PD_IDS_ERR_PARAM;
	return idstorage_write_slice(LEAF_FW_LOT, 0x1A8u, buf, size);
}

int pdLibIdStorageGetLcdModLotInfo(void *outBuf, SceSize size)
{
	if (outBuf == SCE_NULL || size > 24u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_FW_LOT, 0x1A8u, outBuf, size);
}

/* =========================================================================
 * Calibration Leaves (0x0116 Battery, 0x0117 Anadev) & Theme/Jump (0x0110)
 * ========================================================================= */
/* Battery calibration getter lives in leaf0103.c */

int pdLibIdStorageSetBatteryCalibVerify(SceUInt16 vCal, SceUInt16 cCal)
{
	SceUInt16 v[2] = { vCal, cCal };
	return idstorage_write_slice(LEAF_BATT_CAL, 0x00u, v, sizeof(v));
}

int pdLibIdStorageReadAnadevCalibData(void *buf, SceSize size)
{
	if (buf == SCE_NULL || size > 64u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_ANADEV_CAL, 0x00u, buf, size);
}

int pdLibIdStorageWriteAnadevCalibData(const void *buf, SceSize size)
{
	if (buf == SCE_NULL || size > 64u) return PD_IDS_ERR_PARAM;
	return idstorage_write_slice(LEAF_ANADEV_CAL, 0x00u, buf, size);
}

int pdLibIdStorageReadAnadevCalib(void *buf, SceSize size)
{
	return pdLibIdStorageReadAnadevCalibData(buf, size);
}

int pdLibIdStorageWriteAnadevCalib(const void *buf, SceSize size)
{
	return pdLibIdStorageWriteAnadevCalibData(buf, size);
}

int pdLibIdStorageSetCustomThemeVersion(const void *buf)
{
	return idstorage_write_slice(LEAF_THEME_JUMP, 0x00u, buf, 4u);
}

int pdLibIdStorageGetCustomThemeVersion(void *outBuf)
{
	return idstorage_read_slice(LEAF_THEME_JUMP, 0x00u, outBuf, 4u);
}

int pdLibIdStorageGetConfigProcessJumpFlag(SceUInt8 *outFlag)
{
	return idstorage_read_slice(LEAF_THEME_JUMP, 0x10u, outFlag, 1u);
}

int pdLibIdStorageSetConfigProcessJumpFlag(SceUInt8 flag)
{
	return idstorage_write_slice(LEAF_THEME_JUMP, 0x10u, &flag, 1u);
}

/* =========================================================================
 * Process Log / Test Results / Error Codes / Updater Info (Leaf 0x0104)
 * ========================================================================= */
int pdLibIdStorageWriteExecCnt(SceUInt8 cmdId)
{
	int ret = idstorage_load_leaf_or_zero(LEAF_PROC_LOG);
	if (ret < 0) return ret;
	s_leafBuf[0x00] = cmdId;
	s_leafBuf[0x01]++;
	return idstorage_update_leaf_buf(LEAF_PROC_LOG);
}

int pdLibIdStorageWriteErrorCode(SceUInt8 cmdId, int errCode, SceUInt16 detail)
{
	SceUInt32 off;
	int ret;

	if (cmdId > 31u)
		return PD_IDS_ERR_PARAM;
	ret = idstorage_load_leaf_or_zero(LEAF_PROC_LOG);
	if (ret < 0) return ret;
	off = ((SceUInt32)cmdId + 8u) * 8u;
	memcpy(&s_leafBuf[off + 2u], &detail, 2u);
	memcpy(&s_leafBuf[off + 4u], &errCode, 4u);
	return idstorage_update_leaf_buf(LEAF_PROC_LOG);
}

int pdLibIdStorageIncrementTryCount(int slotIdx)
{
	SceUInt32 off;
	SceUInt16 cnt = 0;
	int ret;

	if (slotIdx < 0 || slotIdx > 31)
		return PD_IDS_ERR_PARAM;
	ret = idstorage_load_leaf_or_zero(LEAF_PROC_LOG);
	if (ret < 0)
		return ret;
	off = ((SceUInt32)slotIdx + 8u) * 8u;
	memcpy(&cnt, &s_leafBuf[off], 2u);
	cnt = (cnt == 0xFFFFu) ? 1u : (SceUInt16)(cnt + 1u);
	memcpy(&s_leafBuf[off], &cnt, 2u);
	return idstorage_update_leaf_buf(LEAF_PROC_LOG);
}

int pdLibIdStorageWriteTestResult(int testId, int result)
{
	int ret = idstorage_load_leaf_or_zero(LEAF_PROC_LOG);
	if (ret < 0) return ret;
	memcpy(&s_leafBuf[0x10], &testId, 4u);
	memcpy(&s_leafBuf[0x14], &result, 4u);
	return idstorage_update_leaf_buf(LEAF_PROC_LOG);
}

int pdLibIdStorageWriteProcessId(SceUInt8 procId, SceUInt8 state)
{
	SceUInt8 pair[2] = { procId, state };
	return idstorage_write_slice(LEAF_PROC_LOG, 0x00u, pair, 2u);
}

int pdLibIdStorageReadProcessId(SceUInt8 procIdVal[2])
{
	return idstorage_read_slice(LEAF_PROC_LOG, 0x00u, procIdVal, 2u);
}

int pdLibIdStorageGetUpdaterErrorInfo(void *outBuf, SceSize size)
{
	if (outBuf == SCE_NULL || size > 64u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_PROC_LOG, 0x40u, outBuf, size);
}

int pdLibIdStorageGetUpdaterLogInfo(void *outBuf, SceSize size)
{
	if (outBuf == SCE_NULL || size > 256u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_PROC_LOG, 0x40u, outBuf, size);
}

int pdLibIdStorageGetUpdaterDetailError(void *outBuf, SceSize size)
{
	if (outBuf == SCE_NULL || size > 64u) return PD_IDS_ERR_PARAM;
	return idstorage_read_slice(LEAF_PROC_LOG, 0x140u, outBuf, size);
}
