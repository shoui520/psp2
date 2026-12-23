/*
 * system_update_wizard_senario.cpp: SystemUpdateWizardScenario state machine
 * Covers 0x810c9bd0..0x810cd990 (CEX) & TOOL delta (0x810d5854).
 */
#include "system_update_wizard_senario.h"
#include "system_update_plugin_controller.h"
#include "system_update_plugin_viewctrl.h"
#include "system_update_extra_jobs.h"
#include "page/system_update_check_segment_view.h"
#include "page/system_update_debug_detected_view.h"
#include "page/system_update_debug_detecting_view.h"
#include "page/system_update_detected_view.h"
#include "page/system_update_detecting_pup_view.h"
#include "page/system_update_eula_view.h"
#include "page/system_update_newfeatrue_view.h"
#include "page/system_update_start_update_view.h"
#include "page/system_update_updating_view.h"
#include <std/string.h>
#include <framework.h>
#include <widget/w_button.h>
#include <ui_manager.h>
#include <system_update/system_update_registry.h>
#include <vsh/app/shell/sysupchk.h>

#define RCO_ID_TEMPLATE_TOOLBAR			0xF1B9232Du
#define RCO_ID_PLANE_TOOLBAR			0x772A9311u
#define RCO_ID_BTN_TOOLBAR_ENTER		0xD4A660F6u
#define RCO_ID_BTN_TOOLBAR_NEXT			0x836D5F98u
#define RCO_ID_BTN_TOOLBAR_CANCEL		0x227AC2B0u
#define RCO_ID_BTN_TOOLBAR_BACK			0xCCFA8CBAu
#define RCO_ID_BTN_EULA_NEXT			0x02B5CB45u
#define RCO_ID_BTN_EULA_BACK			0x6A924E8Du

#define RCO_ID_PAGE_CHECKING_PUP		0x43BF9D88u
#define RCO_ID_PAGE_DETECTED			0xD1EB3E67u
#define RCO_ID_PAGE_CHECKING_SEGMENT		0xEED3A907u
#define RCO_ID_PAGE_EULA			0xC3C7A681u
#define RCO_ID_PAGE_FUNCTIONLIST		0x0FBF147Cu
#define RCO_ID_PAGE_START_UPDATE		0x06E921FAu
#define RCO_ID_PAGE_UPDATING			0x2F3A480Du
#define RCO_ID_PAGE_DEBUG_CHECKING_PUP		0x7ED44596u
#define RCO_ID_PAGE_DEBUG_DETECTING		0xE040FEA5u

#define RCO_ID_MSG_CANCEL_UPDATE_CONF		0x2E27EFADu
#define RCO_ID_MSG_CANCEL_UPDATE_NEXT_TIME	0xCBDE9351u
#define RCO_ID_MSG_EULA_DECLINE_CONF		0x1B35862Au

#define SYSTEM_UPDATE_ERROR_COM_NO_UPDATE	((int)0x801825F7)
#define SYSTEM_UPDATE_ERROR_NOT_READY		((int)0x801825F8)
#define SYSTEM_UPDATE_ERROR_NOT_INITED		((int)0x801825F9)
#define SYSTEM_UPDATE_ERROR_NO_MEMORY_SCEN	((int)0x801825FE)
#define SYSTEM_UPDATE_ERROR_DEBUG_MTP_UNSUP	((int)0x801824A2)

using namespace paf;
using namespace paf::ui;
using namespace paf::job;
using namespace paf::common;

SystemUpdateWizardScenario::SystemUpdateWizardScenario()
	: m_wizard(NULL),
	  m_checkJobEnqueued(false),
	  m_downloadJobEnqueued(false),
	  m_plugin(NULL),
	  m_toolbar(NULL),
	  m_inited(false),
	  m_jobSlots(),
	  m_ready(false),
	  m_pageDetectingPup(NULL),
	  m_pageDetected(NULL),
	  m_pageCheckSegment(NULL),
	  m_pageEula(NULL),
	  m_pageNewFeature(NULL),
	  m_pageStartUpdate(NULL),
	  m_pageUpdating(NULL),
	  m_pageDebugDetecting(NULL),
	  m_pageDebugDetected(NULL),
	  m_toolbarEnabled(false),
	  m_nextPageId(),
	  m_shuttingDown(false),
	  m_downloadDoneOnCheckSegment(false),
	  m_launchMode(0),
	  m_localMediaMode(0),
	  m_comMode(0),
	  m_comStartPageEntered(false)
{
}

SystemUpdateWizardScenario::~SystemUpdateWizardScenario()
{
}

WizardPage *SystemUpdateWizardScenario::GetCurrentPage() const
{
	if (m_wizard == NULL)
		return NULL;
	return m_wizard->GetCurrentPage();
}

