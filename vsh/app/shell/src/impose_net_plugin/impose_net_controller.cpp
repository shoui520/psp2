/*
 * SceImposeNet (vs0:vsh/shell/impose_net_plugin.suprx):
 * Main plugin controller state machine, IME plugin lifecycle, and connect jobs.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <common/encoded_string.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <common/string_util.h>
#include <graphics/surface/surface_pool.h>
#include <job/job.h>
#include <allocator/heap_allocator.h>
#include <plugin.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "impose_net_plugin.h"

using namespace paf;
using namespace paf::common;
using namespace paf::graph;
using namespace paf::job;
using namespace paf::memory;
using namespace paf::ui;

static ImposeNetController *s_controllerInstance = NULL;

namespace {

class WaitPrepareConnectJob : public JobItem {
public:
	WaitPrepareConnectJob(ImposeNetController *controller)
		: JobItem("WaitPrepareConnectJob", NULL), m_controller(controller),
		  m_active(true), m_userdata(NULL)
	{
	}

	virtual ~WaitPrepareConnectJob()
	{
	}

	virtual void Cancel()
	{
		m_active = false;
		JobItem::Cancel();
	}

	virtual int32_t Run()
	{
		while (!IsCanceled()) {
			if (m_controller->m_connectDialogShown && m_controller->m_prepareReady)
				break;
			paf::thread::Sleep(60);
		}
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		if (m_active)
			m_controller->StartConnect(result, m_userdata);
	}

	ImposeNetController *m_controller;
	bool m_active;
	char m_activeAlign[3];
	void *m_userdata;
};

} /* namespace */

ImposeNetController::ImposeNetController()
	: m_ui(NULL), m_apData(NULL), m_network(NULL), m_launcher(NULL),
	  m_doneCb(NULL), m_doneUserdata(NULL), m_execMode(0), m_state(IMPOSE_NET_STATE_NONE),
	  m_resultCode(0), m_imeSurfacePool(NULL), m_imeHeap(NULL), m_memblockAddr(NULL),
	  m_initialScanDone(false), m_closing(false), m_launchingSettings(false),
	  m_connectDialogShown(false), m_prepareReady(false), m_waitingConnect(false),
	  m_imeLoadState(0), m_pendingSettingsLaunch(false)
{
	sce_paf_memset(&m_result, 0, sizeof(m_result));
	m_result.launchedSettings = 0;
	s_controllerInstance = this;
}

ImposeNetController::~ImposeNetController()
{
	s_controllerInstance = NULL;
}

void ImposeNetController::Init(Plugin *plugin)
{
	ImposeNetJobQueueManager::Create();
	ImposeNetJobQueueManager::GetInstance()->InitQueues();
	m_apData = new ImposeNetApData();
	m_execMode = (uint32_t)(int32_t)plugin->GetArg("exec_mode", NULL);
	m_apData->Init((int32_t)m_execMode);
}

void ImposeNetController::Start(Plugin *plugin)
{
	(void)plugin;
}

void ImposeNetController::Stop(Plugin *plugin)
{
	(void)plugin;
}

void ImposeNetController::Exit(Plugin *plugin)
{
	(void)plugin;
	if (m_imeSurfacePool != NULL) {
		delete m_imeSurfacePool;
		m_imeSurfacePool = NULL;
	}
	if (m_imeHeap != NULL) {
		delete m_imeHeap;
		m_imeHeap = NULL;
	}
	if (m_network != NULL) {
		delete m_network;
		m_network = NULL;
	}
	if (m_launcher != NULL) {
		m_launcher->UnregisterAppEvent();
		delete m_launcher;
		m_launcher = NULL;
	}
	if (m_ui != NULL) {
		delete m_ui;
		m_ui = NULL;
	}
	if (m_apData != NULL) {
		delete m_apData;
		m_apData = NULL;
	}
	ImposeNetJobQueueManager::Destroy();
}

int32_t ImposeNetController::CreateSubModules(ImposeNetDoneCallback doneCb, void *userdata)
{
	if (m_network != NULL)
		delete m_network;

	m_network = new ImposeNetNetwork(m_apData);
	if (m_network == NULL)
		return IMPOSE_NET_ERR_NO_MEMORY;

	m_network->RegisterCallbacks();
	m_network->SetScanCallback(OnScanDoneCallback, this);

	if (m_ui != NULL)
		delete m_ui;

	m_ui = new ImposeNetUi(m_apData);
	if (m_ui == NULL)
		return IMPOSE_NET_ERR_NO_MEMORY;

	m_ui->SetActionCallback(OnUiActionCallback, this);

	if (m_launcher != NULL)
		delete m_launcher;

	m_launcher = new ImposeNetAppLauncher();
	if (m_launcher == NULL)
		return IMPOSE_NET_ERR_NO_MEMORY;

	m_launcher->RegisterAppEvent();
	m_doneCb = doneCb;
	m_doneUserdata = userdata;
	return 0;
}

