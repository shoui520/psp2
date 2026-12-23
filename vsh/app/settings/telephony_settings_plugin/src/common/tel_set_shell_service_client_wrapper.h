#ifndef TEL_SET_SHELL_SERVICE_CLIENT_WRAPPER_H
#define TEL_SET_SHELL_SERVICE_CLIENT_WRAPPER_H

#include "tel_common.h"
#include "tel_observable_impl.h"
#include "telephony_internal.h"

namespace telephony {
namespace settings {

class TelSetShellServiceClientInterface : public TelObservableInterface {
public:
	virtual ~TelSetShellServiceClientInterface() {}
	virtual int Initialize(bool dialogMode) = 0;
	virtual int Terminate() = 0;
	virtual int EnableWwan(bool enable) = 0;
	virtual int IsEnableWwan(bool *enabled) = 0;
	virtual int VerifyPin(const paf::string &pin) = 0;
	virtual int UnblockPin(const paf::string &puk, const paf::string &newPin) = 0;
	virtual int SetPinProtection(bool enable, const paf::string &pin) = 0;
	virtual int IsPinProtected(bool *enabled) = 0;
	virtual int ChangePinCode(const paf::string &oldPin, const paf::string &newPin) = 0;
	virtual int GetPinStatus(int *status) = 0;
	virtual int GetPinRemain(int *remain) = 0;
	virtual int StartNetScan() = 0;
	virtual int CancelNetScan() = 0;
	virtual int GetNetScanInfoList(TelObjectList<TelNetScanInfo> *list) = 0;
	virtual int SelectOperator(const TelNetScanInfo &info) = 0;
	virtual int ChangeSmsMessageStatus(SceUInt64 messageId, int status) = 0;
	virtual int SetApnInfo(const TelephonyOperator &apn) = 0;
	virtual int RestoreApnInfo() = 0;
	virtual int GetGeneralLogicStatus(int *status) = 0;
	virtual int GetConditionError(int *error) = 0;
	virtual int CheckSimCondition(int *condition) = 0;
	virtual int SetDataRoaming(const bool &enable) = 0;
	virtual int GetDataRoaming(bool *enabled) = 0;
	virtual int SetAutoNetRegister() = 0;
	virtual int GetFlightMode(bool *flightMode) = 0;
	virtual int GetApnInfoList(TelObjectList<TelOperatorApnInfo> *list) = 0;
	virtual int GetCurrentApnInfo(TelephonyOperator *apn) = 0;
	virtual int IsManualNetworkSelection(bool *isManual) = 0;
	virtual int UnlockSim(const TelControlKey &key) = 0;
	virtual int UnblockSim(const TelControlKey &key) = 0;
	virtual int GetSimUnlockRemain(int *remain) = 0;
	virtual int GetSimUnblockRemain(int *remain) = 0;
	virtual int InitApnInfo() = 0;
	virtual int GetControlKeyState(int *state) = 0;
	virtual int GetSimLockStatus(int *status) = 0;
	virtual int GetNetRegistrationInfo(TelNetworkInfo *info) = 0;
	virtual int GetCurrentNetworkInfo(TelNetworkInfo *info) = 0;
	virtual int IsApnInfoInitialized(bool *initialized) = 0;
	virtual int GetProductCode(int *productCode) = 0;
	virtual int GetOperatorCode(int *operatorCode) = 0;
	virtual int DeleteAllSmsMessage() = 0;
	virtual int DeleteSmsMessage(const TelSmsMessageId &messageId) = 0;
	virtual int GetPlmnModeBit(bool *enabled) = 0;
	virtual int ReleasePdpContext() = 0;
	virtual int CheckImsiForOperatorCode(int operatorCode, bool *matched) = 0;
	virtual int GetPhoneNumber(TelPhoneNumber *phoneNumber) = 0;
	virtual int IsFirmwareUpdateAvailable(bool *available) = 0;
	virtual int GetSmsDbPath(paf::string *path) = 0;
};

class TelSetShellServiceClientWrapper
	: public telephony::gui::common::TelObservableImpl<TelSetShellServiceClientInterface> {
public:
	TelSetShellServiceClientWrapper();
	virtual ~TelSetShellServiceClientWrapper() {}

	virtual int Initialize(bool dialogMode);
	virtual int Terminate();
	virtual int EnableWwan(bool enable);
	virtual int IsEnableWwan(bool *enabled);
	virtual int VerifyPin(const paf::string &pin);
	virtual int UnblockPin(const paf::string &puk, const paf::string &newPin);
	virtual int SetPinProtection(bool enable, const paf::string &pin);
	virtual int IsPinProtected(bool *enabled);
	virtual int ChangePinCode(const paf::string &oldPin, const paf::string &newPin);
	virtual int GetPinStatus(int *status);
	virtual int GetPinRemain(int *remain);
	virtual int StartNetScan();
	virtual int CancelNetScan();
	virtual int GetNetScanInfoList(TelObjectList<TelNetScanInfo> *list);
	virtual int SelectOperator(const TelNetScanInfo &info);
	virtual int ChangeSmsMessageStatus(SceUInt64 messageId, int status);
	virtual int SetApnInfo(const TelephonyOperator &apn);
	virtual int RestoreApnInfo();
	virtual int GetGeneralLogicStatus(int *status);
	virtual int GetConditionError(int *error);
	virtual int CheckSimCondition(int *condition);
	virtual int SetDataRoaming(const bool &enable);
	virtual int GetDataRoaming(bool *enabled);
	virtual int SetAutoNetRegister();
	virtual int GetFlightMode(bool *flightMode);
	virtual int GetApnInfoList(TelObjectList<TelOperatorApnInfo> *list);
	virtual int GetCurrentApnInfo(TelephonyOperator *apn);
	virtual int IsManualNetworkSelection(bool *isManual);
	virtual int UnlockSim(const TelControlKey &key);
	virtual int UnblockSim(const TelControlKey &key);
	virtual int GetSimUnlockRemain(int *remain);
	virtual int GetSimUnblockRemain(int *remain);
	virtual int InitApnInfo();
	virtual int GetControlKeyState(int *state);
	virtual int GetSimLockStatus(int *status);
	virtual int GetNetRegistrationInfo(TelNetworkInfo *info);
	virtual int GetCurrentNetworkInfo(TelNetworkInfo *info);
	virtual int IsApnInfoInitialized(bool *initialized);
	virtual int GetProductCode(int *productCode);
	virtual int GetOperatorCode(int *operatorCode);
	virtual int DeleteAllSmsMessage();
	virtual int DeleteSmsMessage(const TelSmsMessageId &messageId);
	virtual int GetPlmnModeBit(bool *enabled);
	virtual int ReleasePdpContext();
	virtual int CheckImsiForOperatorCode(int operatorCode, bool *matched);
	virtual int GetPhoneNumber(TelPhoneNumber *phoneNumber);
	virtual int IsFirmwareUpdateAvailable(bool *available);
	virtual int GetSmsDbPath(paf::string *path);

	void DispatchLogicEvent(const TelEventInfo &event);
	static void OnGeneralLogicEvent(const SceTelephonyInternalGeneralLogicEvent *event, void *arg);
	static void OnSmsLogicEvent(const SceTelephonyInternalSmsLogicEvent *event, void *arg);
};

class TelSetShellServiceClientWrapperFactory {
public:
	static int Create(int type, TelSetShellServiceClientInterface **outClient);
	static int Destroy(TelSetShellServiceClientInterface **client);
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_SET_SHELL_SERVICE_CLIENT_WRAPPER_H */
