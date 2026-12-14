#include "ime_unit.h"
#include "ime_framework.h"
#include "ime_candidate_widget.h"
#include "ime_resource.h"
#include "ime_ui.h"
#include "ime_touch.h"
#include <common/main_thread_call_list.h>
#include <graphics/surface/surface.h>
#include <kernel.h>
#include <math/using_vectormath/v4.h>
#include <stdlib.h>
#include <string.h>
#include <timer/timer.h>
#include <widget/core/animlistener.h>

extern "C" int32_t ScePafMisc_9CB5D72E(void);

namespace {

static const int s_widgetEventIds[5] = {
	0x1000B,
	0x1000D,
	0x1000C,
	0x1000F,
	0x10010,
};

class ImeUnitAnimListener : public paf::ui::AnimListener {
public:
	ImeUnitAnimListener(paf::Timer *t, paf::ui::Widget *w, bool opening,
			    ImeAnimFinishCallback *next)
		: paf::ui::AnimListener(t, w, NULL, NULL, NULL),
		  m_opening(opening),
		  m_next(next)
	{
	}

	virtual ~ImeUnitAnimListener()
	{
	}

	virtual void OnTick(void *tick_context, void *user_context)
	{
		float t;
		if (m_opening)
			t = m_timer->m_mapped_x;
		else
			t = 1.0f - m_timer->m_mapped_x;
		float inv = 1.0f - t;

		float alpha;
		if (m_opening) {
			alpha = (m_timer->m_state != paf::Timer::State_Standby)
					? (m_timer->m_curr * m_timer->m_total_inv)
					: 0.0f;
		} else {
			alpha = 1.0f - ((m_timer->m_state != paf::Timer::State_Standby)
						? (m_timer->m_curr * m_timer->m_total_inv)
						: 0.0f);
		}

		m_widget->SetMetaAlpha(alpha);
		paf::math::v4 pos(0.0f, inv * -360.0f, inv * 0.0f, 1.0f);
		paf::math::v4 rot(inv * -0.7f, 0.0f, 0.0f, 0.0f);
		m_widget->SetRot(rot, 0, NULL, paf::ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);
		m_widget->SetPos(pos);
	}

	virtual void OnFinish(void *tick_context, void *user_context)
	{
		if (m_opening) {
			m_widget->SetMetaAlpha(1.0f);
			paf::math::v4 pos(0.0f, 0.0f, 0.0f, 1.0f);
			m_widget->SetPos(pos);
			paf::math::v4 rot(0.0f, 0.0f, 0.0f, 0.0f);
			m_widget->SetRot(rot, 0, NULL, paf::ui::Widget::ANIM_ROT, 0, 0.0f, NULL,
					 NULL);
		} else {
			m_widget->SetMetaAlpha(0.0f);
			paf::math::v4 pos(0.0f, -360.0f, 0.0f, 1.0f);
			m_widget->SetPos(pos);
			m_widget->Hide(0.0f, 0.0f);
			m_next->OnFinish(0);
		}
	}

	bool m_opening;
	ImeAnimFinishCallback *m_next;
};

class ImeUnitOverlayTimerListener : public paf::ui::EventListener {
public:
	ImeUnitOverlayTimerListener(ImeUnit *unit) : m_unit(unit)
	{
	}

	virtual ~ImeUnitOverlayTimerListener()
	{
	}

	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		ImeUnit *unit = m_unit;
		if (unit->m_candidateOverlay != NULL) {
			unit->m_candidateOverlay->DestroyWidget();
			unit->m_candidateOverlay = NULL;
			unit = m_unit;
		}
		unit->NotifyUnitButtons(true);
		return 0;
	}

	ImeUnit *m_unit;
};

static SceUInt64 s_lastKeyEventTime;
static uint8_t s_abortEventLoop = 0;

static void UnitMainThreadPollCallback(void *userData)
{
	ImeUnit *unit = static_cast<ImeUnit *>(userData);
	unit->ProcessEventQueue();
}

} // namespace

ImeUnitUi::ImeUnitUi()
	: m_root(NULL), m_lang(0), m_panel(NULL), m_framework(NULL),
	  m_candidateLayoutMode(0)
{
}

ImeUnitUi::~ImeUnitUi()
{
}

paf::ui::Widget *ImeUnitUi::GetRoot()
{
	return m_root;
}

void ImeUnitUi::AddPanel(ImeUnitPanel *panel)
{
	m_panels.push_back(panel);
}

