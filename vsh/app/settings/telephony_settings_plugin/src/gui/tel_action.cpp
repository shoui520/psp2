#include "tel_action.h"
#include "tel_apn_list_gui.h"
#include "tel_apn_settings_gui.h"
#include "tel_dialog_callback_object.h"
#include "tel_handler_base.h"
#include "tel_operator_message_detail.h"
#include "tel_operator_message_gui.h"
#include "tel_operator_search_result_gui.h"
#include "tel_operator_settings_top_gui.h"
#include "tel_pin_input_gui.h"
#include "tel_sim_gui.h"
#include "tel_top_gui.h"
#include "../common/tel_set_job_queue.h"
#include <inputdevice/inputdevice.h>
#include <thread/thread.h>
#include <shellsvc.h>
#include <sce_atomic.h>

extern "C" {
int sceShellUtilLock(int type);
int sceShellUtilUnlock(int type);
}
#define SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN 1

namespace telephony {
namespace settings {

namespace {

enum {
	TEL_ERR_GUI_ALLOC = -2136014814,     /* 0x80AF0022 */
	TEL_ERR_GUI_NOT_FOUND = -2136014811  /* 0x80AF0025 */
};

struct ErrorMsgEntry {
	SceInt32 errorCode;
	SceUInt32 msgHash;
};

static const ErrorMsgEntry s_errorMsgTable[5] = {
	{ (SceInt32)0x8010282B, 0xA48B2F66 },
	{ (SceInt32)0x80102827, 0xA48B2F66 },
	{ (SceInt32)0x80102828, 0xA48B2F66 },
	{ (SceInt32)0x801028B5, 0xB903A54A },
	{ (SceInt32)0x801028B3, 0xB903A54A }
};

struct PinInputParam {
	virtual ~PinInputParam() {}
	int mode;
	int msgHash;
	int remain;
};

struct OperatorMessageUpdateParam {
	virtual ~OperatorMessageUpdateParam() {}
	TelSmsMessageId messageId;
};

struct OperatorSearchResultOpenParam {
	TelObjectList<TelNetScanInfo> list;
	TelNetworkInfo netInfo;
};

struct ApnListUpdateParam {
	TelObjectList<TelOperatorApnInfo> list;
	TelephonyOperator currentApn;
	bool initialized;
};

template <typename GuiT>
static inline __attribute__((always_inline)) int RegisterGui(
		paf::map<paf::string, TelGuiBaseInterface *> &guiMap,
		TelObserver *observer,
		TelSetShellServiceClientInterface *client)
{
	GuiT *gui = new (telGetAllocator()) GuiT();
	if (gui == NULL) {
		return TEL_ERR_GUI_ALLOC;
	}
	TelGuiBaseInterface *iface = gui;
	paf::string key(iface->GetPageId());
	paf::pair<paf::map<paf::string, TelGuiBaseInterface *>::iterator, bool> ins =
		guiMap.insert(paf::pair<paf::string, TelGuiBaseInterface *>(key, iface));
	if (!ins.second) {
		delete gui;
		return TEL_ERR_GUI_ALLOC;
	}
	gui->Initialize(static_cast<TelSetShellServiceClientWrapper *>(client));
	iface->AddObserver(observer);
	return 0;
}

} /* namespace */

/* 0x810FA9B0 */
TelGuiManager::TelGuiManager()
	: m_observer(NULL)
	, m_guiMap()
{
}

/* 0x810FA9E0 */
TelGuiManager::~TelGuiManager()
{
}

/* 0x810FA9FE */
int TelGuiManager::Terminate()
{
	for (paf::map<paf::string, TelGuiBaseInterface *>::iterator it = m_guiMap.begin();
	     it != m_guiMap.end(); ++it) {
		TelGuiBaseInterface *gui = it->second;
		gui->RemoveObserver(m_observer);
		delete gui;
	}
	m_guiMap.clear();
	return 0;
}

/* 0x810FAA8E */
int TelGuiManager::Initialize(TelObserver *observer, TelSetShellServiceClientInterface *client)
{
	m_observer = observer;
	int ret = RegisterGui<TelTopGui>(m_guiMap, observer, client);
	if (ret == 0)
		ret = RegisterGui<TelSimGui>(m_guiMap, observer, client);
	if (ret == 0)
		ret = RegisterGui<TelOperatorSearchResultGui>(m_guiMap, observer, client);
	if (ret == 0)
		ret = RegisterGui<TelPinInputGui>(m_guiMap, observer, client);
	if (ret == 0)
		ret = RegisterGui<TelOperatorMessageGui>(m_guiMap, observer, client);
	if (ret == 0)
		ret = RegisterGui<TelOperatorMessageDetail>(m_guiMap, observer, client);
	if (ret == 0)
		ret = RegisterGui<TelApnSettingsGui>(m_guiMap, observer, client);
	if (ret == 0)
		ret = RegisterGui<TelOperatorSettingsTopGui>(m_guiMap, observer, client);
	if (ret == 0)
		ret = RegisterGui<TelApnListGui>(m_guiMap, observer, client);
	if (ret == 0)
		ret = RegisterGui<TelProgressDialog>(m_guiMap, observer, client);
	if (ret != 0) {
		Terminate();
	}
	return ret;
}

/* 0x810FB354 */
int TelGuiManager::Open(const paf::string &pageId, const void *param)
{
	paf::map<paf::string, TelGuiBaseInterface *>::iterator it = m_guiMap.find(pageId);
	if (it == m_guiMap.end() || it->second == NULL) {
		return TEL_ERR_GUI_NOT_FOUND;
	}
	it->second->Open(param);
	return 0;
}

/* 0x810FB3DC */
int TelGuiManager::Update(const paf::string &pageId, const void *param)
{
	paf::map<paf::string, TelGuiBaseInterface *>::iterator it = m_guiMap.find(pageId);
	if (it == m_guiMap.end() || it->second == NULL) {
		return TEL_ERR_GUI_NOT_FOUND;
	}
	it->second->Update(param);
	return 0;
}

/* 0x810FB464 */
int TelGuiManager::Close(const paf::string &pageId)
{
	paf::map<paf::string, TelGuiBaseInterface *>::iterator it = m_guiMap.find(pageId);
	if (it == m_guiMap.end() || it->second == NULL) {
		return TEL_ERR_GUI_NOT_FOUND;
	}
	it->second->Close();
	return 0;
}

/* 0x810FA402 */
TelAction::TelAction()
	: telephony::gui::common::TelObservableImpl<TelObservableInterface>("SceTelSetAction")
	, m_pin1()
	, m_pin2()
	, m_puk()
	, m_netScanList()
	, m_selectedNetScanInfo()
	, m_lastError(0)
	, m_selectedSmsMessage()
	, m_enableSimPinLock(false)
	, m_pinStatus(0)
	, m_currentPageId()
	, m_isManualNetSelection(false)
	, m_remainCount(0)
	, m_netRegistrationInfo()
	, m_currentNetworkInfo()
	, m_selectedSmsMessageId()
	, m_smsStatus(0)
	, m_currentApn()
	, m_deleteMessageIdList()
	, m_deleteTotalCount(0)
	, m_deleteDoneCount(0)
	, m_deleteFailedCount(0)
	, m_isDeletingSms(false)
	, m_permitSimCardLock(false)
	, m_observer(NULL)
	, m_pageStateMap()
	, m_client(NULL)
	, m_dialogIds()
	, m_dialogType(0)
	, m_plugin(NULL)
	, m_inputLocked(false)
	, m_psBtnLocked(false)
	, m_timerId(0)
	, m_plmn()
	, m_isNetworkModeChangePending(false)
	, m_guiManager()
{
}

/* 0x810FA564 */
TelAction::~TelAction()
{
}

/* 0x810FA708 */
int TelAction::Initialize(TelObserver *observer,
			  TelSetShellServiceClientInterface *client,
			  paf::Plugin *plugin)
{
	m_observer = observer;
	m_client = client;
	m_plugin = plugin;
	AddObserver(observer);
	return m_guiManager.Initialize(observer, client);
}

/* 0x810FA734 */
int TelAction::Terminate()
{
	if (m_inputLocked) {
		paf::inputdevice::Unlock(0x7F);
	}
	if (m_psBtnLocked) {
		sceShellUtilUnlock(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN);
	}
	int ret = m_guiManager.Terminate();
	if (m_client != NULL) {
		m_client = NULL;
	}
	if (m_observer != NULL) {
		m_observer = NULL;
	}
	RemoveObserver(m_observer);
	return ret;
}

/* 0x810FA780 */
void TelAction::OnNotify(const TelEventInfo &event)
{
	(void)event;
	TelEventInfo ev(0x1004E, -1, -1);
	NotifyObservers(ev);
}

/* 0x810F6424 */
void TelAction::NotifyEvent(int eventId)
{
	TelEventInfo ev(eventId, -1, -1);
	NotifyObservers(ev);
}

/* 0x810F6468 */
void TelAction::EnqueueJob(int jobType, const TelGuiJobItem::Param &param)
{
	TelGuiJobItem *job = new (telGetAllocator()) TelGuiJobItem(jobType, m_client, param);
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> sp(job);
	TelSetJobQueue::Enqueue(sp);
}

/* 0x810F65A4 */
void TelAction::RequestSetPinProtection(bool enable, const TelPinCode &pin)
{
	TelGuiJobItem::Param param;
	param.pin1 = pin;
	param.intParam = enable ? 1 : 0;
	EnqueueJob(TelGuiJobItem::JOB_SET_PIN_PROTECTION, param);
}

/* 0x810F66D8 */
void TelAction::RequestChangePinCode(const TelPinCode &oldPin,
				     const TelPinCode &newPin,
				     const TelPinCode &confirmPin)
{
	TelGuiJobItem::Param param;
	param.pin1 = oldPin;
	param.pin2 = newPin;
	param.pin3 = confirmPin;
	EnqueueJob(TelGuiJobItem::JOB_CHANGE_PIN_CODE, param);
}

/* 0x810F6818 */
void TelAction::RequestUnblockPin(const TelPukCode &puk,
				  const TelPinCode &newPin,
				  const TelPinCode &confirmPin)
{
	TelGuiJobItem::Param param;
	param.puk = puk;
	param.pin1 = newPin;
	param.pin2 = confirmPin;
	EnqueueJob(TelGuiJobItem::JOB_UNBLOCK_PIN, param);
}

/* 0x810F6958 */
void TelAction::RequestVerifyPin(const TelPinCode &pin)
{
	TelGuiJobItem::Param param;
	param.pin1 = pin;
	EnqueueJob(TelGuiJobItem::JOB_VERIFY_PIN, param);
}

/* 0x810F6A88 */
void TelAction::RequestEnableWwan(bool enable)
{
	TelGuiJobItem::Param param;
	param.intParam = enable ? 1 : 0;
	EnqueueJob(TelGuiJobItem::JOB_ENABLE_WWAN, param);
}

/* 0x810F6BB0 */
void TelAction::RequestStartNetScan()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_START_NET_SCAN, param);
}