int32_t ImposeNetController::MapSetupOption(int32_t setupIdx)
{
	int32_t autoCfg = m_apData->m_apAutoConfig;

	switch (setupIdx) {
	case 0:
		return IMPOSE_NET_SETTINGS_WPS;
	case 1:
		return (autoCfg == 0) ? IMPOSE_NET_SETTINGS_MANUAL : IMPOSE_NET_SETTINGS_AOSS;
	case 2:
		return (autoCfg == 2) ? IMPOSE_NET_SETTINGS_MANUAL : IMPOSE_NET_SETTINGS_RAKURAKU;
	case 3:
		return IMPOSE_NET_SETTINGS_MANUAL;
	default:
		return -1;
	}
}

void ImposeNetController::FinishOrLaunchSettings(void)
{
	if (m_pendingSettingsLaunch) {
		int32_t setupIdx = m_apData->m_selectedSetupIdx - (int32_t)m_apData->m_display.size();
		int32_t mode = MapSetupOption(setupIdx);

		ImposeNetUtilReleaseInputOwnership();
		int32_t ret = m_launcher->LaunchSettings(mode, OnAppLaunchCallback, this);

		if (ret != 0) {
			if (m_state == IMPOSE_NET_STATE_AP_LIST) {
				m_ui->CloseApList();
				m_state = IMPOSE_NET_STATE_NONE;
			}
			m_resultCode = ret;
			m_pendingSettingsLaunch = false;
			BeginClose();
		} else {
			m_launchingSettings = true;
			m_pendingSettingsLaunch = false;
		}
	} else {
		if (m_apData != NULL)
			m_result.configId = m_apData->m_connectedConfigId;
		if (m_doneCb != NULL)
			m_doneCb(m_result, m_resultCode, m_doneUserdata);
	}
}

void ImposeNetController::CloseCurrentDialogs(void)
{
	if (m_network != NULL)
		m_network->UnregisterAll();
	if (m_apData != NULL)
		m_apData->ClearAll();
	if (m_ui != NULL) {
		switch (m_state) {
		case IMPOSE_NET_STATE_CONFIRM_WIFI:
			m_ui->CloseConfirmWifiDialog();
			break;
		case IMPOSE_NET_STATE_CONFIRM_ADHOC:
			m_ui->CloseConfirmAdhocDialog();
			break;
		case IMPOSE_NET_STATE_AP_LIST:
			m_ui->CloseApList();
			break;
		case IMPOSE_NET_STATE_KEY_INPUT:
			m_ui->CloseKeyInputDialog();
			break;
		case 5:
			m_ui->CloseConnectingDialog();
			break;
		case IMPOSE_NET_STATE_WAIT_ETH:
			m_ui->CloseEthWaitDialog();
			break;
		case IMPOSE_NET_STATE_ERROR:
			m_ui->CloseErrorDialog();
			break;
		default:
			break;
		}
	}
}

void ImposeNetController::BeginClose(void)
{
	ImposeNetUtilReleaseInputOwnership();
	m_closing = true;
	if (m_ui != NULL && m_state == IMPOSE_NET_STATE_CONNECTING)
		m_network->DisconnectInet();

	CloseCurrentDialogs();
	if (m_execMode != 0 || m_pendingSettingsLaunch) {
		FinishOrLaunchSettings();
	} else if (Plugin::Find("ime_plugin") != NULL) {
		MainThreadCallList::Register(OnUnloadImeTick, this);
	} else if (m_imeLoadState == 1) {
		m_imeLoadState = 3;
	} else {
		FinishOrLaunchSettings();
	}
}

void ImposeNetController::CheckWifiState(void)
{
	int32_t mode = m_network->GetMode();

	if (mode == 3) {
		m_ui->ShowConfirmAdhocDialog();
		m_state = IMPOSE_NET_STATE_CONFIRM_ADHOC;
	} else if (mode == 1 || mode == 2) {
		if (m_execMode == 0) {
			if (m_network != NULL) {
				int32_t ret = m_network->StartNextScanStep();

				if (ret != 0) {
					m_resultCode = ret;
					BeginClose();
				}
			}
		} else if (m_execMode == 1) {
			m_state = IMPOSE_NET_STATE_AUTO_EXIT;
		}
	} else {
		m_ui->ShowErrorDialog(IDParam(IMPOSE_NET_MSG_ERR_AUTO_RESOLVE), mode);
		m_state = IMPOSE_NET_STATE_ERROR;
	}
}

