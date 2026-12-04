/*
 * SceCompanionDialogPlugin: RemotePlay device registration UI & spinner animator
 * (vsh/cdlg/src/companion_dialog/src/remote_play/ui/remoteplay_ui_devreg.cpp).
 */
#include "remoteplay_ui_devreg.h"
#include "../remoteplay_db.h"
#include <versatileparam/idparam.h>
#include <common/main_thread_call_list.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <math/ngp/v2.h>
#include <math/ngp/v4.h>
#include <thread/thread.h>
#include <common_gui_dialog/common_gui_dialog.h>

extern "C" {
void *sce_paf_memcpy(void *dst, const void *src, SceSize size);
void *sce_paf_memset(void *dst, int c, SceSize size);
SceInt32 CompanionRegistrySaveOrbis(const char *ps4Mac, const char *ps4RegistKey);
bool CompanionIsRemotePlayMode();
}

static const SceUInt32 kHashBtnCancel = 0x8518E281U;
static const SceUInt32 kHashBtnRegister = 0x961B7E9CU;
static const SceUInt32 kHashPinTextBox = 0x57B8480DU;
static const SceUInt32 kHashPinLabel = 0x2A2B4BFCU;
static const SceUInt32 kHashPinContainer = 0x3E43E7C1U;
static const SceUInt32 kHashWaitCancelBtn = 0x084D3801U;

static const SceUInt32 kSpinnerDotCount = 33U;
static const SceUInt32 kSpinnerDotHashes[kSpinnerDotCount] = {
	0xD576C522U, 0x395E468EU, 0x6D6E2A91U, 0x0B20F36AU, 0x27C9E5D9U,
	0xD42D2C48U, 0x5FDEDD95U, 0x9BC343A4U, 0x7D60A385U, 0x484D01EBU,
	0xAA622DB2U, 0xBF1F4B47U, 0xBDE11040U, 0x4D48ECEEU, 0x91F5684EU,
	0xF83C5C18U, 0x30B6C912U, 0xC7509B06U, 0xE90F3AE6U, 0xF1A60BC5U,
	0xFC36AA62U, 0xA9CB5050U, 0xFFEF2D9BU, 0xA88945F3U, 0xF51BAABFU,
	0x8DF4F4ACU, 0x4191D892U, 0x8C3E5B4FU, 0x145B5BA0U, 0xF9F9EAAEU,
	0x4F8B5B48U, 0x9802D5CBU, 0xE9EBB3F1U
};

static RemotePlayApp *g_remotePlayApp = 0;
static RemotePlayDB *g_remotePlayDb = 0;
static SceInt32 g_netInitResult = 0;
static SceInt32 g_pinPageState = 0;
static SceInt32 g_registWaitState = 0;

static __attribute__((always_inline)) inline paf::ui::Plane *FindSpinnerPlane(paf::ui::Widget *root, SceUInt32 hash)
{
	paf::ui::Widget *child = root->FindChild(paf::IDParam(hash), 0);
	if (child == 0)
		return 0;
	if (!child->IsInherit(paf::ui::Plane::TypeName()))
		return 0;
	return static_cast<paf::ui::Plane *>(root->FindChild(paf::IDParam(hash), 0));
}

CompanionSpinnerAnimator::CompanionSpinnerAnimator()
	: m_rootWidget(0)
	, m_fadeOutFlags(0)
	, m_waveDone(false)
	, m_running(false)
	, m_currentIndex(0)
	, m_direction(0)
	, m_cyclePause(false)
{
}

