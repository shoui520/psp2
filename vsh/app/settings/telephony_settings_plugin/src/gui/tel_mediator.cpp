/*
 * tel_mediator.cpp: TelMediator — coordinates TelAction, TelActionContext (SMC FSM),
 * TelSetShellServiceClientInterface, and TelSetMainThreadDispatcher
 * (3.650.011-CEX: 0x810ED9E4..0x810F06EF).
 */
#include <stdlib.h>
#include <std/string.h>
#include <plugin.h>
#include <dbutil/dcn_server.h>
#include <dbutil/dcn_client.h>
#include <widget/w_file_list.h>
#include <ui_manager.h>
#include "tel_mediator.h"
#include "tel_handler_base.h"
#include "tel_option_menu.h"
#include "tel_gui_job_item.h"
#include "tel_pin_input_gui.h"
#include "tel_apn_list_gui.h"
#include "tel_operator_search_result_gui.h"
#include "../common/tel_set_job_queue.h"

extern "C" int sceShellUtilRegisterEventHandler(void (*handler)(int, int, int, void *), void *userData);

namespace telephony {
namespace settings {

/* 0x810ED9E4 */
TelMediator::TelMediator(paf::Plugin *plugin)
	: m_action()
	, m_fsm(m_action)
	, m_client(NULL)
	, m_plugin(plugin)
	, m_launchMode(0)
{
}

/* 0x810EDA86 */
TelMediator::~TelMediator()
{
	Terminate();
}

/* 0x810EDB0E */
int TelMediator::Initialize()
{
	m_launchMode = 0;
	if (m_plugin != NULL) {
		bool found = false;
		paf::Plugin::Argument arg = m_plugin->GetArg("arg", &found);
		if (found) {
			const char *argStr = arg.str.c_str();
			if (argStr != NULL) {
				if (sce_paf_strcmp(argStr, "telephony_operator_message") == 0) {
					m_launchMode = 1;
				} else if (sce_paf_strcmp(argStr, "telephony_top_cs") == 0) {
					m_launchMode = 2;
				}
			}
		}
	}

	dbutil::DCNServer::Initialize();
	dbutil::DCNClient::Initialize(NULL);
	paf::ui::filelist::Manager::InitParam flParam(paf::string("ur0:.."));
	paf::ui::filelist::Manager::Initialize(flParam);

	int ret = TelSetShellServiceClientWrapperFactory::Create(0, &m_client);
	if (ret < 0 || m_client == NULL) {
		return ret;
	}

	ret = m_client->Initialize(m_launchMode == 1);
	if (ret < 0) {
		return ret;
	}

	m_client->AddObserver(this);
	TelHandlerBase::SetPlugin(m_plugin);
	m_action.Initialize(this, m_client, m_plugin);
	return 0;
}

/* 0x810EDCB4 */
int TelMediator::Terminate()
{
	TelSetJobQueue::Terminate();
	m_client->Terminate();
	TelSetShellServiceClientWrapperFactory::Destroy(&m_client);
	TelOptionMenuManager::ClearAll();
	m_action.Terminate();
	int ret = TelHandlerBase::ClearHandlers();
	paf::ui::filelist::Manager::Finalize();
	dbutil::DCNClient::Finalize(false);
	dbutil::DCNServer::Finalize(false);
	return ret;
}

/* 0x810EDCF4 */
int TelMediator::Start()
{
	int ret = sceShellUtilRegisterEventHandler(ShellEventCallback, this);
	if (ret < 0) {
		return ret;
	}

	TelTimerManager::Initialize();
	ret = TelSetJobQueue::Initialize();
	if (ret < 0) {
		return ret;
	}

	m_fsm.setDebugFlag(true);
	if (m_launchMode == 1) {
		m_fsm.RunDialogMode();
	} else if (m_launchMode == 2) {
		m_fsm.RunCSMode();
	} else {
		m_fsm.Run();
	}
	return 0;
}

/* 0x810EDDB0 */
int TelMediator::Stop()
{
	if (m_client != NULL) {
		m_client->RemoveObserver(this);
	}
	TelTimerManager::GetInstance()->CancelAllTimers();
	sceShellUtilRegisterEventHandler(NULL, this);
	return 0;
}

/* 0x810EDE00 */
int TelMediator::Abort()
{
	if (m_client != NULL) {
		m_client->RemoveObserver(this);
	}
	TelTimerManager::GetInstance()->CancelAllTimers();
	sceShellUtilRegisterEventHandler(NULL, this);
	m_fsm.Abort();
	TelTimerManager::Terminate();
	return 0;
}

/* 0x810F0644 */
void TelMediator::ShellEventCallback(int result, int eventType, int param, void *userData)
{
	TelMediator *self = static_cast<TelMediator *>(userData);
	if (self != NULL && eventType == 1 && (param & 1) != 0) {
		if (result != 0) {
			TelEventInfo ev(0x10059, result, -1);
			self->PostMainThread(ev);
		} else {
			TelEventInfo ev(0x1005A, -1, -1);
			self->PostMainThread(ev);
		}
	}
}

/* 0x810EE0F8 */
void TelMediator::HandleUnblockSimEnterEvent(const TelEventInfo &event)
{
	const TelControlKeyEvent *ev = static_cast<const TelControlKeyEvent *>(&event);
	TelControlKey key(ev->GetDataRef());
	m_fsm.Enter(key);
}

/* 0x810EE172 */
void TelMediator::HandleUnlockSimEnterEvent(const TelEventInfo &event)
{
	const TelCarrierLockKeyEvent *ev = static_cast<const TelCarrierLockKeyEvent *>(&event);
	TelCarrierLockKey key(ev->GetDataRef());
	m_fsm.Enter(key);
}

/* 0x810EE1EC */
void TelMediator::HandlePinCodeEnterEvent(const TelEventInfo &event)
{
	const TelPinEvent *ev = static_cast<const TelPinEvent *>(&event);
	TelPinCode pin(ev->GetPin());
	m_fsm.Enter(pin);
}

/* 0x810EF580 */
void TelMediator::HandleOperatorFoundEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() != 0) {
		m_fsm.ErrorOccurred(event.GetEventArg());
		return;
	}
	const TelNetScanInfoEvent *ev = static_cast<const TelNetScanInfoEvent *>(&event);
	TelObjectList<TelNetScanInfo> copy(ev->GetNetScanInfoList());
	if (!copy.empty()) {
		m_fsm.OperatorFound(copy);
	} else {
		m_fsm.OperatorNotFound();
	}
}