void ImeUnitUi::RemovePanel(ImeUnitPanel *panel)
{
	for (paf::list<ImeUnitPanel *>::iterator it = m_panels.begin(); it != m_panels.end();
	     ++it) {
		if (*it == panel) {
			m_panels.erase(it);
			return;
		}
	}
}

__attribute__((noinline)) void ImeUnitUi::PrefetchPanelTextures()
{
	for (paf::list<ImeUnitPanel *>::iterator it = m_panels.begin(); it != m_panels.end();
	     ++it)
		ImePrefetchPanelTextures(*it, ImeGetCandidateView()->GetPredictionJobQueue());
}

void ImeUnitUi::OnPreeditSubmitted()
{
}

void ImeUnitUi::OnVisibleChanged(bool visible)
{
}

int ImeUnitUi::GetUnitClass()
{
	return 1;
}

int ImeUnitUi::GetInputMethodMode()
{
	return 0;
}

ImeUnitPanel *ImeUnitUi::SwitchPanel(ImeUnitPanel *panel)
{
	ImeUnitPanel *prev = NULL;
	ImeUnitPanel *cur = m_panel;
	if (cur != panel) {
		if (cur != NULL) {
			ImeDestroyPanelWidgets(cur);
			cur = m_panel;
		}
		prev = cur;
		m_panel = panel;
		cur = panel;
		if (panel != NULL) {
			ImeBuildPanelTree(panel, false);
			cur = m_panel;
		}
	}
	g_activePanel = cur;
	return prev;
}

void ImeUnitUi::BeginOpenAnimation(paf::ui::Widget *widget)
{
	widget->KillAnim(0x1000D);
	int layoutMode = m_candidateLayoutMode;
	widget->Show(0xff, NULL, NULL, 0.0f);
	if (layoutMode != 0 && m_panel != NULL && m_lang.GetInputMethod() != 7) {
		ImeCandidateView *cand = ImeCandidateView::GetInstance();
		cand->ApplyLayout(3);
		cand->ShowButtonGroup(0);
		cand->HideKeyPreview();
		m_panel->HidePanel();
	}
	widget->SetMetaAlpha(0.0f);
	paf::math::v4 startPos(0.0f, -360.0f, 0.0f, 1.0f);
	widget->SetPos(startPos);

	ImeUnitAnimListener *listener = new (ImeGetHeap()) ImeUnitAnimListener(
		new (ImeGetHeap()) paf::Timer(200.0f, 4, 0, -1, NULL), widget, true, NULL);
	widget->SetAnimListener(0x1000D, listener, 0);
}

void ImeUnitUi::BeginCloseAnimation(paf::ui::Widget *widget, ImeAnimFinishCallback *next)
{
	widget->KillAnim(0x1000D);
	ImeUnitAnimListener *listener = new (ImeGetHeap()) ImeUnitAnimListener(
		new (ImeGetHeap()) paf::Timer(250.0f, 2, 0, -1, NULL), widget, false, next);
	widget->SetAnimListener(0x1000E, listener, 0);
}

void ImeUnitUi::UpdateCandidateLayout(int mode)
{
	m_candidateLayoutMode = mode;
	if (m_panel == NULL)
		return;
	if (!m_framework->CheckSdkVersion())
		return;

	ImeCandidateView *cand = ImeCandidateView::GetInstance();
	if (m_lang.GetInputMethod() == 7) {
		cand->ApplyLayout(3);
		cand->ShowButtonGroup(2);
		cand->SetKeyboardActive(true);
		cand->HideKeyboardToggleButton();
		return;
	}

	if (m_framework->IsKeyInputActive()) {
		cand->ApplyLayout(3);
		cand->ShowButtonGroup(0);
		cand->HideKeyPreview();
		m_panel->HidePanel();
		cand->SetKeyboardActive(false);
		if (m_framework->GetFocusShown() == 1)
			cand->ShowKeyboardToggleButton(NULL);
	} else {
		cand->ApplyLayout(0);
		cand->ShowButtonGroup(0);
		m_panel->ShowPanel();
		cand->SetKeyboardActive(true);
		cand->HideKeyboardToggleButton();
	}
}

__attribute__((noinline)) ImeCandidateView *ImeGetCandidateView()
{
	return ImeCandidateView::GetInstance();
}

