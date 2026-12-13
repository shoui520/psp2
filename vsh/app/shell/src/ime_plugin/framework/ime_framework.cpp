#include "ime_framework.h"
#include "ime_candidate_widget.h"
#include "ime_hid.h"
#include "ime_hid_keymap.h"
#include "ime_resource.h"
#include "ime_ui.h"
#include "ime_unit_pool.h"
#include "plugins.h"
#include <appmgr.h>
#include <framework.h>
#include <inputdevice/inputlistener.h>
#include <inputdevice/pad/pad.h>
#include <kernel.h>
#include <math/ngp/v4.h>
#include <memory/heap_allocator.h>
#include <stdlib.h>
#include <string.h>
#include <thread/thread.h>
#include <vshbridge/vshbridge.h>
#include <widget/core/animlistener.h>
#include <widget/core/environment.h>

extern "C" {
int32_t ScePafMisc_9CB5D72E(void);
void ScePafWidget_B4A4660B(paf::ui::Environment *env, bool enable, int32_t port,
			   bool releaseBeyond);
}

/* External Wave 2 / Wave 4 framework collaborators */
int ImeIwnnFileInitPool(void *mem, int size);
int ImeIwnnFileAttachSecondaryPool(void *mem, int size);
void *ImeIwnnFileDestroyPool();
void *ImeIwnnFileDetachSecondaryPool();
int ImeOpenDictionaryInstance(ImeDictionaryBase **outDic, paf::memory::HeapAllocator *heap,
			      int dicId, int unused, int reqFlags, int mode);
int ImeResolveDictionaryId(int langId, int subMode);
int ImeClearLearningDictionary();
int ImeClearUserDictionary();
void ImeDestroyDictionaryContext(void *context);
void ImeShutdownPredictionQueue();
void *ImeCreatePredictionContext();
void ImeFlushPredictionContext(void *ctx);
void ImeInitPredictionBuffer(void *ctx);

namespace {

static const uint32_t s_gestureButtonCodes[11] = {
	0x10005, 0x10202, 0x10201, 0x10501, 0x10401,
	0x10306, 0x10305, 0x10302, 0x10301, 0x10304, 0x10303,
};

class ImeUnitPreparationJobItem : public paf::job::JobItem {
public:
	ImeUnitPreparationJobItem(ImeFramework *framework, ImeUnit *unit)
		: paf::job::JobItem("SceImeUnitPreparationJobItem", NULL),
		  m_framework(framework), m_unit(unit),
		  m_mutex("SceImeUnitPreparationJobItem", 0)
	{
	}

	virtual ~ImeUnitPreparationJobItem()
	{
	}

	virtual void Cancel()
	{
		m_mutex.Lock();
		paf::job::JobItem::Cancel();
		m_mutex.Unlock();
	}

	virtual int Run()
	{
		m_mutex.Lock();
		if (!IsCanceled())
			m_framework->GetUnitPool()->ActivateUnit(m_unit);
		m_mutex.Unlock();
		return 0;
	}

	virtual void Finish(int result)
	{
		if (!IsCanceled()) {
			ImeFramework *fw = m_framework;
			if (fw->GetState() != 3) {
				m_unit->Start();
				fw->SetState(1);
			}
		}
	}

	ImeFramework *m_framework;
	ImeUnit *m_unit;
	paf::thread::Mutex m_mutex;
};

class ImeOpenAnimationJobItem : public paf::job::JobItem {
public:
	ImeOpenAnimationJobItem(ImeFramework *framework, ImeUnit *unit)
		: paf::job::JobItem("SceImeOpenAnimationJobItem", NULL),
		  m_framework(framework), m_unit(unit)
	{
	}

	virtual ~ImeOpenAnimationJobItem()
	{
	}

	virtual int Run()
	{
		return 0;
	}

	virtual void Finish(int result)
	{
		if (!IsCanceled())
			m_framework->BeginOpen(m_unit);
	}

	ImeFramework *m_framework;
	ImeUnit *m_unit;
};

class ImeJobQueueDeleteJobItem : public paf::job::JobItem {
public:
	ImeJobQueueDeleteJobItem(paf::job::JobQueue *queue)
		: paf::job::JobItem("SceImeJobQueueDeleteJobItem", NULL),
		  m_queue(queue)
	{
		m_queue->CancelAllItems();
	}

	virtual ~ImeJobQueueDeleteJobItem()
	{
	}

	virtual int Run()
	{
		delete m_queue;
		return 0;
	}

	virtual void Finish(int result)
	{
	}

	paf::job::JobQueue *m_queue;
};

class ImeJobQueueEmptyWaitJobItem : public paf::job::JobItem {
public:
	ImeJobQueueEmptyWaitJobItem(ImeFramework *framework, paf::job::JobQueue *queue,
				    bool reopen)
		: paf::job::JobItem("SceImeJobQueueEmptyWaitJobItem", NULL),
		  m_framework(framework), m_queue(queue), m_reopen(reopen)
	{
		m_queue->CancelAllItems();
	}

	virtual ~ImeJobQueueEmptyWaitJobItem()
	{
	}

	virtual int Run()
	{
		m_queue->WaitEmpty();
		return 0;
	}

	virtual void Finish(int result)
	{
		if (m_reopen) {
			ImeFramework *fw = m_framework;
			if (fw->m_started == true) {
				fw->m_candidateView->ClearEntries();
				fw->m_uiController->Open(fw->m_currentUnit);
			}
		} else {
			m_framework->FinishClose();
		}
	}

	ImeFramework *m_framework;
	paf::job::JobQueue *m_queue;
	bool m_reopen;
};

class ImeCloseAnimListener : public ImeAnimFinishCallback {
public:
	ImeCloseAnimListener(ImeFramework *framework)
		: m_framework(framework)
	{
	}

	virtual ~ImeCloseAnimListener()
	{
	}

	virtual void OnFinish(int status)
	{
		if (status == 0)
			m_framework->FinishClose();
		delete this;
	}

	ImeFramework *m_framework;
};

static void HidEventCallback(ImeHidKeyEvent *event, void *userData)
{
	ImeFramework *fw = static_cast<ImeFramework *>(userData);
	if (fw != NULL)
		fw->OnHidKeyEvent(event);
}

static void HidKeyStateCallback(bool pressed, void *userData)
{
	ImeFramework *fw = static_cast<ImeFramework *>(userData);
	if (fw != NULL && fw->m_currentUnit != NULL && fw->m_keyboardActive == true && !pressed)
		fw->DisableHidKeyboard();
}

} // namespace

ImeFramework::DummyFocusPlane::DummyFocusPlane(paf::ui::Widget *parent,
					       paf::ui::Widget::CreateParam *param)
	: paf::ui::Plane(parent, param)
{
}

ImeFramework::DummyFocusPlane::~DummyFocusPlane()
{
}

bool ImeFramework::DummyFocusPlane::IsInherit(const char *type) const
{
	if (type == DummyFocusPlane::GetTypeName())
		return true;
	return paf::ui::Plane::IsInherit(type);
}

char *ImeFramework::DummyFocusPlane::GetTypeName() const
{
	return const_cast<char *>("ImeFramework::DummyFocusPlane");
}