int32_t ImposeNetController::PrepareConnectionFlow(void)
{
	if (ImposeNetUtilIsUsingMobileData()) {
		m_resultCode = IMPOSE_NET_ERR_CANCELED;
		return IMPOSE_NET_ERR_CANCELED;
	}

	int32_t wifiEnabled = 0;
	int32_t ret = m_network->GetWifiEnabled(&wifiEnabled);

	if (ret != 0) {
		m_ui->ShowErrorDialog(IDParam(IMPOSE_NET_MSG_ERR_AUTO_RESOLVE), ret);
		m_resultCode = ret;
		m_state = IMPOSE_NET_STATE_ERROR;
	} else if (wifiEnabled != 0) {
		CheckWifiState();
	} else {
		m_ui->ShowConfirmWifiDialog();
		m_state = IMPOSE_NET_STATE_CONFIRM_WIFI;
	}
	return ret;
}

void ImposeNetController::StartFlow(ImposeNetDoneCallback doneCb, void *userdata)
{
	int32_t ret = CreateSubModules(doneCb, userdata);

	if (ret != 0) {
		m_ui->ShowErrorDialog(IDParam(IMPOSE_NET_MSG_ERR_AUTO_RESOLVE), ret);
		m_resultCode = ret;
		m_state = IMPOSE_NET_STATE_ERROR;
		return;
	}

	int32_t flowRet = PrepareConnectionFlow();

	if ((flowRet == 0 && m_state == IMPOSE_NET_STATE_AUTO_EXIT) ||
	    flowRet == IMPOSE_NET_ERR_CANCELED)
		BeginClose();
}

void ImposeNetController::OnImeLoadedInternal(void)
{
	if (m_imeLoadState == 3) {
		MainThreadCallList::Register(OnUnloadImeTick, this);
		return;
	}

	m_imeLoadState = 2;
	m_ui->ShowApList();
	m_state = IMPOSE_NET_STATE_AP_LIST;
	m_ui->RefreshApList();
	if (m_ui->m_apListScene != NULL) {
		m_ui->m_apListScene->SetTimerListener(
			IMPOSE_NET_TIMER_RESCAN, 5000.0f,
			new EventCBListener(OnRescanTimerCallback, this));
	}
}

void ImposeNetController::OnImePluginLoaded(Plugin *plugin)
{
	ImposeNetController *self =
		reinterpret_cast<ImposeNetController *>((int32_t)plugin->GetArg("userdata", NULL));

	self->OnImeLoadedInternal();
}

void ImposeNetController::OnImePluginUnloaded(const char *name)
{
	(void)name;
	if (s_controllerInstance != NULL)
		s_controllerInstance->FinishOrLaunchSettings();
}

void ImposeNetController::OnUnloadImeTick(void *userdata)
{
	if (userdata != NULL)
		Plugin::UnloadAsync("ime_plugin", OnImePluginUnloaded, 1);
	MainThreadCallList::Unregister(OnUnloadImeTick, userdata);
}

void ImposeNetController::StartConnect(int32_t result, void *userdata)
{
	(void)result;
	(void)userdata;
	m_prepareReady = false;
	m_connectDialogShown = false;
	m_network->StartPolling();

	int32_t ret = m_network->ConnectSelected(OnConnectStateCallback, this);

	if (ret != 0) {
		m_ui->CloseConnectingDialog();
		IDParam msgId;

		if (ret == IMPOSE_NET_ERR_WLAN_80411608) {
			msgId.m_idhash = IMPOSE_NET_MSG_ERR_80411602_03;
			ImposeNetApEntry *ap = m_apData->GetSelected();

			if (ap != NULL && ap->security == 2)
				msgId.m_idhash = IMPOSE_NET_MSG_ERR_80411607;
		} else {
			msgId.m_idhash = IMPOSE_NET_MSG_ERR_AUTO_RESOLVE;
		}
		m_ui->ShowErrorDialog(msgId, ret);
		m_state = IMPOSE_NET_STATE_ERROR;
	} else if (m_ui->m_apListScene != NULL) {
		m_ui->m_apListScene->SetTimerListener(
			IMPOSE_NET_TIMER_CONNECT_TIMEOUT, 20000.0f,
			new EventCBListener(OnConnectTimeoutCallback, this));
	}
}

int32_t ImposeNetController::EnqueueWaitPrepareConnect(void)
{
	SharedPtr<JobItem> job(new WaitPrepareConnectJob(this));

	if (job.get() == NULL)
		return IMPOSE_NET_ERR_INTERNAL;

	ImposeNetJobQueueManager *mgr = ImposeNetJobQueueManager::GetInstance();
	JobQueue *queue = mgr->GetQueue(ImposeNetJobQueueManager::QUEUE_WAIT_CONN);

	queue->Enqueue(job);
	return 0;
}