void SystemUpdateWizardScenario::OnSysupchkCallback(int flags, void *userData)
{
	Plugin::UnloadAsync("sysupchk_plugin", NULL, 0);
	if ((flags & 0xF0) == 0x20) {
		SystemUpdateController::Instance()->RequestCancel();
		static_cast<SystemUpdateWizardScenario *>(userData)->DisableToolbarAll();
	}
}

void SystemUpdateWizardScenario::ParseLaunchArg(Plugin *plugin)
{
	int mode = 0;
	string arg = plugin->GetArg("id", NULL);

	if (arg == "update_settings") {
		mode = 0;
	} else if (arg == "updater") {
		mode = 1;
	} else if (arg == "updater::via_downloader") {
		mode = 2;
	} else if (arg == "updater::via_game") {
		m_localMediaMode = 0;
		mode = 3;
	} else if (arg == "updater::via_mc") {
		m_localMediaMode = 1;
		mode = 3;
	} else if (arg == "updater::com") {
		mode = 1;
		m_localMediaMode = 0;
		m_comMode = 1;
	}
	m_launchMode = mode;
}

int SystemUpdateWizardScenario::Init(Plugin *plugin)
{
	if (plugin == NULL)
		return (int)SYSTEM_UPDATE_ERROR;
	if (m_inited)
		return 0;

	m_plugin = plugin;
	m_inited = true;
	m_jobSlots.Grow(6);
	m_jobSlots.SetRemovedFunction(OnJobRemovedStatic, this);

	int err = SYSTEM_UPDATE_ERROR_NO_MEMORY_SCEN;
	if (m_jobSlots.Size() == 6) {
		m_wizard = PageWizard::GetInstance();
		if (m_wizard != NULL) {
			m_toolbar = new PageToolbar(plugin, IDParam(RCO_ID_TEMPLATE_TOOLBAR),
						    IDParam(RCO_ID_PLANE_TOOLBAR));
			if (m_toolbar != NULL) {
				m_toolbarEnabled = true;
				Plugin::PageOpenParam openParam;
				openParam.overwrite_draw_priority = m_plugin->m_draw_priority;

				m_pageDetectingPup = new SystemUpdateDetectingPupView(
					m_plugin, IDParam(RCO_ID_PAGE_CHECKING_PUP), openParam);
				m_pageDetected = new SystemUpdateDetectedView(
					m_plugin, IDParam(RCO_ID_PAGE_DETECTED), openParam);
				m_pageCheckSegment = new SystemUpdateCheckSegmentView(
					m_plugin, IDParam(RCO_ID_PAGE_CHECKING_SEGMENT), openParam);
				m_pageEula = new SystemUpdateEulaView(
					m_plugin, IDParam(RCO_ID_PAGE_EULA), openParam);
				m_pageNewFeature = new SystemUpdateNewFeatrueView(
					m_plugin, IDParam(RCO_ID_PAGE_FUNCTIONLIST), openParam);
				m_pageStartUpdate = new SystemUpdateStartUpdateView(
					m_plugin, IDParam(RCO_ID_PAGE_START_UPDATE), openParam);
				m_pageUpdating = new SystemUpdateUpdatingView(
					m_plugin, IDParam(RCO_ID_PAGE_UPDATING), openParam);
				m_pageDebugDetecting = new SystemUpdateDebugDetectingView(
					m_plugin, IDParam(RCO_ID_PAGE_DEBUG_CHECKING_PUP), openParam);
				m_pageDebugDetected = new SystemUpdateDebugDetectedView(
					m_plugin, IDParam(RCO_ID_PAGE_DEBUG_DETECTING), openParam);

				if (m_pageDetectingPup != NULL && m_pageDetected != NULL &&
				    m_pageCheckSegment != NULL && m_pageEula != NULL &&
				    m_pageNewFeature != NULL && m_pageStartUpdate != NULL &&
				    m_pageUpdating != NULL && m_pageDebugDetecting != NULL &&
				    m_pageDebugDetected != NULL) {
					m_wizard->RegisterPage(m_pageDetectingPup);
					m_wizard->RegisterPage(m_pageDetected);
					m_wizard->RegisterPage(m_pageCheckSegment);
					m_wizard->RegisterPage(m_pageEula);
					m_wizard->RegisterPage(m_pageNewFeature);
					m_wizard->RegisterPage(m_pageStartUpdate);
					m_wizard->RegisterPage(m_pageUpdating);
					m_wizard->RegisterPage(m_pageDebugDetecting);
					m_wizard->RegisterPage(m_pageDebugDetected);

					m_pageDetectingPup->AddObserver(this);
					m_pageDetected->AddObserver(this);
					m_pageCheckSegment->AddObserver(this);
					m_pageEula->AddObserver(this);
					m_pageNewFeature->AddObserver(this);
					m_pageStartUpdate->AddObserver(this);
					m_pageUpdating->AddObserver(this);
					m_pageDebugDetecting->AddObserver(this);
					m_pageDebugDetected->AddObserver(this);
					m_toolbar->AddObserver(this);

					m_comMode = 0;
					m_comStartPageEntered = false;
					ParseLaunchArg(plugin);

					if (SystemUpdateController::Create()) {
						SystemUpdateResult res =
							SystemUpdateController::Instance()->Init(plugin, this);
						err = res.error;
						if (err == 0) {
							m_shuttingDown = false;
							m_ready = true;
							m_downloadDoneOnCheckSegment = false;
							return 0;
						}
					}
				}
			}
		}
	}

	if (SystemUpdateController::Instance() != NULL) {
		SystemUpdateController::Instance()->CancelAll();
		if (SystemUpdateController::Instance() != NULL)
			SystemUpdateController::Instance()->Term();
	}

	delete m_pageDetectingPup; m_pageDetectingPup = NULL;
	delete m_pageDetected; m_pageDetected = NULL;
	delete m_pageCheckSegment; m_pageCheckSegment = NULL;
	delete m_pageEula; m_pageEula = NULL;
	delete m_pageNewFeature; m_pageNewFeature = NULL;
	delete m_pageStartUpdate; m_pageStartUpdate = NULL;
	delete m_pageUpdating; m_pageUpdating = NULL;
	delete m_pageDebugDetecting; m_pageDebugDetecting = NULL;
	delete m_pageDebugDetected; m_pageDebugDetected = NULL;
	delete m_toolbar; m_toolbar = NULL;
	if (m_wizard != NULL)
		PageWizard::DestroyInstance();

	if (err == 0)
		err = (int)SYSTEM_UPDATE_ERROR;
	return err;
}