void ImeGestureListener::OnUpdate(const paf::inputdevice::Data *data)
{
	uint32_t cur = data->m_pad_data->buttons & 0x71EFFu;
	uint32_t prev = data->m_pad_data_pre->buttons & 0x71EFFu;
	uint32_t justPressed = cur & ~prev;
	uint32_t diff = cur ^ prev;
	uint32_t rising = diff & cur;
	uint32_t falling = diff & prev;

	ImeFramework *fw = m_framework;

	if (justPressed != 0) {
		m_pendingKeys = justPressed;
		if ((justPressed & 0xFFFFEFFFu) != 0 && fw->IsKeyInputActive()) {
			ImeUnitEvent ev;
			ev.type = 0x10014;
			ev.code = 0;
			ev.mode = 1;
			ev.option = 0;
			ev.state = 1;
			ev.flags = 0;
			fw->m_currentUnit->PushUnitEvent(&ev);
			ev.mode = 2;
			ev.flags = 0;
			fw->m_currentUnit->PushUnitEvent(&ev);
			fw->m_lastKeyMask = cur;
			return;
		}
	}

	uint32_t enterFlag = cur & 0x400u;
	uint32_t cancelFlag = cur & 0x800u;
	if (enterFlag != 0 && cancelFlag != 0) {
		enterFlag &= static_cast<uint16_t>(m_pendingKeys);
		cancelFlag &= static_cast<uint16_t>(m_pendingKeys);
	}

	uint32_t acceptMask = fw->QueryState(6) ? 16u : 32u;
	uint32_t acceptPressed = rising & acceptMask;
	uint32_t cancelPressed;
	if (m_isDolce) {
		cancelPressed = falling & 0x20000u;
	} else {
		cancelPressed = ((falling & 0x200u) != 0 && (cur & 0x1000u) == 0) ? 1u : 0u;
	}

	uint32_t squarePressed = rising & 0x40u;
	uint32_t lTriggerHeld = cur & 0x40u;
	uint32_t rTriggerHeld = cur & 0x10000u;
	uint32_t dpadUDLR = cur & 0x80u;
	uint32_t spacePressed = rising & 0x10000u;
	uint32_t swipeBits = rising & 0x40000u;

	fw->m_lastKeyMask = cur;

	if (fw->GetState() != 1 || fw->GetUiController()->IsBusy() || fw->m_scene == NULL)
		return;

	paf::ui::Environment *env = fw->m_scene->m_env;
	if (env->m_focus_enabled &&
	    (env->m_focus_cursor.m_target == NULL ||
	     fw->m_scene->FindChild(env->m_focus_cursor.m_target, 0) == NULL))
		return;

	if (acceptPressed != 0) {
		paf::Framework::Instance()->PlayCommonSE(24, 1.0f, false);
		if (!ImeGetCandidateView()->CanClosePanel()) {
			ImeUnitEvent ev;
			ev.type = 0x10003;
			ev.code = 0;
			ev.mode = 1;
			ev.option = 0;
			ev.state = 1;
			ev.flags = 0;
			fw->m_currentUnit->PushUnitEvent(&ev);
			ev.mode = 2;
			fw->m_currentUnit->PushUnitEvent(&ev);
		}
	}

	if ((squarePressed != 0 && rTriggerHeld != 0) ||
	    (lTriggerHeld != 0 && spacePressed != 0)) {
		ImeUnit *unit = fw->m_currentUnit;
		if (unit != NULL && unit->m_ui->m_panel != NULL &&
		    ImeHasPanelButtonCode(unit->m_ui->m_panel, 0x10007)) {
			paf::Framework::Instance()->PlayCommonSE(24, 1.0f, false);
			ImeUnitEvent ev;
			ev.type = 0x10007;
			ev.code = 0;
			ev.mode = 1;
			ev.option = 0;
			ev.state = 1;
			ev.flags = 0;
			unit->PushUnitEvent(&ev);
			ev.mode = 2;
			ev.flags = 0;
			unit->PushUnitEvent(&ev);
			return;
		}
	}

	if (spacePressed != 0) {
		static const uint32_t s_spaceCodes[2] = { 0x10002, 0x1000A };
		for (size_t i = 0; i < 2; ++i) {
			ImeUnit *unit = fw->m_currentUnit;
			if (unit != NULL && unit->m_ui->m_panel != NULL &&
			    ImeHasPanelButtonCode(unit->m_ui->m_panel, s_spaceCodes[i])) {
				paf::Framework::Instance()->PlayCommonSE(24, 1.0f, false);
				ImeUnitEvent ev;
				ev.type = s_spaceCodes[i];
				ev.code = 0;
				ev.mode = 1;
				ev.option = 0;
				ev.state = 1;
				ev.flags = 0;
				unit->PushUnitEvent(&ev);
				ev.mode = 2;
				ev.flags = 0;
				unit->PushUnitEvent(&ev);
				break;
			}
		}
	}

	if (swipeBits != 0) {
		for (size_t i = 0; i < 11; ++i) {
			ImeUnit *unit = fw->m_currentUnit;
			if (unit != NULL && unit->m_ui->m_panel != NULL &&
			    ImeHasPanelButtonCode(unit->m_ui->m_panel, s_gestureButtonCodes[i])) {
				paf::Framework::Instance()->PlayCommonSE(24, 1.0f, false);
				ImeUnitEvent ev;
				ev.type = s_gestureButtonCodes[i];
				ev.code = 0;
				ev.mode = 1;
				ev.option = 0;
				ev.state = 1;
				ev.flags = 0;
				unit->PushUnitEvent(&ev);
				ev.mode = 2;
				ev.flags = 0;
				unit->PushUnitEvent(&ev);
				break;
			}
		}
	}

	if (cancelPressed != 0 && !m_touching && fw->GetInputType() != 259) {
		paf::Framework::Instance()->PlayCommonSE(24, 1.0f, false);
		ImeUnitEvent ev;
		ev.type = 0x10006;
		ev.code = 0;
		ev.mode = 1;
		ev.option = 0;
		ev.state = 1;
		ev.flags = 0;
		fw->m_currentUnit->PushUnitEvent(&ev);
		ev.mode = 2;
		ev.flags = 0;
		fw->m_currentUnit->PushUnitEvent(&ev);
	}

	if ((cur & 0x1200u) == 0x1200u)
		m_touching = true;
	else if ((cur & 0x1200u) == 0)
		m_touching = false;

	if (diff != 0) {
		m_lastKeyTime = sceKernelGetProcessTimeWide();
		m_repeatCount = 0;
	} else {
		SceUInt64 now = sceKernelGetProcessTimeWide();
		if (now - m_lastKeyTime <= 40000ULL)
			return;
		++m_repeatCount;
		m_lastKeyTime = now;
		if (m_repeatCount < 10)
			return;
	}

	if (enterFlag != 0) {
		if (dpadUDLR != 0 && fw->GetInputType() != 259 && fw->QueryState(7) == 0) {
			paf::Framework::Instance()->PlayCommonSE(24, 1.0f, false);
			fw->OnClear();
			return;
		}
		if (fw->GetInputType() != 259) {
			paf::Framework::Instance()->PlayCommonSE(24, 1.0f, false);
			fw->OnCaretMove(0);
			return;
		}
	}
	if (cancelFlag != 0 && fw->GetInputType() != 259) {
		paf::Framework::Instance()->PlayCommonSE(24, 1.0f, false);
		fw->OnCaretMove(1);
		return;
	}
	if (dpadUDLR != 0) {
		paf::Framework::Instance()->PlayCommonSE(24, 1.0f, false);
		ImeUnitEvent ev;
		ev.type = 0x10001;
		ev.code = 0;
		ev.mode = 1;
		ev.option = 0;
		ev.state = 1;
		ev.flags = 0;
		fw->m_currentUnit->PushUnitEvent(&ev);
		ev.mode = 2;
		ev.flags = 0;
		fw->m_currentUnit->PushUnitEvent(&ev);
	} else if (lTriggerHeld != 0 && rTriggerHeld == 0) {
		paf::Framework::Instance()->PlayCommonSE(24, 1.0f, false);
		ImeUnit *unit = fw->m_currentUnit;
		uint32_t code = 0x20u;
		if (unit != NULL && unit->m_ui->m_panel != NULL &&
		    ImeHasPanelButtonCode(unit->m_ui->m_panel, 0x3000)) {
			code = 0x3000;
		}
		ImeUnitEvent ev;
		ev.type = code;
		ev.code = 0;
		ev.mode = 1;
		ev.option = 0;
		ev.state = 1;
		ev.flags = 0;
		unit->PushUnitEvent(&ev);
		ev.mode = 2;
		ev.flags = 0;
		unit->PushUnitEvent(&ev);
	}
}

ImeFramework::ImeFramework(paf::Plugin *plugin)
	: m_scene(NULL), m_currentUnit(NULL), m_unitPool(NULL),
	  m_dicHeap(NULL), m_dicHeapMem(NULL), m_symbols(NULL),
	  m_caret(0), m_plugin(plugin), m_config(NULL),
	  m_state(3), m_allowFocus(false), m_visible(false),
	  m_aborted(false), m_enableKeyInput(true), m_enterButtonSwap(true),
	  m_focusShown(false), m_started(false), m_smallMemory(false),
	  m_keyboardActive(false), m_predictionJobQueue(NULL),
	  m_setupJobQueue(NULL), m_finalizeJobQueue(NULL),
	  m_uiController(NULL), m_candidateView(NULL), m_hidKeyboard(NULL),
	  m_dummyFocusPlane(NULL), m_lastKeyMask(0)
{
	ImeResource::Create(plugin, true);
}

