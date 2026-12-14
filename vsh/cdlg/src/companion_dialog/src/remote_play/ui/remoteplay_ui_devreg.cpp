/*
 * SceCompanionDialogPlugin: RemotePlay device registration UI
 * (vsh/cdlg/src/companion_dialog/src/remote_play/ui/remoteplay_ui_devreg.cpp).
 */
#include "remoteplay_ui_devreg.h"
#include "../remoteplay_db.h"
#include <versatileparam/idparam.h>
#include <common/char_encoding.h>
#include <common/main_thread_call_list.h>
#include <graphics/gutil.h>
#include <graphics/surface/surface_pool.h>
#include <allocator/heap_allocator.h>
#include <timer/timer.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <math/math.h>
#include <thread/thread.h>
#include <common_gui_dialog.h>

extern "C" {
void *sce_paf_memcpy(void *dst, const void *src, SceSize size);
void *sce_paf_memset(void *dst, int c, SceSize size);
long sce_paf_strtol(const char *nptr, char **endptr, int base);
paf::memory::HeapAllocator *GetGlobalHeapAllocator(void);
SceInt32 CompanionRegistrySaveOrbis(const char *ps4Mac, const char *ps4RegistKey);
extern bool g_companionIsRemotePlayMode;
}

static const SceUInt32 kHashBtnCancel = 0x85180BC1U;
static const SceUInt32 kHashBtnRegister = 0x961AD6DCU;
static const SceUInt32 kHashPinInfoText = 0x62CC2DBAU;
static const SceUInt32 kHashPinTextBox = 0x57B86A9DU;
static const SceUInt32 kHashPinLabel = 0x2A2B3BFCU;
static const SceUInt32 kHashPinScrollView = 0x3E441BC1U;
static const SceUInt32 kHashWaitCancelBtn = 0x084D2561U;

static const SceUInt32 kHashCommonErrorMsg = 0xC51AA4A4U;
static const SceUInt32 kHashErrCannotRegister = 0x8B81A07CU;
static const SceUInt32 kHashErrPs4NotFound = 0x51BDE75DU;
static const SceUInt32 kHashErrPinMismatch = 0xFAAB5B27U;

static const SceInt32 kEventButtonDecide = 0x10000008;
static const SceInt32 kEventTextBoxBeginEdit = 0x10000007;
static const SceInt32 kEventTextBoxCancelEdit = 0x1000000B;
static const SceInt32 kEventTextBoxEndEdit = 0x10000008;
static const SceInt32 kEventLayoutReady = 0x00100004;

static const SceUInt32 kSpinnerDotCount = 33;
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
static SceUInt32 g_lastFreeHeapKb = 0;
static SceUInt32 g_lastFreePoolKb = 0;
static SceInt32 g_pinPageState = 0;
static SceInt32 g_registWaitState = 0;

template <typename T>
static inline T *FindChildByType(paf::ui::Widget *parent, SceUInt32 idHash)
{
	if (parent->FindChild(paf::IDParam(idHash), 0) != NULL) {
		paf::ui::Widget *child = parent->FindChild(paf::IDParam(idHash), 0);
		if (child->IsInherit(T::TypeName()))
			return static_cast<T *>(parent->FindChild(paf::IDParam(idHash), 0));
	}
	return NULL;
}

class RemotePlayErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~RemotePlayErrorDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		g_registWaitState = 3;
	}
};

class RemotePlayAppStartErrorHandler : public CommonGuiDialogHandler {
public:
	virtual ~RemotePlayAppStartErrorHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
	}
};

/* 0x810020FE */
static void OnRegistCompleteMainThread(void *userData)
{
	SceInt32 result = (SceInt32)(SceIntPtr)userData;
	if (result == 0) {
		g_registWaitState = 4;
	} else if (result == (SceInt32)0x801014C5) {
		g_registWaitState = 2;
	} else {
		RemotePlayUiShowErrorDialog(result);
	}
}