ImeLanguageDescriptor &ImeLanguageDescriptor::Build(SceUInt64 languages, SceUInt32 inputMethod,
						    SceUInt32 subMode)
{
	int langId = 0;
	for (int bit = 0; bit < 64; ++bit) {
		if ((languages & 1ULL) != 0) {
			langId = bit + 1;
			break;
		}
		languages >>= 1;
	}
	if (langId == 0)
		langId = 0;

	uint32_t methodBits;
	switch (inputMethod) {
	default:
		methodBits = (inputMethod & 0x3Fu) << 20;
		break;
	case 256:
	case 261:
		methodBits = 6u << 20;
		break;
	case 4:
		methodBits = 4u << 20;
		break;
	case 5:
		methodBits = 5u << 20;
		break;
	case 259:
		methodBits = 7u << 20;
		break;
	case 260:
		methodBits = 8u << 20;
		break;
	case 3:
		methodBits = 3u << 20;
		break;
	}

	uint32_t subModeIdx = 1;
	for (int i = 0; i < 8; ++i) {
		if ((subMode >> i) == 1u)
			subModeIdx = static_cast<uint32_t>(i + 1);
	}

	value = (static_cast<uint32_t>(langId & 0x3F) << 26) | methodBits |
		(subModeIdx & 0xFFFFFu);
	return *this;
}

__attribute__((noinline)) uint32_t ImeLanguageDescriptor::GetLanguageId() const
{
	return value >> 26;
}

uint32_t ImeLanguageDescriptor::GetInputMethod() const
{
	return (value >> 20) & 0x3F;
}

uint32_t ImeLanguageDescriptor::GetSubMode() const
{
	return value & 0xFFFFF;
}

ImeUnit::ImeUnit(ImeUnitUi *ui)
	: m_ui(ui), m_candidateOverlay(NULL),
	  m_started(false), m_visible(false), m_boundEvents(false)
{
	m_autodelete = false;
}

ImeUnit::~ImeUnit()
{
	BindCandidateEvents(false);
	if (m_ui != NULL) {
		delete m_ui;
		m_ui = NULL;
	}
}

void ImeUnit::SetRoot(paf::ui::Widget *root)
{
	m_ui->m_root = root;
}

void ImeUnit::BindCandidateEvents(bool enable)
{
	if (enable == m_boundEvents)
		return;

	m_boundEvents = enable;
	if (enable) {
		s_lastKeyEventTime = sceKernelGetProcessTimeWide();
		paf::ui::Widget *panel = ImeCandidateView::GetInstance()->m_headerText;
		for (int i = 0; i < 5; ++i)
			panel->AddEventListener(s_widgetEventIds[i], this, false);
		m_ui->Prepare();
		panel->m_hit_detect_mode = 2;
		panel->m_hit_detect_b_mode = 2;
	} else {
		m_ui->Release();
		if (m_ui->m_root != NULL) {
			paf::ui::Widget *panel = ImeCandidateView::GetInstance()->m_headerText;
			if (panel != NULL) {
				for (int i = 0; i < 5; ++i)
					panel->DeleteEventListener(s_widgetEventIds[i], this);
			}
		}
		if (m_candidateOverlay != NULL) {
			m_candidateOverlay->DestroyWidget();
			m_candidateOverlay = NULL;
		}
	}
}

void ImeUnit::SetVisibleFlag(bool visible)
{
	if (visible == m_visible)
		return;

	if (visible) {
		m_ui->OnFocusEnable();
		m_visible = visible;
	} else {
		m_visible = false;
		m_ui->OnFocusDisable();
	}
}

int ImeUnit::RefreshFocus()
{
	m_ui->OnFocusDisable();
	m_ui->OnFocusEnable();
	m_visible = true;
	return 1;
}

void ImeUnit::ActivateAndBindCandidateEvents()
{
	if (m_boundEvents) {
		m_ui->Release();
		if (m_ui->m_root != NULL) {
			paf::ui::Widget *panel = ImeCandidateView::GetInstance()->m_headerText;
			if (panel != NULL) {
				for (int i = 0; i < 5; ++i)
					panel->DeleteEventListener(s_widgetEventIds[i], this);
			}
		}
		if (m_candidateOverlay != NULL) {
			m_candidateOverlay->DestroyWidget();
			m_candidateOverlay = NULL;
		}
	}

	m_boundEvents = true;
	s_lastKeyEventTime = sceKernelGetProcessTimeWide();
	paf::ui::Widget *panel = ImeCandidateView::GetInstance()->m_headerText;
	for (int i = 0; i < 5; ++i)
		panel->AddEventListener(s_widgetEventIds[i], this, false);
	m_ui->Prepare();
	panel->m_hit_detect_mode = 2;
	panel->m_hit_detect_b_mode = 2;
}