/* 0x810F6C88 */
void TelAction::RequestCancelNetScan()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_CANCEL_NET_SCAN, param);
}

/* 0x810F6D60 */
void TelAction::RequestSelectOperator(const TelNetScanInfo &info)
{
	TelGuiJobItem::Param param;
	param.netScanInfo = info;
	EnqueueJob(TelGuiJobItem::JOB_SELECT_OPERATOR, param);
}

/* 0x810F6E90 */
void TelAction::RequestSetApnInfo(const TelephonyOperator &apn)
{
	TelGuiJobItem::Param param;
	param.apnInfo = apn;
	EnqueueJob(TelGuiJobItem::JOB_SET_APN_INFO, param);
}

/* 0x810F6FD4 */
void TelAction::SetInputLock(bool lock, bool showBusyIndicator)
{
	if (m_inputLocked != lock) {
		m_inputLocked = lock;
		if (lock) {
			paf::inputdevice::Lock(0x7F);
			if (showBusyIndicator) {
				TelHandlerBase::StartBusyIndicator();
			}
		} else {
			paf::inputdevice::Unlock(0x7F);
			TelHandlerBase::StopBusyIndicator();
		}
	}
}

/* 0x810F7006 */
void TelAction::SetPsButtonLock(bool lock)
{
	if (m_psBtnLocked != lock) {
		m_psBtnLocked = lock;
		int ret = lock ? sceShellUtilLock(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN)
			       : sceShellUtilUnlock(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN);
		if (ret != 0) {
			TelEventInfo ev(0x10022, 0x10059, ret);
			NotifyObservers(ev);
		}
	}
}