int SystemUpdateWizardScenario::Term()
{
	if (!m_inited || !m_ready)
		return 0;

	if (m_toolbar != NULL)
		m_toolbar->RemoveObserver(this);
	if (m_pageDetectingPup != NULL) m_pageDetectingPup->RemoveObserver(this);
	if (m_pageDetected != NULL) m_pageDetected->RemoveObserver(this);
	if (m_pageCheckSegment != NULL) m_pageCheckSegment->RemoveObserver(this);
	if (m_pageEula != NULL) m_pageEula->RemoveObserver(this);
	if (m_pageNewFeature != NULL) m_pageNewFeature->RemoveObserver(this);
	if (m_pageStartUpdate != NULL) m_pageStartUpdate->RemoveObserver(this);
	if (m_pageUpdating != NULL) m_pageUpdating->RemoveObserver(this);
	if (m_pageDebugDetecting != NULL) m_pageDebugDetecting->RemoveObserver(this);
	if (m_pageDebugDetected != NULL) m_pageDebugDetected->RemoveObserver(this);

	if (m_wizard != NULL)
		m_wizard->ClearPages();

	delete m_pageDetectingPup; m_pageDetectingPup = NULL;
	delete m_pageDetected; m_pageDetected = NULL;
	delete m_pageCheckSegment; m_pageCheckSegment = NULL;
	delete m_pageEula; m_pageEula = NULL;
	delete m_pageNewFeature; m_pageNewFeature = NULL;
	delete m_pageStartUpdate; m_pageStartUpdate = NULL;
	delete m_pageUpdating; m_pageUpdating = NULL;
	delete m_pageDebugDetecting; m_pageDebugDetecting = NULL;
	delete m_pageDebugDetected; m_pageDebugDetected = NULL;
	delete m_toolbar; m_toolbar = NULL;

	if (m_wizard != NULL)
		PageWizard::DestroyInstance();
	if (SystemUpdateController::Instance() != NULL) {
		SystemUpdateController::Instance()->Term();
		SystemUpdateController::Destroy();
	}
	m_wizard = NULL;
	m_plugin = NULL;
	m_inited = false;
	return 0;
}

int SystemUpdateWizardScenario::Start()
{
	if (!m_inited)
		return SYSTEM_UPDATE_ERROR_NOT_INITED;
	if (!m_ready)
		return SYSTEM_UPDATE_ERROR_NOT_READY;

	PageWizard::InitParam initParam;
	initParam.backgroundPriority = m_plugin->m_draw_priority;
	initParam.foregroundPriority = m_plugin->m_draw_priority - 10;
	m_wizard->Initialize(m_plugin, initParam);

	m_toolbar->Create(m_wizard->GetForegroundScene());
	m_toolbar->AddButton(IDParam(RCO_ID_BTN_TOOLBAR_ENTER));
	m_toolbar->AddButton(IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
	m_toolbar->AddButton(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL));
	m_toolbar->AddButton(IDParam(RCO_ID_BTN_TOOLBAR_BACK));
	m_toolbar->SetButtonKey(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL), 0x20);
	m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
	m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_BACK));
	m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL));
	m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_ENTER));
	return 0;
}

