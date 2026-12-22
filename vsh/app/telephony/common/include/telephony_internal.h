/*
 * telephony_internal.h: sceTelephonyInternal, the client side of the shell
 * service's telephony methods (0x050000..). Every call is one synchronous
 * request to SceShellSvc; the general and SMS logic events come back through
 * the ShellSvc events the library registers while it is initialized.
 */
#ifndef SCE_TELEPHONY_INTERNAL_H
#define SCE_TELEPHONY_INTERNAL_H

#include "tel_common.h"

/* a NULL output or input buffer */
#define SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER	(-2146424823)	/* 0x80102809 */
/* the PIN or the PUK a caller passes is not one */
#define SCE_TELEPHONY_INTERNAL_ERROR_INVALID_PIN	(-2146424795)	/* 0x80102825 */
#define SCE_TELEPHONY_INTERNAL_ERROR_INVALID_PUK	(-2146424794)	/* 0x80102826 */
/* ReleasePdpContext: the context is being released, or there is none to release */
#define SCE_TELEPHONY_INTERNAL_ERROR_PDP_RELEASE_BUSY	(-2146424772)	/* 0x8010283C */
#define SCE_TELEPHONY_INTERNAL_ERROR_PDP_RELEASE_STATE	(-2146424771)	/* 0x8010283D */

/*
 * The events the service queues for the client, as it sends them: the shell's
 * telephony plugin fills the same layouts (TelGeneralLegacyEventRecord and
 * TelSmsLegacyEventRecord in its tel_internal.h).
 */
struct SceTelephonyInternalGeneralLogicEvent {
	int category;
	int eventId;
	int eventArg;
	int eventResult;
};

struct SceTelephonyInternalSmsLogicEvent {
	int category;
	int eventId;
	int eventArg;
	int eventResult;
	SceUInt64 messageId;
};

typedef void (*SceTelephonyInternalGeneralLogicCallback)(
	const SceTelephonyInternalGeneralLogicEvent *event, void *arg);
typedef void (*SceTelephonyInternalSmsLogicCallback)(
	const SceTelephonyInternalSmsLogicEvent *event, void *arg);

/* the sizes of the text buffers the service fills, terminator included */
enum {
	SCE_TELEPHONY_INTERNAL_PHONE_NUMBER_SIZE = 33,
	SCE_TELEPHONY_INTERNAL_IMEI_SIZE = 33,
	SCE_TELEPHONY_INTERNAL_ICCID_SIZE = 21,
	SCE_TELEPHONY_INTERNAL_PIN_SIZE = 9
};

/* the network the phone is registered on (0x05002D) */
struct SceTelephonyInternalNetRegistrationInfo {
	int registrationState;
	int mcc;
	int mnc;
	int signalRssi;
};

int sceTelephonyInternalInitialize(void);
int sceTelephonyInternalTerminate(void);
int sceTelephonyInternalRegisterGeneralLogicCallback(
	SceTelephonyInternalGeneralLogicCallback callback, void *arg);
int sceTelephonyInternalUnregisterGeneralLogicCallback(
	SceTelephonyInternalGeneralLogicCallback callback, void *arg);
int sceTelephonyInternalRegisterSmsLogicCallback(
	SceTelephonyInternalSmsLogicCallback callback, void *arg);
int sceTelephonyInternalUnregisterSmsLogicCallback(
	SceTelephonyInternalSmsLogicCallback callback, void *arg);

int sceTelephonyInternalGetGeneralLogicStatus(int *status);
int sceTelephonyInternalGetFlightMode(int *flightMode);
int sceTelephonyInternalEnableWwan(int enable);
int sceTelephonyInternalIsEnableWwan(int *enabled);
int sceTelephonyInternalGetPhoneNumber(char *phoneNumber);
int sceTelephonyInternalGetImei(char *imei);
int sceTelephonyInternalGetIccid(char *iccid);
int sceTelephonyInternalVerifyPin(const char *pin);
int sceTelephonyInternalUnblockPin(const char *puk, const char *newPin);
int sceTelephonyInternalGetPinStatus(int *status);
int sceTelephonyInternalGetPinRemain(int *remain);
int sceTelephonyInternalSetApnInfoTemp(const telephony::TelOperatorApnRawRecord *apnInfo);
int sceTelephonyInternalSetApnInfoSave(const telephony::TelOperatorApnRawRecord *apnInfo);
int sceTelephonyInternalSetApnInfoWithBillingPlan(
	const telephony::TelOperatorApnRawRecord *apnInfo);
