#ifndef TEL_ACTION_H
#define TEL_ACTION_H

#include <std/map>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include "tel_common.h"
#include "tel_gui_interface.h"
#include "tel_gui_job_item.h"
#include "tel_observable_impl.h"
#include "../common/tel_set_shell_service_client_wrapper.h"

namespace telephony {
namespace settings {

class TelGuiManager {
public:
	TelGuiManager();
	~TelGuiManager();

	int Initialize(TelObserver *observer, TelSetShellServiceClientInterface *client);
	int Terminate();
	int Open(const paf::string &pageId, const void *param);
	int Update(const paf::string &pageId, const void *param);
	int Close(const paf::string &pageId);

private:
	TelGuiBaseInterface *FindGui(paf::string pageId);

	TelObserver *m_observer;
	paf::map<paf::string, TelGuiBaseInterface *> m_guiMap;
};

class TelAction
	: public telephony::gui::common::TelObservableImpl<TelObservableInterface>
	, public TelObserver {
public:
	TelAction();
	virtual ~TelAction();

	int Initialize(TelObserver *observer, TelSetShellServiceClientInterface *client, paf::Plugin *plugin);
	int Terminate();
	virtual void OnNotify(const TelEventInfo &event);

	void NotifyEvent(int eventId);
	void EnqueueJob(int jobType, TelGuiJobItem::Param param);

	/* Job dispatchers */
	void RequestSetPinProtection(bool enable, const TelPinCode &pin);
	void RequestChangePinCode(const TelPinCode &oldPin, const TelPinCode &newPin, const TelPinCode &confirmPin);
	void RequestUnblockPin(const TelPukCode &puk, const TelPinCode &newPin, const TelPinCode &confirmPin);
	void RequestVerifyPin(const TelPinCode &pin);
	void RequestEnableWwan(bool enable);
	void RequestStartNetScan();
	void RequestCancelNetScan();
	void RequestSelectOperator(const TelNetScanInfo &info);
	void RequestSetApnInfo(const TelephonyOperator &apn);
	void RequestGetNetScanInfoList();
	void RequestRestoreNetSelectionMode();
	void RequestSetAutoNetRegister();
	void RequestUnlockSim(const TelControlKey &key);
	void RequestUnblockSim(const TelControlKey &key);
	void RequestGetApnInfoList();
	void RequestGetSimLockStatus();
	void RequestInitApnInfo();
	void RequestGetPinStatus();
	void RequestIsManualNetworkSelection();
	void RequestGetGeneralLogicStatus();
	void RequestCheckSimCondition();
	void RequestSetDataRoaming(bool enable);
	void RequestGetNetRegistrationInfo();
	void RequestCompareNetworkInfo(const TelNetworkInfo &netInfo, const TelNetScanInfo &scanInfo);
	void RequestGetPinRemain();
	void RequestGetSimUnlockRemain();
	void RequestGetSimUnblockRemain();
	void RequestIsShowApnWhenSimLocked();
	void RequestGetControlKeyState();
	void RequestGetCurrentNetworkInfo();
	void RequestReleasePdpContext();
	void RequestDeleteSmsMessage(const TelSmsMessageId &messageId);
	void RequestMarkSmsAsRead(const TelSmsMessage &message);
	void RequestIsPermitSimCardLock();
	void RequestIsFirmwareUpdateAvailable();

	/* Input / PS button / Timer / Delete progress helpers */
	void SetInputLock(bool lock, bool showBusyIndicator);
	void SetPsButtonLock(bool lock);
	bool OnSmsDeleteSucceeded();
	bool OnSmsDeleteFailed();
	void StartTimer(int timeoutMs);
	void CancelTimer();
	void SetNetworkModeChangePending(bool pending);
	bool IsNetworkModeChangePending() const;

	/* Dialog helpers */
	void CloseTopDialog();
	void ShowMessageDialog(CommonGuiMessageDialogParam *param);
	void ShowLayoutDialog(const paf::wstring &text, const CommonGuiDialogLayout *layout);
	void ShowResourceDialog(const paf::IDParam &msgId, const CommonGuiDialogLayout *layout);
	void ShowErrorDialog(int errorCode);
	void CloseDialog();
	void ShowPinLockedNeedPukDialog();
	void ShowCannotUnlockPinDialog();

	/* Page helpers */
	void NotifyPageChanged(const char *pageId);
	void CloseAllPages();
	void Default();
	void OpenOperatorSearchResult(const TelObjectList<TelNetScanInfo> &list, const TelNetworkInfo &netInfo);
	void CloseOperatorSearchResult();
	void UpdateSimSettings(int param);
	void OpenTop();
	void CloseTop();
	void UpdateTop(int itemIndex, int updateFlags);
	void OpenTopCs();
	void CloseTopCs();
	void UpdateTopCs(int itemIndex, int updateFlags);
	void OpenPinPukInput(SceUInt32 msgHash, int mode, int remain);
	void ClosePinPukInput();
	void UpdatePinPukInput(int mode);
	void OpenOperatorMessage();
	void CloseOperatorMessage();
	void UpdateOperatorMessage(const TelSmsMessageId &messageId);
	void OpenOperatorMessageDetail(const TelSmsMessage &message);
	void CloseOperatorMessageDetail();
	void OpenApnSettings();
	void CloseApnSettings();
	void OpenSimSettings(bool enable);
	void CloseSimSettings();
	void OpenOperatorSettingsTop();
	void CloseOperatorSettingsTop();
	void UpdateOperatorSettingsTop();
	void OpenApnList();
	void CloseApnList();
	void UpdateApnList(const TelObjectList<TelOperatorApnInfo> &list, const TelephonyOperator &curApn, bool initialized);
	void OpenProgressDialog(int type);
	void CloseProgressDialog();
	void UpdateProgressDialog(int progress);

	/* State accessors used by TelMediator / SM */
	TelPinCode &GetPin1() { return m_pin1; }
	TelPinCode &GetPin2() { return m_pin2; }
	TelPukCode &GetPuk() { return m_puk; }
	TelObjectList<TelNetScanInfo> &GetNetScanList() { return m_netScanList; }
	TelNetScanInfo &GetSelectedNetScanInfo() { return m_selectedNetScanInfo; }
	TelSmsMessage &GetSelectedSmsMessage() { return m_selectedSmsMessage; }
	paf::string &GetCurrentPageId() { return m_currentPageId; }
	bool GetIsManualNetSelection() const { return m_isManualNetSelection; }
	void SetIsManualNetSelection(bool v) { m_isManualNetSelection = v; }
	TelNetworkInfo &GetNetRegistrationInfo() { return m_netRegistrationInfo; }
	TelNetworkInfo &GetCurrentNetworkInfo() { return m_currentNetworkInfo; }
	TelSmsMessageId &GetSelectedSmsMessageId() { return m_selectedSmsMessageId; }
	TelephonyOperator &GetCurrentApn() { return m_currentApn; }
	TelObjectList<TelSmsMessageId> &GetDeleteMessageIdList() { return m_deleteMessageIdList; }
	paf::vector<TelSmsMessageId> &GetDeleteMessageIdVec() { return m_deleteMessageIdList; }
	int GetDeleteTotalCount() const { return m_deleteTotalCount; }
	void SetDeleteTotalCount(int v) { m_deleteTotalCount = v; }
	int GetDeleteDoneCount() const { return m_deleteDoneCount; }
	void SetDeleteDoneCount(int v) { m_deleteDoneCount = v; }
	int GetDeleteFailedCount() const { return m_deleteFailedCount; }
	void SetDeleteFailedCount(int v) { m_deleteFailedCount = v; }
	bool IsDeletingSms() const { return m_isDeletingSms; }
	void SetIsDeletingSms(bool v) { m_isDeletingSms = v; }
	bool GetPermitSimCardLock() const { return m_permitSimCardLock; }
	void SetPermitSimCardLock(bool v) { m_permitSimCardLock = v; }
	int GetLastError() const { return m_lastError; }
	void SetLastError(int v) { m_lastError = v; }
	int GetRemainCount() const { return m_remainCount; }
	void SetRemainCount(int v) { m_remainCount = v; }
	bool GetEnableSimPinLock() const { return m_enableSimPinLock; }
	void SetEnableSimPinLock(bool v) { m_enableSimPinLock = v; }
	int GetPinStatus() const { return m_pinStatus; }
	void SetPinStatus(int v) { m_pinStatus = v; }
	int GetSmsStatus() const { return m_smsStatus; }
	void SetSmsStatus(int v) { m_smsStatus = v; }
	TelephonyPlmn &GetPlmn() { return m_plmn; }

private:
	TelPinCode m_pin1;
	TelPinCode m_pin2;
	TelPukCode m_puk;
	TelObjectList<TelNetScanInfo> m_netScanList;
	TelNetScanInfo m_selectedNetScanInfo;
	int m_lastError;
	TelSmsMessage m_selectedSmsMessage;
	bool m_enableSimPinLock;
	int m_pinStatus;
	paf::string m_currentPageId;
	bool m_isManualNetSelection;
	int m_remainCount;
	TelNetworkInfo m_netRegistrationInfo;
	TelNetworkInfo m_currentNetworkInfo;
	TelSmsMessageId m_selectedSmsMessageId;
	int m_smsStatus;
	TelephonyOperator m_currentApn;
	TelObjectList<TelSmsMessageId> m_deleteMessageIdList;
	int m_deleteTotalCount;
	int m_deleteDoneCount;
	int m_deleteFailedCount;
	bool m_isDeletingSms;
	bool m_permitSimCardLock;
	TelObserver *m_observer;
	paf::map<paf::string, int> m_pageStateMap;
	TelSetShellServiceClientInterface *m_client;
	paf::vector<int> m_dialogIds;
	paf::Plugin *m_plugin;
	bool m_inputLocked;
	bool m_psBtnLocked;
	int m_timerId;
	TelephonyPlmn m_plmn;
	bool m_isNetworkModeChangePending;
	TelGuiManager m_guiManager;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_ACTION_H */