void ImposeNetController::KillRescanTimer(void)
{
	Widget *scene = m_ui->m_apListScene;

	if (scene != NULL &&
	    scene->m_map_t_listener.find(IMPOSE_NET_TIMER_RESCAN) != scene->m_map_t_listener.end())
		scene->KillTimer(IMPOSE_NET_TIMER_RESCAN);
}

int32_t ImposeNetController::StartEthConnect(void)
{
	m_network->m_isConnectingEth = true;
	wstring msg;

	msg.assign(NULL, 0);
	const wchar_t *fmt = ImposeNetUtilGetString(IDParam(IMPOSE_NET_MSG_CONNECTING_FMT));
	const wchar_t *wiredStr = ImposeNetUtilGetString(IDParam(IMPOSE_NET_MSG_WIRED));

	msg = vshFormatMessage(fmt, wiredStr);
	m_ui->ShowConnectingDialog(msg);
	m_state = IMPOSE_NET_STATE_CONNECTING;
	m_waitingConnect = true;
	return EnqueueWaitPrepareConnect();
}

void ImposeNetController::KillConnectTimer(void)
{
	Widget *scene = m_ui->m_apListScene;

	if (scene != NULL &&
	    scene->m_map_t_listener.find(IMPOSE_NET_TIMER_CONNECT_TIMEOUT) !=
		    scene->m_map_t_listener.end())
		scene->KillTimer(IMPOSE_NET_TIMER_CONNECT_TIMEOUT);
}

void ImposeNetController::ReturnToApListOrKeyInput(void)
{
	ImposeNetApEntry *ap = m_apData->GetSelected();

	if (m_resultCode == IMPOSE_NET_ERR_CONFIG_FULL || ap == NULL ||
	    ap->security == 0 || ap->configId != 0) {
		m_connectDialogShown = false;
		m_apData->m_selected = NULL;
		m_ui->ShowApListScene();
		m_state = IMPOSE_NET_STATE_AP_LIST;
		m_network->m_scanPhase = 0;
		m_network->StartPolling();
		if (m_ui->m_apListScene != NULL) {
			m_ui->m_apListScene->SetTimerListener(
				IMPOSE_NET_TIMER_RESCAN, 0.0f,
				new EventCBListener(OnRescanTimerCallback, this));
		}
	} else {
		m_ui->ShowKeyInputDialog();
		m_state = IMPOSE_NET_STATE_KEY_INPUT;
	}
}

void ImposeNetController::HandleUiOk(void)
{
	int32_t ret = 0;

	switch (m_state) {
	case IMPOSE_NET_STATE_CONFIRM_WIFI:
		m_ui->CloseConfirmWifiDialog();
		ret = m_network->SetWifiEnabled(1);
		if (ret == 0) {
			CheckWifiState();
			if (m_state == IMPOSE_NET_STATE_AUTO_EXIT)
				BeginClose();
		}
		break;

	case IMPOSE_NET_STATE_CONFIRM_ADHOC:
		m_ui->CloseConfirmAdhocDialog();
		ret = m_network->DisconnectAdhoc(OnAdhocDoneCallback, this);
		break;

	case IMPOSE_NET_STATE_KEY_INPUT: {
		wstring key;

		key.assign(NULL, 0);
		key = m_apData->m_enteredKey;
		if (key.size() != 0) {
			if (!m_network->IsScanning())
				m_prepareReady = true;

			wstring msg;

			msg.assign(NULL, 0);
			ImposeNetApEntry *ap = m_apData->GetSelected();
			const wchar_t *fmt =
				ImposeNetUtilGetString(IDParam(IMPOSE_NET_MSG_CONNECTING_FMT));
			EncodedString ssidEnc;

			ScePafMisc_C11CB5E4(&ssidEnc, ap->ssid, EncodedString::Encoding_Utf8);
			msg = vshFormatMessage(fmt, ScePafMisc_53948F03(&ssidEnc));
			ScePafMisc_B45A7521(&ssidEnc);

			m_ui->ShowConnectingDialog(msg);
			m_state = IMPOSE_NET_STATE_CONNECTING;
			m_waitingConnect = true;
			m_network->m_isConnectingWifi = true;
			EnqueueWaitPrepareConnect();
		} else {
			m_state = IMPOSE_NET_STATE_KEY_INPUT;
		}
		return;
	}

	case IMPOSE_NET_STATE_ERROR:
		m_waitingConnect = false;
		m_prepareReady = false;
		ReturnToApListOrKeyInput();
		return;

	default:
		return;
	}

	if (ret != 0) {
		if (ret == IMPOSE_NET_ERR_INVALID_SSID) {
			m_ui->ShowErrorDialog(IDParam(IMPOSE_NET_MSG_INVALID_SSID), 0);
		} else {
			m_ui->ShowErrorDialog(IDParam(IMPOSE_NET_MSG_ERR_AUTO_RESOLVE), ret);
		}
		m_resultCode = ret;
		m_state = IMPOSE_NET_STATE_ERROR;
	}
}

