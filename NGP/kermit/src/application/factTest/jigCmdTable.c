/*
 * NGP/kermit/src/application/factTest/jigCmdTable.c
 *
 * Complete 441-entry master jig command dispatch table for Sony SDK 4.00 factTest.
 */

#include "factTest.h"

extern int pdLibJigCmdClearNetConfig(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComCheckFtmMode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComCheckSku(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComCtrlMode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComGetDbgInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComGetHomeNetwork(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComGetRevId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComGetRssi(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComGetState(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComGetVoiceNumber(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComGpsGetAllSats(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComGpsGetSatSummary(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComGpsGetSnr(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComGpsStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComGpsStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadAndStoreIccId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadAndStoreImsi(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadGpio(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadIccIdIdStorage(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadImeiBarcode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadImeiIdStorage(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadImeiModem(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadImsiIdStorage(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadLeaf0113(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadNv(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadPartsNoBarcode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComReadSkuFields(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComResetTerm(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComStartFtm(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComStartFtmMode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComStopFtm(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComStopFtmMode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComWriteImeiBarcode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComWriteImeiFromModem(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComWriteLeaf0113(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComWriteNv(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdComWritePartsNoBarcode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdConfigstorageVerify(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdConfigstorageWrite(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdConfigstorageWriteVerify(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdCreateIdStorageLeaf(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdCtrlApUpdate(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdDeleteIdStorageLeaf(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdEtherCheckGpio(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdEtherReadMacAddress(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdEtherWakeOnGpioTest(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdEtherWriteMacAddress(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdFormatForShipmentAndProductOff(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGcCheckAccess(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGcGetLastSector(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetAbbyVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetAbbyVersionUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetAnadevNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetBarkleyVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetBarkleyVersionUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetBatteryCalibration(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetBatteryNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetBtNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetCameraNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetComNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetComType(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetConfigProcessJumpFlag(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetConfigstorageVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetConfigurationInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetConsoleId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetCookieVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetCookieVersionUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetCpNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetCurrentTick(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetDKey(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetDeviceVersionList(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetDeviceVersionList2(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetDeviceVersionList3(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetDisplayNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetElmoVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetElmoVersionUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetEmagNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetEmmcVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetEmmcVersion2(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetEmmcVersion2Unity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetEmmcVersionUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetErnieDLVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetErnieHwInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetErnieVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetErnieVersionUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetGpsNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetHdmiNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetLastError(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetManufacturesStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetMicroUsbInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetNvsManufactureFlag(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetOpenPsId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetPscode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetSimNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetSimPackNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetSixSenseNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetTouchInfoUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetTouchNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetUpdaterDetailError(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetUpdaterErrorInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetUpdaterLogInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetVisibleId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetVshAndPreInsVerUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetVshPreInsCustomVerUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdGetWlanNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdIdStorageShipmentCheck(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdInitIdStorage(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdInitProcessId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdIsSafeMode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdIsUpdateMode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdLoopback(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdMcCheckRemovable(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdMcGetInsertState(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdMmcGetDeviceHealth(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdMmcGetSmart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdMotionGetBarkleyVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdMotionGetBarkleyVersionEx(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdMotionGetEvaInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdMultiCheckConnect(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdMultiCtrlPower(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdMultiGetWakeupRequest(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdNop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdOverwriteWlanNetConfig(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerCtrlAcSupply(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerCtrlBatteryCharge(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerCtrlForceReset(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerCtrlManualChargeMode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerCtrlPowerLed(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerCtrlSysReset(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerCtrlUSBSupply(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerCtrlUdcdChargeSetting(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetACStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetBatteryCalibData(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetBatteryCurrent(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetBatteryLifePercent(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetBatteryRelativeCap(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetBatteryRemainCap(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetBatteryTemp(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetBatteryVolt(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetChargeStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetChargeStatusManage(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetCookieRegStatus3(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetManualChargeMode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetPowerlockStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetTemperature(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerGetUSBChargerDetectionResult(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerHibernate(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerHibernateWithWait(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerReadAbbyReg(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerReadCookieReg(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerSetChargeCurrent(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerSetMicroUsbPort(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerSetPowerLock(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerSetSupplyCurrentLimit(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerStandby(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerSuspend(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerWriteAbbyReg(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPowerWriteCookieReg(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPupUpdatePolling(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdPupUpdateStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadAllProcessId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadAnadevCalib(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadAudioParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadBatteryLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadColorVariation(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadContentsVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadCustomDataVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadCustomThemeVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadDeviceLocation(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadFactSoftVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadGcpId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadIdStorageLeaf(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadIdlog(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadIdpsCert(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadKibanId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadLaunchOptionData(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadLaunchOptionFlag(SceUInt8 *prmBuf, SceUInt32 *prmLen);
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
extern int pdLibJigCmdReadTouchpanelLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadUsbMtp(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadUtoken(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadVshVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdReadWlanRegion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdRmCheckAccess(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdRmCheckFile(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdRmGetInsertState(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSaveBatteryCalibration(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetAnadevNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetBatteryNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetBtNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetCameraNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetComNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetComType(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetConfigProcessJumpFlag(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetConfigurationInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetCpNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetCurrentTick(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetCurrentTickUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetDisplayNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetEmagNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetGpsNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetHdmiNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetProductModeOff(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetSdModeOff(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetSimNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetSimPackNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetSixSenseNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetTouchNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSetWlanNum(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSysconGetLogInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSysconLogStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdSysconLogStartWaiting(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdTouchGetConfigVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdTouchGetDeviceInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdTouchGetDeviceInfoAll(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdTouchGetLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdTpCypExecCalibration(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdTpCypExecPanelScan(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdTpCypExecSelfTest(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdTpCypGetCalibrationData(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdTpCypGetPanelScanData(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdTpCypInitPanelScan(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdTpCypRestartTouchDataScan(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdTpCypStopTouchDataScan(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdUpdateUtoken(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdUsbGetDetStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWlanBtCheckWakeupGpio(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWlanBtReadBdAddrIdStorage(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWlanBtReadBtMacAddress(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWlanBtReadHwRevision(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWlanBtReadModuleInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWlanBtReadRssi(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWlanBtReadWlanApChannel(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWlanBtReadWlanMacAddress(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWlanBtWriteBtMacAddress(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWlanBtWriteModuleInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWlanBtWriteWlanApChannel(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWlanBtWriteWlanMacAddress(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteAbbyFWVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteAllProcessId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteAnadevCalib(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteAudioParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteBarkleyFWVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteBatteryLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteColorVariation(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteComFwVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteComHwInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteContentsVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteCookieFWVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteDeviceLocation(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteDeviceLocationUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteElmoFWVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteEmmcFWVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteErnieCfgVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteErnieDlVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteErnieFWVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteErnieHwInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteEtherNetConfig(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteFactSoftVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteGcpId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteIdStoragePartial(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteIdlog(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteIdlogUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteIdpsCert(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteIdpsCertAndWlanRegion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteKibanId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteKibanIdUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteLaunchOptionData(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteLcdModLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteOledLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWritePatternVerify(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteProcessId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteProductId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteProductIdUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteProductTypeInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteProductTypeInfoUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteSubLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteTemperatureThreshold(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteTouchConfigVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteTouchLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteTouchPanelFWVer(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteUsbMtp(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteUsbMtpUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteWlanNetConfig(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdLibJigCmdWriteWlanRegion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdProdHdmiDispatch(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAnadevCalibCmdGetApParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAnadevCalibCmdReadApParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAnadevCalibCmdStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAnadevCalibCmdStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAnadevCalibCmdTestStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAnadevCalibCmdWriteApParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdCheckHp(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdCheckMic(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdGetLoopbackDbgTime(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdLoopbackExt(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdLoopbackInt(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdLoopbackLine(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdLoopbackMic(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdLoopbackStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdOutSelectExt(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdOutSelectHp(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdOutSelectLine(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdOutSelectSpk(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdSetMicroUsbAutoCtrl(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdSinOutL(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdSinOutLR(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdSinOutR(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdSinOutStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestAudioCmdStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestBarkleyErrataCmdGetStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestBarkleyErrataCmdStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestBtWlanCmdBtStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestBtWlanCmdBtState(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestBtWlanCmdBtStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestBtWlanCmdGetTargetBdAddr(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestBtWlanCmdSetRssiRange(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestBtWlanCmdSetTargetBdAddr(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestBtWlanCmdUnsupported(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestBtWlanCmdWlanStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestBtWlanCmdWlanState(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestBtWlanCmdWlanStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdCapture(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdClearCapture(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdClose(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdExecColorAll(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdExecColorFlare(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdExecColorReso(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdExecColorRgb(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdExecColorSolari(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdExecColorSquare(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdExecWhiteAll(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdExecWhiteDot(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdExecWhiteShading(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdExecWhiteSpot(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdFreeze(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdGetCaptureList(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdGetColorParams(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdGetColorResult(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdGetFailInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdGetWhiteParams(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdGetWhiteResult(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdOpen(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdReadCapture(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdReadFailImage(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdReadRegBurst(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdSelectDev(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdSetColorAllParams(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdSetColorFlareParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdSetColorResoParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdSetColorRgbParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdSetColorSolariParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdSetColorSquareParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdSetFramerate(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdSetResolution(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdSetWhiteAllParams(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdSetWhiteDotParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdSetWhiteShadingParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCameraCmdSetWhiteSpotParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCmdGetDeviceInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCmdGetVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCtrlCmdAnadevTestGetResult(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCtrlCmdAnadevTestReset(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCtrlCmdAnadevTestStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCtrlCmdAnadevTestStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCtrlCmdAnadevTestThreshold(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCtrlCmdPadTestGetResult(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCtrlCmdPadTestGetState(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCtrlCmdPadTestReset(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCtrlCmdPadTestStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestCtrlCmdPadTestStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestDisplayBlankCmd(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestGpuCmdControl(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestGpuCmdGetCount(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestGxmCmdStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestGxmCmdStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestIdWriteCmdEnd(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestIntgCmdLoadControl(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestJigCmdChangeInterface(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestJigCmdEndTest(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestMotionCalibCmdEnd(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestMotionCalibCmdGetDeviceId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestMotionCalibCmdGetRawSamples(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestMotionCalibCmdGetResult(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestMotionCalibCmdGetStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestMotionCalibCmdReadCalibData(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestMotionCalibCmdReadInternalData(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestMotionCalibCmdSetSeqStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestMotionCalibCmdStartMeasure(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestMotionCalibCmdUpdateFuncTest(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestPowerCmdArmCoreLoadCtrl(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestPowerCmdArmCoreLoadStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestPowerCmdSetConfigMode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestPowerCmdVipVideoCtrl(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestPowerCmdVnzVipAudioCtrl(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestPowerCmdVnzVipVideoCtrl(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestProcessCmdJump(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestProcessCmdUnsupported(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdConfigUpdate(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdExecSelfTest(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdFirmUpdate(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdGetDeviceInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdGetPanelInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdGetSelfTest3(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdIntPinCheck(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdJigGetData(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdJigStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdJigStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdMultiStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdMultiStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdMultiStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdReadReg(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdRefDataResult10(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdRefDataResult11(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdRefDataStart10(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdRefDataStart11(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdRefDataState10(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdRefDataState11(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdResetPort(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdSelfTest4Result(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdSelfTest4Start(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdSelfTest4State(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdTestStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestTouchCmdWriteReg(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestUniqCnCmdEnd(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestUniqCnCmdInit(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestUniqCnCmdSend(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestUsbCmdDevSerialFinalize(SceUInt8 *prmBuf, SceUInt32 *prmLen);
extern int pdTestUsbCmdDevSerialInit(SceUInt8 *prmBuf, SceUInt32 *prmLen);

const PdJigCmdTableEntry g_factJigCmdTable[] = {
	{ 0x0000u, pdLibJigCmdNop, 0x13u },
	{ 0x0001u, pdLibJigCmdLoopback, 0x13u },
	{ 0x0002u, pdLibJigCmdWritePatternVerify, 0x13u },
	{ 0x0003u, pdLibJigCmdReadPattern, 0x13u },
	{ 0x0010u, pdLibJigCmdGetLastError, 0x13u },
	{ 0x0100u, pdLibJigCmdWriteEtherNetConfig, 0x12u },
	{ 0x0101u, pdLibJigCmdWriteWlanNetConfig, 0x12u },
	{ 0x0102u, pdLibJigCmdReadNetConfig, 0x12u },
	{ 0x0103u, pdLibJigCmdClearNetConfig, 0x12u },
	{ 0x0104u, pdLibJigCmdOverwriteWlanNetConfig, 0x13u },
	{ 0x0110u, pdTestJigCmdChangeInterface, 0x12u },
	{ 0x1000u, pdLibJigCmdWriteIdpsCert, 0x12u },
	{ 0x1001u, pdLibJigCmdReadIdpsCert, 0x12u },
	{ 0x1002u, pdTestIdWriteCmdEnd, 0x12u },
	{ 0x1003u, pdLibJigCmdWriteIdpsCertAndWlanRegion, 0x12u },
	{ 0x1010u, pdLibJigCmdGetVisibleId, 0x13u },
	{ 0x1011u, pdLibJigCmdGetConsoleId, 0x12u },
	{ 0x1012u, pdLibJigCmdGetOpenPsId, 0x12u },
	{ 0x1013u, pdLibJigCmdSetCurrentTick, 0x02u },
	{ 0x1014u, pdLibJigCmdGetCurrentTick, 0x02u },
	{ 0x1015u, pdLibJigCmdIsSafeMode, 0x13u },
	{ 0x1016u, pdLibJigCmdIsUpdateMode, 0x13u },
	{ 0x1017u, pdLibJigCmdGetPscode, 0x12u },
	{ 0x1018u, pdLibJigCmdReadIdStorageLeaf, 0x13u },
	{ 0x1019u, pdLibJigCmdReadUtoken, 0x13u },
	{ 0x101Au, pdLibJigCmdUpdateUtoken, 0x13u },
	{ 0x101Bu, pdLibJigCmdIdStorageShipmentCheck, 0x13u },
	{ 0x101Cu, pdLibJigCmdSetCurrentTickUnity, 0x02u },
	{ 0x2000u, pdLibJigCmdWriteProcessId, 0x13u },
	{ 0x2001u, pdLibJigCmdReadProcessId, 0x13u },
	{ 0x2002u, pdLibJigCmdWriteAllProcessId, 0x13u },
	{ 0x2003u, pdLibJigCmdReadAllProcessId, 0x13u },
	{ 0x2004u, pdLibJigCmdReadSoftVer, 0x13u },
	{ 0x2005u, pdLibJigCmdReadVshVersion, 0x12u },
	{ 0x2006u, pdLibJigCmdWriteColorVariation, 0x12u },
	{ 0x2007u, pdLibJigCmdReadColorVariation, 0x12u },
	{ 0x2008u, pdLibJigCmdWriteAudioParam, 0x12u },
	{ 0x2009u, pdLibJigCmdReadAudioParam, 0x12u },
	{ 0x200Au, pdLibJigCmdWriteWlanRegion, 0x12u },
	{ 0x200Bu, pdLibJigCmdReadWlanRegion, 0x12u },
	{ 0x200Cu, pdLibJigCmdInitProcessId, 0x13u },
	{ 0x200Du, pdLibJigCmdWriteAnadevCalib, 0x02u },
	{ 0x200Eu, pdLibJigCmdReadAnadevCalib, 0x02u },
	{ 0x200Fu, pdLibJigCmdGetNvsManufactureFlag, 0x13u },
	{ 0x2010u, pdLibJigCmdGetErnieVersion, 0x13u },
	{ 0x2011u, pdLibJigCmdGetEmmcVersion, 0x13u },
	{ 0x2012u, pdLibJigCmdGetElmoVersion, 0x13u },
	{ 0x2013u, pdLibJigCmdGetCookieVersion, 0x03u },
	{ 0x2014u, pdLibJigCmdTouchGetDeviceInfo, 0x02u },
	{ 0x2015u, pdLibJigCmdGetBarkleyVersion, 0x03u },
	{ 0x2016u, pdLibJigCmdGetAbbyVersion, 0x03u },
	{ 0x2017u, pdLibJigCmdGetErnieHwInfo, 0x13u },
	{ 0x2018u, pdLibJigCmdGetErnieDLVersion, 0x13u },
	{ 0x2019u, pdLibJigCmdGetConfigstorageVersion, 0x13u },
	{ 0x201Au, pdLibJigCmdWlanBtReadHwRevision, 0x13u },
	{ 0x201Bu, pdLibJigCmdTouchGetConfigVersion, 0x03u },
	{ 0x201Cu, pdLibJigCmdTouchGetLotInfo, 0x02u },
	{ 0x201Du, pdLibJigCmdTouchGetDeviceInfoAll, 0x02u },
	{ 0x201Eu, pdLibJigCmdSaveBatteryCalibration, 0x02u },
	{ 0x201Fu, pdLibJigCmdGetBatteryCalibration, 0x02u },
	{ 0x2020u, pdLibJigCmdWriteKibanId, 0x13u },
	{ 0x2021u, pdLibJigCmdReadKibanId, 0x13u },
	{ 0x2022u, pdLibJigCmdWriteProductId, 0x13u },
	{ 0x2023u, pdLibJigCmdReadProductId, 0x13u },
	{ 0x2024u, pdLibJigCmdWriteGcpId, 0x13u },
	{ 0x2025u, pdLibJigCmdReadGcpId, 0x13u },
	{ 0x2026u, pdLibJigCmdWriteIdlog, 0x12u },
	{ 0x2027u, pdLibJigCmdReadIdlog, 0x13u },
	{ 0x2028u, pdLibJigCmdWriteUsbMtp, 0x13u },
	{ 0x2029u, pdLibJigCmdReadUsbMtp, 0x13u },
	{ 0x202Au, pdLibJigCmdInitIdStorage, 0x13u },
	{ 0x202Bu, pdLibJigCmdWriteDeviceLocation, 0x13u },
	{ 0x202Cu, pdLibJigCmdReadDeviceLocation, 0x13u },
	{ 0x202Du, pdLibJigCmdWriteProductTypeInfo, 0x13u },
	{ 0x202Eu, pdLibJigCmdReadProductTypeInfo, 0x13u },
	{ 0x2030u, pdLibJigCmdReadPreInsPkgVersion, 0x12u },
	{ 0x2031u, pdLibJigCmdWriteContentsVer, 0x12u },
	{ 0x2032u, pdLibJigCmdReadContentsVer, 0x12u },
	{ 0x2033u, pdLibJigCmdWriteFactSoftVer, 0x13u },
	{ 0x2034u, pdLibJigCmdReadFactSoftVer, 0x13u },
	{ 0x2035u, pdLibJigCmdGetVshAndPreInsVerUnity, 0x12u },
	{ 0x2036u, pdLibJigCmdReadCustomDataVersion, 0x12u },
	{ 0x2037u, pdLibJigCmdGetVshPreInsCustomVerUnity, 0x12u },
	{ 0x2038u, pdLibJigCmdReadCustomThemeVersion, 0x12u },
	{ 0x2039u, pdLibJigCmdGetEmmcVersion2, 0x13u },
	{ 0x2040u, pdLibJigCmdReadTouchpanelLotInfo, 0x02u },
	{ 0x2042u, pdLibJigCmdWriteBatteryLotInfo, 0x03u },
	{ 0x2043u, pdLibJigCmdReadBatteryLotInfo, 0x03u },
	{ 0x2044u, pdLibJigCmdWriteOledLotInfo, 0x03u },
	{ 0x2045u, pdLibJigCmdReadOledLotInfo, 0x03u },
	{ 0x2046u, pdLibJigCmdWriteSubLotInfo, 0x03u },
	{ 0x2047u, pdLibJigCmdReadSubLotInfo, 0x03u },
	{ 0x2048u, pdLibJigCmdWriteLcdModLotInfo, 0x03u },
	{ 0x2049u, pdLibJigCmdReadLcdModLotInfo, 0x03u },
	{ 0x2050u, pdTestTouchCmdFirmUpdate, 0x02u },
	{ 0x2060u, pdLibJigCmdWriteLaunchOptionData, 0x12u },
	{ 0x2061u, pdLibJigCmdReadLaunchOptionData, 0x12u },
	{ 0x2062u, pdLibJigCmdReadLaunchOptionFlag, 0x12u },
	{ 0x2063u, pdLibJigCmdWriteTemperatureThreshold, 0x12u },
	{ 0x2064u, pdLibJigCmdReadTemperatureThreshold, 0x12u },
	{ 0x2070u, pdLibJigCmdGetErnieVersionUnity, 0x13u },
	{ 0x2071u, pdLibJigCmdGetEmmcVersionUnity, 0x13u },
	{ 0x2072u, pdLibJigCmdGetElmoVersionUnity, 0x13u },
	{ 0x2073u, pdLibJigCmdGetCookieVersionUnity, 0x03u },
	{ 0x2074u, pdLibJigCmdGetTouchInfoUnity, 0x02u },
	{ 0x2075u, pdLibJigCmdGetBarkleyVersionUnity, 0x03u },
	{ 0x2076u, pdLibJigCmdGetAbbyVersionUnity, 0x03u },
	{ 0x2077u, pdLibJigCmdWriteKibanIdUnity, 0x13u },
	{ 0x2078u, pdLibJigCmdWriteProductIdUnity, 0x13u },
	{ 0x2079u, pdLibJigCmdWriteProductTypeInfoUnity, 0x13u },
	{ 0x207Au, pdLibJigCmdWriteIdlogUnity, 0x13u },
	{ 0x207Bu, pdLibJigCmdWriteUsbMtpUnity, 0x13u },
	{ 0x207Cu, pdLibJigCmdWriteDeviceLocationUnity, 0x13u },
	{ 0x207Du, pdLibJigCmdGetEmmcVersion2Unity, 0x13u },
	{ 0x2100u, pdLibJigCmdGetDeviceVersionList, 0x12u },
	{ 0x2101u, pdLibJigCmdGetDeviceVersionList2, 0x02u },
	{ 0x2102u, pdLibJigCmdGetDeviceVersionList3, 0x02u },
	{ 0x2110u, pdLibJigCmdWriteErnieFWVer, 0x13u },
	{ 0x2111u, pdLibJigCmdWriteEmmcFWVer, 0x13u },
	{ 0x2112u, pdLibJigCmdWriteElmoFWVer, 0x13u },
	{ 0x2113u, pdLibJigCmdWriteCookieFWVer, 0x03u },
	{ 0x2114u, pdLibJigCmdWriteTouchPanelFWVer, 0x02u },
	{ 0x2115u, pdLibJigCmdWriteBarkleyFWVer, 0x03u },
	{ 0x2116u, pdLibJigCmdWriteAbbyFWVer, 0x03u },
	{ 0x2117u, pdLibJigCmdWriteErnieHwInfo, 0x13u },
	{ 0x2118u, pdLibJigCmdWriteErnieDlVer, 0x13u },
	{ 0x2119u, pdLibJigCmdWriteErnieCfgVer, 0x13u },
	{ 0x211Au, pdLibJigCmdWriteComHwInfo, 0x13u },
	{ 0x211Bu, pdLibJigCmdWriteComFwVer, 0x03u },
	{ 0x211Cu, pdLibJigCmdWriteTouchConfigVersion, 0x03u },
	{ 0x211Du, pdLibJigCmdWriteTouchLotInfo, 0x03u },
	{ 0x2200u, pdLibJigCmdSysconLogStart, 0x12u },
	{ 0x2201u, pdLibJigCmdSysconGetLogInfo, 0x13u },
	{ 0x2202u, pdLibJigCmdSysconLogStartWaiting, 0x13u },
	{ 0x2210u, pdLibJigCmdConfigstorageWrite, 0x13u },
	{ 0x2211u, pdLibJigCmdConfigstorageVerify, 0x13u },
	{ 0x2212u, pdLibJigCmdConfigstorageWriteVerify, 0x13u },
	{ 0x2220u, pdLibJigCmdGetManufacturesStatus, 0x13u },
	{ 0x2300u, pdLibJigCmdSetConfigProcessJumpFlag, 0x12u },
	{ 0x2301u, pdLibJigCmdGetConfigProcessJumpFlag, 0x12u },
	{ 0x2F00u, pdTestProcessCmdJump, 0x12u },
	{ 0x2F02u, pdLibJigCmdSetProductModeOff, 0x12u },
	{ 0x2F03u, pdTestProcessCmdUnsupported, 0x12u },
	{ 0x2F04u, pdLibJigCmdSetSdModeOff, 0x13u },
	{ 0x2F05u, pdLibJigCmdFormatForShipmentAndProductOff, 0x13u },
	{ 0x3000u, pdLibJigCmdSetComNum, 0x13u },
	{ 0x3001u, pdLibJigCmdGetComNum, 0x13u },
	{ 0x3002u, pdLibJigCmdSetCpNum, 0x13u },
	{ 0x3003u, pdLibJigCmdGetCpNum, 0x13u },
	{ 0x3004u, pdLibJigCmdSetWlanNum, 0x13u },
	{ 0x3005u, pdLibJigCmdGetWlanNum, 0x13u },
	{ 0x3006u, pdLibJigCmdSetBtNum, 0x13u },
	{ 0x3007u, pdLibJigCmdGetBtNum, 0x13u },
	{ 0x3008u, pdLibJigCmdSetBatteryNum, 0x13u },
	{ 0x3009u, pdLibJigCmdGetBatteryNum, 0x13u },
	{ 0x300Au, pdLibJigCmdSetHdmiNum, 0x13u },
	{ 0x300Bu, pdLibJigCmdGetHdmiNum, 0x13u },
	{ 0x300Cu, pdLibJigCmdSetCameraNum, 0x13u },
	{ 0x300Du, pdLibJigCmdGetCameraNum, 0x13u },
	{ 0x300Eu, pdLibJigCmdSetTouchNum, 0x13u },
	{ 0x300Fu, pdLibJigCmdGetTouchNum, 0x13u },
	{ 0x3010u, pdLibJigCmdSetSixSenseNum, 0x13u },
	{ 0x3011u, pdLibJigCmdGetSixSenseNum, 0x13u },
	{ 0x3012u, pdLibJigCmdSetEmagNum, 0x13u },
	{ 0x3013u, pdLibJigCmdGetEmagNum, 0x13u },
	{ 0x3014u, pdLibJigCmdSetGpsNum, 0x13u },
	{ 0x3015u, pdLibJigCmdGetGpsNum, 0x13u },
	{ 0x3016u, pdLibJigCmdSetAnadevNum, 0x13u },
	{ 0x3017u, pdLibJigCmdGetAnadevNum, 0x13u },
	{ 0x3018u, pdLibJigCmdSetDisplayNum, 0x13u },
	{ 0x3019u, pdLibJigCmdGetDisplayNum, 0x13u },
	{ 0x301Au, pdLibJigCmdSetSimNum, 0x13u },
	{ 0x301Bu, pdLibJigCmdGetSimNum, 0x13u },
	{ 0x301Cu, pdLibJigCmdSetSimPackNum, 0x13u },
	{ 0x301Du, pdLibJigCmdGetSimPackNum, 0x13u },
	{ 0x301Eu, pdLibJigCmdSetComType, 0x13u },
	{ 0x301Fu, pdLibJigCmdGetComType, 0x13u },
	{ 0x3020u, pdLibJigCmdSetConfigurationInfo, 0x13u },
	{ 0x3021u, pdLibJigCmdGetConfigurationInfo, 0x13u },
	{ 0x4000u, pdLibJigCmdPowerSuspend, 0x13u },
	{ 0x4001u, pdLibJigCmdPowerStandby, 0x13u },
	{ 0x4002u, pdLibJigCmdPowerCtrlForceReset, 0x03u },
	{ 0x4003u, pdLibJigCmdPowerCtrlSysReset, 0x03u },
	{ 0x4004u, pdLibJigCmdPowerHibernate, 0x03u },
	{ 0x4005u, pdTestUsbCmdDevSerialInit, 0x03u },
	{ 0x4006u, pdTestUsbCmdDevSerialFinalize, 0x03u },
	{ 0x4007u, pdLibJigCmdPowerSetPowerLock, 0x13u },
	{ 0x4008u, pdLibJigCmdPowerCtrlPowerLed, 0x03u },
	{ 0x400Au, pdLibJigCmdPowerCtrlAcSupply, 0x13u },
	{ 0x400Bu, pdLibJigCmdPowerGetBatteryLifePercent, 0x13u },
	{ 0x400Cu, pdLibJigCmdPowerHibernateWithWait, 0x13u },
	{ 0x400Du, pdLibJigCmdPowerGetPowerlockStatus, 0x13u },
	{ 0x4011u, pdLibJigCmdPowerSetChargeCurrent, 0x03u },
	{ 0x4012u, pdLibJigCmdPowerSetSupplyCurrentLimit, 0x03u },
	{ 0x4013u, pdLibJigCmdPowerGetChargeStatus, 0x03u },
	{ 0x4014u, pdLibJigCmdPowerCtrlUSBSupply, 0x03u },
	{ 0x4015u, pdLibJigCmdPowerGetChargeStatusManage, 0x03u },
	{ 0x4016u, pdLibJigCmdPowerGetCookieRegStatus3, 0x03u },
	{ 0x4017u, pdLibJigCmdPowerCtrlBatteryCharge, 0x03u },
	{ 0x4018u, pdLibJigCmdPowerGetACStatus, 0x03u },
	{ 0x4019u, pdLibJigCmdPowerGetUSBChargerDetectionResult, 0x03u },
	{ 0x401Au, pdLibJigCmdPowerCtrlUdcdChargeSetting, 0x02u },
	{ 0x401Bu, pdLibJigCmdPowerCtrlManualChargeMode, 0x03u },
	{ 0x401Cu, pdLibJigCmdPowerGetManualChargeMode, 0x03u },
	{ 0x4021u, pdLibJigCmdPowerGetBatteryVolt, 0x03u },
	{ 0x4022u, pdLibJigCmdPowerGetBatteryRemainCap, 0x03u },
	{ 0x4023u, pdLibJigCmdPowerGetBatteryTemp, 0x03u },
	{ 0x4024u, pdLibJigCmdPowerGetBatteryCurrent, 0x03u },
	{ 0x4025u, pdLibJigCmdPowerGetBatteryRelativeCap, 0x03u },
	{ 0x4026u, pdLibJigCmdPowerGetBatteryCalibData, 0x03u },
	{ 0x4030u, pdTestPowerCmdVnzVipAudioCtrl, 0x13u },
	{ 0x4031u, pdTestGxmCmdStart, 0x13u },
	{ 0x4032u, pdTestGxmCmdStop, 0x13u },
	{ 0x4033u, pdTestPowerCmdVipVideoCtrl, 0x13u },
	{ 0x4035u, pdTestPowerCmdArmCoreLoadCtrl, 0x13u },
	{ 0x4036u, pdTestPowerCmdArmCoreLoadStatus, 0x13u },
	{ 0x4037u, pdTestPowerCmdSetConfigMode, 0x13u },
	{ 0x4038u, pdTestGpuCmdControl, 0x11u },
	{ 0x4039u, pdTestGpuCmdGetCount, 0x11u },
	{ 0x403Au, pdTestIntgCmdLoadControl, 0x13u },
	{ 0x4040u, pdTestCmdGetDeviceInfo, 0x13u },
	{ 0x4060u, pdLibJigCmdPowerGetTemperature, 0x10u },
	{ 0x4101u, pdTestAudioCmdSinOutStop, 0x02u },
	{ 0x4102u, pdTestAudioCmdSinOutLR, 0x02u },
	{ 0x4103u, pdTestAudioCmdSinOutL, 0x02u },
	{ 0x4104u, pdTestAudioCmdSinOutR, 0x02u },
	{ 0x4105u, pdTestAudioCmdOutSelectHp, 0x02u },
	{ 0x4106u, pdTestAudioCmdOutSelectExt, 0x02u },
	{ 0x4107u, pdTestAudioCmdLoopbackStop, 0x02u },
	{ 0x4108u, pdTestAudioCmdLoopbackMic, 0x02u },
	{ 0x4109u, pdTestAudioCmdLoopbackLine, 0x02u },
	{ 0x410Au, pdTestAudioCmdLoopbackInt, 0x02u },
	{ 0x410Bu, pdTestAudioCmdCheckHp, 0x02u },
	{ 0x410Cu, pdTestAudioCmdCheckMic, 0x02u },
	{ 0x410Du, pdTestAudioCmdStop, 0x02u },
	{ 0x410Eu, pdTestAudioCmdOutSelectSpk, 0x02u },
	{ 0x410Fu, pdTestAudioCmdOutSelectLine, 0x02u },
	{ 0x4110u, pdTestAudioCmdLoopbackExt, 0x02u },
	{ 0x4111u, pdTestAudioCmdSetMicroUsbAutoCtrl, 0x02u },
	{ 0x4121u, pdTestAudioCmdGetLoopbackDbgTime, 0x02u },
	{ 0x4202u, pdLibJigCmdMotionGetBarkleyVersion, 0x03u },
	{ 0x4210u, pdTestMotionCalibCmdGetDeviceId, 0x02u },
	{ 0x4211u, pdTestMotionCalibCmdGetStatus, 0x02u },
	{ 0x4212u, pdTestMotionCalibCmdSetSeqStatus, 0x02u },
	{ 0x4213u, pdTestMotionCalibCmdStartMeasure, 0x02u },
	{ 0x4214u, pdTestMotionCalibCmdGetResult, 0x02u },
	{ 0x4215u, pdTestAudioCmdStart, 0x02u },
	{ 0x4216u, pdTestMotionCalibCmdReadCalibData, 0x02u },
	{ 0x4217u, pdTestMotionCalibCmdGetRawSamples, 0x02u },
	{ 0x421Au, pdTestMotionCalibCmdUpdateFuncTest, 0x03u },
	{ 0x421Bu, pdTestMotionCalibCmdReadInternalData, 0x03u },
	{ 0x421Cu, pdLibJigCmdMotionGetEvaInfo, 0x03u },
	{ 0x421Du, pdLibJigCmdMotionGetBarkleyVersionEx, 0x03u },
	{ 0x4220u, pdTestMotionCalibCmdEnd, 0x02u },
	{ 0x4321u, pdLibJigCmdMmcGetSmart, 0x13u },
	{ 0x4322u, pdLibJigCmdMmcGetDeviceHealth, 0x13u },
	{ 0x4330u, pdLibJigCmdGcCheckAccess, 0x13u },
	{ 0x4331u, pdLibJigCmdMcGetInsertState, 0x13u },
	{ 0x4340u, pdLibJigCmdGcGetLastSector, 0x13u },
	{ 0x4350u, pdLibJigCmdMcCheckRemovable, 0x13u },
	{ 0x4400u, pdLibJigCmdWlanBtWriteWlanMacAddress, 0x12u },
	{ 0x4401u, pdLibJigCmdWlanBtReadWlanMacAddress, 0x13u },
	{ 0x4402u, pdLibJigCmdWlanBtCheckWakeupGpio, 0x13u },
	{ 0x4403u, pdLibJigCmdWlanBtWriteWlanApChannel, 0x12u },
	{ 0x4404u, pdLibJigCmdWlanBtReadWlanApChannel, 0x12u },
	{ 0x4405u, pdLibJigCmdWlanBtReadRssi, 0x12u },
	{ 0x4406u, pdTestBtWlanCmdSetRssiRange, 0x12u },
	{ 0x4410u, pdLibJigCmdWlanBtWriteBtMacAddress, 0x12u },
	{ 0x4411u, pdLibJigCmdWlanBtReadBtMacAddress, 0x13u },
	{ 0x4412u, pdTestBtWlanCmdSetTargetBdAddr, 0x12u },
	{ 0x4413u, pdTestBtWlanCmdGetTargetBdAddr, 0x12u },
	{ 0x4414u, pdLibJigCmdWlanBtReadBdAddrIdStorage, 0x12u },
	{ 0x4420u, pdLibJigCmdWlanBtWriteModuleInfo, 0x13u },
	{ 0x4421u, pdLibJigCmdWlanBtReadModuleInfo, 0x13u },
	{ 0x4430u, pdLibJigCmdEtherWriteMacAddress, 0x10u },
	{ 0x4431u, pdLibJigCmdEtherReadMacAddress, 0x10u },
	{ 0x4432u, pdLibJigCmdEtherWakeOnGpioTest, 0x10u },
	{ 0x4433u, pdLibJigCmdEtherCheckGpio, 0x10u },
	{ 0x4440u, pdTestBtWlanCmdWlanStart, 0x10u },
	{ 0x4441u, pdTestBtWlanCmdWlanStop, 0x10u },
	{ 0x4442u, pdTestBtWlanCmdWlanState, 0x10u },
	{ 0x4443u, pdTestBtWlanCmdBtStart, 0x10u },
	{ 0x4444u, pdTestBtWlanCmdBtStop, 0x10u },
	{ 0x4445u, pdTestBtWlanCmdBtState, 0x10u },
	{ 0x4501u, pdLibJigCmdComStartFtmMode, 0x02u },
	{ 0x4502u, pdLibJigCmdComStopFtmMode, 0x02u },
	{ 0x4503u, pdLibJigCmdComStartFtm, 0x02u },
	{ 0x4504u, pdLibJigCmdComStopFtm, 0x02u },
	{ 0x4505u, pdLibJigCmdComGetRssi, 0x02u },
	{ 0x4506u, pdLibJigCmdComGetRevId, 0x02u },
	{ 0x4507u, pdLibJigCmdComReadImeiIdStorage, 0x02u },
	{ 0x4508u, pdLibJigCmdComCheckSku, 0x02u },
	{ 0x4509u, pdTestJigCmdEndTest, 0x02u },
	{ 0x4510u, pdLibJigCmdComWriteLeaf0113, 0x02u },
	{ 0x4511u, pdLibJigCmdComReadLeaf0113, 0x02u },
	{ 0x4512u, pdLibJigCmdComWriteImeiBarcode, 0x02u },
	{ 0x4513u, pdLibJigCmdComReadImeiBarcode, 0x02u },
	{ 0x4514u, pdLibJigCmdComWritePartsNoBarcode, 0x02u },
	{ 0x4515u, pdLibJigCmdComReadPartsNoBarcode, 0x02u },
	{ 0x4516u, pdLibJigCmdComCtrlMode, 0x02u },
	{ 0x4517u, pdLibJigCmdComWriteImeiFromModem, 0x02u },
	{ 0x4518u, pdLibJigCmdComReadAndStoreImsi, 0x02u },
	{ 0x4519u, pdLibJigCmdComReadImsiIdStorage, 0x02u },
	{ 0x451Au, pdLibJigCmdComReadAndStoreIccId, 0x02u },
	{ 0x451Bu, pdLibJigCmdComReadIccIdIdStorage, 0x02u },
	{ 0x451Cu, pdLibJigCmdComGetState, 0x02u },
	{ 0x451Du, pdLibJigCmdComReadImeiModem, 0x02u },
	{ 0x451Eu, pdLibJigCmdComGetHomeNetwork, 0x02u },
	{ 0x451Fu, pdLibJigCmdComGetVoiceNumber, 0x02u },
	{ 0x4520u, pdLibJigCmdComGpsStart, 0x02u },
	{ 0x4521u, pdLibJigCmdComGpsStop, 0x02u },
	{ 0x4522u, pdLibJigCmdComGpsGetSnr, 0x02u },
	{ 0x4523u, pdLibJigCmdComGpsGetSatSummary, 0x02u },
	{ 0x4524u, pdLibJigCmdComGpsGetAllSats, 0x02u },
	{ 0x4530u, pdLibJigCmdComReadGpio, 0x02u },
	{ 0x4531u, pdLibJigCmdComWriteNv, 0x02u },
	{ 0x4532u, pdLibJigCmdComReadNv, 0x02u },
	{ 0x4533u, pdLibJigCmdComReadSkuFields, 0x02u },
	{ 0x4534u, pdLibJigCmdComResetTerm, 0x02u },
	{ 0x4535u, pdLibJigCmdComCheckFtmMode, 0x02u },
	{ 0x4540u, pdLibJigCmdComGetDbgInfo, 0x02u },
	{ 0x4600u, pdTestCameraCmdOpen, 0x02u },
	{ 0x4601u, pdTestCameraCmdClose, 0x02u },
	{ 0x4602u, pdTestCameraCmdSelectDev, 0x02u },
	{ 0x4603u, pdTestCameraCmdSetResolution, 0x02u },
	{ 0x4604u, pdTestCameraCmdSetFramerate, 0x02u },
	{ 0x4605u, pdTestCameraCmdFreeze, 0x02u },
	{ 0x4606u, pdTestCameraCmdCapture, 0x02u },
	{ 0x4607u, pdTestCameraCmdGetCaptureList, 0x02u },
	{ 0x4608u, pdTestCameraCmdReadCapture, 0x02u },
	{ 0x4609u, pdTestCameraCmdClearCapture, 0x02u },
	{ 0x4610u, pdTestCameraCmdGetFailInfo, 0x02u },
	{ 0x4611u, pdTestCameraCmdReadFailImage, 0x02u },
	{ 0x4620u, pdTestCameraCmdExecWhiteAll, 0x02u },
	{ 0x4621u, pdTestCameraCmdSetWhiteDotParam, 0x02u },
	{ 0x4622u, pdTestCameraCmdSetWhiteSpotParam, 0x02u },
	{ 0x4623u, pdTestCameraCmdSetWhiteShadingParam, 0x02u },
	{ 0x4624u, pdTestCameraCmdExecWhiteDot, 0x02u },
	{ 0x4625u, pdTestCameraCmdExecWhiteSpot, 0x02u },
	{ 0x4626u, pdTestCameraCmdExecWhiteShading, 0x02u },
	{ 0x462Du, pdTestCameraCmdSetWhiteAllParams, 0x02u },
	{ 0x462Eu, pdTestCameraCmdGetWhiteResult, 0x02u },
	{ 0x462Fu, pdTestCameraCmdGetWhiteParams, 0x02u },
	{ 0x4630u, pdTestCameraCmdExecColorAll, 0x02u },
	{ 0x4631u, pdTestCameraCmdSetColorSquareParam, 0x02u },
	{ 0x4632u, pdTestCameraCmdSetColorFlareParam, 0x02u },
	{ 0x4633u, pdTestCameraCmdSetColorResoParam, 0x02u },
	{ 0x4634u, pdTestCameraCmdSetColorRgbParam, 0x02u },
	{ 0x4635u, pdTestCameraCmdSetColorSolariParam, 0x02u },
	{ 0x4636u, pdTestCameraCmdExecColorSquare, 0x02u },
	{ 0x4637u, pdTestCameraCmdExecColorFlare, 0x02u },
	{ 0x4638u, pdTestCameraCmdExecColorReso, 0x02u },
	{ 0x4639u, pdTestCameraCmdExecColorRgb, 0x02u },
	{ 0x463Au, pdTestCameraCmdExecColorSolari, 0x02u },
	{ 0x463Du, pdTestCameraCmdSetColorAllParams, 0x02u },
	{ 0x463Eu, pdTestCameraCmdGetColorResult, 0x02u },
	{ 0x463Fu, pdTestCameraCmdGetColorParams, 0x02u },
	{ 0x4700u, pdTestTouchCmdConfigUpdate, 0x02u },
	{ 0x4701u, pdTestTouchCmdMultiStart, 0x02u },
	{ 0x4702u, pdTestTouchCmdMultiStop, 0x02u },
	{ 0x4703u, pdTestTouchCmdMultiStatus, 0x02u },
	{ 0x4704u, pdTestTouchCmdTestStop, 0x02u },
	{ 0x4710u, pdTestTouchCmdGetPanelInfo, 0x02u },
	{ 0x4711u, pdTestTouchCmdJigStart, 0x02u },
	{ 0x4712u, pdTestTouchCmdJigStop, 0x02u },
	{ 0x4713u, pdTestTouchCmdJigGetData, 0x02u },
	{ 0x4714u, pdTestTouchCmdGetDeviceInfo, 0x02u },
	{ 0x4715u, pdTestTouchCmdExecSelfTest, 0x02u },
	{ 0x4720u, pdTestTouchCmdSelfTest4Start, 0x02u },
	{ 0x4721u, pdTestTouchCmdSelfTest4State, 0x02u },
	{ 0x4722u, pdTestTouchCmdSelfTest4Result, 0x02u },
	{ 0x4730u, pdTestTouchCmdGetSelfTest3, 0x02u },
	{ 0x4740u, pdTestTouchCmdRefDataStart11, 0x02u },
	{ 0x4741u, pdTestTouchCmdRefDataResult11, 0x02u },
	{ 0x4742u, pdTestTouchCmdRefDataState11, 0x02u },
	{ 0x4743u, pdTestTouchCmdRefDataStart10, 0x02u },
	{ 0x4744u, pdTestTouchCmdRefDataResult10, 0x02u },
	{ 0x4745u, pdTestTouchCmdRefDataState10, 0x02u },
	{ 0x4750u, pdTestTouchCmdIntPinCheck, 0x02u },
	{ 0x4760u, pdLibJigCmdTpCypStopTouchDataScan, 0x02u },
	{ 0x4761u, pdLibJigCmdTpCypRestartTouchDataScan, 0x02u },
	{ 0x4762u, pdLibJigCmdTpCypExecCalibration, 0x02u },
	{ 0x4763u, pdLibJigCmdTpCypGetCalibrationData, 0x02u },
	{ 0x4764u, pdLibJigCmdTpCypInitPanelScan, 0x02u },
	{ 0x4765u, pdLibJigCmdTpCypExecPanelScan, 0x02u },
	{ 0x4766u, pdLibJigCmdTpCypGetPanelScanData, 0x02u },
	{ 0x4767u, pdLibJigCmdTpCypExecSelfTest, 0x02u },
	{ 0x4800u, pdTestUniqCnCmdSend, 0x03u },
	{ 0x4801u, pdTestUniqCnCmdInit, 0x03u },
	{ 0x4802u, pdTestUniqCnCmdEnd, 0x03u },
	{ 0x4810u, pdLibJigCmdUsbGetDetStatus, 0x10u },
	{ 0x4901u, pdTestAnadevCalibCmdStart, 0x02u },
	{ 0x4902u, pdTestAnadevCalibCmdStop, 0x02u },
	{ 0x4903u, pdTestAnadevCalibCmdWriteApParam, 0x02u },
	{ 0x4904u, pdTestAnadevCalibCmdReadApParam, 0x02u },
	{ 0x4905u, pdTestAnadevCalibCmdGetApParam, 0x02u },
	{ 0x4906u, pdLibJigCmdCtrlApUpdate, 0x02u },
	{ 0x490Au, pdTestAnadevCalibCmdTestStop, 0x02u },
	{ 0x4A01u, pdLibJigCmdRmCheckFile, 0x13u },
	{ 0x4A02u, pdLibJigCmdRmCheckAccess, 0x13u },
	{ 0x4A03u, pdLibJigCmdRmGetInsertState, 0x13u },
	{ 0x4B00u, pdLibJigCmdMultiCheckConnect, 0x02u },
	{ 0x4B01u, pdLibJigCmdMultiGetWakeupRequest, 0x02u },
	{ 0x4B02u, pdLibJigCmdMultiCtrlPower, 0x02u },
	{ 0x4B03u, pdLibJigCmdGetMicroUsbInfo, 0x03u },
	{ 0x4C00u, pdTestCtrlCmdAnadevTestStart, 0x02u },
	{ 0x4C01u, pdTestCtrlCmdAnadevTestStop, 0x02u },
	{ 0x4C02u, pdTestCtrlCmdAnadevTestGetResult, 0x02u },
	{ 0x4C03u, pdTestCtrlCmdAnadevTestReset, 0x02u },
	{ 0x4C04u, pdTestCtrlCmdAnadevTestThreshold, 0x02u },
	{ 0x4D00u, pdTestCtrlCmdPadTestStart, 0x02u },
	{ 0x4D01u, pdTestCtrlCmdPadTestStop, 0x02u },
	{ 0x4D02u, pdTestCtrlCmdPadTestGetState, 0x02u },
	{ 0x4D03u, pdTestCtrlCmdPadTestReset, 0x02u },
	{ 0x4D04u, pdTestCtrlCmdPadTestGetResult, 0x02u },
	{ 0x4E00u, pdLibJigCmdPupUpdateStart, 0x13u },
	{ 0x4E01u, pdLibJigCmdPupUpdatePolling, 0x13u },
	{ 0x4F00u, pdProdHdmiDispatch, 0x10u },
	{ 0xF001u, pdLibJigCmdPowerReadAbbyReg, 0x03u },
	{ 0xF002u, pdLibJigCmdPowerWriteAbbyReg, 0x03u },
	{ 0xF003u, pdLibJigCmdPowerReadCookieReg, 0x03u },
	{ 0xF004u, pdLibJigCmdPowerWriteCookieReg, 0x03u },
	{ 0x1018u, pdLibJigCmdReadIdStorageLeaf, 0x13u },
	{ 0xF006u, pdTestTouchCmdReadReg, 0x02u },
	{ 0xF007u, pdTestTouchCmdWriteReg, 0x02u },
	{ 0xF008u, pdTestTouchCmdResetPort, 0x02u },
	{ 0xF009u, pdLibJigCmdWriteIdStoragePartial, 0x13u },
	{ 0xF00Au, pdLibJigCmdCreateIdStorageLeaf, 0x13u },
	{ 0xF00Bu, pdLibJigCmdGetUpdaterErrorInfo, 0x13u },
	{ 0xF00Cu, pdLibJigCmdGetUpdaterLogInfo, 0x13u },
	{ 0xF00Du, pdTestPowerCmdVnzVipVideoCtrl, 0x12u },
	{ 0xF00Eu, pdLibJigCmdGetDKey, 0x12u },
	{ 0xF00Fu, pdLibJigCmdGetUpdaterDetailError, 0x13u },
	{ 0xF010u, pdLibJigCmdDeleteIdStorageLeaf, 0x13u },
	{ 0xF011u, pdLibJigCmdPowerSetMicroUsbPort, 0x03u },
	{ 0xF012u, pdTestDisplayBlankCmd, 0x02u },
	{ 0xF014u, pdTestBarkleyErrataCmdStart, 0x03u },
	{ 0xF015u, pdTestBarkleyErrataCmdGetStatus, 0x03u },
	{ 0xF016u, pdTestCameraCmdReadRegBurst, 0x02u },
	{ 0xF017u, pdTestBtWlanCmdUnsupported, 0x12u },
	{ 0xFF00u, pdTestCmdGetVersion, 0x13u },
};

const SceUInt32 g_factJigCmdTableCount =
	(SceUInt32)(sizeof(g_factJigCmdTable) / sizeof(g_factJigCmdTable[0]));