int sceTelephonyInternalRestoreApnInfo(void);
int sceTelephonyInternalGetProductCode(int *productCode);
int sceTelephonyInternalGetOperatorProfileCount(int productCode, int *count);
int sceTelephonyInternalGetOperatorProfile(int index,
	telephony::TelOperatorProfileRawRecord *profile);
int sceTelephonyInternalGetApnInfoListCount(int *count);
int sceTelephonyInternalGetApnInfoListItem(int index, telephony::TelOperatorApnRawRecord *apnInfo);
int sceTelephonyInternalGetCurrentApnInfo(telephony::TelOperatorApnRawRecord *apnInfo);
int sceTelephonyInternalGetNetRegistrationInfo(SceTelephonyInternalNetRegistrationInfo *info);
int sceTelephonyInternalSetRegistrationAppNetMode(int mode);
int sceTelephonyInternalCheckSimCondition(int *condition);
int sceTelephonyInternalGetControlKeyState(int *state);
int sceTelephonyInternalIs3GModel(int *is3G);
int sceTelephonyInternalIsApnInfoInitialized(int *initialized);
int sceTelephonyInternalGetConditionError(int *error);
int sceTelephonyInternalGetCurrentSignalLevel(int *level);
int sceTelephonyInternalSetBillingPlan(int billingPlan);
int sceTelephonyInternalGetBillingPlan(int *billingPlan);
int sceTelephonyInternalSetDebugForceFlag(int flag);
int sceTelephonyInternalGetDebugForceFlag(int *flag);
int sceTelephonyInternalReleasePdpContext(void);
int sceTelephonyInternalCheckImsiForOperatorCode(const int *operatorCode);
int sceTelephonyInternalDeleteAllSmsMessage(void);
int sceTelephonyInternalEnableUsbSetting(void);
int sceTelephonyInternalDisableUsbSetting(void);
int sceTelephonyInternalSetCarrierTestInfoDetail(int enable);
int sceTelephonyInternalGetCarrierTestInfo(char *infoBuf);
int sceTelephonyInternalSetPinProtection(int enable, const char *pin);
int sceTelephonyInternalIsPinProtected(int *enabled);
int sceTelephonyInternalChangePinCode(const char *oldPin, const char *newPin);
int sceTelephonyInternalGetSmsDbPath(char *pathBuf);
int sceTelephonyInternalDeleteSmsMessage(SceUInt64 messageId);
int sceTelephonyInternalInitApnInfo(void);
int sceTelephonyInternalStartNetScan(void);
int sceTelephonyInternalCancelNetScan(void);
int sceTelephonyInternalGetNetScanInfoCount(int *count);
int sceTelephonyInternalGetNetScanInfoItem(int index, void *rawInfo);
int sceTelephonyInternalSetAutoNetRegister(void);
int sceTelephonyInternalSelectOperator(const void *rawInfo);
int sceTelephonyInternalSetDataRoaming(int enable);
int sceTelephonyInternalGetDataRoaming(int *enabled);
int sceTelephonyInternalGetSimLockStatus(int *status);
int sceTelephonyInternalIsManualNetworkSelection(int *isManual);
int sceTelephonyInternalUnlockSim(const char *key);
int sceTelephonyInternalUnblockSim(const char *key);
int sceTelephonyInternalGetSimUnlockRemain(int *remain);
int sceTelephonyInternalGetSimUnblockRemain(int *remain);
int sceTelephonyInternalGetOperatorCode(int *operatorCode);
int sceTelephonyInternalGetCurrentNetworkInfo(SceTelephonyInternalNetRegistrationInfo *info);
int sceTelephonyInternalGetPlmnModeBit(int *enabled);
int sceTelephonyInternalIsFirmwareUpdateAvailable(int *available);

#endif /* SCE_TELEPHONY_INTERNAL_H */