void ImposeNetController::HandleUiAction(int32_t action)
{
	if (m_closing)
		return;

	switch (action) {
	case IMPOSE_NET_ACTION_OK:
		HandleUiOk();
		break;

	case IMPOSE_NET_ACTION_CANCEL:
		switch (m_state) {
		case IMPOSE_NET_STATE_KEY_INPUT:
			m_apData->m_selected = NULL;
			m_ui->ShowApListScene();
			m_state = IMPOSE_NET_STATE_AP_LIST;
			m_network->m_scanPhase = 0;
			m_network->StartPolling();
			if (m_ui->m_apListScene != NULL) {
				m_ui->m_apListScene->SetTimerListener(
					IMPOSE_NET_TIMER_RESCAN, 0.0f,
					new EventCBListener(OnRescanTimerCallback, this));
			}
			break;

		case IMPOSE_NET_STATE_CONNECTING:
			m_network->DisconnectInet();
			break;

		case IMPOSE_NET_STATE_WAIT_ETH:
			m_network->StopEthLinkWatch();
			m_ui->CloseEthWaitDialog();
			m_ui->ShowApListScene();
			m_state = IMPOSE_NET_STATE_AP_LIST;
			m_network->m_scanPhase = 0;
			m_network->StartPolling();
			if (m_ui->m_apListScene != NULL) {
				m_ui->m_apListScene->SetTimerListener(
					IMPOSE_NET_TIMER_RESCAN, 0.0f,
					new EventCBListener(OnRescanTimerCallback, this));
			}
			break;

		default:
			m_resultCode = IMPOSE_NET_ERR_CANCELED;
			BeginClose();
			break;
		}
		break;

	case IMPOSE_NET_ACTION_LIST_CLOSE:
		if (m_state == IMPOSE_NET_STATE_AP_LIST) {
			m_ui->CloseApList();
			m_state = IMPOSE_NET_STATE_NONE;
		}
		if (!m_pendingSettingsLaunch && !m_launchingSettings) {
			KillRescanTimer();
			KillConnectTimer();
			m_network->m_scanPhase = 4;
			m_network->StopPolling();
			m_network->UnregisterAll();
			if (m_network != NULL) {
				delete m_network;
				m_network = NULL;
			}
			m_resultCode = IMPOSE_NET_ERR_CANCELED;
			BeginClose();
		}
		break;

	case IMPOSE_NET_ACTION_CONNECT_SHOWN:
		if (m_waitingConnect)
			m_connectDialogShown = true;
		break;

	case IMPOSE_NET_ACTION_SELECT_AP: {
		if (m_pendingSettingsLaunch || m_launchingSettings)
			break;

		m_network->m_scanPhase = 4;
		m_network->StopPolling();

		ImposeNetApEntry *ap = m_apData->GetSelected();

		if (ap == NULL)
			break;

		bool needKeyInput = false;

		KillRescanTimer();
		if (m_apData->IsSelectedRegistered() != 0) {
			EncodedString keyEnc;

			ScePafMisc_C11CB5E4(&keyEnc, ap->securityKey, EncodedString::Encoding_Utf8);
			m_apData->m_enteredKey = wstring(ScePafMisc_53948F03(&keyEnc));
			ScePafMisc_B45A7521(&keyEnc);
		} else {
			m_apData->m_enteredKey = wstring(L"");
			if (m_apData->m_registered.size() >= NETCTL_MAX_CONFIGS) {
				CommonGuiMessageDialogParam param;

				param.priority = 35;
				param.defaultButton = 0;
				param.title.format = wstring(ImposeNetUtilGetString(
					IDParam(IMPOSE_NET_MSG_CONFIG_FULL_FMT)));
				param.title.args.push_back(wstring(L"30"));
				m_ui->ShowErrorParamDialog(param);
				m_resultCode = IMPOSE_NET_ERR_CONFIG_FULL;
				m_state = IMPOSE_NET_STATE_ERROR;
				break;
			}
			if (ap->confType == 0) {
				if (ap->security == 1 || ap->security == 2)
					needKeyInput = true;
			} else if (ap->confType == 1 && m_apData->IsRegionJapan()) {
				EncodedString keyEnc;

				ScePafMisc_C11CB5E4(&keyEnc, IMPOSE_NET_PS_SPOT_WPA_KEY,
						    EncodedString::Encoding_Utf8);
				m_apData->m_enteredKey = wstring(ScePafMisc_53948F03(&keyEnc));
				ScePafMisc_B45A7521(&keyEnc);
			}
		}

		if (needKeyInput) {
			m_ui->HideApListScene();
			m_ui->ShowKeyInputDialog();
			m_state = IMPOSE_NET_STATE_KEY_INPUT;
		} else {
			m_ui->HideApListScene();
			wstring ssidWide;
			string ssidUtf8(ap->ssid);

			ssidWide.assign(NULL, 0);
			Utf8ToUtf16(ssidUtf8, &ssidWide, 0);
			wstring checkCopy = ssidWide;

			if (!ImposeNetUtilValidateString(checkCopy, 5)) {
				m_ui->ShowErrorDialog(IDParam(IMPOSE_NET_MSG_INVALID_SSID), 0);
				m_state = IMPOSE_NET_STATE_ERROR;
				break;
			}

			wstring msg;

			msg.assign(NULL, 0);
			if (ap->confType == 1 && m_apData->IsRegionJapan()) {
				const wchar_t *fmt = ImposeNetUtilGetString(
					IDParam(IMPOSE_NET_MSG_CONNECTING_FMT));
				const wchar_t *spot = ImposeNetUtilGetString(
					IDParam(IMPOSE_NET_MSG_PLAYSTATION_SPOT));

				msg = vshFormatMessage(fmt, spot);
			} else {
				const wchar_t *fmt = ImposeNetUtilGetString(
					IDParam(IMPOSE_NET_MSG_CONNECTING_FMT));
				EncodedString ssidEnc;

				ScePafMisc_C11CB5E4(&ssidEnc, ap->ssid,
						    EncodedString::Encoding_Utf8);
				msg = vshFormatMessage(fmt, ScePafMisc_53948F03(&ssidEnc));
				ScePafMisc_B45A7521(&ssidEnc);
			}
			m_ui->ShowConnectingDialog(msg);
			m_state = IMPOSE_NET_STATE_CONNECTING;
			m_waitingConnect = true;
			m_network->m_isConnectingWifi = true;
			EnqueueWaitPrepareConnect();
		}

		if (!m_network->IsScanning())
			m_prepareReady = true;
		break;
	}

	case IMPOSE_NET_ACTION_SELECT_WIRED: {
		m_network->m_scanPhase = 4;
		m_network->StopPolling();
		m_prepareReady = true;
		KillRescanTimer();
		m_ui->HideApListScene();

		bool linked = false;
		int32_t ret = m_network->CheckEthLink(&linked);

		if (ret == 0) {
			if (linked) {
				StartEthConnect();
			} else {
				m_ui->ShowEthWaitDialog();
				ret = m_network->StartEthLinkWatch(OnEthLinkReadyCallback, this);
				m_state = IMPOSE_NET_STATE_WAIT_ETH;
			}
		}
		if (ret < 0) {
			m_ui->ShowErrorDialog(IDParam(IMPOSE_NET_MSG_ERR_AUTO_RESOLVE), ret);
			m_resultCode = ret;
			m_state = IMPOSE_NET_STATE_ERROR;
		}
		break;
	}

	case IMPOSE_NET_ACTION_SELECT_SETUP:
		if (!m_pendingSettingsLaunch && !m_launchingSettings) {
			KillRescanTimer();
			m_network->m_scanPhase = 4;
			m_network->UnregisterAll();
			if (m_network != NULL) {
				delete m_network;
				m_network = NULL;
			}
			if (m_apData->m_selectedSetupIdx - (int32_t)m_apData->m_display.size() >=
			    0) {
				m_resultCode = 0;
				m_pendingSettingsLaunch = true;
				if (Plugin::Find("ime_plugin") != NULL)
					MainThreadCallList::Register(OnUnloadImeTick, this);
				else if (m_imeLoadState == 1)
					m_imeLoadState = 3;
				else
					FinishOrLaunchSettings();
			}
		}
		break;

	default:
		break;
	}
}