ImeFramework::~ImeFramework()
{
}

void ImeFramework::OpenScene()
{
	paf::Plugin::PageOpenParam param;
	if (m_openParam.type == 259 || m_openParam.type == 261)
		param.overwrite_draw_priority = 26;

	paf::IDParam id(0x9917A0ABu);
	paf::ui::Scene *scene = m_plugin->PageOpen(id, param);
	ScePafWidget_4AD02636(scene, 0x4000);
	scene->SetFocus(NULL);
	m_scene = scene;
	m_candidateView = ImeCandidateView::Create(scene, m_uiController);
	scene->Hide(0.0f, 0.0f);
	m_unitPool->AttachScene(scene);

	DummyFocusPlane *plane = new (ImeGetHeap()) DummyFocusPlane(scene, NULL);
	if (plane != NULL) {
		paf::math::v4 sz(10.0f, 10.0f, 0.0f, 0.0f);
		plane->SetSize(sz, NULL, 0x10004);
		paf::math::v4 col(0.0f, 0.0f, 0.0f, 0.0f);
		plane->SetColor(col);
		if (!plane->m_cursor_hidden)
			plane->m_composite_focus = false;
	}
	m_dummyFocusPlane = plane;
}

void ImeFramework::Start()
{
	ImeUiInitialize();
	paf::job::JobQueue::Option opt;
	opt.stackSize = 0x4000;
	m_predictionJobQueue =
		new (ImeGetHeap()) paf::job::JobQueue("SceImePredictionJobQueue", &opt);

	opt.priority = 0x100000F5;
	m_setupJobQueue = new (ImeGetHeap()) paf::job::JobQueue("SceImeSetupJobQueue", &opt);

	m_hidKeyboard = new (ImeGetHeap()) ImeHid();
	m_hidKeyboard->m_keyboard.m_keyStateUserData = this;
	m_hidKeyboard->m_keyboard.m_keyStateCallback = HidKeyStateCallback;
	m_hidKeyboard->m_keyboard.Start();

	sce_paf_memset(&m_openParam, 0, sizeof(m_openParam));

	paf::Plugin::Argument argSmallMem = m_plugin->GetArg("small_memory", NULL);
	bool smallMem = (static_cast<int>(argSmallMem) == 1);

	const char *dicHeapName;
	SceSize dicHeapSize;
	SceSize workBufSize;
	if (smallMem) {
		dicHeapName = "SceImeDictionaryS";
		m_smallMemory = true;
		dicHeapSize = 327680;
		workBufSize = 0x40000;
	} else {
		dicHeapName = "SceImeDictionary";
		m_smallMemory = false;
		dicHeapSize = 0x00264000;
		workBufSize = 3072;
	}

	m_candidateLists[0] = new (ImeGetHeap()) ImeCandidateList(0, 73);
	m_candidateLists[1] = new (ImeGetHeap()) ImeCandidateList(1, 100);
	m_unitPool = new (ImeGetHeap()) ImeUnitPool(NULL, this);
	m_uiController = new (ImeGetHeap()) ImeUiController(m_unitPool, this);

	OpenScene();

	m_dicHeapMem = m_plugin->m_private_heap->sce_paf_malloc(dicHeapSize);
	m_dicHeap = new (ImeGetHeap()) paf::memory::HeapAllocator(
		m_dicHeapMem, dicHeapSize, dicHeapName, NULL);

	m_symbols = new (ImeGetHeap()) ImeSymbols();
	void *iwnnWork = m_dicHeap->sce_paf_memalign(0x40u, workBufSize);
	ImeIwnnFileInitPool(iwnnWork, static_cast<int>(workBufSize));
	m_symbols->StartLoad();
	m_preedit.Reserve(30);

	paf::common::SharedPtr<ImeGestureListener> listener(
		new (ImeGetHeap()) ImeGestureListener(this));
	m_gestureListener = listener;
	paf::inputdevice::AddInputListener(m_gestureListener);

	paf::Plugin::Argument argConfig = m_plugin->GetArg("config", NULL);
	ImeConfigInterface *cfg = reinterpret_cast<ImeConfigInterface *>(
		static_cast<int>(argConfig));
	if (!smallMem && cfg != NULL) {
		ImeLanguageDescriptor req(cfg->GetLastUnit());
		ImeUnit *unit = m_unitPool->GetOrCreateUnit(req);
		m_currentUnit = unit;
		if (unit == NULL) {
			m_unitPool->BuildSupportedUnits(0ULL, 0, 0, m_config);
			ImeLanguageDescriptor cfgLang(cfg->GetLastUnit());
			const ImeLanguageDescriptor &resolved =
				m_unitPool->ResolveLanguage(cfgLang);
			m_currentUnit = m_unitPool->GetOrCreateUnit(resolved);
		}
		if (m_currentUnit != NULL) {
			m_currentUnit->BindCandidateEvents(true);
			m_currentUnit->m_ui->PrefetchPanelTextures();
			m_currentUnit->BindCandidateEvents(false);
		}
	}

	if (m_scene != NULL) {
		ScePafWidget_B4A4660B(m_scene->m_env, true, -1, false);
		ScePafWidget_164BFFA5(m_scene, 4064);
		m_scene->m_keycode_capture = false;
		m_candidateView->SetActive(false);
		m_unitPool->DeactivateAll();
		ImeCandidateView::Destroy();
		m_candidateView = NULL;
		m_plugin->PageCloseAll();
		m_scene = NULL;
		m_dummyFocusPlane = NULL;
	}
	m_started = true;
}

void ImeFramework::CloseSceneImmediate()
{
	if (m_currentUnit != NULL && m_hidKeyboard != NULL)
		m_hidKeyboard->Stop();

	m_setupJobQueue->CancelAllItems();
	m_predictionJobQueue->CancelAllItems();

	if (m_candidateView != NULL) {
		m_candidateView->HideKeyPreview();
		m_candidateView->ClearEntries();
	}

	m_caret = 0;
	m_preedit.ZeroBuffer();
	m_keyListener.ClearEvents();
	m_uiController->Close();

	if (m_currentUnit != NULL)
		m_currentUnit->Deactivate();
	m_visible = false;
}

void ImeFramework::Stop()
{
	m_started = false;
	CloseSceneImmediate();

	m_finalizeJobQueue =
		new (g_imeHeap) paf::job::JobQueue("SceImeFinalizeJobQueue", NULL);

	{
		paf::common::SharedPtr<paf::job::JobItem> delPred(
			new (g_imeHeap) ImeJobQueueDeleteJobItem(m_predictionJobQueue));
		m_finalizeJobQueue->Enqueue(delPred);
	}
	m_predictionJobQueue = NULL;

	{
		paf::common::SharedPtr<paf::job::JobItem> delSetup(
			new (g_imeHeap) ImeJobQueueDeleteJobItem(m_setupJobQueue));
		m_finalizeJobQueue->Enqueue(delSetup);
	}
	m_setupJobQueue = NULL;

	if (m_hidKeyboard != NULL) {
		delete m_hidKeyboard;
		m_hidKeyboard = NULL;
	}

	paf::inputdevice::DelInputListener(m_gestureListener);
	m_gestureListener.reset();

	if (m_scene != NULL) {
		ScePafWidget_B4A4660B(m_scene->m_env, true, -1, false);
		ScePafWidget_164BFFA5(m_scene, 4064);
		m_scene->m_keycode_capture = false;
		m_candidateView->SetActive(false);
		m_unitPool->DeactivateAll();
		ImeCandidateView::Destroy();
		m_candidateView = NULL;
		m_plugin->PageCloseAll();
		m_scene = NULL;
		m_dummyFocusPlane = NULL;
	}

	m_preedit.Clear();
	ImeUiFinalize();
	ImeResource::Destroy();
}