/* 0x81002130 */
static void OnRegistWorkerFinished(SceInt32 result, const RemotePlayRecord *record, const uint8_t *mac)
{
	(void)mac;
	if (g_remotePlayApp == 0)
		return;

	SceInt32 finalResult = result;
	if (finalResult == 0 && record != 0) {
		char ps4Mac[12];
		char ps4RegistKey[8];
		sce_paf_memcpy(ps4Mac, record->ps4Mac, sizeof(ps4Mac));
		sce_paf_memcpy(ps4RegistKey, record->ps4RegistKey, sizeof(ps4RegistKey));
		SceInt32 regRet = CompanionRegistrySaveOrbis(ps4Mac, ps4RegistKey);
		if (regRet < 0) {
			finalResult = regRet;
		} else if (g_companionIsRemotePlayMode) {
			char apSsid[33];
			char apBssid[33];
			char apKey[64];
			uint8_t rpKey[16];
			sce_paf_memcpy(apSsid, record->apSsid, sizeof(apSsid));
			sce_paf_memcpy(apBssid, record->apBssid, sizeof(apBssid));
			sce_paf_memcpy(apKey, record->apKey, sizeof(apKey));
			sce_paf_memcpy(rpKey, record->rpKey, sizeof(rpKey));
			SceInt32 dbRet = RemotePlayUiSaveRegistration(
				ps4Mac, ps4RegistKey, apSsid, apBssid, apKey, rpKey);
			if (dbRet < 0)
				finalResult = dbRet;
		}
	}
	paf::thread::CallQueue::main_thread_callqueue.Enqueue(
		"", OnRegistCompleteMainThread, (void *)(SceIntPtr)finalResult);
}

/* 0x81001582 */
static void OnPinRegisterClicked(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	paf::ui::Widget *btn = static_cast<paf::ui::Widget *>(handler);
	paf::ui::Widget *parent = btn->m_parent;
	paf::ui::TextBox *pinBox = static_cast<paf::ui::TextBox *>(
		parent->FindChild(paf::IDParam(kHashPinTextBox), 0));
	if (pinBox != 0 && !pinBox->IsEditing()) {
		static_cast<paf::ui::ButtonBase *>(btn)->Disable(false);
		g_pinPageState = 3;
	}
}

/* 0x81001630 */
static void OnPinCancelClicked(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	paf::ui::Widget *btn = static_cast<paf::ui::Widget *>(handler);
	paf::ui::Widget *parent = btn->m_parent;
	paf::ui::TextBox *pinBox = static_cast<paf::ui::TextBox *>(
		parent->FindChild(paf::IDParam(kHashPinTextBox), 0));
	if (pinBox != 0 && !pinBox->IsEditing()) {
		static_cast<paf::ui::ButtonBase *>(btn)->Disable(false);
		g_pinPageState = 2;
	}
}

/* 0x8100221A */
static void OnWaitCancelClicked(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	static_cast<paf::ui::ButtonBase *>(handler)->Disable(false);
	if (g_remotePlayApp != 0)
		g_remotePlayApp->AbortDeviceRegister();
}

/* 0x810016DE */
static void OnPinKeyboardOpen(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	paf::ui::Widget *page = static_cast<paf::ui::Widget *>(userData);
	if (page == 0)
		return;
	paf::ui::Widget *container = page->FindChild(paf::IDParam(kHashPinScrollView), 0);
	paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	paf::math::v4 pos = container->GetPos(1, NULL, zero);
	pos.set_y(pos.extract_y() + 180.0f);
	paf::Timer *timer = new paf::Timer(200.0f, 0, false, -1, NULL);
	container->SetPos(pos, timer, paf::ui::Widget::ANIM_MOVE, 2, 0.0f, NULL, NULL);
}

/* 0x81001B64 */
static void OnPinKeyboardCancel(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	static_cast<paf::ui::TextBox *>(handler)->EndEdit();
}

/* 0x81001822 */
static void OnPinKeyboardClose(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	paf::ui::Widget *page = static_cast<paf::ui::Widget *>(userData);
	if (page == 0)
		return;
	paf::ui::Widget *container = page->FindChild(paf::IDParam(kHashPinScrollView), 0);
	paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	paf::math::v4 pos = container->GetPos(1, NULL, zero);
	pos.set_y(pos.extract_y() - 180.0f);
	paf::Timer *timer = new paf::Timer(200.0f, 0, false, -1, NULL);
	container->SetPos(pos, timer, paf::ui::Widget::ANIM_MOVE, 2, 0.0f, NULL, NULL);

	paf::wstring text;
	static_cast<paf::ui::Text *>(handler)->GetString(text);

	paf::ui::Button *regBtn = FindChildByType<paf::ui::Button>(page, kHashBtnRegister);
	if (regBtn == 0)
		return;
	if (text.size() == 8) {
		paf::string utf8;
		paf::common::Utf16ToUtf8(text, &utf8);
		g_remotePlayApp->SetPin((SceUInt32)sce_paf_strtol(utf8.c_str(), 0, 10));
		regBtn->Enable(false);
	} else {
		regBtn->Disable(false);
	}
}