void ImeSetAbortEventLoop(bool abort)
{
	s_abortEventLoop = abort;
}

void ImeUnit::ProcessEventQueue()
{
	if (!m_visible || !m_started)
		return;

	ImeUnitPanel *panel = m_ui->m_panel;
	if (panel != NULL)
		ImeFlushPanelQueue(panel);

	s_abortEventLoop = 0;
	for (;;) {
		paf::list<ImeUnitEvent>::iterator it = m_eventQueue.begin();
		if (it == m_eventQueue.end())
			break;
		ImeUnitEvent &ev = *it;
		if (m_ui->m_lang.GetLanguageId() == 14 || m_ui->m_lang.GetLanguageId() == 16 ||
		    m_ui->m_lang.GetLanguageId() == 17 || m_ui->m_lang.GetLanguageId() == 41 ||
		    m_ui->m_lang.GetLanguageId() == 42) {
			int state = ImeGetCandidateView()->GetOpenCloseState();
			if (ev.type == 32 || ev.type == 12288) {
				int animState = ImeGetCandidateView()->GetAnimState();
				if (state == 0)
					return;
				if (state == 1 && animState == 0) {
					SceUInt64 dt = (sceKernelGetProcessTimeWide() -
							s_lastKeyEventTime) /
						       1000;
					if (dt < 3000)
						return;
				} else if (state == 2 && animState == 0) {
					SceUInt64 dt = (sceKernelGetProcessTimeWide() -
							s_lastKeyEventTime) /
						       1000;
					if (dt < 80)
						return;
				}
				ImeGetCandidateView()->SetMode(3);
			} else if (state == 2) {
				ImeGetCandidateView()->SetMode(3);
			}
		}

		if (s_abortEventLoop == 1 || !m_visible || !m_started)
			return;

		if (ev.type != 0) {
			if (ev.state != 0 ||
			    ImeHasPanelButtonCode(m_ui->m_panel, static_cast<int>(ev.type))) {
				ImePanelKeyHandler *handler = panel->m_keyHandler;
				if (handler != NULL) {
					if (ev.state == 2) {
						m_ui->UpdateCandidateLayout(1);
					} else {
						m_ui->m_framework->DisableHidKeyboard();
					}
					if (ev.state == 2)
						m_ui->m_framework->ShowDummyFocus();

					if (ev.type == 0x10014) {
						ev.type = 0;
						ev.mode = 0;
					} else {
						switch (ev.mode) {
						case 1:
							handler->OnKeyPress(&ev);
							break;
						case 2:
							handler->OnKeyRelease(&ev);
							break;
						case 4:
							handler->OnKeyLongPress(&ev);
							break;
						case 5:
							handler->OnKeyCancel(&ev);
							break;
						case 6:
							handler->OnKeyDoubleTap(&ev);
							break;
						default:
							break;
						}
						s_lastKeyEventTime = sceKernelGetProcessTimeWide();
						if (!m_started) {
							m_eventQueue.clear();
							return;
						}
						ev.type = 0;
						ev.mode = 0;
					}
				}
			} else {
				ev.type = 0;
				ev.mode = 0;
			}
		}
		m_eventQueue.pop_front();
	}
}

void ImeUnit::Start()
{
	if (!m_started) {
		m_started = true;
		paf::ui::Widget *panel = ImeGetCandidateView()->m_headerText;
		panel->m_hit_detect_b_mode = 0;
		panel->m_hit_detect_mode = 0;
		m_ui->PrefetchPanelTextures();
		m_ui->OnActivate();
		paf::common::MainThreadCallList::Register(UnitMainThreadPollCallback, this);
	}
}

void ImeUnit::Activate()
{
	m_eventQueue.clear();
	ImeCandidateView *cand = ImeGetCandidateView();
	paf::ui::Widget *panel = cand->m_headerText;
	cand->m_unitListener = this;
	panel->m_hit_detect_b_mode = 0;
	panel->m_hit_detect_mode = 0;
	g_activePanel = m_ui->m_panel;
}

void ImeUnit::Deactivate()
{
	if (m_started) {
		paf::common::MainThreadCallList::Unregister(UnitMainThreadPollCallback, this);
		m_started = false;
		m_ui->OnDeactivate();
		m_ui->m_candidateLayoutMode = 0;
		ImeCandidateView *view = ImeGetCandidateView();
		paf::ui::Widget *panel = view->m_headerText;
		view->m_unitListener = NULL;
		panel->m_hit_detect_b_mode = 2;
		panel->m_hit_detect_mode = 2;
		m_eventQueue.clear();
	}
}