void ImeFramework::Destroy()
{
	for (int i = 0; i < 2; ++i) {
		delete m_candidateLists[i];
		m_candidateLists[i] = NULL;
	}

	delete m_uiController;
	m_uiController = NULL;

	for (paf::list<ImeDictionaryBase *>::iterator it = m_dicCacheList.begin();
	     it != m_dicCacheList.end(); ++it) {
		delete *it;
	}

	delete m_unitPool;
	m_unitPool = NULL;

	void *workBuf = ImeIwnnFileDetachSecondaryPool();
	if (workBuf != NULL)
		m_dicHeap->sce_paf_free(workBuf);

	void *dicBuf = ImeIwnnFileDestroyPool();
	if (dicBuf != NULL)
		m_dicHeap->sce_paf_free(dicBuf);

	m_symbols->Destroy();
	delete m_symbols;
	m_symbols = NULL;

	delete m_dicHeap;
	m_dicHeap = NULL;
	m_plugin->m_private_heap->sce_paf_free(m_dicHeapMem);
}

void ImeFramework::OnBackspace()
{
	uint32_t len = GetPreedit()->Length();
	if (len == 0) {
		m_keyListener.SendSimpleEvent(SCE_IME_VSH_EVENT_BACKSPACE);
		return;
	}
	if (m_caret != 0) {
		m_preedit.EraseRange(m_caret - 1, 1);
		--m_caret;
		if (len == 1)
			m_keyListener.SendEvent(SCE_IME_VSH_EVENT_COMMIT, m_preedit.Data(), 0);
		else
			m_keyListener.SendEvent(SCE_IME_VSH_EVENT_UPDATE_PREEDIT, m_preedit.Data(),
						m_caret);
	} else if (m_currentUnit != NULL) {
		uint32_t langId = m_currentUnit->m_ui->m_lang.GetLanguageId();
		if ((langId >= 1 && langId <= 13) || (langId >= 18 && langId <= 20)) {
			m_keyListener.SendEvent(SCE_IME_VSH_EVENT_COMMIT, m_preedit.Data(), 0);
			m_preedit.Truncate();
			m_keyListener.SendSimpleEvent(SCE_IME_VSH_EVENT_BACKSPACE);
		}
	}
}

void ImeFramework::OnSpace()
{
	m_keyListener.SendSimpleEvent(SCE_IME_VSH_EVENT_SENTENCE_SPACE);
}

void ImeFramework::OnClear()
{
	if ((m_openParam.flags & 1) == 0) {
		m_caret = 0;
		m_preedit.ZeroBuffer();
		m_keyListener.SendSimpleEvent(SCE_IME_VSH_EVENT_CLEAR);
	}
}

void ImeFramework::OnDelete()
{
	uint32_t len = GetPreedit()->Length();
	if (len != 0) {
		if (m_caret < len) {
			m_preedit.EraseRange(m_caret, 1);
			m_keyListener.SendEvent(SCE_IME_VSH_EVENT_UPDATE_PREEDIT, m_preedit.Data(),
						m_caret);
			return;
		}
		if (m_currentUnit == NULL)
			return;
		uint32_t langId = m_currentUnit->m_ui->m_lang.GetLanguageId();
		if ((langId == 0 || langId > 13) && (langId < 18 || langId > 20))
			return;
	}
	m_keyListener.SendSimpleEvent(SCE_IME_VSH_EVENT_DELETE);
}

void ImeFramework::OnDeleteToStart()
{
	if (GetPreedit()->Length() == 0) {
		m_keyListener.SendSimpleEvent(SCE_IME_VSH_EVENT_DELETE_TO_START);
		return;
	}
	if (m_caret != 0) {
		m_preedit.EraseRange(0, m_caret);
		m_caret = 0;
		m_keyListener.SendEvent(SCE_IME_VSH_EVENT_UPDATE_PREEDIT, m_preedit.Data(), 0);
	}
}

void ImeFramework::OnCaretMove(int dir)
{
	if (m_state != 1 || m_uiController->IsBusy() || !m_enableKeyInput)
		return;

	switch (dir) {
	case 0:
		if (GetPreedit()->IsEmpty()) {
			if (m_currentUnit->m_started)
				m_currentUnit->m_ui->OnOpen();
		} else if (m_caret != 0) {
			--m_caret;
			m_keyListener.SendEvent(SCE_IME_VSH_EVENT_UPDATE_PREEDIT, m_preedit.Data(),
						m_caret);
			if (m_currentUnit->m_started)
				m_currentUnit->m_ui->OnOpen();
			return;
		} else if (!m_currentUnit->m_ui->HasActiveSelection()) {
			CommitCurrent();
			if (m_currentUnit->m_started)
				m_currentUnit->m_ui->OnPreeditSubmitted();
		} else {
			if (m_currentUnit->m_ui->HasActiveSelection() && m_currentUnit->m_started)
				m_currentUnit->m_ui->OnOpen();
			return;
		}
		m_keyListener.SendSimpleEvent(SCE_IME_VSH_EVENT_CARET_LEFT);
		break;
	case 1:
		if (GetPreedit()->IsEmpty()) {
			if (m_currentUnit->m_started)
				m_currentUnit->m_ui->OnOpen();
			m_keyListener.SendSimpleEvent(SCE_IME_VSH_EVENT_CARET_RIGHT);
			return;
		}
		if (m_caret < GetPreedit()->Length()) {
			++m_caret;
			m_keyListener.SendEvent(SCE_IME_VSH_EVENT_UPDATE_PREEDIT, m_preedit.Data(),
						m_caret);
			if (m_currentUnit->m_started)
				m_currentUnit->m_ui->OnOpen();
			return;
		}
		if (m_caret == GetPreedit()->Length() &&
		    !m_currentUnit->m_ui->HasActiveSelection()) {
			CommitCurrent();
			if (m_currentUnit->m_started)
				m_currentUnit->m_ui->OnPreeditSubmitted();
			m_keyListener.SendSimpleEvent(SCE_IME_VSH_EVENT_CARET_RIGHT);
			return;
		}
		if (m_currentUnit->m_ui->HasActiveSelection() && m_currentUnit->m_started)
			m_currentUnit->m_ui->OnOpen();
		break;
	case 2:
		if (GetPreedit()->IsEmpty()) {
			if (m_currentUnit->m_started)
				m_currentUnit->m_ui->OnOpen();
			m_keyListener.SendSimpleEvent(SCE_IME_VSH_EVENT_CARET_UP);
		}
		break;
	case 3:
		if (GetPreedit()->IsEmpty()) {
			if (m_currentUnit->m_started)
				m_currentUnit->m_ui->OnOpen();
			m_keyListener.SendSimpleEvent(SCE_IME_VSH_EVENT_CARET_DOWN);
		}
		break;
	default:
		break;
	}
}

void ImeFramework::OnInsertChar(uint16_t ch)
{
	uint16_t buf[2];
	buf[0] = ch;
	buf[1] = 0;
	m_keyListener.SendEvent(SCE_IME_VSH_EVENT_INSERT, buf, 0);
}

void ImeFramework::CommitAndInsertString(const uint16_t *str)
{
	if (!GetPreedit()->IsEmpty()) {
		m_keyListener.SendEvent(SCE_IME_VSH_EVENT_COMMIT, m_preedit.Data(), 0);
		m_caret = 0;
		m_preedit.ZeroBuffer();
	}
	m_keyListener.SendEvent(SCE_IME_VSH_EVENT_INSERT, str, 0);
}

int ImeFramework::SetPreedit(const uint16_t *str)
{
	size_t len = sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(str), 30);
	ImeString s(str, static_cast<uint16_t>(len));
	return UpdatePreedit(s, len);
}

int ImeFramework::SetPreeditStr(const ImeString &str)
{
	str.Length();
	return UpdatePreedit(str, str.Length());
}

int ImeFramework::UpdatePreedit(const ImeString &str, unsigned int caret)
{
	if (m_preedit.Equals(str.Data()) && m_caret == caret)
		return 0;

	m_preedit.Assign(str.Data());
	uint32_t len = m_preedit.Length();
	if (caret > len)
		return 0x801007A6;

	m_caret = caret;
	if (len == 0)
		m_keyListener.SendEvent(SCE_IME_VSH_EVENT_COMMIT, m_preedit.Data(), 0);
	else
		m_keyListener.SendEvent(SCE_IME_VSH_EVENT_UPDATE_PREEDIT, m_preedit.Data(), m_caret);
	return 0;
}

int ImeFramework::SetPreeditCaret(const uint16_t *str, unsigned int caret)
{
	size_t len = sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(str), 30);
	ImeString s(str, static_cast<uint16_t>(len));
	return UpdatePreedit(s, caret);
}

ImeString *ImeFramework::GetPreedit()
{
	return &m_preedit;
}

uint32_t ImeFramework::GetPreeditCaret()
{
	return m_caret;
}