void ImposeNetController::OnUiActionCallback(int32_t action, void *userdata)
{
	ImposeNetController *self = static_cast<ImposeNetController *>(userdata);

	if (self != NULL)
		self->HandleUiAction(action);
}

void ImposeNetController::HandleAppLaunchResult(int32_t status)
{
	if (status == 1) {
		if (m_state == IMPOSE_NET_STATE_AP_LIST) {
			m_ui->CloseApList();
			m_state = IMPOSE_NET_STATE_NONE;
		}
		if (m_network != NULL) {
			m_network->UnregisterAll();
			delete m_network;
			m_network = NULL;
		}
		return;
	}

	if (status == 3) {
		if (m_launcher != NULL) {
			m_result.launchedAppPid = m_launcher->m_settingsPid;
			m_result.launchedSettings = 1;
		}
		if (m_network != NULL) {
			m_network->UnregisterAll();
			delete m_network;
			m_network = NULL;
		}
		m_resultCode = 0;
		BeginClose();
	} else if (status == 2) {
		if (m_launcher != NULL) {
			m_result.launchedAppPid = m_launcher->m_settingsPid;
			m_result.launchedSettings = 1;
		}
		m_resultCode = 0;
		BeginClose();
	} else {
		m_resultCode = status;
		BeginClose();
	}
}

