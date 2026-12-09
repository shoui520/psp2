/*
 * NGP/kermit/src/application/commitmentReport/jigCmdTable.c
 *
 * Exact 134-entry Jig PC command dispatch table for commitmentReport
 * (0x81098084..0x810986CC, SDK 3.300.010).
 */

#include "commitmentReport.h"

extern int pdLibJigCmdClearNetConfig(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComGetHomeNetwork(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComGetState(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComGetVoiceNumber(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadAndStoreIccId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadAndStoreImsi(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadIccIdIdStorage(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadImeiBarcode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadImeiIdStorage(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadImeiModem(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadImsiIdStorage(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadLeaf0113(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadPartsNoBarcode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComStartFtmMode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComStopFtmMode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdConfigstorageVerify(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdConfigstorageWrite(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdConfigstorageWriteVerify(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdEtherReadMacAddress(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdFormatForShipmentAndProductOff(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetAnadevNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetBatteryNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetBtNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetCameraNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetComNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetComType(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetConfigurationInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetConsoleId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetCpNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetCurrentTick(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetDeviceVersionList(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetDisplayNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetEmagNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetGpsNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetHdmiNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetLastError(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetManufacturesStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetOpenPsId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetPscode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetSimNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetSimPackNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetSixSenseNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetTouchNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetUpdaterDetailError(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetUpdaterErrorInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetUpdaterLogInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetVisibleId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetVshAndPreInsVerUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetVshPreInsCustomVerUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetWlanNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdIdStorageShipmentCheck(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdInitProcessId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdLoopback(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdMcCheckRemovable(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdMcGetInsertState(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdNop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerCtrlPowerLed(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetBatteryLifePercent(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetBatteryRelativeCap(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetManualChargeMode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerHibernate(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerSetPowerLock(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerStandby(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPupUpdatePolling(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPupUpdateStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadAllProcessId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadAudioParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadBatteryLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadColorVariation(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadContentsVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadCustomDataVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadCustomThemeVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadDeviceLocation(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadFactSoftVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadIdStorageLeaf(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadIdlog(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadKibanId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadLcdModLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadNetConfig(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadOledLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadPattern(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadPreInsPkgVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadProcessId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadProductId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadProductTypeInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadSoftVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadSubLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadTemperatureThreshold(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadUsbMtp(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadUtoken(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadVshVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadWlanRegion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdRmCheckAccess(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdRmCheckFile(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdRmGetInsertState(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetCurrentTick(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetProductModeOff(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSysconGetLogInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSysconLogStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSysconLogStartWaiting(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdUpdateUtoken(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdUsbGetDetStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWlanBtReadBdAddrIdStorage(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWlanBtReadBtMacAddress(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWlanBtReadModuleInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWlanBtReadWlanMacAddress(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteAllProcessId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteColorVariation(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteContentsVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteDeviceLocation(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteDeviceLocationUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteEtherNetConfig(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteFactSoftVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteIdStoragePartial(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteIdlog(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteIdlogUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWritePatternVerify(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteProductTypeInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteProductTypeInfoUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteTemperatureThreshold(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteUsbMtp(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteUsbMtpUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteWlanNetConfig(SceUInt8 *prmBuf, SceUInt32 *prmLen);

const PdJigCmdTableEntry g_factJigCmdTable[] = {
	{ 0x0000u, pdLibJigCmdNop, 0x24u },
	{ 0x0001u, pdLibJigCmdLoopback, 0x24u },
	{ 0x0002u, pdLibJigCmdWritePatternVerify, 0x24u },
	{ 0x0003u, pdLibJigCmdReadPattern, 0x24u },
	{ 0x0010u, pdLibJigCmdGetLastError, 0x24u },
	{ 0x0100u, pdLibJigCmdWriteEtherNetConfig, 0x24u },
	{ 0x0101u, pdLibJigCmdWriteWlanNetConfig, 0x24u },
	{ 0x0102u, pdLibJigCmdReadNetConfig, 0x24u },
	{ 0x0103u, pdLibJigCmdClearNetConfig, 0x24u },
	{ 0x1010u, pdLibJigCmdGetVisibleId, 0x24u },
	{ 0x1011u, pdLibJigCmdGetConsoleId, 0x24u },
	{ 0x1012u, pdLibJigCmdGetOpenPsId, 0x24u },
	{ 0x1013u, pdLibJigCmdSetCurrentTick, 0x24u },
	{ 0x1014u, pdLibJigCmdGetCurrentTick, 0x24u },
	{ 0x1015u, pdLibJigCmdIsSafeMode, 0x24u },
	{ 0x1016u, pdLibJigCmdIsUpdateMode, 0x24u },
	{ 0x1017u, pdLibJigCmdGetPscode, 0x24u },
	{ 0x1018u, pdLibJigCmdReadIdStorageLeaf, 0x24u },
	{ 0x1019u, pdLibJigCmdReadUtoken, 0x24u },
	{ 0x101Au, pdLibJigCmdUpdateUtoken, 0x24u },
	{ 0x101Bu, pdLibJigCmdIdStorageShipmentCheck, 0x24u },
	{ 0x2000u, pdLibJigCmdWriteProcessId, 0x24u },
	{ 0x2001u, pdLibJigCmdReadProcessId, 0x24u },
	{ 0x2002u, pdLibJigCmdWriteAllProcessId, 0x24u },
	{ 0x2003u, pdLibJigCmdReadAllProcessId, 0x24u },
	{ 0x2004u, pdLibJigCmdReadSoftVer, 0x24u },
	{ 0x2005u, pdLibJigCmdReadVshVersion, 0x24u },
	{ 0x2006u, pdLibJigCmdWriteColorVariation, 0x24u },
	{ 0x2007u, pdLibJigCmdReadColorVariation, 0x24u },
	{ 0x2009u, pdLibJigCmdReadAudioParam, 0x24u },
	{ 0x200Bu, pdLibJigCmdReadWlanRegion, 0x24u },
	{ 0x200Cu, pdLibJigCmdInitProcessId, 0x24u },
	{ 0x2021u, pdLibJigCmdReadKibanId, 0x24u },
	{ 0x2023u, pdLibJigCmdReadProductId, 0x24u },
	{ 0x2026u, pdLibJigCmdWriteIdlog, 0x24u },
	{ 0x2027u, pdLibJigCmdReadIdlog, 0x24u },
	{ 0x2028u, pdLibJigCmdWriteUsbMtp, 0x24u },
	{ 0x2029u, pdLibJigCmdReadUsbMtp, 0x24u },
	{ 0x202Au, pdLibJigCmdInitIdStorage, 0x24u },
	{ 0x202Bu, pdLibJigCmdWriteDeviceLocation, 0x24u },
	{ 0x202Cu, pdLibJigCmdReadDeviceLocation, 0x24u },
	{ 0x202Du, pdLibJigCmdWriteProductTypeInfo, 0x24u },
	{ 0x202Eu, pdLibJigCmdReadProductTypeInfo, 0x24u },
	{ 0x202Fu, pdCommitCmdGetStatus, 0x24u },
	{ 0x2030u, pdLibJigCmdReadPreInsPkgVersion, 0x24u },
	{ 0x2031u, pdLibJigCmdWriteContentsVer, 0x24u },
	{ 0x2032u, pdLibJigCmdReadContentsVer, 0x24u },
	{ 0x2033u, pdLibJigCmdWriteFactSoftVer, 0x24u },
	{ 0x2034u, pdLibJigCmdReadFactSoftVer, 0x24u },
	{ 0x2035u, pdLibJigCmdGetVshAndPreInsVerUnity, 0x24u },
	{ 0x2036u, pdLibJigCmdReadCustomDataVersion, 0x24u },
	{ 0x2037u, pdLibJigCmdGetVshPreInsCustomVerUnity, 0x24u },
	{ 0x2038u, pdLibJigCmdReadCustomThemeVersion, 0x24u },
	{ 0x2043u, pdLibJigCmdReadBatteryLotInfo, 0x24u },
	{ 0x2045u, pdLibJigCmdReadOledLotInfo, 0x24u },
	{ 0x2047u, pdLibJigCmdReadSubLotInfo, 0x24u },
	{ 0x2049u, pdLibJigCmdReadLcdModLotInfo, 0x24u },
	{ 0x2063u, pdLibJigCmdWriteTemperatureThreshold, 0x24u },
	{ 0x2064u, pdLibJigCmdReadTemperatureThreshold, 0x24u },
	{ 0x2079u, pdLibJigCmdWriteProductTypeInfoUnity, 0x24u },
	{ 0x207Au, pdLibJigCmdWriteIdlogUnity, 0x24u },
	{ 0x207Bu, pdLibJigCmdWriteUsbMtpUnity, 0x24u },
	{ 0x207Cu, pdLibJigCmdWriteDeviceLocationUnity, 0x24u },
	{ 0x2100u, pdLibJigCmdGetDeviceVersionList, 0x24u },
	{ 0x2200u, pdLibJigCmdSysconLogStart, 0x24u },
	{ 0x2201u, pdLibJigCmdSysconGetLogInfo, 0x24u },
	{ 0x2202u, pdLibJigCmdSysconLogStartWaiting, 0x24u },
	{ 0x2210u, pdLibJigCmdConfigstorageWrite, 0x24u },
	{ 0x2211u, pdLibJigCmdConfigstorageVerify, 0x24u },
	{ 0x2212u, pdLibJigCmdConfigstorageWriteVerify, 0x24u },
	{ 0x2220u, pdLibJigCmdGetManufacturesStatus, 0x24u },
	{ 0x2F02u, pdLibJigCmdSetProductModeOff, 0x24u },
	{ 0x2F03u, pdLibJigCmdFormatForShipmentOnly, 0x24u },
	{ 0x2F05u, pdLibJigCmdFormatForShipmentAndProductOff, 0x24u },
	{ 0x3001u, pdLibJigCmdGetComNum, 0x24u },
	{ 0x3003u, pdLibJigCmdGetCpNum, 0x24u },
	{ 0x3005u, pdLibJigCmdGetWlanNum, 0x24u },
	{ 0x3007u, pdLibJigCmdGetBtNum, 0x24u },
	{ 0x3009u, pdLibJigCmdGetBatteryNum, 0x24u },
	{ 0x300Bu, pdLibJigCmdGetHdmiNum, 0x24u },
	{ 0x300Du, pdLibJigCmdGetCameraNum, 0x24u },
	{ 0x300Fu, pdLibJigCmdGetTouchNum, 0x24u },
	{ 0x3011u, pdLibJigCmdGetSixSenseNum, 0x24u },
	{ 0x3013u, pdLibJigCmdGetEmagNum, 0x24u },
	{ 0x3015u, pdLibJigCmdGetGpsNum, 0x24u },
	{ 0x3017u, pdLibJigCmdGetAnadevNum, 0x24u },
	{ 0x3019u, pdLibJigCmdGetDisplayNum, 0x24u },
	{ 0x301Bu, pdLibJigCmdGetSimNum, 0x24u },
	{ 0x301Du, pdLibJigCmdGetSimPackNum, 0x24u },
	{ 0x301Fu, pdLibJigCmdGetComType, 0x24u },
	{ 0x3021u, pdLibJigCmdGetConfigurationInfo, 0x24u },
	{ 0x4001u, pdLibJigCmdPowerStandby, 0x24u },
	{ 0x4004u, pdLibJigCmdPowerHibernate, 0x04u },
	{ 0x4007u, pdLibJigCmdPowerSetPowerLock, 0x24u },
	{ 0x4008u, pdLibJigCmdPowerCtrlPowerLed, 0x24u },
	{ 0x4009u, pdLibJigCmdPowerHibernateWithWait, 0x24u },
	{ 0x400Bu, pdLibJigCmdPowerGetBatteryLifePercent, 0x24u },
	{ 0x400Cu, pdLibJigCmdPowerHibernateWithWait, 0x04u },
	{ 0x401Cu, pdLibJigCmdPowerGetManualChargeMode, 0x24u },
	{ 0x4025u, pdLibJigCmdPowerGetBatteryRelativeCap, 0x24u },
	{ 0x4331u, pdLibJigCmdMcGetInsertState, 0x24u },
	{ 0x4341u, pdLibJigCmdCheckVshFiles, 0x24u },
	{ 0x4350u, pdLibJigCmdMcCheckRemovable, 0x24u },
	{ 0x4401u, pdLibJigCmdWlanBtReadWlanMacAddress, 0x24u },
	{ 0x4411u, pdLibJigCmdWlanBtReadBtMacAddress, 0x24u },
	{ 0x4421u, pdLibJigCmdWlanBtReadModuleInfo, 0x24u },
	{ 0x4414u, pdLibJigCmdWlanBtReadBdAddrIdStorage, 0x24u },
	{ 0x4431u, pdLibJigCmdEtherReadMacAddress, 0x20u },
	{ 0x4501u, pdLibJigCmdComStartFtmMode, 0x24u },
	{ 0x4502u, pdLibJigCmdComStopFtmMode, 0x24u },
	{ 0x4507u, pdLibJigCmdComReadImeiIdStorage, 0x24u },
	{ 0x4511u, pdLibJigCmdComReadLeaf0113, 0x24u },
	{ 0x4513u, pdLibJigCmdComReadImeiBarcode, 0x24u },
	{ 0x4515u, pdLibJigCmdComReadPartsNoBarcode, 0x24u },
	{ 0x4518u, pdLibJigCmdComReadAndStoreImsi, 0x24u },
	{ 0x4519u, pdLibJigCmdComReadImsiIdStorage, 0x24u },
	{ 0x451Au, pdLibJigCmdComReadAndStoreIccId, 0x24u },
	{ 0x451Bu, pdLibJigCmdComReadIccIdIdStorage, 0x24u },
	{ 0x451Cu, pdLibJigCmdComGetState, 0x24u },
	{ 0x451Du, pdLibJigCmdComReadImeiModem, 0x24u },
	{ 0x451Eu, pdLibJigCmdComGetHomeNetwork, 0x24u },
	{ 0x451Fu, pdLibJigCmdComGetVoiceNumber, 0x24u },
	{ 0x4810u, pdLibJigCmdUsbGetDetStatus, 0x20u },
	{ 0x4A01u, pdLibJigCmdRmCheckFile, 0x24u },
	{ 0x4A02u, pdLibJigCmdRmCheckAccess, 0x24u },
	{ 0x4A03u, pdLibJigCmdRmGetInsertState, 0x24u },
	{ 0x4E00u, pdLibJigCmdPupUpdateStart, 0x24u },
	{ 0x4E01u, pdLibJigCmdPupUpdatePolling, 0x24u },
	{ 0x4F00u, pdLibJigCmdHdmiCecPolling, 0x20u },
	{ 0xF009u, pdLibJigCmdWriteIdStoragePartial, 0x24u },
	{ 0xF00Bu, pdLibJigCmdGetUpdaterErrorInfo, 0x24u },
	{ 0xF00Cu, pdLibJigCmdGetUpdaterLogInfo, 0x24u },
	{ 0xF00Fu, pdLibJigCmdGetUpdaterDetailError, 0x24u },
	{ 0xF013u, pdLibJigCmdInvalidateMCEmu, 0x24u },
};

const SceUInt32 g_factJigCmdTableCount =
	(SceUInt32)(sizeof(g_factJigCmdTable) / sizeof(g_factJigCmdTable[0]));