int ImeFramework::InsertPreeditChar(uint16_t ch, uint8_t flags)
{
	if (GetPreedit()->Length() + 1 > m_preedit.m_capacity) {
		if ((flags & 2) == 0)
			return 0x801007A3;
		CommitCurrent();
	}
	m_preedit.InsertChar(static_cast<int>(m_caret), ch);
	if ((flags & 1) == 0)
		++m_caret;
	m_keyListener.SendEvent(SCE_IME_VSH_EVENT_UPDATE_PREEDIT, m_preedit.Data(), m_caret);
	return 0;
}

int ImeFramework::InsertPreeditString(const uint16_t *str, uint8_t moveCaret)
{
	uint32_t curLen = GetPreedit()->Length();
	size_t addLen = sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(str), 30);
	if (addLen == 0)
		return 0;

	uint32_t newLen = curLen + static_cast<uint32_t>(addLen);
	if (newLen > m_preedit.m_capacity)
		return 0x801007A3;

	for (uint32_t i = newLen - 1; i >= m_caret + addLen; --i)
		m_preedit.Data()[i] = m_preedit.Data()[i - addLen];

	for (size_t i = 0; i < addLen; ++i)
		m_preedit.Data()[m_caret + i] = str[i];

	if (moveCaret != 0)
		m_caret += static_cast<uint32_t>(addLen);
	m_preedit.Data()[newLen] = 0;
	m_keyListener.SendEvent(SCE_IME_VSH_EVENT_UPDATE_PREEDIT, m_preedit.Data(), m_caret);
	return 0;
}

void ImeFramework::OnEnterKey()
{
	/* a multi-line field takes the line feed; a single-line one reports the enter key */
	if (QueryState(0) != 0)
		OnInsertChar(0x0A);
	else
		m_keyListener.SendSimpleEvent(SCE_IME_EVENT_PRESS_ENTER);
}

void ImeFramework::OnSubmit()
{
	int value;
	if (m_config->GetValue(0, 257, &value) >= 0) {
		int submitCount = value & 7;
		if (submitCount < 1) {
			value = (value & ~7) | (submitCount + 1);
			m_config->SetValue(0, 257, value);
		}
	}

	m_keyListener.SendKeycodeEvent(SCE_IME_EVENT_PRESS_CLOSE,
				       ScePafWidget_529FB877(
					       paf::Framework::Instance()->GetEnvironmentInstance(), -1));
	m_caret = 0;
	m_preedit.ZeroBuffer();

	if (m_scene != NULL && m_scene->m_hold_count <= 0)
		m_currentUnit->BeginCloseAnim(m_scene, new ImeCloseAnimListener(this));
	if (m_currentUnit != NULL)
		m_currentUnit->Deactivate();
}

int ImeFramework::CommitCurrent()
{
	if (!GetPreedit()->IsEmpty()) {
		m_keyListener.SendEvent(SCE_IME_VSH_EVENT_COMMIT, m_preedit.Data(), 0);
		m_caret = 0;
		m_preedit.ZeroBuffer();
	}
	return 0;
}

bool ImeFramework::IsFirstSubmit()
{
	if (m_config == NULL)
		return false;
	int value;
	if (m_config->GetValue(0, 257, &value) < 0)
		return false;
	return (value & 7) == 0;
}

bool ImeFramework::IsAssistanceEnabled()
{
	/* predictions and conversion help: plain text, URL and mail fields without NO_ASSISTANCE */
	SceUInt32 type = m_openParam.type;
	if (type != SCE_IME_TYPE_DEFAULT && type != SCE_IME_TYPE_URL && type != SCE_IME_TYPE_MAIL)
		return false;
	return (m_openParam.option & SCE_IME_OPTION_NO_ASSISTANCE) == 0;
}

ImeCandidateList *ImeFramework::SetActiveCandidateList(int index)
{
	if (index < 0 || index >= 2)
		return NULL;
	ImeCandidateList *list = m_candidateLists[index];
	list->m_ownerUnit = m_currentUnit;
	return list;
}

int ImeFramework::LoadUnitDictionary(ImeDictionaryBase **outDic, int dicId, int reqFlags,
				     int mode)
{
	for (paf::list<ImeDictionaryBase *>::iterator it = m_dicCacheList.begin();
	     it != m_dicCacheList.end(); ++it) {
		ImeDictionaryBase *dic = *it;
		if (dic->m_dicId == static_cast<uint32_t>(dicId)) {
			if ((dic->m_flags & static_cast<uint32_t>(reqFlags)) ==
			    static_cast<uint32_t>(reqFlags)) {
				*outDic = dic;
				dic->SetMode(mode);
				return 0;
			}
			if (mode == 8)
				OnDicReload1();
			else
				OnDicReload2();
			break;
		}
	}

	void *work = ImeIwnnFileDetachSecondaryPool();
	if (work != NULL)
		m_dicHeap->sce_paf_free(work);

	if (m_dicCacheList.size() >= 2 ||
	    dicId == 14 || dicId == 17 || dicId == 18 || dicId == 19 || dicId == 21) {
		if (mode == 8)
			OnDicReload1();
		else
			OnDicReload2();
	}

	ImeDictionaryBase *loaded = NULL;
	m_dicHeap->GetFreeSize();
	int err = ImeOpenDictionaryInstance(&loaded, m_dicHeap, dicId, 0, reqFlags, mode);
	if (err < 0) {
		if (mode == 8)
			OnDicReload1();
		else
			OnDicReload2();
		m_dicHeap->GetFreeSize();
		err = ImeOpenDictionaryInstance(&loaded, m_dicHeap, dicId, 0, reqFlags, mode);
		if (err < 0) {
			*outDic = NULL;
			return err;
		}
	}

	size_t freeSz = m_dicHeap->GetFreeSize();
	if (freeSz > 0x800u) {
		size_t allocSz = freeSz - 1024;
		void *buf = m_dicHeap->sce_paf_memalign(0x40u, allocSz);
		if (buf != NULL)
			ImeIwnnFileAttachSecondaryPool(buf, static_cast<int>(allocSz));
	}
	if (loaded != NULL)
		m_dicCacheList.push_back(loaded);
	*outDic = loaded;
	return 0;
}

ImeSymbols *ImeFramework::GetSymbols()
{
	return m_symbols;
}

bool ImeFramework::IsKeyInputActive()
{
	if (m_currentUnit == NULL || m_hidKeyboard == NULL)
		return false;
	return (m_hidKeyboard->m_keyboard.HasKeyboard() && m_keyboardActive == true);
}

bool ImeFramework::CheckSdkVersion()
{
	return (m_openParam.sdkVersion >= 0x02500000u);
}

bool ImeFramework::IsHidInputAllowed()
{
	if (m_scene == NULL)
		return false;
	if (!IsKeyInputActive() && m_lastKeyMask != 0)
		return false;
	return m_uiController == NULL || m_uiController->IsBusy() != true;
}

bool ImeFramework::HasJapaneseUnit() const
{
	if (m_unitPool != NULL)
		return m_unitPool->HasJapaneseUnit();
	return false;
}

bool ImeFramework::IsHidNativeLayout()
{
	return m_hidKeyboard->m_keyboard.GetKeymapShiftState() == IME_HID_SHIFT_NATIVE;
}

void ImeFramework::SetEnableKeyInput(bool en)
{
	m_enableKeyInput = en;
}

bool ImeFramework::GetVisible()
{
	return m_visible;
}

bool ImeFramework::QueryState(int what)
{
	switch (what) {
	case 0:
		return (m_openParam.option & 1) != 0;
	case 1: {
		int value = 0;
		m_config->GetValue(0, 3, &value);
		return value == 1;
	}
	case 2:
		return m_unitPool->GetUnitCount() != 1;
	case 3:
		return m_allowFocus;
	case 4:
		if (m_currentUnit != NULL) {
			SceUInt64 language;
			switch (m_currentUnit->m_ui->m_lang.GetLanguageId()) {
			case 3:
				language = SCE_IME_LANGUAGE_ENGLISH_US;
				break;
			case 19:
				language = SCE_IME_LANGUAGE_ENGLISH_GB;
				break;
			default:
				return false;
			}
			int value = 0;
			m_config->GetValue(language, 4, &value);
			return value == 1;
		}
		return false;
	case 5:
		return (m_openParam.option & 8) != 0;
	case 6:
		return m_enterButtonSwap;
	case 7:
		return (m_openParam.flags & 1) != 0;
	default:
		ImeFailAbort();
		return false;
	}
}