/* 0x810F7072 */
bool TelAction::OnSmsDeleteSucceeded()
{
	m_deleteDoneCount++;
	if (m_deleteTotalCount == m_deleteDoneCount) {
		TelEventInfo ev(0x1005C, -1, -1);
		NotifyObservers(ev);
		return false;
	}
	return true;
}

/* 0x810F70D4 */
bool TelAction::OnSmsDeleteFailed()
{
	m_deleteDoneCount++;
	m_deleteFailedCount++;
	if (m_deleteTotalCount == m_deleteDoneCount) {
		TelEventInfo ev(0x1005C, -1, -1);
		NotifyObservers(ev);
		return false;
	}
	return true;
}

/* 0x810F7140 */
void TelAction::RequestGetNetScanInfoList()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_GET_NET_SCAN_INFO_LIST, param);
}

/* 0x810F7218 */
void TelAction::StartTimer(int timeoutMs)
{
	TelEventInfo ev(0x10027, -1, -1);
	TelephonyResult res = TelTimerManager::GetInstance()->StartTimer(timeoutMs, m_observer, &m_timerId, ev);
	(void)res.GetErrorCode();
}

/* 0x810F728A */
void TelAction::CancelTimer()
{
	TelTimerManager::GetInstance()->CancelTimer(m_timerId);
	m_timerId = 0;
}