/* 0x810EF67A */
void TelMediator::HandleApnListEvent(const TelEventInfo &event)
{
	int err = event.GetEventArg();
	if (err != 0) {
		m_fsm.ErrorOccurred(err);
		return;
	}
	const TelApnInfoEvent *apnEv = static_cast<const TelApnInfoEvent *>(&event);
	TelObjectList<TelOperatorApnInfo> list = apnEv->GetApnList();
	TelephonyOperator curApn = apnEv->GetCurrentApn();
	bool initialized = (event.GetEventResult() != 0);
	m_fsm.GetApnListFinished(list, curApn, initialized);
}

/* 0x810EF914 */
void TelMediator::HandleIsManualNetSelectionEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() >= 0) {
		m_fsm.IsManualNetworkSelectoinJobFinished(event.GetEventArg() != 0);
	} else {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EDE7E */
void TelMediator::HandleUnblockSimFailedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() == (int)0x80102834) {
		m_fsm.UnblockSimFailed();
	} else {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EDEE4 */
void TelMediator::HandleUnlockSimFailedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() == (int)0x80102834) {
		m_fsm.UnlockSimFailed();
	} else {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EDF4A */
void TelMediator::HandleGeneralStatusErrorEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() >= 0 || event.GetEventArg() == -1) {
		m_fsm.GeneralStatusError();
	} else {
		m_fsm.GeneralStatusError(event.GetEventArg());
	}
}