/* 0x81001B6E */
static void AdjustMessageTextLayout(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	paf::ui::Text *infoText = static_cast<paf::ui::Text *>(handler);
	paf::ui::Widget *page = static_cast<paf::ui::Widget *>(userData);

	paf::math::v2 bounds;
	infoText->GetBounds(bounds);
	paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	paf::math::v4 textPos = infoText->GetPos(0, NULL, zero);

	float bottomY = textPos.extract_y() - bounds.extract_y();
	float targetY = (bottomY - 224.0f) * 0.5f;
	if (bottomY - targetY < 96.0f)
		targetY = bottomY - 96.0f;

	paf::ui::Widget *pinBox = page->FindChild(paf::IDParam(kHashPinTextBox), 0);
	paf::math::v4 pinPos = pinBox->GetPos(0, NULL, zero);
	pinPos.set_y(targetY);
	pinBox->SetPos(pinPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	paf::ui::Widget *pinLabel = page->FindChild(paf::IDParam(kHashPinLabel), 0);
	paf::math::v4 labelPos = pinLabel->GetPos(0, NULL, zero);
	labelPos.set_y(targetY);
	pinLabel->SetPos(labelPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	paf::ui::ScrollView *scrollView = FindChildByType<paf::ui::ScrollView>(page, kHashPinScrollView);
	scrollView->Show(0xff, NULL, NULL, 0.0f);
}

/* 0x81002B22 / 0x81002B3E / 0x81002B5E */
RemotePlayDeviceRegisterThread::RemotePlayDeviceRegisterThread(SceUInt32 pin, RemotePlayRegistCallback cb)
	: paf::thread::Thread(0x10000104, 0x4000, "SceRemotePlayDeviceRegister", 0)
	, m_pin(pin)
	, m_callback(cb)
{
}

RemotePlayDeviceRegisterThread::~RemotePlayDeviceRegisterThread()
{
}

void RemotePlayDeviceRegisterThread::EntryFunction()
{
	RemotePlayRecord record;
	uint8_t localMac[8];
	sce_paf_memset(&record, 0, sizeof(record));
	RemotePlaySessionInit(&m_session, 2);
	SceInt32 ret = RemotePlaySessionRegister(&m_session, m_pin, &record, localMac);
	m_callback(ret, &record, localMac);
	RemotePlaySessionTerm(&m_session);
}

void RemotePlayDeviceRegisterThread::RequestAbort()
{
	RemotePlaySessionAbort(&m_session);
}

/* 0x81002BC2 / 0x81002BF2 / 0x81002C2A */
__attribute__((noinline)) RemotePlayApp::RemotePlayApp()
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

/* 0x81002EB4 */
void RemotePlayApp::OnMainThreadTick(void *userData)
{
	(void)userData;
	RemotePlayNetCheckCallback();
}

/* 0x81002C66 */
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

/* 0x81002C96 */
void RemotePlayApp::OnStart(paf::Plugin *plugin)
{
	if (g_netInitResult != 0) {
		CommonGuiMessageDialogParam param(g_netInitResult);
		param.option.flags = 19;
		param.defaultButton = 1;
		param.messageId = kHashCommonErrorMsg;
		SceCommonGuiDialog_A6422883(plugin, &param, new RemotePlayAppStartErrorHandler(), NULL);
	}
}

/* 0x81002DC4 */
void RemotePlayApp::OnStop(paf::Plugin *plugin)
{
	(void)plugin;
}

/* 0x81002DC6 */
SceInt32 RemotePlayApp::OnUnload(paf::Plugin *plugin)
{
	(void)plugin;
	if (g_netInitResult == 0) {
		paf::common::MainThreadCallList::Unregister(OnMainThreadTick, 0);
		RemotePlayNetTerm();
	}
	return g_netInitResult;
}

/* 0x81002DE8 */
__attribute__((noinline)) void RemotePlayApp::StartDeviceRegister(RemotePlayRegistCallback cb)
{
	m_mutex.Lock();
	if (m_worker == 0) {
		m_worker = new RemotePlayDeviceRegisterThread(m_pin, cb);
		if (m_worker != 0)
			m_worker->Start();
	}
	m_mutex.Unlock();
}

/* 0x81002E66 */
__attribute__((noinline)) void RemotePlayApp::AbortDeviceRegister()
{
	m_mutex.Lock();
	if (m_worker != 0)
		m_worker->RequestAbort();
	m_mutex.Unlock();
}

/* 0x81002E88 */
__attribute__((noinline)) void RemotePlayApp::JoinDeviceRegister()
{
	m_mutex.Lock();
	if (m_worker != 0) {
		m_worker->Join();
		delete m_worker;
		m_worker = 0;
	}
	m_mutex.Unlock();
}

/* 0x81000C04 */
SceInt32 RemotePlayUiStart(paf::Plugin *plugin)
{
	if (g_remotePlayApp == 0) {
		g_remotePlayApp = new RemotePlayApp();
		g_remotePlayApp->OnLoad(plugin);
		g_remotePlayApp->OnStart(plugin);
	}
	return 0;
}

/* 0x81000C46 */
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

/* 0x81001474 */
SceInt32 RemotePlayUiGetPinState()
{
	return g_pinPageState;
}

/* 0x8100147A */
SceInt32 RemotePlayUiGetRegistState()
{
	return g_registWaitState;
}

/* 0x81000DC6 */
void RemotePlayUiInitPinPage(SceInt32 eventId, paf::ui::Widget *pageWidget)
{
	(void)eventId;
	RemotePlayDumpFreeMemory(__FILE__, __LINE__);

	paf::ui::Widget *cancelBtn = pageWidget->FindChild(paf::IDParam(kHashBtnCancel), 0);
	if (cancelBtn != 0) {
		cancelBtn->AddEventListener(kEventButtonDecide,
			new paf::ui::EventCBListener(OnPinCancelClicked, 0), false);
	}

	paf::ui::Widget *regBtn = pageWidget->FindChild(paf::IDParam(kHashBtnRegister), 0);
	if (regBtn != 0) {
		regBtn->AddEventListener(kEventButtonDecide,
			new paf::ui::EventCBListener(OnPinRegisterClicked, 0), false);
		static_cast<paf::ui::ButtonBase *>(regBtn)->Disable(false);
	}

	paf::ui::Text *infoText = FindChildByType<paf::ui::Text>(pageWidget, kHashPinInfoText);
	infoText->AddEventListener(kEventLayoutReady,
		new paf::ui::EventCBListener(AdjustMessageTextLayout, pageWidget), true);

	paf::ui::TextBox *pinBox = static_cast<paf::ui::TextBox *>(
		pageWidget->FindChild(paf::IDParam(kHashPinTextBox), 0));
	if (pinBox != 0) {
		pinBox->SetSelectionMode(false);
		if (pinBox->SetEditMode(true) >= 0 && pinBox->SetEditAutoTransitionMode(false) >= 0)
			pinBox->SetMaxLength(8);
		paf::ui::TextBox::ImeParam imeParam;
		imeParam.supportedLanguages = 0;
		imeParam.languagesForced = false;
		imeParam.type = 4;
		imeParam.option = 0;
		imeParam.enterLabel = 2;
		pinBox->SetImeParam(imeParam);
		pinBox->AddEventListener(kEventTextBoxBeginEdit,
			new paf::ui::EventCBListener(OnPinKeyboardOpen, pageWidget), false);
		pinBox->AddEventListener(kEventTextBoxCancelEdit,
			new paf::ui::EventCBListener(OnPinKeyboardCancel, 0), false);
		pinBox->AddEventListener(kEventTextBoxEndEdit,
			new paf::ui::EventCBListener(OnPinKeyboardClose, pageWidget), false);

		paf::ui::ScrollView *scrollView = FindChildByType<paf::ui::ScrollView>(
			pageWidget, kHashPinScrollView);
		scrollView->Hide(0xff, NULL, NULL, 0.0f);
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		scrollView->SetViewPadding(zero);
		g_pinPageState = 1;
	}
}

/* 0x81001480 */
void RemotePlayUiInitWaitPage(SceInt32 eventId, paf::ui::Widget *pageWidget)
{
	(void)eventId;
	paf::ui::Widget *cancelBtn = pageWidget->FindChild(paf::IDParam(kHashWaitCancelBtn), 0);
	if (cancelBtn != 0) {
		cancelBtn->AddEventListener(kEventButtonDecide,
			new paf::ui::EventCBListener(OnWaitCancelClicked, 0), false);
	}
	g_remotePlayApp->StartDeviceRegister(OnRegistWorkerFinished);
	g_registWaitState = 1;
}

/* 0x81001F02 */
void RemotePlayUiShowErrorDialog(SceInt32 errorCode)
{
	paf::IDParam msgId("");
	CommonGuiMessageDialogParam param(errorCode);

	switch (errorCode) {
	case (SceInt32)0x80108B02:
		msgId.SetIDHash(kHashErrCannotRegister);
		param.defaultButton = 0;
		param.cancelButton = 0;
		break;
	case (SceInt32)0x80108B03:
	case (SceInt32)0x80108B04:
	case (SceInt32)0x801014C7:
		msgId.SetIDHash(kHashErrPs4NotFound);
		param.defaultButton = 0;
		param.cancelButton = 0;
		break;
	case (SceInt32)0x80108B09:
		msgId.SetIDHash(kHashErrPinMismatch);
		param.defaultButton = 0;
		param.cancelButton = 0;
		break;
	default:
		msgId.SetIDHash(0);
		break;
	}

	param.messageId = msgId.GetIDHash();
	param.option.flags = 19;
	SceInt32 dlgId = SceCommonGuiDialog_A6422883(
		g_remotePlayApp->GetPlugin(), &param, new RemotePlayErrorDialogHandler(), NULL);
	if (dlgId >= 0) {
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		SceCommonGuiDialog_206623FF(dlgId, zero, zero);
	}
}

/* 0x810029C0 */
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

/* 0x81002AD4 */
__attribute__((noinline)) void RemotePlayDumpFreeMemory(const char *file, SceInt32 line)
{
	(void)file;
	(void)line;
	SceUInt32 heapKb = (SceUInt32)(GetGlobalHeapAllocator()->GetFreeSize() >> 10);
	SceUInt32 poolKb = (SceUInt32)(paf::gutil::GetDefaultSurfacePool()->GetFreeSize() >> 10);
	if (g_lastFreeHeapKb != heapKb || g_lastFreePoolKb != poolKb) {
		g_lastFreeHeapKb = heapKb;
		g_lastFreePoolKb = poolKb;
	}
}

/* --- CompanionSpinnerAnimator (0x8100ADF0..0x8100B768) --- */

/* 0x8100ADF0 */
CompanionSpinnerAnimator::CompanionSpinnerAnimator()
	: m_root(0)
	, m_dotStates(0)
	, m_paused(false)
	, m_active(false)
	, m_curIdx(0)
	, m_direction(0)
	, m_waitingReverse(false)
{
}

/* 0x8100AE04 */
CompanionSpinnerAnimator::~CompanionSpinnerAnimator()
{
}

/* 0x8100AE08 */
void CompanionSpinnerAnimator::Start(paf::ui::Widget *root)
{
	if (m_root != 0)
		return;

	m_root = root;
	m_dotStates = new uint8_t[kSpinnerDotCount];
	for (SceUInt32 idx = 0; idx < kSpinnerDotCount; ++idx)
		m_dotStates[idx] = 0;

	m_paused = false;
	m_active = true;
	m_curIdx = 0;
	m_direction = 0;
	m_waitingReverse = false;

	paf::common::MainThreadCallList::Register(OnTick, this);

	for (SceUInt32 idx = 0; idx < kSpinnerDotCount; ++idx) {
		paf::ui::Plane *dot = FindChildByType<paf::ui::Plane>(root, kSpinnerDotHashes[idx]);
		if (dot != 0) {
			dot->m_user_data[0] = (void *)(SceUIntPtr)idx;
			dot->SetMetaAlpha(0.0f, NULL, paf::ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		}
	}
}

/* 0x8100AFF6 */
bool CompanionSpinnerAnimator::IsWaitingReverse() const
{
	return m_waitingReverse;
}

/* 0x8100AFFA */
void CompanionSpinnerAnimator::Stop()
{
	if (m_root == 0)
		return;

	for (SceUInt32 idx = 0; idx < kSpinnerDotCount; ++idx) {
		paf::ui::Plane *dot = FindChildByType<paf::ui::Plane>(m_root, kSpinnerDotHashes[idx]);
		if (dot != 0) {
			paf::Timer *timer = new paf::Timer(125.0f, 0, false, -1, NULL);
			dot->SetMetaAlpha(0.0f, timer, paf::ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		}
	}

	paf::common::MainThreadCallList::Unregister(OnTick, this);
	m_active = false;
	delete[] m_dotStates;
	m_root = 0;
	m_dotStates = 0;
}

/* 0x8100B262 */
void CompanionSpinnerAnimator::OnTick(void *userData)
{
	CompanionSpinnerAnimator *self = static_cast<CompanionSpinnerAnimator *>(userData);
	if (!self->m_active)
		return;

	for (SceUInt32 idx = 0; idx < kSpinnerDotCount; ++idx) {
		if (self->m_dotStates[idx] != 0) {
			self->m_dotStates[idx] = 0;
			paf::ui::Plane *dot = FindChildByType<paf::ui::Plane>(
				self->m_root, kSpinnerDotHashes[idx]);
			paf::Timer *timer = new paf::Timer(260.0f, 0, false, -1, NULL);
			dot->SetMetaAlpha(0.0f, timer, (SceInt32)idx, 0, 0.0f,
				OnFadeOutComplete, self);
		}
	}

	if (!self->m_paused) {
		if ((SceUInt32)self->m_curIdx < kSpinnerDotCount) {
			if (self->m_root != 0 && self->m_root->m_children.size() > 0) {
				paf::ui::Plane *dot = FindChildByType<paf::ui::Plane>(
					self->m_root, kSpinnerDotHashes[self->m_curIdx]);
				if (dot != 0) {
					SceInt32 dotIndex = (SceInt32)(SceIntPtr)dot->m_user_data[0];
					paf::Timer *timer = new paf::Timer(70.0f, 0, false, -1, NULL);
					dot->SetMetaAlpha(1.0f, timer, dotIndex, 0, 0.0f,
						OnFadeInComplete, self);
				}
			}
		}

		if (self->m_direction != 0) {
			--self->m_curIdx;
			if (self->m_curIdx < 0)
				self->m_paused = true;
		} else {
			++self->m_curIdx;
			if ((SceUInt32)self->m_curIdx >= kSpinnerDotCount)
				self->m_paused = true;
		}
	}
}

/* 0x8100B66A */
void CompanionSpinnerAnimator::OnFadeInComplete(paf::Timer *timer, paf::ui::AnimListener *listener,
	void *widget, void *userData, void *unused)
{
	(void)timer;
	(void)listener;
	(void)unused;
	CompanionSpinnerAnimator *self = static_cast<CompanionSpinnerAnimator *>(userData);
	if (!self->m_active)
		return;
	paf::ui::Widget *dot = static_cast<paf::ui::Widget *>(widget);
	SceUInt32 dotIdx = (SceUInt32)(SceUIntPtr)dot->m_user_data[0];
	self->m_dotStates[dotIdx] = 1;
}

/* 0x8100B67A */
void CompanionSpinnerAnimator::OnFadeOutComplete(paf::Timer *timer, paf::ui::AnimListener *listener,
	void *widget, void *userData, void *unused)
{
	(void)timer;
	(void)listener;
	(void)unused;
	CompanionSpinnerAnimator *self = static_cast<CompanionSpinnerAnimator *>(userData);
	if (!self->m_active)
		return;
	paf::ui::Widget *dot = static_cast<paf::ui::Widget *>(widget);
	SceUInt32 dotIdx = (SceUInt32)(SceUIntPtr)dot->m_user_data[0];
	if (self->m_direction == 0 && dotIdx == 32) {
		self->m_waitingReverse = true;
		self->m_curIdx = 32;
		self->m_direction = 1;
		dot->SetTimerListener(0x01000020, 200.0f,
			new paf::ui::EventCBListener(OnReverseDelayElapsed, self));
	} else if (self->m_direction == 1 && dotIdx == 0) {
		self->m_curIdx = 0;
		self->m_direction = 0;
		self->m_waitingReverse = true;
		dot->SetTimerListener(0x01000000, 1750.0f,
			new paf::ui::EventCBListener(OnReverseDelayElapsed, self));
	}
}

/* 0x8100B758 */
void CompanionSpinnerAnimator::OnReverseDelayElapsed(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	CompanionSpinnerAnimator *self = static_cast<CompanionSpinnerAnimator *>(userData);
	if (self->m_waitingReverse)
		self->m_waitingReverse = false;
	if (self->m_active)
		self->m_paused = false;
}