int SystemUpdateWizardScenario::Stop()
{
	if (m_shuttingDown)
		return 0;
	m_shuttingDown = true;
	if (!m_inited)
		return SYSTEM_UPDATE_ERROR_NOT_INITED;
	if (m_ready) {
		SystemUpdateController::Instance()->CancelAll();
		if (m_wizard != NULL)
			m_wizard->Finalize();
	}
	return 0;
}

void SystemUpdateWizardScenario::BeginUpdateFlow()
{
	bool debugUpdate = false;
	SystemUpdateResult regRes = systemUpdateGetDebugRegFlag(0, &debugUpdate);
	int err = 0;
	int detail = regRes.detail;
	bool isDebugFlow = false;

	if (regRes.error == 0 && debugUpdate && m_launchMode == 0) {
		int src = SystemUpdateController::Instance()->GetUpdateSource();
		if (src == 0) {
			SystemUpdateController::Instance()->SetUpdateSource(8);
			isDebugFlow = true;
		} else if (src == 3) {
			SystemUpdateController::Instance()->SetUpdateSource(7);
			isDebugFlow = true;
		} else if (src == 1) {
			SystemUpdateController::Instance()->SetUpdateSource(9);
			isDebugFlow = true;
		} else if (src == 2) {
			SystemUpdateController::Instance()->SetUpdateSource(10);
			isDebugFlow = true;
		} else if (src == 4) {
			err = SYSTEM_UPDATE_ERROR_DEBUG_MTP_UNSUP;
			m_pageUpdating->StopProgressTimer();
			SystemUpdateViewCtrl::Instance()->ShowError(err, detail);
			return;
		}
	}

	SystemUpdateResult res = SystemUpdateController::Instance()->CreateJobs((int)(uintptr_t)&m_jobSlots);
	err = res.error;
	detail = res.detail;
	if (err == 0) {
		int slotKind;
		if (isDebugFlow) {
			m_nextPageId = IDParam(RCO_ID_PAGE_DEBUG_CHECKING_PUP);
			slotKind = 5;
			m_pageDebugDetecting->SetDeferredJob(&m_jobSlots, 5,
				SystemUpdateController::Instance()->GetCheckJob(), NULL);
		} else {
			m_nextPageId = IDParam(RCO_ID_PAGE_CHECKING_PUP);
			slotKind = 1;
			m_pageDetectingPup->SetDeferredJob(&m_jobSlots, 1,
				SystemUpdateController::Instance()->GetCheckJob(),
				SystemUpdateController::Instance()->GetLocalQueue());
		}
		m_checkJobEnqueued = true;
		res = SystemUpdateController::Instance()->PreparePage(m_nextPageId);
		err = res.error;
		detail = res.detail;
		if (err == 0) {
			SystemUpdateController::Instance()->SetJobState(slotKind, 1);
			m_wizard->PushPage(m_nextPageId, 2);
			m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL));
			m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
			m_toolbar->Show();
		}
	}

	if (err != 0) {
		m_pageUpdating->StopProgressTimer();
		SystemUpdateViewCtrl::Instance()->ShowError(err, detail);
	}
}

SystemUpdateResult SystemUpdateWizardScenario::CheckAlreadyDownloaded(bool *outShown)
{
	SystemUpdateResult res = SystemUpdateViewCtrl::Instance()->CheckAlreadyDownloaded(m_plugin, outShown);
	if (res.error != 0) {
		m_pageUpdating->StopProgressTimer();
		SystemUpdateViewCtrl::Instance()->ShowError(res.error, res.detail);
	}
	return res;
}

void SystemUpdateWizardScenario::OnCheckPupSizeReady()
{
	m_toolbar->EnableButton(IDParam(RCO_ID_BTN_TOOLBAR_ENTER));
}

void SystemUpdateWizardScenario::FocusToolbarButton(SceUInt32 idHash)
{
	Scene *fg = m_wizard->GetForegroundScene();
	if (fg == NULL)
		return;
	Widget *w = fg->FindChild(IDParam(idHash), 0);
	if (w != NULL && w->IsInherit(Button::TypeName()))
		w->SetFocus(false);
}