void ImposeNetController::OnAppLaunchCallback(int32_t status, void *userdata)
{
	ImposeNetController *self = static_cast<ImposeNetController *>(userdata);

	if (self != NULL)
		self->HandleAppLaunchResult(status);
}

void ImposeNetController::HandleAdhocDisconnected(void)
{
	if (m_execMode == 0) {
		if (m_network != NULL) {
			int32_t ret = m_network->StartNextScanStep();

			if (ret != 0) {
				m_resultCode = ret;
				BeginClose();
			}
		}
	} else if (m_execMode == 1) {
		BeginClose();
	}
}

void ImposeNetController::OnAdhocDoneCallback(void *userdata)
{
	ImposeNetController *self = static_cast<ImposeNetController *>(userdata);

	if (self != NULL)
		self->HandleAdhocDisconnected();
}

void ImposeNetController::LoadImePlugin(void)
{
	if (m_memblockAddr == NULL)
		return;

	HeapAllocator::Option poolOpt;

	poolOpt.entry_max = 0;
	poolOpt.warning_size = 0;
	poolOpt.disable_dbgprint = false;
	poolOpt.disable_assert_on_alloc_failure = true;
	poolOpt.memblk_type = memory::AllocationBlockType_User;
	poolOpt.alignment = 0;
	SurfacePool *pool = new SurfacePool(m_memblockAddr, 0x12C000, "impose_net_plugin",
					    &poolOpt, (SurfacePool::MemoryType)0);
	HeapAllocator *heap = new HeapAllocator(
		static_cast<char *>(m_memblockAddr) + 0x12C000, 0xD4000, "SceImePrivateHeap",
		NULL);

	Plugin::InitParam param;

	param.name = "ime_plugin";
	param.resource_file = "vs0:vsh/shell/ime_plugin.rco";
	param.caller_name = "__main__";
	param.module_file = "vs0:vsh/shell/ime_plugin.suprx";
	param.surface_pool = pool;
	param.module_interface_version = 1;
	param.module_option = 1;
	param.option = 16;
	param.arguments["small_memory"] = Plugin::Argument(1);
	param.arguments["userdata"] = Plugin::Argument(reinterpret_cast<int32_t>(this));
	param.decode_heap_size = 0;
	param.decode_heap = heap;

	m_imeSurfacePool = pool;
	m_imeHeap = heap;
	Plugin::LoadAsync(param, OnImePluginLoaded, 1);
	m_imeLoadState = 1;
}

void ImposeNetController::HandleScanComplete(int32_t errorCode)
{
	if (m_closing || m_pendingSettingsLaunch || m_launchingSettings)
		return;

	if (!m_initialScanDone) {
		if (m_apData->m_scanned.size() != 0) {
			m_initialScanDone = true;
			LoadImePlugin();
		} else {
			m_resultCode = (errorCode != 0) ? errorCode : IMPOSE_NET_ERR_SCAN_FAILED;
			BeginClose();
		}
		return;
	}

	if (m_network->m_scanPhase == 4) {
		if (m_waitingConnect)
			m_prepareReady = true;
	} else if (m_network->m_scanPhase != 5) {
		m_ui->RefreshApList();
		if (m_ui->m_apListScene != NULL) {
			m_ui->m_apListScene->SetTimerListener(
				IMPOSE_NET_TIMER_RESCAN, 5000.0f,
				new EventCBListener(OnRescanTimerCallback, this));
		}
	}
}

void ImposeNetController::OnScanDoneCallback(int32_t errorCode, void *userdata)
{
	ImposeNetController *self = static_cast<ImposeNetController *>(userdata);

	if (self != NULL)
		self->HandleScanComplete(errorCode);
}