/* 0x810F72CC */
void TelAction::RequestRestoreNetSelectionMode()
{
	TelephonyPlmn plmn;
	TelNetworkInfo netInfo(m_netRegistrationInfo);
	int rat = 0;
	netInfo.GetPlmn(&plmn);
	netInfo.GetMappedNetworkType(&rat);

	TelNetScanInfo scanInfo;
	scanInfo.SetRadioCapability(rat);
	scanInfo.SetPlmnCodes(plmn.GetMcc(), plmn.GetMnc());

	TelGuiJobItem::Param param;
	param.netScanInfo = scanInfo;
	param.intParam = m_isManualNetSelection ? 1 : 0;
	EnqueueJob(TelGuiJobItem::JOB_SET_NETWORK_SELECTION_MODE, param);
}

/* 0x810F74C8 */
void TelAction::RequestSetAutoNetRegister()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_SET_AUTO_NET_REGISTER, param);
}

/* 0x810F75A0 */
void TelAction::SetNetworkModeChangePending(bool pending)
{
	m_isNetworkModeChangePending = pending;
}

/* 0x810F75A6 */
bool TelAction::IsNetworkModeChangePending() const
{
	return m_isNetworkModeChangePending;
}

/* 0x810F75AC */
void TelAction::RequestUnlockSim(const TelControlKey &key)
{
	TelGuiJobItem::Param param;
	param.unlockKey = key;
	EnqueueJob(TelGuiJobItem::JOB_UNLOCK_SIM, param);
}

/* 0x810F76DC */
void TelAction::RequestUnblockSim(const TelControlKey &key)
{
	TelGuiJobItem::Param param;
	param.unblockKey = key;
	EnqueueJob(TelGuiJobItem::JOB_UNBLOCK_SIM, param);
}

/* 0x810F780C */
void TelAction::RequestGetApnInfoList()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_GET_APN_INFO_LIST, param);
}

/* 0x810F78E4 */
void TelAction::RequestGetSimLockStatus()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_GET_SIM_LOCK_STATUS, param);
}

/* 0x810F79BC */
void TelAction::RequestInitApnInfo()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_INIT_APN_INFO, param);
}

/* 0x810F7A94 */
void TelAction::RequestGetPinStatus()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_GET_PIN_STATUS, param);
}

/* 0x810F7B6C */
void TelAction::RequestIsManualNetworkSelection()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_IS_MANUAL_NETWORK_SELECTION, param);
}

/* 0x810F7C44 */
void TelAction::RequestGetGeneralLogicStatus()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_GET_GENERAL_LOGIC_STATUS, param);
}

/* 0x810F7D1C */
void TelAction::RequestCheckSimCondition()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_CHECK_SIM_CONDITION, param);
}

/* 0x810F7DF4 */
void TelAction::RequestSetDataRoaming(bool enable)
{
	TelGuiJobItem::Param param;
	param.intParam = enable ? 1 : 0;
	EnqueueJob(TelGuiJobItem::JOB_SET_DATA_ROAMING, param);
}