void SystemUpdateWizardScenario::OnShellLocked(int err, int detail)
{
	if (m_shuttingDown)
		return;

	SystemUpdateResult res = { err, detail };
	if (res.error == 0) {
		if (m_comMode == 1) {
			m_nextPageId = IDParam(RCO_ID_PAGE_START_UPDATE);
			res = SystemUpdateController::Instance()->PreparePage(m_nextPageId);
			if (res.error == 0) {
				JobQueue *q = SystemUpdateController::Instance()->GetLocalQueue();
				if (q != NULL) {
					SystemUpdateController::Instance()->SetDownloadRunning(true);
					m_pageStartUpdate->SetDeferredJob(&m_jobSlots, 2,
						SystemUpdateController::Instance()->GetDownloadJob(), q);
					m_downloadJobEnqueued = true;
				} else {
					res.error = SYSTEM_UPDATE_ERROR_NO_MEMORY_SCEN;
				}
				SystemUpdateController::Instance()->SetJobState(2, 1);
				m_wizard->PushPage(m_nextPageId, 2);
				m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL));
				m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_BACK));
				m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_ENTER));
				m_toolbar->DisableButton(IDParam(RCO_ID_BTN_TOOLBAR_ENTER));
				m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
				m_comStartPageEntered = true;
				m_toolbar->Show();
			}
		} else {
			m_nextPageId = IDParam(RCO_ID_PAGE_CHECKING_SEGMENT);
			res = SystemUpdateController::Instance()->PreparePage(m_nextPageId);
			if (res.error == 0) {
				if (SystemUpdateController::Instance()->GetUpdateSource() == 5)
					UIManager::open("system_update.xml", "id_main_dummy", 0);
				JobQueue *q = SystemUpdateController::Instance()->GetLocalQueue();
				if (q != NULL) {
					SystemUpdateController::Instance()->SetDownloadRunning(true);
					m_pageCheckSegment->SetDeferredJob(&m_jobSlots, 2,
						SystemUpdateController::Instance()->GetDownloadJob(), q);
					m_downloadJobEnqueued = true;
				} else {
					res.error = SYSTEM_UPDATE_ERROR_NO_MEMORY_SCEN;
				}
				SystemUpdateController::Instance()->SetJobState(2, 1);
				m_wizard->PushPage(m_nextPageId, 2);
				m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL));
				m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
			}
		}
	}

	if (res.error != 0) {
		m_pageUpdating->StopProgressTimer();
		SystemUpdateViewCtrl::Instance()->ShowError(res.error, res.detail);
	}
}

void SystemUpdateWizardScenario::StartDownloadedUpdate(int source)
{
	if (m_shuttingDown || source != 5)
		return;

	SystemUpdateController::Instance()->SetUpdateSource(5);
	SystemUpdateResult res = SystemUpdateController::Instance()->CreateJobs((int)(uintptr_t)&m_jobSlots);
	if (res.error == 0)
		res = SystemUpdateController::Instance()->CheckBatteryAndConfirmCloseApps();
	if (res.error != 0) {
		m_pageUpdating->StopProgressTimer();
		SystemUpdateViewCtrl::Instance()->ShowError(res.error, res.detail);
	}
}

void SystemUpdateWizardScenario::DisableToolbarAll()
{
	if (m_toolbar != NULL) {
		m_toolbar->DisableButton(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL));
		m_toolbar->DisableButton(IDParam(RCO_ID_BTN_TOOLBAR_BACK));
		m_toolbar->DisableButton(IDParam(RCO_ID_BTN_TOOLBAR_ENTER));
		m_toolbar->DisableButton(IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
		m_toolbarEnabled = false;
	}
}

void SystemUpdateWizardScenario::EnqueueJobSlot(
	JobSlots *slots, SceUInt32 slotIndex, JobItem *job)
{
	if (slots != NULL) {
		SharedPtr<JobItem> ptr(job);
		slots->Enqueue(slotIndex, JobQueue::default_queue, ptr);
	}
}

SystemUpdateResult SystemUpdateWizardScenario::HandleToolbarCancel(WizardPage *page)
{
	if (page->GetID().GetIDHash() == RCO_ID_PAGE_UPDATING) {
		wstring msg;
		if (SystemUpdateController::Instance()->GetUpdateSource() == 0 && m_comMode != 1)
			msg = m_plugin->GetString(IDParam(RCO_ID_MSG_CANCEL_UPDATE_NEXT_TIME));
		else
			msg = m_plugin->GetString(IDParam(RCO_ID_MSG_CANCEL_UPDATE_CONF));
		SystemUpdateViewCtrl::Instance()->ShowDialog(msg, 1, true);
	} else {
		Framework::Instance()->PlayCommonSE(2, 0.0f, false);
		SystemUpdateController::Instance()->RequestCancel();
		DisableToolbarAll();
	}
	SystemUpdateResult res = { 0, 0 };
	return res;
}

SystemUpdateResult SystemUpdateWizardScenario::HandleToolbarEnter(WizardPage *page)
{
	SystemUpdateResult res = { 0, 0 };
	if (page->GetID().GetIDHash() == RCO_ID_PAGE_START_UPDATE) {
		if (SystemUpdateController::Instance()->m_extractDoneBeforeUpdatingPage) {
			res = SystemUpdateController::Instance()->CheckBatteryAndReboot();
		} else {
			m_nextPageId = IDParam(RCO_ID_PAGE_UPDATING);
			res = SystemUpdateController::Instance()->PreparePage(m_nextPageId);
			if (res.error == 0) {
				m_wizard->PushPage(m_nextPageId, 2);
				m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL));
				m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_BACK));
				m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_ENTER));
				m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
				m_toolbar->SetButtonFocusable(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL), true);
				m_toolbar->Show();
			}
		}
	}
	return res;
}