void ImposeNetController::HandleConnectState(int32_t prevState, int32_t newState,
					     int32_t eventCode, int32_t errorCode)
{
	(void)prevState;
	IDParam errId;

	if (errorCode != 0) {
		bool wasCanceled = m_ui->m_connectingCanceled;

		m_network->ClearConnectCallback();
		KillConnectTimer();
		m_network->m_isConnectingWifi = false;
		m_network->StopPolling();
		m_ui->CloseConnectingDialog();
		if (wasCanceled) {
			ReturnToApListOrKeyInput();
			return;
		}

		m_resultCode = errorCode;
		IDParam msgId;

		if (errorCode == IMPOSE_NET_ERR_WLAN_80411608) {
			msgId.m_idhash = IMPOSE_NET_MSG_ERR_80411602_03;
			ImposeNetApEntry *ap = m_apData->GetSelected();

			if (ap != NULL && ap->security == 2)
				msgId.m_idhash = IMPOSE_NET_MSG_ERR_80411607;
		} else {
			msgId.m_idhash = IMPOSE_NET_MSG_ERR_AUTO_RESOLVE;
		}
		m_ui->ShowErrorDialog(msgId, errorCode);
		m_state = IMPOSE_NET_STATE_ERROR;
		return;
	}

	if (newState == 4 && eventCode == 6) {
		m_network->ClearConnectCallback();
		KillConnectTimer();
		m_network->m_isConnectingWifi = false;
		m_network->StopPolling();
		m_ui->CloseConnectingDialog();

		if (!m_network->m_isConnectingEth && m_apData->IsSelectedRegistered() == 0) {
			int32_t saveRet = m_apData->SaveSelectedToRegistry();

			if (saveRet != 0) {
				if (saveRet == IMPOSE_NET_ERR_INVALID_SSID) {
					m_ui->ShowErrorDialog(IDParam(IMPOSE_NET_MSG_INVALID_SSID),
							      0);
				} else {
					m_ui->ShowErrorDialog(
						IDParam(IMPOSE_NET_MSG_ERR_AUTO_RESOLVE), saveRet);
				}
				m_state = IMPOSE_NET_STATE_ERROR;
			} else {
				m_state = IMPOSE_NET_STATE_AP_LIST;
				m_ui->CloseApList();
				m_resultCode = 0;
				BeginClose();
			}
			return;
		}

		m_state = IMPOSE_NET_STATE_AP_LIST;
		m_resultCode = 0;
		BeginClose();
		return;
	}

	if (newState == 0) {
		bool wasCanceled = m_ui->m_connectingCanceled;

		m_network->ClearConnectCallback();
		m_ui->CloseConnectingDialog();
		m_network->m_isConnectingWifi = false;
		m_network->StopPolling();
		if (wasCanceled) {
			ReturnToApListOrKeyInput();
			return;
		}

		errId.m_idhash = IMPOSE_NET_MSG_ERR_AUTO_RESOLVE;
		int32_t errCode = IMPOSE_NET_ERR_CONNECT_FAILED;
		Widget *scene = m_ui->m_apListScene;

		if (scene != NULL) {
			if (scene->m_map_t_listener.find(IMPOSE_NET_TIMER_CONNECT_TIMEOUT) ==
			    scene->m_map_t_listener.end()) {
				errId.m_idhash = IMPOSE_NET_MSG_ERR_TIMEOUT;
				errCode = IMPOSE_NET_ERR_CONNECT_TIMEOUT;
			} else {
				KillConnectTimer();
			}
		}
		m_resultCode = errCode;
		m_ui->ShowErrorDialog(errId, errCode);
		m_state = IMPOSE_NET_STATE_ERROR;
	}
}

void ImposeNetController::OnConnectStateCallback(int32_t prevState, int32_t newState,
						 int32_t eventCode, int32_t errorCode,
						 int32_t reserved, void *userdata)
{
	(void)reserved;
	ImposeNetController *self = static_cast<ImposeNetController *>(userdata);

	if (self != NULL)
		self->HandleConnectState(prevState, newState, eventCode, errorCode);
}

void ImposeNetController::HandleRescanTimer(void)
{
	if (m_network != NULL && m_network->m_scanPhase != 4 && m_network->m_scanPhase != 5) {
		int32_t ret = m_network->StartNextScanStep();

		if (ret != 0) {
			m_ui->ShowErrorDialog(IDParam(IMPOSE_NET_MSG_ERR_AUTO_RESOLVE), ret);
			m_resultCode = ret;
			m_state = IMPOSE_NET_STATE_ERROR;
		}
	}
}

void ImposeNetController::OnRescanTimerCallback(int32_t type, Handler *self,
						Event *ev, void *userdata)
{
	(void)type;
	(void)self;
	(void)ev;
	ImposeNetController *ctrl = static_cast<ImposeNetController *>(userdata);

	if (ctrl != NULL)
		ctrl->HandleRescanTimer();
}

void ImposeNetController::OnConnectTimeoutCallback(int32_t type, Handler *self,
						   Event *ev, void *userdata)
{
	(void)type;
	(void)self;
	(void)ev;
	ImposeNetController *ctrl = static_cast<ImposeNetController *>(userdata);

	if (ctrl != NULL && ctrl->m_network != NULL)
		ctrl->m_network->DisconnectInet();
}

void ImposeNetController::OnEthLinkReadyCallback(int32_t errorCode, void *userdata)
{
	(void)errorCode;
	ImposeNetController *ctrl = static_cast<ImposeNetController *>(userdata);

	if (ctrl != NULL) {
		ctrl->m_ui->CloseEthWaitDialog();
		ctrl->StartEthConnect();
	}
}