int ImeFramework::GetEnterLabel()
{
	if (QueryState(0) == 0)
		return m_openParam.enterLabel;
	return 4;
}

int ImeFramework::GetFocusShown()
{
	if (QueryState(0) != 0)
		return m_focusShown;
	return 0;
}

SceUInt32 ImeFramework::GetInputType()
{
	return m_openParam.type;
}

void ImeFramework::Abort()
{
	if (!m_started)
		return;

	CommitCurrent();
	paf::common::SharedPtr<paf::job::JobItem> job(
		new (g_imeHeap) ImeJobQueueEmptyWaitJobItem(
			this, m_predictionJobQueue, true));
	paf::job::JobQueue::default_queue->Enqueue(job);
	m_candidateView->ClearEntries();
	m_currentUnit->Deactivate();
}

bool ImeFramework::DisableHidKeyboard()
{
	if (m_currentUnit == NULL || m_keyboardActive != true)
		return false;

	m_keyboardActive = false;
	if (m_dummyFocusPlane != NULL)
		m_dummyFocusPlane->EnableFocusEvent(false);
	m_currentUnit->m_ui->UpdateCandidateLayout(0);
	if (m_hidKeyboard != NULL)
		m_hidKeyboard->ResetKeymap();
	return true;
}

void ImeFramework::ShowDummyFocus()
{
	if (m_dummyFocusPlane != NULL) {
		m_dummyFocusPlane->EnableFocusEvent(true);
		m_dummyFocusPlane->SetFocus(NULL);
	}
}

void ImeFramework::OnDicReload1()
{
	void *work = ImeIwnnFileDetachSecondaryPool();
	if (work != NULL)
		m_dicHeap->sce_paf_free(work);

	for (paf::list<ImeDictionaryBase *>::iterator it = m_dicCacheList.begin();
	     it != m_dicCacheList.end();) {
		delete *it;
		it = m_dicCacheList.erase(it);
	}
	m_unitPool->DeactivateAllExcept(NULL);
}

void ImeFramework::OnDicReload2()
{
	void *work = ImeIwnnFileDetachSecondaryPool();
	if (work != NULL)
		m_dicHeap->sce_paf_free(work);

	for (paf::list<ImeDictionaryBase *>::iterator it = m_dicCacheList.begin();
	     it != m_dicCacheList.end();) {
		delete *it;
		it = m_dicCacheList.erase(it);
	}
	m_unitPool->DeactivateAllExcept(m_currentUnit);
}

paf::job::JobQueue *ImeFramework::GetPredictionJobQueue()
{
	return m_predictionJobQueue;
}

int ImeFramework::GetDicWords(SceUInt64 language, void *outWords)
{
	int langId = 0;
	SceUInt64 mask = language;
	for (int i = 0; i < 64; ++i) {
		if (mask & 1) {
			langId = i + 1;
			break;
		}
		mask >>= 1;
	}

	int dicId = ImeResolveDictionaryId(langId, 0);
	ImeDictionaryBase *dic;
	int err = LoadUnitDictionary(&dic, dicId, 8, 8);
	if (err < 0)
		return err;

	err = dic->BeginGetWords();
	if (err == static_cast<int>(0x80100781))
		return 0;
	if (err < 0)
		return err;

	int count = 0;
	uint8_t *dst = static_cast<uint8_t *>(outWords);
	for (;;) {
		err = dic->GetNextWord(dst);
		if (err == static_cast<int>(0x80100781))
			return count;
		if (err < 0)
			return err;
		++count;
		dst += 104;
	}
}

void ImeFramework::SetEventListener(ImePluginEventListener *listener)
{
	m_keyListener.m_listener = listener;
}


int ImeFramework::AddDicWord(SceUInt64 language, void *word)
{
	int langId = 0;
	SceUInt64 mask = language;
	for (int i = 0; i < 64; ++i) {
		if (mask & 1) {
			langId = i + 1;
			break;
		}
		mask >>= 1;
	}

	int dicId = ImeResolveDictionaryId(langId, 0);
	ImeDictionaryBase *dic;
	int err = LoadUnitDictionary(&dic, dicId, 8, 8);
	if (err < 0)
		return err;

	int res = dic->AddWord(word);
	dic->FlushSync();
	m_unitPool->DeactivateAllExcept(NULL);
	return res;
}

int ImeFramework::DeleteDicWord(SceUInt64 language, void *word)
{
	int langId = 0;
	SceUInt64 mask = language;
	for (int i = 0; i < 64; ++i) {
		if (mask & 1) {
			langId = i + 1;
			break;
		}
		mask >>= 1;
	}

	int dicId = ImeResolveDictionaryId(langId, 0);
	ImeDictionaryBase *dic;
	int err = LoadUnitDictionary(&dic, dicId, 8, 8);
	if (err < 0)
		return err;

	int res = dic->DeleteWord(word);
	dic->FlushSync();
	m_unitPool->DeactivateAllExcept(NULL);
	return res;
}

int ImeFramework::ReplaceDicWord(SceUInt64 language, void *oldWord, void *newWord)
{
	int langId = 0;
	SceUInt64 mask = language;
	for (int i = 0; i < 64; ++i) {
		if (mask & 1) {
			langId = i + 1;
			break;
		}
		mask >>= 1;
	}

	int dicId = ImeResolveDictionaryId(langId, 0);
	ImeDictionaryBase *dic;
	int err = LoadUnitDictionary(&dic, dicId, 8, 8);
	if (err < 0)
		return err;

	int res = dic->ReplaceWord(oldWord, newWord);
	dic->FlushSync();
	m_unitPool->DeactivateAllExcept(NULL);
	return res;
}

int ImeFramework::ClearLearningDic()
{
	OnDicReload1();
	m_unitPool->DeactivateAllExcept(NULL);
	m_symbols->LoadFromResource();
	return ImeClearLearningDictionary();
}

int ImeFramework::ClearUserDic()
{
	OnDicReload1();
	m_unitPool->DeactivateAllExcept(NULL);
	return ImeClearUserDictionary();
}

void ImeFramework::BeginOpen(ImeUnit *unit)
{
	unit->BeginOpenAnim(m_scene);
	paf::common::SharedPtr<paf::job::JobItem> job(
		new (g_imeHeap) ImeUnitPreparationJobItem(this, unit));
	m_setupJobQueue->Enqueue(job);
	if (m_openParam.focusShown != 0)
		paf::Framework::Instance()->GetEnvironmentInstance()->ShowFocus(-1);
	unit->Activate();
	if (m_hidKeyboard != NULL)
		m_hidKeyboard->SetCallback(HidEventCallback, this, m_config, unit);
}

void ImeFramework::FinishClose()
{
	if (m_state != 2)
		return;

	if (m_predictionJobQueue->NumItems() != 0) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new (g_imeHeap) ImeJobQueueEmptyWaitJobItem(
				this, m_predictionJobQueue, false));
		paf::job::JobQueue::default_queue->Enqueue(job);
		return;
	}

	if (m_scene != NULL) {
		ScePafWidget_B4A4660B(m_scene->m_env, true, -1, false);
		ScePafWidget_164BFFA5(m_scene, 4064);
		m_scene->m_keycode_capture = false;
		m_candidateView->SetActive(false);
		m_unitPool->DeactivateAll();
		ImeCandidateView::Destroy();
		m_candidateView = NULL;
		m_plugin->PageCloseAll();
		m_scene = NULL;
		m_dummyFocusPlane = NULL;
	}
	m_state = 3;
}

void ImeFramework::SwitchUnit(ImeUnit *unit)
{
	if (m_state != 1)
		return;

	m_currentUnit = unit;
	unit->Activate();
	m_config->SetLastUnit(static_cast<int>(unit->m_ui->m_lang.value));

	paf::common::SharedPtr<paf::job::JobItem> job(
		new (g_imeHeap) ImeUnitPreparationJobItem(this, unit));
	m_setupJobQueue->Enqueue(job);

	if (m_hidKeyboard != NULL) {
		m_hidKeyboard->Stop();
		m_hidKeyboard->SetCallback(HidEventCallback, this, m_config, m_currentUnit);
	}
}