SystemUpdateResult SystemUpdateWizardScenario::HandleToolbarBack(WizardPage *page)
{
	SystemUpdateResult res = { 0, 0 };
	if (page->GetID().GetIDHash() == RCO_ID_PAGE_START_UPDATE) {
		m_nextPageId = IDParam(RCO_ID_PAGE_FUNCTIONLIST);
		res = SystemUpdateController::Instance()->PreparePage(m_nextPageId);
		if (res.error == 0) {
			m_wizard->PushPage(m_nextPageId, 3);
			m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL));
			m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_ENTER));
			m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_BACK));
			m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
			m_toolbar->SetButtonFocusable(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL), false);
			m_toolbar->SetButtonFocusable(IDParam(RCO_ID_BTN_TOOLBAR_NEXT), false);
			m_toolbar->SetButtonFocus(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL), 3,
						  IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
			m_toolbar->SetButtonFocus(IDParam(RCO_ID_BTN_TOOLBAR_NEXT), 2,
						  IDParam(RCO_ID_BTN_TOOLBAR_CANCEL));
			m_toolbar->Show();
		}
	}
	return res;
}

SystemUpdateResult SystemUpdateWizardScenario::HandleToolbarNext(WizardPage *page)
{
	SystemUpdateResult res = { 0, 0 };
	SceUInt32 h = page->GetID().GetIDHash();
	if (h == RCO_ID_PAGE_DETECTED) {
		res = SystemUpdateController::Instance()->CheckBatteryAndConfirmCloseApps();
		return res;
	}
	if (h == RCO_ID_PAGE_FUNCTIONLIST) {
		m_nextPageId = IDParam(RCO_ID_PAGE_START_UPDATE);
		res = SystemUpdateController::Instance()->PreparePage(m_nextPageId);
		if (res.error == 0) {
			m_wizard->PushPage(m_nextPageId, 2);
			m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL));
			m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_BACK));
			m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_ENTER));
			m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
			m_toolbar->SetButtonFocusable(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL), true);
			m_toolbar->SetButtonFocusable(IDParam(RCO_ID_BTN_TOOLBAR_BACK), false);
			m_toolbar->SetButtonFocusable(IDParam(RCO_ID_BTN_TOOLBAR_ENTER), false);
			m_toolbar->SetButtonFocus(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL), 3, IDParam((uint32_t)0));
			m_toolbar->SetButtonFocus(IDParam(RCO_ID_BTN_TOOLBAR_NEXT), 2, IDParam((uint32_t)0));
			m_toolbar->Show();
		}
	}
	Framework::Instance()->PlayCommonSE(1, 0.0f, false);
	return res;
}

SystemUpdateResult SystemUpdateWizardScenario::HandleToolbarEvent(
	WizardPage *page, int eventId, const IDParam *btnId)
{
	SystemUpdateResult res = { 0, 0 };
	if (page == NULL || btnId == NULL) {
		res.error = (int)SYSTEM_UPDATE_ERROR;
		return res;
	}
	if (eventId == 0) {
		switch (btnId->GetIDHash()) {
		case RCO_ID_BTN_TOOLBAR_ENTER:
			res = HandleToolbarEnter(page);
			DisableToolbarAll();
			break;
		case RCO_ID_BTN_TOOLBAR_BACK:
			res = HandleToolbarBack(page);
			DisableToolbarAll();
			break;
		case RCO_ID_BTN_TOOLBAR_NEXT:
			res = HandleToolbarNext(page);
			DisableToolbarAll();
			break;
		case RCO_ID_BTN_TOOLBAR_CANCEL:
			res = HandleToolbarCancel(page);
			break;
		default:
			break;
		}
	}
	return res;
}

void SystemUpdateWizardScenario::EnableToolbarForPage(PageObservable *sender)
{
	if (m_toolbar == NULL)
		return;

	if (sender == static_cast<PageObservable *>(m_pageDetectingPup) ||
	    sender == static_cast<PageObservable *>(m_pageDetected) ||
	    sender == static_cast<PageObservable *>(m_pageCheckSegment) ||
	    sender == static_cast<PageObservable *>(m_pageEula) ||
	    sender == static_cast<PageObservable *>(m_pageNewFeature) ||
	    sender == static_cast<PageObservable *>(m_pageStartUpdate) ||
	    sender == static_cast<PageObservable *>(m_pageUpdating) ||
	    sender == static_cast<PageObservable *>(m_pageDebugDetecting) ||
	    sender == static_cast<PageObservable *>(m_pageDebugDetected)) {
		m_toolbar->EnableButton(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL));
		m_toolbar->EnableButton(IDParam(RCO_ID_BTN_TOOLBAR_BACK));
		if (m_comMode == 1 && m_comStartPageEntered)
			m_toolbar->DisableButton(IDParam(RCO_ID_BTN_TOOLBAR_ENTER));
		else
			m_toolbar->EnableButton(IDParam(RCO_ID_BTN_TOOLBAR_ENTER));
		m_toolbar->EnableButton(IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
	}
	m_toolbarEnabled = true;
}