/* 0x810EDFB4 */
void TelMediator::HandleChangePinCodeFailedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() == (int)0x80102825) {
		m_fsm.ChangePinCodeFailed();
	} else {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EE01A */
void TelMediator::HandleSetPinProtectionFailedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() == (int)0x80102825) {
		m_fsm.SetPinProtectionFailed();
	} else {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EE080 */
void TelMediator::HandleUnblockPinFailedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() == (int)0x80102826) {
		m_fsm.UnblockPinFailed();
	} else if (event.GetEventArg() != 0) {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EE268 */
void TelMediator::HandleOperatorSettingsSelectedEvent()
{
	m_fsm.OperatorSettingsSelected();
}

/* 0x810EEF2A */
void TelMediator::HandlePageOpenedEvent(const TelEventInfo &event)
{
	const TelPageEvent *ev = static_cast<const TelPageEvent *>(&event);
	TelStringObject pageObj(ev->GetDataRef());
	m_fsm.PageOpened(pageObj.GetString());
}

/* 0x810EEFB4 */
void TelMediator::HandlePageClosedEvent(const TelEventInfo &event)
{
	const TelPageEvent *ev = static_cast<const TelPageEvent *>(&event);
	TelStringObject pageObj(ev->GetDataRef());
	m_fsm.PageClosed(pageObj.GetString());
}

/* 0x810EF03E */
void TelMediator::HandlePageActivatedEvent(const TelEventInfo &event)
{
	const TelPageEvent *ev = static_cast<const TelPageEvent *>(&event);
	TelStringObject pageObj(ev->GetDataRef());
	m_fsm.PageActivated(pageObj.GetString());
}

/* 0x810EF0C8 */
void TelMediator::HandlePageDeactivatedEvent(const TelEventInfo &event)
{
	const TelPageEvent *ev = static_cast<const TelPageEvent *>(&event);
	TelStringObject pageObj(ev->GetDataRef());
	m_fsm.PageDeactivated(pageObj.GetString());
}

/* 0x810EF152 */
void TelMediator::HandlePinStatusCheckedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() >= 0) {
		m_fsm.PinStatusChecked(event.GetEventArg());
	} else {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EF1B8 */
void TelMediator::HandleCheckSimLockStatusFinishedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() >= 0) {
		m_fsm.CheckSimLockStatusFinished(event.GetEventArg());
	} else {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EF21C */
void TelMediator::HandleJobUnlockSimFailedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() == (int)0x80102834) {
		m_fsm.UnlockSimFailed();
	} else if (event.GetEventArg() != 0) {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EF292 */
void TelMediator::HandleJobUnblockSimFailedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() == (int)0x80102834) {
		m_fsm.UnblockSimFailed();
	} else if (event.GetEventArg() != 0) {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EF308 */
void TelMediator::HandleJobSetPinProtectionFailedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() == (int)0x80102825) {
		m_fsm.SetPinProtectionFailed();
	} else if (event.GetEventArg() != 0) {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EF37E */
void TelMediator::HandleJobChangePinCodeFailedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() == (int)0x80102825) {
		m_fsm.ChangePinCodeFailed();
	} else if (event.GetEventArg() == (int)0x80102B22) {
		m_fsm.IncorrectPin();
	} else if (event.GetEventArg() != 0) {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EF428 */
void TelMediator::HandleVerifyPinFailedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() == (int)0x80102825) {
		m_fsm.VerifyPinFailed();
	} else if (event.GetEventArg() != 0) {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EF49E */
void TelMediator::HandleJobUnblockPinFailedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() == (int)0x80102825) {
		m_fsm.InvalidPin();
	} else if (event.GetEventArg() == (int)0x80102826) {
		m_fsm.InvalidPuk();
	} else if (event.GetEventArg() == (int)0x80102B22) {
		m_fsm.IncorrectPin();
	} else if (event.GetEventArg() != 0) {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EF980 */
void TelMediator::HandleGeneralStatusEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() < 0) {
		m_fsm.ErrorOccurred(event.GetEventArg());
		return;
	}
	int status = event.GetEventArg();
	if (status == 1189 || status == 1185 || status == 4) {
		m_fsm.GeneralStatusError(event.GetEventResult());
	} else if (status == 3) {
		m_fsm.GeneralNetworkReady();
	} else if (status == 2) {
		m_fsm.GeneralSetupReady();
	} else if (status == 1) {
		m_fsm.GeneralStatusReady();
	} else if (status == 0) {
		m_fsm.GeneralStatusNotReady();
	} else {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EFAD4 */
void TelMediator::HandleGetNetRegInfoFinishedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() != 0) {
		m_fsm.ErrorOccurred(event.GetEventArg());
	} else {
		const TelNetworkInfoEvent *ev =
			static_cast<const TelNetworkInfoEvent *>(&event);
		m_fsm.GetNetRegInfoFinished(ev->GetNetworkInfo());
	}
}