void CompanionSpinnerAnimator::Start(paf::ui::Widget *rootWidget)
{
	if (m_rootWidget != 0)
		return;

	m_rootWidget = rootWidget;
	m_fadeOutFlags = new bool[kSpinnerDotCount];
	for (SceUInt32 idx = 0; idx < kSpinnerDotCount; ++idx)
		m_fadeOutFlags[idx] = false;
	m_waveDone = false;
	m_running = true;
	m_currentIndex = 0;
	m_direction = 0;
	m_cyclePause = false;

	paf::common::MainThreadCallList::Register(OnTick, this);
	for (SceUInt32 idx = 0; idx < kSpinnerDotCount; ++idx) {
		paf::ui::Plane *plane = FindSpinnerPlane(rootWidget, kSpinnerDotHashes[idx]);
		if (plane != 0) {
			plane->m_user_data[0] = (void *)(SceUIntPtr)idx;
			plane->SetMetaAlpha(0.0f, 0, paf::ui::Widget::ANIM_META_ALPHA, 0, 0.0f, 0, 0);
		}
	}
}

void CompanionSpinnerAnimator::Stop()
{
	if (m_rootWidget == 0)
		return;

	for (SceUInt32 idx = 0; idx < kSpinnerDotCount; ++idx) {
		paf::ui::Plane *plane = FindSpinnerPlane(m_rootWidget, kSpinnerDotHashes[idx]);
		if (plane != 0) {
			plane->SetMetaAlpha(0.0f, new paf::Timer(125.0f), paf::ui::Widget::ANIM_META_ALPHA,
				0, 0.0f, 0, 0);
		}
	}
	paf::common::MainThreadCallList::Unregister(OnTick, this);
	m_running = false;
	delete[] m_fadeOutFlags;
	m_rootWidget = 0;
	m_fadeOutFlags = 0;
}

void CompanionSpinnerAnimator::OnTick(void *userData)
{
	CompanionSpinnerAnimator *self = static_cast<CompanionSpinnerAnimator *>(userData);
	if (self == 0 || !self->m_running)
		return;

	for (SceUInt32 idx = 0; idx < kSpinnerDotCount; ++idx) {
		if (self->m_fadeOutFlags[idx]) {
			self->m_fadeOutFlags[idx] = false;
			paf::ui::Plane *plane = FindSpinnerPlane(self->m_rootWidget, kSpinnerDotHashes[idx]);
			plane->SetMetaAlpha(0.0f, new paf::Timer(260.0f), (SceInt32)idx,
				0, 0.0f, OnFadeOutComplete, self);
		}
	}

	if (!self->m_waveDone) {
		if ((SceUInt32)self->m_currentIndex < kSpinnerDotCount && self->m_rootWidget != 0) {
			paf::ui::Plane *plane = FindSpinnerPlane(
				self->m_rootWidget, kSpinnerDotHashes[self->m_currentIndex]);
			if (plane != 0) {
				SceInt32 animId = (SceInt32)(SceUIntPtr)plane->m_user_data[0];
				plane->SetMetaAlpha(1.0f, new paf::Timer(70.0f), animId,
					0, 0.0f, OnFadeInComplete, self);
			}
		}

		if (self->m_direction != 0) {
			--self->m_currentIndex;
			if (self->m_currentIndex < 0)
				self->m_waveDone = true;
		} else {
			++self->m_currentIndex;
			if ((SceUInt32)self->m_currentIndex >= kSpinnerDotCount)
				self->m_waveDone = true;
		}
	}
}

void CompanionSpinnerAnimator::OnFadeInComplete(paf::Timer *timer, paf::ui::AnimListener *listener,
	void *widget, void *userData, void *extra)
{
	(void)timer;
	(void)listener;
	(void)extra;
	CompanionSpinnerAnimator *self = static_cast<CompanionSpinnerAnimator *>(userData);
	paf::ui::Widget *dotWidget = static_cast<paf::ui::Widget *>(widget);
	if (self != 0 && self->m_running && dotWidget != 0) {
		SceUInt32 dotIdx = (SceUInt32)(SceUIntPtr)dotWidget->m_user_data[0];
		self->m_fadeOutFlags[dotIdx] = true;
	}
}