void ImeFramework::SendUnitInitEvents(int eventId)
{
	ImeUnitEvent ev;
	ev.type = static_cast<SceUInt32>(eventId);
	ev.code = 0;
	ev.mode = 1;
	ev.option = 0;
	ev.state = 1;
	ev.flags = 0;
	m_currentUnit->PushUnitEvent(&ev);

	ev.mode = 2;
	m_currentUnit->PushUnitEvent(&ev);
}

void ImeFramework::SwitchUnitAndOpen(ImeServiceOpenParam *param, bool isOpen)
{
	ImeConfigInterface *config = m_config;
	int focusSetting = 0;
	config->GetValue(0, 2, &focusSetting);

	bool allowFocus = false;
	if (focusSetting != 0 && (param->option & 2) == 0 && param->type == 0)
		allowFocus = true;
	m_allowFocus = allowFocus;
	m_enableKeyInput = true;
	m_focusShown = true;
	m_candidateView->ClearEntries();

	m_unitPool->BuildSupportedUnits(param->supportedLanguages, param->languagesForced,
					param->type, config);
	m_hidKeyboard->m_keyboard.Prepare(m_config, this);

	/* a keyboard typed recently: open in the keyboard's language */
	bool hidActive = m_hidKeyboard->IsRecentEvent();
	ImeLanguageDescriptor hidLang(m_hidKeyboard->m_keyboard.m_lastLang);
	const ImeLanguageDescriptor &hidUnitLang = m_unitPool->ResolveLanguage(hidLang);

	/* the keyboard's language has no unit of its own here */
	bool hidLangMissing = false;
	if (hidUnitLang.GetLanguageId() != hidLang.GetLanguageId() ||
	    (m_openParam.type != 0 && m_openParam.type != 4))
		hidLangMissing = true;
	if (!hidLangMissing && hidUnitLang.GetLanguageId() == hidLang.GetLanguageId() &&
	    hidUnitLang.GetLanguageId() == 41) {
		bool subModeDiffers = false;
		if (hidUnitLang.GetSubMode() != hidLang.GetSubMode())
			subModeDiffers = true;
		hidLangMissing = subModeDiffers;
	}
	m_hidKeyboard->SetKeymapEnabled(hidLangMissing);

	ImeLanguageDescriptor activeReq(0);
	if (hidActive)
		activeReq = hidLang;
	else
		activeReq.value = static_cast<uint32_t>(config->GetLastUnit());

	const ImeLanguageDescriptor &resolved = m_unitPool->ResolveLanguage(activeReq);
	if (resolved.GetLanguageId() != 0)
		m_config->SetLastUnit(static_cast<int>(resolved.value));

	ImeLanguageDescriptor prevLang(0);
	if (m_currentUnit != NULL)
		prevLang = m_currentUnit->m_ui->m_lang;

	ImeUnit *unit = m_unitPool->GetOrCreateUnit(resolved);
	m_currentUnit = unit;

	paf::math::v4 zeroPos(0.0f, 0.0f, 0.0f, 1.0f);
	unit->m_ui->m_root->SetPos(zeroPos);
	m_caret = 0;
	m_aborted = false;
	m_state = 0;

	if (prevLang.value != unit->m_ui->m_lang.value && prevLang.value != 0) {
		ImeUnit *oldUnit = m_unitPool->GetOrCreateUnit(prevLang);
		oldUnit->BindCandidateEvents(false);
	}

	unit->ActivateAndBindCandidateEvents();

	if (IsKeyInputActive() && CheckSdkVersion()) {
		unit->m_ui->UpdateCandidateLayout(0);
	} else if (resolved.GetInputMethod() == 7) {
		m_candidateView->ApplyLayout(3);
		m_candidateView->ShowButtonGroup(2);
	} else {
		m_candidateView->ApplyLayout(0);
		m_candidateView->ShowButtonGroup(0);
		if (hidActive) {
			unit->m_ui->UpdateCandidateLayout(1);
			m_keyboardActive = true;
		} else {
			unit->m_ui->UpdateCandidateLayout(0);
		}
	}

	if (isOpen) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new (g_imeHeap) ImeOpenAnimationJobItem(this, unit));
		m_setupJobQueue->Enqueue(job);
	} else {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new (g_imeHeap) ImeUnitPreparationJobItem(this, unit));
		m_setupJobQueue->Enqueue(job);
		if (m_openParam.focusShown != 0)
			paf::Framework::Instance()->GetEnvironmentInstance()->ShowFocus(-1);
		unit->Activate();
		if (m_hidKeyboard != NULL) {
			m_hidKeyboard->Stop();
			m_hidKeyboard->SetCallback(HidEventCallback, this, m_config,
						   m_currentUnit);
		}
	}
}

void ImeFramework::Open(ImeServiceOpenParam *param)
{
	if (m_state != 3)
		return;

	if (m_smallMemory == true) {
		switch (param->type) {
		case 1:
		case 2:
		case 3:
		case 256:
		case 259:
		case 260:
		case 261:
			break;
		default:
			return;
		}
	}

	m_openParam = *param;
	SceUInt32 type = m_openParam.type;
	if (type == 257)
		type = 4;
	else if (type == 258)
		type = 5;
	m_openParam.type = type;

	int appSwap;
	bool swap = (sceAppMgrAppParamGetInt(m_openParam.pid, 16, &appSwap) >= 0) &&
		    ((ScePafMisc_9CB5D72E() == 0 && appSwap == 1) ||
		     (ScePafMisc_9CB5D72E() == 1 && appSwap == 0));
	m_enterButtonSwap = swap;

	OpenScene();
	m_preedit.ZeroBuffer();
	m_keyboardActive = false;

	m_candidateView->UpdateRect(m_cursorPos, IsAssistanceEnabled() ? 1 : 0);
	SwitchUnitAndOpen(&m_openParam, true);

	if (m_currentUnit->m_ui->m_lang.GetInputMethod() == 7)
		m_candidateView->ShowButtonGroup(2);
	else
		m_candidateView->ShowButtonGroup(0);

	ScePafWidget_42C5A4D4(m_scene, 1, 0);
	m_keyListener.SendStructEvent(SCE_IME_EVENT_OPEN, m_cursorPos);
	ScePafWidget_B4A4660B(m_scene->m_env, true, -1, false);
	ScePafWidget_21125870(m_scene, 4064);
	m_scene->m_keycode_capture = true;

	if (m_enterButtonSwap) {
		ScePafWidget_21125870(m_scene, 16);
		ScePafWidget_164BFFA5(m_scene, 32);
	}

	paf::Plugin *impose = paf::Plugin::Find("impose_plugin");
	if (impose != NULL) {
		ImposePluginInterface *iface =
			reinterpret_cast<ImposePluginInterface *>(impose->GetInterface(1));
		if (iface != NULL)
			iface->lockTouchEmulation();
	}
	m_candidateView->SetActive(true);
}

void ImeFramework::Update(ImeServiceOpenParam *param)
{
	CloseSceneImmediate();
	m_openParam = *param;
	SceUInt32 type = m_openParam.type;
	if (type == 257)
		type = 4;
	else if (type == 258)
		type = 5;
	m_openParam.type = type;

	int appSwap;
	bool swap = (sceAppMgrAppParamGetInt(m_openParam.pid, 16, &appSwap) >= 0) &&
		    ((ScePafMisc_9CB5D72E() == 0 && appSwap == 1) ||
		     (ScePafMisc_9CB5D72E() == 1 && appSwap == 0));
	m_enterButtonSwap = swap;

	bool reopen = false;
	if (param->type == 259) {
		if (m_scene != NULL) {
			ScePafWidget_B4A4660B(m_scene->m_env, true, -1, false);
			ScePafWidget_164BFFA5(m_scene, 4064);
			m_scene->m_keycode_capture = false;
			m_candidateView->SetActive(false);
			m_unitPool->DeactivateAll();
			ImeCandidateView::Destroy();
			m_candidateView = NULL;
			m_plugin->PageCloseAll();
			m_scene = NULL;
			m_dummyFocusPlane = NULL;
		}
		OpenScene();
		reopen = true;
	}

	m_candidateView->UpdateRect(m_cursorPos, IsAssistanceEnabled() ? 1 : 0);
	m_candidateView->ShowButtonGroup(0);
	m_keyListener.SendStructEvent(SCE_IME_EVENT_OPEN, m_cursorPos);
	ScePafWidget_B4A4660B(m_scene->m_env, true, -1, false);
	SwitchUnitAndOpen(&m_openParam, reopen);
	ScePafWidget_42C5A4D4(m_scene, 1, 0);

	if (m_enterButtonSwap) {
		ScePafWidget_21125870(m_scene, 16);
		ScePafWidget_164BFFA5(m_scene, 32);
	}
}