/* 0x810EFB3C */
void TelMediator::HandleGetPinRemainFinishedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() >= 0) {
		m_fsm.GetPinRemainFinished(event.GetEventArg());
	} else {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EFBA2 */
void TelMediator::HandleGetSimUnlockRemainFinishedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() >= 0) {
		m_fsm.GetSimUnlockRemainFinished(event.GetEventArg());
	} else {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EFC08 */
void TelMediator::HandleGetSimUnblockRemainFinishedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() >= 0) {
		m_fsm.GetSimUnblockRemainFinished(event.GetEventArg());
	} else {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EFC70 */
void TelMediator::HandleGetSimLockBlockTypeFinishedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() >= 0) {
		m_fsm.GetSimLockBlockTypeFinished(event.GetEventArg());
	} else {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EFCD6 */
void TelMediator::HandleGetSavedNetRegInfoFinishedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() >= 0) {
		const TelNetworkInfoEvent *ev =
			static_cast<const TelNetworkInfoEvent *>(&event);
		m_fsm.GetSavedNetRegInfoFinished(ev->GetNetworkInfo());
	} else {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EFD3E */
void TelMediator::HandleInetDidDisconnectEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() >= 0) {
		m_fsm.InetDidDisconnect();
	} else {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EFD9C */
void TelMediator::HandleCheckPermitSimCardLockRequestFinishedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() >= 0) {
		bool permit = (event.GetEventArg() != 0);
		m_fsm.CheckPermitSimCardLockRequestFinished(permit);
	} else {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EFE2A */
void TelMediator::HandleUpdateCheckComVersionRequestFinishedEvent(const TelEventInfo &event)
{
	if (event.GetEventArg() >= 0) {
		bool available = (event.GetEventArg() != 0);
		m_fsm.UpdateCheckComVersionRequestFinished(available);
	} else {
		m_fsm.ErrorOccurred(event.GetEventArg());
	}
}

/* 0x810EFEBC */
void TelMediator::HandleBackToPageEvent(const TelEventInfo &event)
{
	if (m_client != NULL) {
		m_client->RemoveObserver(this);
	}
	TelTimerManager::GetInstance()->CancelAllTimers();
	sceShellUtilRegisterEventHandler(NULL, this);
	const TelPageEvent *ev = static_cast<const TelPageEvent *>(&event);
	paf::string pageId(ev->GetPageId());
	if (!pageId.empty()) {
		::UIManager::backToPage(pageId.c_str(), true);
	} else {
		::UIManager::backToPage(NULL, true);
	}
}

/* 0x810EE290 */
void TelMediator::OnNotify(const TelEventInfo &event)
{
	int id = event.GetEventId();
	if (id > 0x10062) {
		if (id > 0x20000 && id <= 0x2002F) {
			switch (id) {
			case 0x20001:
				m_fsm.WwanSettingSucceeded();
				break;
			case 0x20002:
			case 0x20011:
			case 0x20013:
			case 0x2001D:
			case 0x20027:
			case 0x2002F:
				m_fsm.ErrorOccurred(event.GetEventArg());
				break;
			case 0x20003:
				m_fsm.VerifyPinSucceeded();
				break;
			case 0x20004:
				HandleVerifyPinFailedEvent(event);
				break;
			case 0x20005:
				m_fsm.UnblockPinSucceeded();
				break;
			case 0x20006:
				HandleUnblockPinFailedEvent(event);
				break;
			case 0x20007:
				m_fsm.SetPinProtectionSucceeded();
				break;
			case 0x20008:
				HandleSetPinProtectionFailedEvent(event);
				break;
			case 0x20009:
				m_fsm.ChangePinCodeSucceeded();
				break;
			case 0x2000A:
				HandleChangePinCodeFailedEvent(event);
				break;
			case 0x2000B:
			case 0x2000C:
			case 0x2000D:
			case 0x2000E:
			case 0x2000F:
			case 0x2001A:
			case 0x2001B:
			case 0x20024:
			case 0x20026:
			case 0x2002B:
			case 0x2002C:
			case 0x2002D:
				break;
			case 0x20010:
				m_fsm.SmsStatutsUpdateSucceeded();
				break;
			case 0x20012:
				m_fsm.SetApnSucceeded();
				break;
			case 0x20014:
				m_fsm.StartNetScanSucceeded();
				break;
			case 0x20015:
				m_fsm.StartNetScanFailed();
				break;
			case 0x20016:
				m_fsm.GeneralStatusReady();
				break;
			case 0x20017:
				m_fsm.GeneralSetupReady();
				break;
			case 0x20018:
				m_fsm.GeneralNetworkReady();
				break;
			case 0x20019:
				HandleGeneralStatusErrorEvent(event);
				break;
			case 0x2001C:
				m_fsm.RegisterNetScanInfoSucceeded();
				break;
			case 0x2001E:
				m_fsm.SimDisabled();
				break;
			case 0x2001F:
				m_fsm.NetRegistrationUpdated();
				break;
			case 0x20020:
				m_fsm.UnlockSimSucceeded();
				break;
			case 0x20021:
				HandleUnlockSimFailedEvent(event);
				break;
			case 0x20022:
				m_fsm.UnblockSimSucceeded();
				break;
			case 0x20023:
				HandleUnblockSimFailedEvent(event);
				break;
			case 0x20025:
				m_fsm.SimLockInfoUpdated();
				break;
			case 0x20028: {
				m_action.SetIsDeletingSms(false);
				const TelEventWithPayload<TelSmsMessageId, 2> *ev =
					static_cast<const TelEventWithPayload<TelSmsMessageId, 2> *>(&event);
				m_fsm.DeleteOneSmsMessageSucceeded(ev->GetPayload());
				break;
			}
			case 0x20029:
				m_action.SetIsDeletingSms(false);
				m_fsm.DeleteOneSmsMessageFailed();
				break;
			case 0x2002A:
				m_fsm.PlmnModeBitUpdated(event.GetEventArg() != 0);
				break;
			case 0x2002E:
				m_fsm.SetDataRoamingPermissionSucceeded();
				break;
			default:
				abort();
				break;
			}
		}
		return;
	}

	if (id <= 0x10009) {
		return;
	}

	switch (id) {
	case 0x1000A:
	case 0x1000B:
	case 0x1000C:
	case 0x1000D:
	case 0x1001F:
	case 0x10021:
	case 0x10022:
	case 0x10027:
	case 0x1002F:
	case 0x10031:
	case 0x10032:
	case 0x10033:
	case 0x10035:
	case 0x10036:
	case 0x10037:
	case 0x10038:
	case 0x10039:
	case 0x1003A:
	case 0x1003B:
	case 0x1003C:
	case 0x1003D:
	case 0x1003E:
	case 0x1003F:
	case 0x10040:
	case 0x10041:
	case 0x10042:
	case 0x10043:
	case 0x10044:
	case 0x10045:
	case 0x10046:
	case 0x10047:
	case 0x10048:
	case 0x10049:
	case 0x1004A:
	case 0x1004B:
	case 0x1004C:
	case 0x1004D:
	case 0x1004F:
	case 0x10050:
	case 0x10051:
	case 0x10052:
	case 0x10053:
	case 0x10054:
	case 0x10057:
	case 0x10058:
	case 0x10059:
	case 0x1005C:
	case 0x1005D:
	case 0x1005E:
	case 0x1005F:
		PostMainThread(event);
		break;
	case 0x1000E:
		m_fsm.ApnSettingsSelected();
		break;
	case 0x1000F:
		m_fsm.SimSettingsSelected();
		break;
	case 0x10010:
		HandleOperatorSettingsSelectedEvent();
		break;
	case 0x10011:
		m_fsm.EnableWwanPushed();
		break;
	case 0x10012:
		m_fsm.DisableWwanPushed();
		break;
	case 0x10013:
		m_fsm.EnableSimPinLock();
		break;
	case 0x10014:
		m_fsm.DisableSimPinLock();
		break;
	case 0x10015:
		m_fsm.ChangePinCodePushed();
		break;
	case 0x10016:
	case 0x10023:
	case 0x10024:
	case 0x10025:
	case 0x10026:
	case 0x1002B:
	case 0x10034:
	case 0x10055:
	case 0x10056:
	case 0x1005A:
		break;
	case 0x10017:
	case 0x10018:
		HandlePinCodeEnterEvent(event);
		break;
	case 0x10019: {
		const TelPukEvent *ev = static_cast<const TelPukEvent *>(&event);
		m_fsm.Enter(ev->GetPuk());
		break;
	}
	case 0x1001A: {
		const TelEventWithPayload<TelSmsMessage, 1> *ev =
			static_cast<const TelEventWithPayload<TelSmsMessage, 1> *>(&event);
		TelSmsMessage copy(ev->GetPayload());
		m_fsm.SmsMessageSelected(copy);
		break;
	}
	case 0x1001B: {
		const TelApnEvent *ev = static_cast<const TelApnEvent *>(&event);
		m_fsm.Enter(ev->GetApn());
		break;
	}
	case 0x1001C:
		m_fsm.InitApnPushed();
		break;
	case 0x1001D:
		m_fsm.Canceled();
		break;
	case 0x1001E:
		m_fsm.StateThrough();
		break;
	case 0x10020:
		m_fsm.ErrorOccurred(event.GetEventArg());
		break;
	case 0x10028:
		m_fsm.OperatorAutoPushed();
		break;
	case 0x10029:
		m_fsm.OperatorManualPushed();
		break;
	case 0x1002A:
		m_fsm.DataRoamingPushed(event.GetEventArg() != 0);
		break;
	case 0x1002C:
		m_fsm.RemoveSimLock();
		break;
	case 0x1002D:
		HandleUnlockSimEnterEvent(event);
		break;
	case 0x1002E:
		HandleUnblockSimEnterEvent(event);
		break;
	case 0x10030:
		m_fsm.ApnManualSelected();
		break;
	case 0x1004E:
		m_fsm.HiddenCommandEnterd();
		break;
	case 0x1005B: {
		const TelEventWithPayload<TelObjectList<TelSmsMessageId>, 4> *ev =
			static_cast<const TelEventWithPayload<TelObjectList<TelSmsMessageId>, 4> *>(&event);
		m_fsm.DeleteSmsMessagesRequest(ev->GetPayload());
		break;
	}
	case 0x10060: {
		const TelNetScanInfoListEvent *ev =
			static_cast<const TelNetScanInfoListEvent *>(&event);
		m_fsm.CurrentOperatorSelected(ev->GetList()[0]);
		break;
	}
	case 0x10061: {
		const TelNetScanInfoListEvent *ev =
			static_cast<const TelNetScanInfoListEvent *>(&event);
		m_fsm.HomeOperatorSelected(ev->GetList()[0]);
		break;
	}
	case 0x10062: {
		const TelNetScanInfoListEvent *ev =
			static_cast<const TelNetScanInfoListEvent *>(&event);
		m_fsm.OperatorSelected(ev->GetList()[0]);
		break;
	}
	default:
		abort();
		break;
	}
}

/* 0x810EFF6A */
void TelMediator::OnHandleEvent(const TelEventInfo &event)
{
	switch (event.GetEventId()) {
	case 0x1000A:
		HandlePageOpenedEvent(event);
		break;
	case 0x1000B:
		HandlePageClosedEvent(event);
		break;
	case 0x1000C:
		m_fsm.Canceled();
		break;
	case 0x1000D:
		m_fsm.Accepted();
		break;
	case 0x10021:
		HandleBackToPageEvent(event);
		break;
	case 0x10022: {
		TelEventInfo forwarded(event.GetEventArg(), -1, -1);
		forwarded.SetEventResult(event.GetEventResult());
		OnNotify(forwarded);
		break;
	}
	case 0x10027:
		m_fsm.NetworkConnectionTimeOut();
		break;
	case 0x1002F:
		HandleApnListEvent(event);
		break;
	case 0x10031:
		HandleCheckSimLockStatusFinishedEvent(event);
		break;
	case 0x10032:
		HandleJobUnlockSimFailedEvent(event);
		break;
	case 0x10033:
		HandleJobUnblockSimFailedEvent(event);
		break;
	case 0x10035:
		HandleJobSetPinProtectionFailedEvent(event);
		break;
	case 0x10036:
		HandleJobChangePinCodeFailedEvent(event);
		break;
	case 0x10037:
		HandleVerifyPinFailedEvent(event);
		break;
	case 0x10038:
		HandleJobUnblockPinFailedEvent(event);
		break;
	case 0x10039:
	case 0x1003A:
	case 0x1003B:
	case 0x1003C:
	case 0x1003D:
	case 0x1003E:
	case 0x10042:
	case 0x10043:
	case 0x10045:
	case 0x10046:
	case 0x10049:
	case 0x10057:
	case 0x10058:
	case 0x1005D:
		if (event.GetEventArg() != 0) {
			m_fsm.ErrorOccurred(event.GetEventArg());
		}
		break;
	case 0x1003F:
		HandlePinStatusCheckedEvent(event);
		break;
	case 0x10040:
		HandleGetPinRemainFinishedEvent(event);
		break;
	case 0x10041:
		HandleIsManualNetSelectionEvent(event);
		break;
	case 0x10044:
		HandleOperatorFoundEvent(event);
		break;
	case 0x10047:
		HandleGeneralStatusEvent(event);
		break;
	case 0x10048:
		m_fsm.CheckSimConditionFinished(event.GetEventArg());
		break;
	case 0x1004A:
		HandleGetNetRegInfoFinishedEvent(event);
		break;
	case 0x1004B:
		if (event.GetEventArg() == 1) {
			m_fsm.NetworkRegistered();
		}
		break;
	case 0x1004C:
		HandleGetSimUnlockRemainFinishedEvent(event);
		break;
	case 0x1004D:
		HandleGetSimUnblockRemainFinishedEvent(event);
		break;
	case 0x1004F:
		HandlePageActivatedEvent(event);
		break;
	case 0x10050:
		HandlePageDeactivatedEvent(event);
		break;
	case 0x10051:
		if (event.GetEventArg() >= 0) {
			m_fsm.CheckEnableApnSettingsFinished(event.GetEventArg() != 0);
		}
		break;
	case 0x10052:
		HandleGetSimLockBlockTypeFinishedEvent(event);
		break;
	case 0x10053:
		HandleGetSavedNetRegInfoFinishedEvent(event);
		break;
	case 0x10054:
		HandleInetDidDisconnectEvent(event);
		break;
	case 0x10059:
		m_fsm.ErrorOccurred(event.GetEventArg());
		break;
	case 0x1005A:
		m_fsm.PsButtonLockSucceeded();
		break;
	case 0x1005C:
		m_fsm.DeleteSmsMessagesSucceeded();
		break;
	case 0x1005E:
		HandleCheckPermitSimCardLockRequestFinishedEvent(event);
		break;
	case 0x1005F:
		HandleUpdateCheckComVersionRequestFinishedEvent(event);
		break;
	default:
		break;
	}
}

} /* namespace settings */
} /* namespace telephony */