void CompanionSpinnerAnimator::OnFadeOutComplete(paf::Timer *timer, paf::ui::AnimListener *listener,
	void *widget, void *userData, void *extra)
{
	(void)timer;
	(void)listener;
	(void)extra;
	CompanionSpinnerAnimator *self = static_cast<CompanionSpinnerAnimator *>(userData);
	paf::ui::Widget *dotWidget = static_cast<paf::ui::Widget *>(widget);
	if (self == 0 || !self->m_running || dotWidget == 0)
		return;

	SceUInt32 dotIdx = (SceUInt32)(SceUIntPtr)dotWidget->m_user_data[0];
	if (self->m_direction == 0 && dotIdx == 32U) {
		self->m_cyclePause = true;
		self->m_currentIndex = 32;
		self->m_direction = 1;
		dotWidget->SetTimerListener(0x01000020, 0.0f,
			new paf::ui::EventCBListener(OnReverseDelayElapsed, self));
	} else if (self->m_direction == 1 && dotIdx == 0U) {
		self->m_currentIndex = 0;
		self->m_direction = 0;
		self->m_cyclePause = true;
		dotWidget->SetTimerListener(0x01000000, 0.0f,
			new paf::ui::EventCBListener(OnReverseDelayElapsed, self));
	}
}

void CompanionSpinnerAnimator::OnReverseDelayElapsed(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	CompanionSpinnerAnimator *self = static_cast<CompanionSpinnerAnimator *>(userData);
	if (self == 0)
		return;
	if (self->m_cyclePause)
		self->m_cyclePause = false;
	if (self->m_running)
		self->m_waveDone = false;
}

class RemotePlayErrorCloseHandler : public CommonGuiDialogHandler {
public:
	virtual ~RemotePlayErrorCloseHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
	}
};