void ImeFramework::Close()
{
	if (m_state == 3 || m_state == 2)
		return;

	m_state = 2;
	CloseSceneImmediate();

	for (paf::list<ImeDictionaryBase *>::iterator it = m_dicCacheList.begin();
	     it != m_dicCacheList.end(); ++it) {
		(*it)->Close();
	}

	if (m_symbols != NULL) {
		m_symbols->Flush();
		m_symbols->CloseList();
	}

	paf::Plugin *impose = paf::Plugin::Find("impose_plugin");
	if (impose != NULL) {
		ImposePluginInterface *iface =
			reinterpret_cast<ImposePluginInterface *>(impose->GetInterface(1));
		if (iface != NULL)
			iface->unlockTouchEmulation();
	}

	if (m_scene != NULL && m_scene->m_hold_count <= 0)
		m_currentUnit->BeginCloseAnim(m_scene, new ImeCloseAnimListener(this));
}

void ImeFramework::SetCaret(unsigned int caret)
{
	if (m_state != 1 || m_uiController->IsBusy())
		return;

	if (caret <= GetPreedit()->Length() && m_caret != caret) {
		m_caret = caret;
		if (m_currentUnit->m_started)
			m_currentUnit->m_ui->OnOpen();
	}
}

void ImeFramework::UpdateCursorPos(const uint32_t *pos)
{
	if (m_cursorPos[0] != pos[0] || m_cursorPos[1] != pos[1] ||
	    m_cursorPos[2] != pos[2] || m_cursorPos[3] != pos[3]) {
		m_cursorPos[0] = pos[0];
		m_cursorPos[1] = pos[1];
		m_cursorPos[2] = pos[2];
		m_cursorPos[3] = pos[3];
		m_keyListener.SendStructEvent(SCE_IME_EVENT_CHANGE_SIZE, m_cursorPos);
	}
}

bool ImeFramework::IsOpen() const
{
	if (m_state == 1)
		return !m_uiController->IsBusy();
	return false;
}

void ImeFramework::SetVisible(bool visible)
{
	m_visible = visible;
	if (m_state == 1 && !m_uiController->IsBusy()) {
		if (m_currentUnit->m_started)
			m_currentUnit->m_ui->OnVisibleChanged(visible);
	}
}

void ImeFramework::SetText(int action)
{
	if (m_state == 1 && !m_uiController->IsBusy()) {
		if (action == 1) {
			m_caret = 0;
			m_preedit.ZeroBuffer();
		} else if (action == 2) {
			CommitCurrent();
		} else {
			ImeFailAbort();
		}
		if (m_currentUnit->m_started)
			m_currentUnit->m_ui->OnPreeditSubmitted();
	}
}

int ImeFramework::RequestUnitChange(const ImeLanguageDescriptor &lang)
{
	const ImeLanguageDescriptor &resolved = m_unitPool->ResolveLanguage(lang);
	uint32_t curVal = 0;
	if (m_currentUnit != NULL)
		curVal = m_currentUnit->m_ui->m_lang.value;

	if (curVal == resolved.value)
		return 2;
	if (m_setupJobQueue->NumItems() != 0)
		return 1;

	m_keyboardActive = true;
	if (m_hidKeyboard->IsKeymapEnabled() == true)
		return 2;

	ImeUnit *nextUnit = m_unitPool->GetOrCreateUnit(resolved);
	if (curVal != nextUnit->m_ui->m_lang.value && curVal != 0) {
		m_currentUnit->Deactivate();
		m_currentUnit->BindCandidateEvents(false);
	}
	nextUnit->BindCandidateEvents(true);

	paf::math::v4 zeroPos(0.0f, 0.0f, 0.0f, 1.0f);
	nextUnit->m_ui->m_root->SetPos(zeroPos);
	SwitchUnit(nextUnit);
	ShowDummyFocus();
	nextUnit->m_ui->UpdateCandidateLayout(1);
	return 0;
}

void ImeFramework::OnHidKeyEvent(const void *event)
{
	const ImeHidKeyEvent *ev = static_cast<const ImeHidKeyEvent *>(event);
	ImeUnit *unit = m_currentUnit;
	if (unit == NULL || m_uiController == NULL || m_hidKeyboard == NULL)
		return;
	if (m_uiController->IsBusy())
		return;
	if (ev->imeKeyCode == 0x1004C)
		return;

	if (m_hidKeyboard->m_keyboard.HasKeyboard()) {
		if (!m_keyboardActive) {
			ImeUnitUi *ui = unit->m_ui;
			m_keyboardActive = true;
			ui->UpdateCandidateLayout(1);
		}
		m_focusShown = false;
	}

	if (m_hidKeyboard->IsKeymapEnabled() == true &&
	    m_currentUnit->m_ui->GetInputMethodMode() == 1) {
		ImeUnitEvent unitEv;
		unitEv.type = 0x10049;
		unitEv.code = 0;
		unitEv.mode = 1;
		unitEv.option = 0;
		unitEv.state = 2;
		unitEv.flags = 1;
		m_currentUnit->PushUnitEvent(&unitEv);

		unitEv.mode = 2;
		unitEv.flags = 0;
		m_currentUnit->PushUnitEvent(&unitEv);
	}

	if (ev->keyAction == 0) {
		if ((ev->keyFlags & 0x40) != 0 ||
		    (ev->charCode != -1 && ev->charCode != 0)) {
			ImeUnitEvent unitEv;
			unitEv.type = 0x10001;
			unitEv.code = 0;
			unitEv.mode = 1;
			unitEv.option = 0;
			unitEv.state = 2;
			unitEv.flags = 1;
			m_currentUnit->PushUnitEvent(&unitEv);

			unitEv.type = static_cast<SceUInt32>(ev->imeKeyCode);
			unitEv.code = 0;
			unitEv.mode = 2;
			unitEv.option = 0;
			unitEv.state = 2;
			unitEv.flags = 0;
			m_currentUnit->PushUnitEvent(&unitEv);
		} else {
			ImeUnitEvent unitEv;
			unitEv.type = static_cast<SceUInt32>(ev->imeKeyCode);
			unitEv.code = 0;
			unitEv.mode = 1;
			unitEv.option = 0;
			unitEv.state = 2;
			unitEv.flags = 1;
			m_currentUnit->PushUnitEvent(&unitEv);

			unitEv.type = static_cast<SceUInt32>(ev->imeKeyCode);
			unitEv.code = 0;
			unitEv.mode = 2;
			unitEv.option = 0;
			unitEv.state = 2;
			unitEv.flags = 0;
			m_currentUnit->PushUnitEvent(&unitEv);
		}

		if (ev->charCode != -1 && ev->charCode != 0) {
			ImeUnitEvent unitEv;
			unitEv.type = static_cast<SceUInt32>(ev->charCode);
			unitEv.code = 0;
			unitEv.mode = 1;
			unitEv.option = 0;
			unitEv.state = 2;
			unitEv.flags = 1;
			m_currentUnit->PushUnitEvent(&unitEv);

			unitEv.type = static_cast<SceUInt32>(ev->charCode);
			unitEv.code = 0;
			unitEv.mode = 2;
			unitEv.option = 0;
			unitEv.state = 2;
			unitEv.flags = 0;
			m_currentUnit->PushUnitEvent(&unitEv);
		}
	}
}

void ImeFramework::Initialize(paf::Plugin *plugin)
{
	if (g_imeFramework == NULL) {
		g_imeHeap = plugin->m_private_heap;
		g_imeStringHeap = new (g_imeHeap) paf::memory::HeapAllocator(
			g_imeStringHeapBuffer, sizeof(g_imeStringHeapBuffer),
			"SceImeString", NULL);
		g_imeFramework = new (g_imeHeap) ImeFramework(plugin);
	}
}

void ImeFramework::Terminate()
{
	if (g_imeFramework != NULL)
		delete g_imeFramework;
	g_imeFramework = NULL;
	if (g_imeStringHeap != NULL)
		delete g_imeStringHeap;
	g_imeStringHeap = NULL;
}