void SystemUpdateWizardScenario::OnPageNotify(
	PageObservable *sender, int32_t eventId, const paf::IDParam &pageId)
{
	if (m_shuttingDown)
		return;

	if (sender != m_toolbar && eventId == 0)
		EnableToolbarForPage(sender);

	SystemUpdateResult res = { 0, 0 };
	if (sender == m_toolbar) {
		res = HandleToolbarEvent(m_wizard->GetCurrentPage(), eventId, &pageId);
		if (res.error != 0) {
			m_pageUpdating->StopProgressTimer();
			SystemUpdateViewCtrl::Instance()->ShowError(res.error, res.detail);
		}
		return;
	}

	if (sender == static_cast<PageObservable *>(m_pageEula)) {
		if (eventId != 5 || !m_toolbarEnabled)
			return;
		SceUInt32 btnHash = pageId.GetIDHash();
		if (btnHash == RCO_ID_BTN_EULA_NEXT) {
#if FW_TYPE_CEX
			bool hasFuncList = (SystemUpdateController::Instance()->m_textBufs.newFeature.size() != 0);
			m_nextPageId = IDParam(hasFuncList ? RCO_ID_PAGE_FUNCTIONLIST : RCO_ID_PAGE_START_UPDATE);
#else
			bool hasFuncList = false;
			m_nextPageId = IDParam(RCO_ID_PAGE_START_UPDATE);
#endif
			res = SystemUpdateController::Instance()->PreparePage(m_nextPageId);
			if (res.error == 0) {
				if (m_downloadDoneOnCheckSegment) {
					SystemUpdateController::Instance()->SetJobState(4, 1);
					JobItem *exJob = SystemUpdateController::Instance()->GetExtractJob();
					if (exJob != NULL)
						EnqueueJobSlot(&m_jobSlots, 4, exJob);
				}
				m_wizard->PushPage(m_nextPageId, 2);
				m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL));
				m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
				if (hasFuncList) {
					m_toolbar->SetButtonFocusable(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL), false);
					m_toolbar->SetButtonFocusable(IDParam(RCO_ID_BTN_TOOLBAR_NEXT), false);
					m_toolbar->SetButtonFocus(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL), 3,
								  IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
					m_toolbar->SetButtonFocus(IDParam(RCO_ID_BTN_TOOLBAR_NEXT), 2,
								  IDParam(RCO_ID_BTN_TOOLBAR_CANCEL));
				} else {
					m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_ENTER));
					m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
				}
				m_toolbar->Show();
				DisableToolbarAll();
			}
			if (res.error != 0) {
				m_pageUpdating->StopProgressTimer();
				SystemUpdateViewCtrl::Instance()->ShowError(res.error, res.detail);
			}
		} else if (btnHash == RCO_ID_BTN_EULA_BACK) {
			wstring msg(m_plugin->GetString(IDParam(RCO_ID_MSG_EULA_DECLINE_CONF)));
			SystemUpdateViewCtrl::Instance()->ShowDialog(msg, 6, true);
		}
		return;
	}

	if (sender == static_cast<PageObservable *>(m_pageDebugDetected)) {
		if (eventId == 5) {
			m_nextPageId = IDParam(RCO_ID_PAGE_DETECTED);
			res = SystemUpdateController::Instance()->PreparePage(m_nextPageId);
			if (res.error == 0) {
				m_wizard->PushPage(m_nextPageId, 2);
				m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL));
				m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
				m_toolbar->Show();
			}
		} else if (eventId == 7) {
			const int *errPair = reinterpret_cast<const int *>(&pageId);
			res.error = errPair[4];
			res.detail = errPair[5];
		} else {
			return;
		}
		if (res.error != 0) {
			m_pageUpdating->StopProgressTimer();
			SystemUpdateViewCtrl::Instance()->ShowError(res.error, res.detail);
		}
	}
}