/* 0x810F7F1C */
void TelAction::RequestGetNetRegistrationInfo()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_GET_NET_REGISTRATION_INFO, param);
}

/* 0x810F7FF4 */
void TelAction::RequestCompareNetworkInfo(const TelNetworkInfo &netInfo, const TelNetScanInfo &scanInfo)
{
	TelGuiJobItem::Param param;
	param.networkInfo = netInfo;
	param.netScanInfo = scanInfo;
	EnqueueJob(TelGuiJobItem::JOB_COMPARE_NETWORK_INFO, param);
}

/* 0x810F814E */
void TelAction::RequestGetPinRemain()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_GET_PIN_REMAIN, param);
}

/* 0x810F8226 */
void TelAction::RequestGetSimUnlockRemain()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_GET_SIM_UNLOCK_REMAIN, param);
}

/* 0x810F82FE */
void TelAction::RequestGetSimUnblockRemain()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_GET_SIM_UNBLOCK_REMAIN, param);
}

/* 0x810F83D6 */
void TelAction::RequestIsShowApnWhenSimLocked()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_IS_SHOW_APN_WHEN_SIM_LOCKED, param);
}

/* 0x810F84AE */
void TelAction::RequestGetControlKeyState()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_GET_CONTROL_KEY_STATE, param);
}

/* 0x810F8586 */
void TelAction::RequestGetCurrentNetworkInfo()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_GET_CURRENT_NETWORK_INFO, param);
}

/* 0x810F865E */
void TelAction::RequestReleasePdpContext()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_RELEASE_PDP_CONTEXT, param);
}

/* 0x810F8736 */
void TelAction::RequestDeleteSmsMessage(const TelSmsMessageId &messageId)
{
	m_isDeletingSms = true;
	TelGuiJobItem::Param param;
	param.smsMessageId = messageId;
	EnqueueJob(TelGuiJobItem::JOB_DELETE_SMS_MESSAGE, param);
}

/* 0x810F886C */
void TelAction::RequestMarkSmsAsRead(const TelSmsMessage &message)
{
	TelGuiJobItem::Param param;
	param.smsMessage = message;
	EnqueueJob(TelGuiJobItem::JOB_MARK_SMS_AS_READ, param);
}

/* 0x810F8A54 */
void TelAction::RequestIsPermitSimCardLock()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_IS_PERMIT_SIM_CARD_LOCK, param);
}

/* 0x810F8B2C */
void TelAction::RequestIsFirmwareUpdateAvailable()
{
	TelGuiJobItem::Param param;
	EnqueueJob(TelGuiJobItem::JOB_IS_FIRMWARE_UPDATE_AVAILABLE, param);
}

/* 0x810F8C04 */
void TelAction::CloseTopDialog()
{
	if (!m_dialogIds.empty()) {
		paf::thread::RMutex::main_thread_mutex.Lock();
		SceCommonGuiDialog_BC311DC0(m_dialogIds.back());
		m_dialogIds.pop_back();
		paf::thread::RMutex::main_thread_mutex.Unlock();
	}
}