static void AdjustMessageTextLayout(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	paf::ui::Text *textWidget = static_cast<paf::ui::Text *>(handler);
	paf::ui::Widget *pageWidget = static_cast<paf::ui::Widget *>(userData);
	if (textWidget == 0 || pageWidget == 0)
		return;

	paf::math::v2 bounds(0.0f, 0.0f);
	textWidget->GetBounds(bounds);
	paf::math::v4 textPos = textWidget->GetPos(0, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	float bottomY = textPos.extract_y() - bounds.extract_y();
	float targetY = (bottomY - 224.0f) * 0.5f;
	if (bottomY - targetY < 96.0f)
		targetY = bottomY - 96.0f;

	paf::ui::Widget *pinBox = pageWidget->FindChild(paf::IDParam(kHashPinTextBox), 0);
	if (pinBox != 0) {
		paf::math::v4 boxPos = pinBox->GetPos(0, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		boxPos.set_y(targetY);
		pinBox->SetPos(boxPos, 0, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, 0, 0);
	}

	paf::ui::Widget *pinLabel = pageWidget->FindChild(paf::IDParam(kHashPinLabel), 0);
	if (pinLabel != 0) {
		paf::math::v4 labelPos = pinLabel->GetPos(0, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		labelPos.set_y(targetY);
		pinLabel->SetPos(labelPos, 0, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, 0, 0);
	}

	paf::ui::Widget *scrollCandidate = pageWidget->FindChild(paf::IDParam(kHashPinContainer), 0);
	paf::ui::ScrollView *scrollView = 0;
	if (scrollCandidate != 0 && scrollCandidate->IsInherit(paf::ui::ScrollView::TypeName()))
		scrollView = static_cast<paf::ui::ScrollView *>(
			pageWidget->FindChild(paf::IDParam(kHashPinContainer), 0));
	if (scrollView != 0)
		scrollView->Show(0xff, 0, 0, 0.0f);
}

static void OnRegistCompleteMainThread(void *userData)
{
	SceInt32 result = (SceInt32)(SceIntPtr)userData;
	if (result == 0) {
		g_registWaitState = 2;
	} else {
		g_registWaitState = 3;
		RemotePlayUiShowErrorDialog(result);
	}
}

static void OnRegistWorkerFinished(SceInt32 result, const RemotePlayRecord *record, const uint8_t *mac)
{
	(void)mac;
	if (g_remotePlayApp == 0)
		return;
	SceInt32 finalResult = result;
	if (finalResult == 0 && record != 0) {
		SceInt32 regRet = CompanionRegistrySaveOrbis(record->ps4Mac, record->ps4RegistKey);
		if (regRet < 0) {
			finalResult = regRet;
		} else if (CompanionIsRemotePlayMode()) {
			SceInt32 dbRet = RemotePlayUiSaveRegistration(
				record->ps4Mac, record->ps4RegistKey,
				record->apSsid, record->apBssid, record->apKey, record->rpKey);
			if (dbRet < 0)
				finalResult = dbRet;
		}
	}
	paf::common::MainThreadCallList::Register(OnRegistCompleteMainThread, (void *)(SceIntPtr)finalResult);
}

static void OnPinCancelClicked(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	paf::ui::ButtonBase *btn = static_cast<paf::ui::ButtonBase *>(handler);
	if (btn != 0)
		btn->Disable(false);
	g_pinPageState = 2;
}

static void OnPinRegisterClicked(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	paf::ui::ButtonBase *btn = static_cast<paf::ui::ButtonBase *>(handler);
	if (btn != 0)
		btn->Disable(false);
	g_pinPageState = 3;
}

static void OnWaitCancelClicked(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	paf::ui::ButtonBase *btn = static_cast<paf::ui::ButtonBase *>(handler);
	if (btn != 0)
		btn->Disable(false);
	if (g_remotePlayApp != 0)
		g_remotePlayApp->AbortDeviceRegister();
}

static void OnPinKeyboardOpen(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	paf::ui::Widget *page = static_cast<paf::ui::Widget *>(userData);
	if (page == 0)
		return;
	paf::ui::Widget *container = page->FindChild(paf::IDParam(kHashPinContainer), 0);
	if (container != 0) {
		paf::math::v4 shifted(0.0f, 180.0f, 0.0f, 0.0f);
		container->SetPos(shifted);
	}
}

static void OnPinKeyboardClose(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	paf::ui::Widget *page = static_cast<paf::ui::Widget *>(userData);
	if (page == 0)
		return;
	paf::ui::Widget *container = page->FindChild(paf::IDParam(kHashPinContainer), 0);
	if (container != 0) {
		paf::math::v4 origin(0.0f, 0.0f, 0.0f, 0.0f);
		container->SetPos(origin);
	}
}

RemotePlayDeviceRegisterThread::RemotePlayDeviceRegisterThread(SceUInt32 pin, RemotePlayRegistCallback cb)
	: paf::thread::Thread(0x10000104, 0x4000, "SceRemotePlayDeviceRegister", 0)
	, m_pin(pin)
	, m_callback(cb)
{
	RemotePlaySessionInit(&m_session, 2);
}

RemotePlayDeviceRegisterThread::~RemotePlayDeviceRegisterThread()
{
}

void RemotePlayDeviceRegisterThread::EntryFunction()
{
	RemotePlayRecord record;
	uint8_t localMac[8];
	sce_paf_memset(&record, 0, sizeof(record));
	sce_paf_memset(localMac, 0, sizeof(localMac));
	RemotePlaySessionInit(&m_session, 2);
	SceInt32 ret = RemotePlaySessionRegister(&m_session, m_pin, &record, localMac);
	if (m_callback != 0)
		m_callback(ret, &record, localMac);
}

void RemotePlayDeviceRegisterThread::RequestAbort()
{
	RemotePlaySessionAbort(&m_session);
}

RemotePlayApp::RemotePlayApp()
	: m_plugin(0)
	, m_mutex("SceRemotePlayApp", 0)
	, m_pin(0)
	, m_worker(0)
{
}

RemotePlayApp::~RemotePlayApp()
{
	while (m_worker != 0)
		paf::thread::Sleep(16);
}

void RemotePlayApp::OnMainThreadTick(void *userData)
{
	(void)userData;
	RemotePlayNetCheckCallback();
}

SceInt32 RemotePlayApp::OnLoad(paf::Plugin *plugin)
{
	g_netInitResult = RemotePlayNetInit();
	if (g_netInitResult == 0) {
		RemotePlayNetSetKeepAlive(0);
		m_plugin = plugin;
		paf::common::MainThreadCallList::Register(OnMainThreadTick, 0);
	}
	return g_netInitResult;
}

SceInt32 RemotePlayApp::OnStart(paf::Plugin *plugin)
{
	if (g_netInitResult != 0 && plugin != 0)
		RemotePlayUiShowErrorDialog(g_netInitResult);
	return 0;
}

SceInt32 RemotePlayApp::OnStop(paf::Plugin *plugin)
{
	(void)plugin;
	if (g_netInitResult == 0) {
		paf::common::MainThreadCallList::Unregister(OnMainThreadTick, 0);
		RemotePlayNetTerm();
	}
	return g_netInitResult;
}

SceInt32 RemotePlayApp::OnUnload(paf::Plugin *plugin)
{
	(void)plugin;
	return 0;
}

void RemotePlayApp::StartDeviceRegister(RemotePlayRegistCallback cb)
{
	m_mutex.Lock();
	if (m_worker == 0) {
		m_worker = new RemotePlayDeviceRegisterThread(m_pin, cb);
		if (m_worker != 0)
			m_worker->Start();
	}
	m_mutex.Unlock();
}

void RemotePlayApp::AbortDeviceRegister()
{
	m_mutex.Lock();
	if (m_worker != 0)
		m_worker->RequestAbort();
	m_mutex.Unlock();
}

void RemotePlayApp::JoinDeviceRegister()
{
	m_mutex.Lock();
	if (m_worker != 0) {
		m_worker->Join();
		delete m_worker;
		m_worker = 0;
	}
	m_mutex.Unlock();
}

SceInt32 RemotePlayUiStart(paf::Plugin *plugin)
{
	if (g_remotePlayApp == 0) {
		g_remotePlayApp = new RemotePlayApp();
		if (g_remotePlayApp != 0) {
			g_remotePlayApp->OnLoad(plugin);
			g_remotePlayApp->OnStart(plugin);
		}
	}
	return 0;
}

void RemotePlayUiStop(paf::Plugin *plugin)
{
	if (g_remotePlayApp != 0) {
		g_remotePlayApp->AbortDeviceRegister();
		g_remotePlayApp->JoinDeviceRegister();
		g_remotePlayApp->OnStop(plugin);
		g_remotePlayApp->OnUnload(plugin);
		delete g_remotePlayApp;
		g_remotePlayApp = 0;
	}
}

SceInt32 RemotePlayUiGetPinState()
{
	return g_pinPageState;
}

SceInt32 RemotePlayUiGetRegistState()
{
	return g_registWaitState;
}

void RemotePlayUiInitPinPage(paf::ui::Widget *pageWidget)
{
	if (pageWidget == 0)
		return;
	paf::ui::Widget *cancelBtn = pageWidget->FindChild(paf::IDParam(kHashBtnCancel), 0);
	if (cancelBtn != 0)
		cancelBtn->AddEventCallback(0x10000008, OnPinCancelClicked, 0);

	paf::ui::Widget *regBtn = pageWidget->FindChild(paf::IDParam(kHashBtnRegister), 0);
	if (regBtn != 0) {
		regBtn->AddEventCallback(0x10000008, OnPinRegisterClicked, 0);
		static_cast<paf::ui::ButtonBase *>(regBtn)->Disable(false);
	}

	paf::ui::Widget *pinBox = pageWidget->FindChild(paf::IDParam(kHashPinTextBox), 0);
	if (pinBox != 0) {
		pinBox->AddEventCallback(0x10000007, OnPinKeyboardOpen, pageWidget);
		pinBox->AddEventCallback(0x10000008, OnPinKeyboardClose, pageWidget);
		pinBox->AddEventCallback(0x00100004, AdjustMessageTextLayout, pageWidget);
		g_pinPageState = 1;
	}
}

void RemotePlayUiInitWaitPage(paf::ui::Widget *pageWidget)
{
	if (pageWidget == 0)
		return;
	paf::ui::Widget *cancelBtn = pageWidget->FindChild(paf::IDParam(kHashWaitCancelBtn), 0);
	if (cancelBtn != 0)
		cancelBtn->AddEventCallback(0x10000008, OnWaitCancelClicked, 0);
	if (g_remotePlayApp != 0)
		g_remotePlayApp->StartDeviceRegister(OnRegistWorkerFinished);
	g_registWaitState = 1;
}

void RemotePlayUiShowErrorDialog(SceInt32 errorCode)
{
	paf::IDParam msgId;
	CommonGuiMessageDialogParam param;
	param.type = errorCode;

	switch (errorCode) {
	case (SceInt32)0x80108B02:
		msgId = paf::IDParam(0x8B81A07CU);
		param.defaultButton = 0;
		param.cancelButton = 0;
		break;
	case (SceInt32)0x80108B03:
	case (SceInt32)0x80108B04:
	case (SceInt32)0x801014C7:
		msgId = paf::IDParam(0x51BDE75DU);
		param.defaultButton = 0;
		param.cancelButton = 0;
		break;
	case (SceInt32)0x80108B09:
		msgId = paf::IDParam(0xFAAB5B27U);
		param.defaultButton = 0;
		param.cancelButton = 0;
		break;
	default:
		msgId = paf::IDParam((SceUInt32)0);
		break;
	}

	param.messageId = msgId.GetIDHash();
	param.option.flags = 0x13;

	paf::Plugin *plugin = (g_remotePlayApp != 0) ? g_remotePlayApp->GetPlugin() : 0;
	RemotePlayErrorCloseHandler *closeHandler = new RemotePlayErrorCloseHandler();
	SceInt32 dlgId = SceCommonGuiDialog_A6422883(plugin, &param, closeHandler, 0);
	if (dlgId >= 0) {
		paf::math::v4 zeroColor(0.0f, 0.0f, 0.0f, 0.0f);
		SceCommonGuiDialog_206623FF(dlgId, zeroColor, zeroColor);
	}
}

SceInt32 RemotePlayUiSaveRegistration(const char *ps4Mac, const char *ps4RegistKey,
	const char *apSsid, const char *apBssid, const char *apKey, const uint8_t *rpKey)
{
	if (g_remotePlayDb == 0) {
		g_remotePlayDb = new RemotePlayDB();
		if (g_remotePlayDb == 0)
			return -1;
	}
	RemotePlayRecord rec;
	sce_paf_memcpy(&rec, g_remotePlayDb->GetRecord(), sizeof(rec));
	if (g_remotePlayDb->IsLocked() == 0) {
		sce_paf_memcpy(rec.apSsid, apSsid, sizeof(rec.apSsid));
		sce_paf_memcpy(rec.apBssid, apBssid, sizeof(rec.apBssid));
		sce_paf_memcpy(rec.apKey, apKey, sizeof(rec.apKey));
		sce_paf_memset(rec.apName, 0, sizeof(rec.apName));
		rec.rpKeyType = 0;
		sce_paf_memcpy(rec.rpKey, rpKey, sizeof(rec.rpKey));
		sce_paf_memset(rec.ps4Nickname, 0, sizeof(rec.ps4Nickname));
		sce_paf_memcpy(rec.ps4Mac, ps4Mac, sizeof(rec.ps4Mac));
		sce_paf_memcpy(rec.ps4RegistKey, ps4RegistKey, sizeof(rec.ps4RegistKey));
		g_remotePlayDb->SetRecord(&rec);
		g_remotePlayDb->Flush();
	}
	return 0;
}