void SystemUpdateWizardScenario::OnJobRemoved(
	SceUInt32 slotIndex, SharedPtr<JobItem> job)
{
	if (systemUpdateIsShuttingDown()) {
		if (slotIndex == 2)
			SystemUpdateController::Instance()->FinishCancelAndClose();
		return;
	}
	if (m_shuttingDown) {
		if (slotIndex == 2)
			SystemUpdateController::Instance()->SignalDownloadFinished();
		SystemUpdateController::Instance()->ClearJobPtr((int)slotIndex);
		return;
	}

	SystemUpdateResult res = { 0, 0 };
	SystemUpdateJob *suJob = static_cast<SystemUpdateJob *>(job.get());

	switch (slotIndex) {
	case 1:
		{
			SystemUpdateResult jr = suJob->GetResult();
			res = SystemUpdateController::Instance()->OnJobCompleted(1, jr.error, jr.detail);
			if (res.error != 0) {
				if (res.error == SYSTEM_UPDATE_ERROR_COM_NO_UPDATE && m_comMode == 1) {
					ShellSysupchkParam param;
					param.caller = "__main__";
					param.callback = OnSysupchkCallback;
					param.arg = this;
					param.checkMode = 1;
					param.dialogMode = 3;
					param.launchMode = 1;
					param.launchApiType = 0;
					ShellSysupchkInitParam initParam;
					initParam.SetParam(param);
					initParam.Load(NULL, 0);
					res.error = 0;
				}
			} else if (m_comMode == 1) {
				res = SystemUpdateController::Instance()->CheckBatteryAndConfirmCloseApps();
			} else {
				m_nextPageId = IDParam(RCO_ID_PAGE_DETECTED);
				res = SystemUpdateController::Instance()->PreparePage(m_nextPageId);
				if (res.error == 0) {
					m_wizard->PushPage(m_nextPageId, 2);
					m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL));
					m_toolbar->ShowButton(IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
					m_toolbar->Show();
					DisableToolbarAll();
				}
			}
		}
		break;
	case 2:
		{
			WizardPage *cur = m_wizard->GetCurrentPage();
			if (cur == NULL || cur->GetID().GetIDHash() != RCO_ID_PAGE_UPDATING)
				SystemUpdateController::Instance()->m_lockedForUpdate = false;
			if (!job->IsCanceled()) {
				SystemUpdateResult jr = suJob->GetResult();
				res = SystemUpdateController::Instance()->OnJobCompleted(2, jr.error, jr.detail);
				if (res.error == 0) {
					WizardPage *cur2 = m_wizard->GetCurrentPage();
					if (cur2 != NULL && cur2->GetID().GetIDHash() == RCO_ID_PAGE_CHECKING_SEGMENT) {
						m_downloadDoneOnCheckSegment = true;
					} else {
						res = SystemUpdateController::Instance()->SetJobState(4, 1);
						if (res.error == 0) {
							JobItem *exJob = SystemUpdateController::Instance()->GetExtractJob();
							if (exJob != NULL)
								EnqueueJobSlot(&m_jobSlots, 4, exJob);
						}
					}
				}
			}
		}
		break;
	case 3:
		if (!job->IsCanceled()) {
			SystemUpdateResult jr = suJob->GetResult();
			res = SystemUpdateController::Instance()->OnJobCompleted(3, jr.error, jr.detail);
			if (res.error == 0 && m_comMode != 1) {
				m_nextPageId = IDParam(RCO_ID_PAGE_EULA);
				res = SystemUpdateController::Instance()->PreparePage(m_nextPageId);
				if (res.error == 0) {
					m_wizard->PushPage(m_nextPageId, 2);
					m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_CANCEL));
					m_toolbar->HideButton(IDParam(RCO_ID_BTN_TOOLBAR_NEXT));
					m_toolbar->Hide();
				}
			}
		}
		break;
	case 4:
		if (!job->IsCanceled()) {
			SystemUpdateResult jr = suJob->GetResult();
			res = SystemUpdateController::Instance()->OnJobCompleted(4, jr.error, jr.detail);
		}
		break;
	case 5:
		if (!job->IsCanceled()) {
			SystemUpdateResult jr = suJob->GetResult();
			res = SystemUpdateController::Instance()->OnJobCompleted(5, jr.error, jr.detail);
			if (res.error == 0) {
				m_nextPageId = IDParam(RCO_ID_PAGE_DEBUG_DETECTING);
				res = SystemUpdateController::Instance()->PreparePage(m_nextPageId);
				if (res.error == 0)
					m_wizard->PushPage(m_nextPageId, 2);
			}
		}
		break;
	default:
		break;
	}

	SystemUpdateController::Instance()->ClearJobPtr((int)slotIndex);
	if (slotIndex == 3) {
		if (res.error == 0)
			return;
		SystemUpdateController::Instance()->CancelJobs();
	}
	if (res.error != 0) {
		m_pageUpdating->StopProgressTimer();
		SystemUpdateViewCtrl::Instance()->ShowError(res.error, res.detail);
	}
}

void SystemUpdateWizardScenario::OnJobRemovedStatic(
	SceUInt32 slotIndex, SharedPtr<JobItem> job, void *userData)
{
	if (userData != NULL)
		static_cast<SystemUpdateWizardScenario *>(userData)->OnJobRemoved(slotIndex, job);
}

int SystemUpdateWizardScenario::GetLaunchMode() const
{
	return m_launchMode;
}

int SystemUpdateWizardScenario::GetLocalMediaMode() const
{
	return m_localMediaMode;
}

bool SystemUpdateWizardScenario::IsComMode() const
{
	return m_comMode != 0;
}