/* 0x810F8C58 */
void TelAction::ShowMessageDialog(CommonGuiMessageDialogParam *param)
{
	for (size_t i = m_dialogIds.size(); i != 0; --i) {
		CloseTopDialog();
	}
	TelDialogCallbackObject *cb = new TelDialogCallbackObject();
	if (cb == NULL) {
		return;
	}
	cb->AddObserver(m_observer);
	paf::thread::RMutex::main_thread_mutex.Lock();
	int dialogId = SceCommonGuiDialog_A6422883(m_plugin, param, cb, NULL);
	if (dialogId >= 0) {
		m_dialogIds.push_back(dialogId);
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x810F8D04 */
void TelAction::ShowLayoutDialog(const paf::wstring &text, const CommonGuiDialogLayout *layout)
{
	TelDialogCallbackObject *cb = new TelDialogCallbackObject();
	if (cb == NULL) {
		return;
	}
	cb->AddObserver(m_observer);

	CommonGuiLayoutDialogParam param;
	param.layout = *layout;
	param.text = text;
	param.handler = cb;
	param.resourcePlugin = m_plugin;

	paf::thread::RMutex::main_thread_mutex.Lock();
	int dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (dialogId >= 0) {
		m_dialogIds.push_back(dialogId);
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x810F8EC4 */
void TelAction::ShowResourceDialog(const paf::IDParam &msgId, const CommonGuiDialogLayout *layout)
{
	paf::wstring text(TelHandlerBase::GetPlugin()->GetString(msgId));
	ShowLayoutDialog(text, layout);
}

/* 0x810F8F40 */
void TelAction::ShowErrorDialog(int errorCode)
{
	for (int i = 0; i < 5; ++i) {
		if (errorCode == s_errorMsgTable[i].errorCode) {
			paf::IDParam id(s_errorMsgTable[i].msgHash);
			paf::wstring text(TelHandlerBase::GetPlugin()->GetString(id));
			ShowLayoutDialog(text, &SceCommonGuiDialog_AF75CA6D);
			return;
		}
	}

	CommonGuiMessageDialogParam param;
	param.type = errorCode;
	param.messageId = 0xC51AA4A4; /* msg_error_occurred */
	ShowMessageDialog(&param);
}

/* 0x810F9104 */
void TelAction::CloseDialog()
{
	CloseTopDialog();
}

/* 0x810F910C */
void TelAction::OpenOperatorSearchResult(const TelObjectList<TelNetScanInfo> &list,
					 const TelNetworkInfo &netInfo)
{
	OperatorSearchResultOpenParam param;
	param.list = list;
	param.netInfo = netInfo;
	m_guiManager.Open(paf::string("telephony_operator_search_result"), &param);
}

/* 0x810F9262 */
void TelAction::CloseOperatorSearchResult()
{
	m_guiManager.Close(paf::string("telephony_operator_search_result"));
}

/* 0x810F92D0 */
void TelAction::UpdateSimSettings(int param)
{
	m_guiManager.Update(paf::string("telephony_sim_settings"), &param);
}

/* 0x810F9340 */
void TelAction::OpenTop()
{
	int openArg = 0;
	m_guiManager.Open(paf::string("telephony_top"), &openArg);
}

/* 0x810F93AE */
void TelAction::CloseTop()
{
	m_guiManager.Close(paf::string("telephony_top"));
}

/* 0x810F941A */
void TelAction::UpdateTop(int itemIndex, int updateFlags)
{
	int param[2] = { itemIndex, updateFlags };
	m_guiManager.Update(paf::string("telephony_top"), param);
}

/* 0x810F948C */
void TelAction::OpenTopCs()
{
	int openArg = 0;
	m_guiManager.Open(paf::string("telephony_top_cs"), &openArg);
}

/* 0x810F94FA */
void TelAction::CloseTopCs()
{
	m_guiManager.Close(paf::string("telephony_top_cs"));
}

/* 0x810F9566 */
void TelAction::UpdateTopCs(int itemIndex, int updateFlags)
{
	int param[2] = { itemIndex, updateFlags };
	m_guiManager.Update(paf::string("telephony_top_cs"), param);
}

/* 0x810F95D8 */
void TelAction::NotifyPageChanged(const char *pageId)
{
	paf::string idStr(pageId);
	TelPageEvent ev(0x10021, -1, -1, idStr);
	NotifyObservers(ev);
}

/* 0x810F96CC */
void TelAction::CloseAllPages()
{
	::UIManager::closeAllPages();
}

/* 0x810F96CC */
void TelAction::OpenPinPukInput(SceUInt32 msgHash, int mode, int remain)
{
	PinInputParam param;
	param.msgHash = msgHash;
	param.remain = remain;
	param.mode = mode;
	m_guiManager.Open(paf::string("telephony_pin_puk_input"), &param);
}

/* 0x810F974E */
void TelAction::ClosePinPukInput()
{
	m_guiManager.Close(paf::string("telephony_pin_puk_input"));
}

/* 0x810F97BA */
void TelAction::UpdatePinPukInput(int mode)
{
	PinInputParam param;
	param.mode = mode;
	param.msgHash = 0;
	param.remain = 0;
	m_guiManager.Update(paf::string("telephony_pin_puk_input"), &param);
}

/* 0x810F983C */
void TelAction::OpenOperatorMessage()
{
	int openArg = 0;
	m_guiManager.Open(paf::string("telephony_operator_message"), &openArg);
}

/* 0x810F98AA */
void TelAction::CloseOperatorMessage()
{
	m_guiManager.Close(paf::string("telephony_operator_message"));
}

/* 0x810F9916 */
void TelAction::UpdateOperatorMessage(const TelSmsMessageId &messageId)
{
	OperatorMessageUpdateParam param;
	param.messageId = TelSmsMessageId(0);
	param.messageId = messageId;
	m_guiManager.Update(paf::string("telephony_operator_message"), &param);
}

/* 0x810F99D0 */
void TelAction::OpenOperatorMessageDetail(const TelSmsMessage &message)
{
	TelSmsMessage copy(message);
	m_guiManager.Open(paf::string("telephony_operator_message_detail"), &copy);
}

/* 0x810F9B02 */
void TelAction::CloseOperatorMessageDetail()
{
	m_guiManager.Close(paf::string("telephony_operator_message_detail"));
}

/* 0x810F9B6E */
void TelAction::OpenApnSettings()
{
	int openArg = 0;
	m_guiManager.Open(paf::string("telephony_apn_settings"), &openArg);
}

/* 0x810F9BDC */
void TelAction::CloseApnSettings()
{
	m_guiManager.Close(paf::string("telephony_apn_settings"));
}

/* 0x810F9C48 */
void TelAction::OpenSimSettings(bool enable)
{
	m_guiManager.Open(paf::string("telephony_sim_settings"), &enable);
}

/* 0x810F9CBA */
void TelAction::CloseSimSettings()
{
	m_guiManager.Close(paf::string("telephony_sim_settings"));
}

/* 0x810F9D26 */
void TelAction::ShowPinLockedNeedPukDialog()
{
	CommonGuiMessageDialogParam param;
	param.type = (SceInt32)0x8010282C;
	param.messageId = 0x445A88BC; /* msg_error_pin_locked_need_puk */
	ShowMessageDialog(&param);
}

/* 0x810F9E30 */
void TelAction::ShowCannotUnlockPinDialog()
{
	CommonGuiMessageDialogParam param;
	param.type = (SceInt32)0x8010282D;
	param.messageId = 0xCA075200; /* msg_error_cannot_unlock_pin_contact_operator */
	ShowMessageDialog(&param);
}

/* 0x810F9F3A */
void TelAction::OpenOperatorSettingsTop()
{
	int openArg = 0;
	m_guiManager.Open(paf::string("telephony_operator_settings_top"), &openArg);
}

/* 0x810F9FA8 */
void TelAction::CloseOperatorSettingsTop()
{
	m_guiManager.Close(paf::string("telephony_operator_settings_top"));
}

/* 0x810FA014 */
void TelAction::UpdateOperatorSettingsTop()
{
	int openArg = 0;
	m_guiManager.Update(paf::string("telephony_operator_settings_top"), &openArg);
}

/* 0x810FA082 */
void TelAction::OpenApnList()
{
	int openArg = 0;
	m_guiManager.Open(paf::string("telephony_apn_list"), &openArg);
}

/* 0x810FA0F0 */
void TelAction::CloseApnList()
{
	m_guiManager.Close(paf::string("telephony_apn_list"));
}

/* 0x810FA15C */
void TelAction::UpdateApnList(const TelObjectList<TelOperatorApnInfo> &list,
			      const TelephonyOperator &curApn,
			      bool initialized)
{
	ApnListUpdateParam param;
	param.list = list;
	param.currentApn = curApn;
	param.initialized = initialized;
	m_guiManager.Update(paf::string("telephony_apn_list"), &param);
}

/* 0x810FA2B0 */
void TelAction::OpenProgressDialog(int type)
{
	int param[2] = { type, 0 };
	m_guiManager.Open(paf::string("telephony_progress_dialog"), param);
}

/* 0x810FA322 */
void TelAction::CloseProgressDialog()
{
	m_guiManager.Close(paf::string("telephony_progress_dialog"));
}

/* 0x810FA38E */
void TelAction::UpdateProgressDialog(int progress)
{
	int param[2] = { 0, progress };
	m_guiManager.Update(paf::string("telephony_progress_dialog"), param);
}

} /* namespace settings */
} /* namespace telephony */