void ImeUnit::PushUnitEvent(const ImeUnitEvent *ev)
{
	m_eventQueue.push_back(*ev);
	if (m_ui->m_panel != NULL && ev->state != 2)
		ImeDispatchPanelKeyEvent(m_ui->m_panel, ev);
}

int32_t ImeUnit::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	uint32_t port = static_cast<uint8_t>(e->GetDetail());
	paf::ui::Environment *env = ImeGetCandidateView()->m_headerText->m_env;
	paf::ui::TouchInfo *info = NULL;
	if (port < 8) {
		info = &env->m_touch_state[0][port];
		info->m_port = 0;
		info->m_id = static_cast<int32_t>(port);
	}
	paf::math::v4 hitPos = info->m_line_end;
	if (port < 2) {
		ImeTouchInputEvent touchEv;
		touchEv.type = static_cast<SceUInt32>(type);
		touchEv.port = port;
		touchEv.x = static_cast<int32_t>(hitPos.extract_x());
		touchEv.y = static_cast<int32_t>(hitPos.extract_y());
		g_touchTracker.HandleTouchEvent(static_cast<ImeUnitEventListener *>(this), &touchEv);
	}
	return 0;
}

void ImeUnit::BeginOpenAnim(paf::ui::Widget *root)
{
	m_ui->BeginOpenAnimation(root);
}

void ImeUnit::BeginCloseAnim(paf::ui::Widget *root, ImeAnimFinishCallback *next)
{
	m_ui->BeginCloseAnimation(root, next);
}

void ImeUnit::SwitchCandidatePanel(bool show, paf::Timer *timer,
				   paf::ui::AnimCB finCb, void *finData)
{
	if (show) {
		if (m_candidateOverlay == NULL) {
			paf::ui::Plane *plane =
				new (ImeGetHeap()) paf::ui::Plane(m_ui->m_root, NULL);
			paf::math::v4 pos(0.0f, -154.0f, 0.0f, 0.0f);
			plane->SetPos(pos);
			paf::math::v4 size(975.0f, 275.0f, 0.0f, 0.0f);
			plane->SetSize(size, NULL, 0x10004);
			plane->SetTexture(ImeResource::GetInstance()->GetTexture(0xE7AA76F5u));
			plane->SetParent(plane->m_parent, NULL, 5);
			plane->m_hit_detect_b_mode = 2;
			plane->m_hit_detect_mode = 2;
			m_candidateOverlay = plane;
			plane->SetMetaAlpha(0.0f);
		}
		m_candidateOverlay->SetMetaAlpha(1.0f, timer, 0x10003, 0, 0.0f, finCb, finData);
	} else if (m_candidateOverlay != NULL) {
		m_candidateOverlay->SetMetaAlpha(0.0f, timer, 0x10003, 0, 0.0f, NULL, NULL);
		float timeout = timer->GetCurrTime();
		ImeUnitOverlayTimerListener *listener =
			new (ImeGetHeap()) ImeUnitOverlayTimerListener(this);
		m_candidateOverlay->SetTimerListener(0x01000004, timeout, listener);
	}
}

/* the row's child at the index where it is a key button */
static ImeButton *GetRowButton(paf::ui::Widget *row, int index)
{
	if (row->GetChild(index) != NULL && row->GetChild(index)->IsInherit(ImeButton::TypeName()))
		return static_cast<ImeButton *>(row->GetChild(index));
	return NULL;
}

void ImeUnit::NotifyUnitButtons(bool active)
{
	int rowCount = static_cast<int>(m_ui->GetRoot()->m_children.size());
	for (int i = 0; i < rowCount; ++i) {
		paf::ui::Widget *row = m_ui->GetRoot()->GetChild(i);
		if (row == NULL)
			continue;
		int colCount = static_cast<int>(row->m_children.size());
		for (int j = 0; j < colCount; ++j) {
			ImeButton *btn = GetRowButton(row, j);
			if (btn != NULL && btn->m_desc.bgTexId != 0x84EFFA9Bu) {
				btn->EnableFocusEvent(active);
				if (active == true && btn->m_desc.keyCode == 0x10004)
					btn->SetFocus(
						static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
			}
		}
	}
}
