#include "ime_candidate_widget.h"

#include <common/main_thread_call_list.h>
#include <framework.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/drawobj/plane_obj.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/surface/surface.h>
#include <graphics/text/text_layout.h>
#include <graphics/text/text_style.h>
#include <kernel.h>
#include <math/ngp/v2.h>
#include <math/ngp/v3.h>
#include <math/ngp/v4.h>
#include <memory/heap_allocator.h>
#include <std/string.h>
#include <stdlib.h>
#include <string.h>
#include <timer/timer.h>
#include <vshbridge/vshbridge.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_scroll_bar.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>

#include "ime_candidate_list.h"
#include "ime_framework.h"

extern "C" int sce_paf_abs(int x);
#include "ime_resource.h"
#include "ime_ui.h"
#include "ime_unit.h"

namespace {

static const uint32_t s_titleListenerEvents[6] = {
	0x1000BU, 0x1000DU, 0x1000CU, 0x1000FU, 0x1000EU, 0x20004U,
};

struct CandidateButtonSlot {
	paf::graph::TextObj *textObj;
	uint32_t extra;
};

struct CandidateFocusQuery {
	int32_t dir;
	paf::ui::Widget *best;
};

class CandidateFocusSearchVisitor : public ImePanelButtonVisitorBase {
public:
	CandidateFocusSearchVisitor()
	{
	}

	virtual ~CandidateFocusSearchVisitor()
	{
	}

	virtual void Visit(ImeButton *button, void *userData) = 0;
};

static void MainThreadPollCallback(void *userData)
{
	ImeCandidateView *view = static_cast<ImeCandidateView *>(userData);
	if (view->m_sourceList != NULL && view->m_sourceList->FlushToView())
		view->m_panel->m_needsResetOnShow = false;
}

static inline paf::ui::EventCBListener *NewEventListener(paf::ui::HandlerCB cb, void *userData)
{
	return new paf::ui::EventCBListener(cb, userData);
}

static float ComputePanelBaseY()
{
	int32_t offset = 247;
	if (ImeGetCandidateView()->GetLayoutMode() == 3)
		offset = 0;
	return static_cast<float>(offset) + (-272.0f);
}

static inline void SetWidgetSizeZeroTimer(paf::ui::Widget *w, float width, float height,
				   int32_t animId = 0x10004)
{
	w->SetSize(paf::math::v4(width, height, 0.0f, 0.0f), NULL, animId, 0, 0.0f,
		   NULL, NULL);
}

static inline void SetWidgetPosZeroTimer(paf::ui::Widget *w, float x, float y,
				  int32_t animId = 0x10000)
{
	w->SetPos(paf::math::v4(x, y, 0.0f, 0.0f), NULL, animId, 0, 0.0f,
		  NULL, NULL);
}

static void SetWidgetColorZero(paf::ui::Widget *w)
{
	w->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10001, 0, 0.0f,
		    NULL, NULL);
}

static void SetWidgetColorWhite(paf::ui::Widget *w)
{
	w->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, 0x10001, 0, 0.0f,
		    NULL, NULL);
}

} // namespace

static inline paf::graph::DrawStyle MakeDrawStyle(uint32_t lighting)
{
	paf::graph::DrawStyle style;
	style.blend = 1;
	style.depth = 1;
	style.lighting = lighting;
	style.face_cull = 0;
	style.scissor = 0;
	style.deepen_color = 0;
	style.reduce_transparency = 0;
	style.surface_draw = 0;
	style.unused_bits = 0;
	return style;
}

class ImeKeyPreviewPlane : public paf::ui::Plane {
public:
	__attribute__((always_inline)) ImeKeyPreviewPlane(paf::ui::Widget *parent, paf::ui::Widget::CreateParam *param)
		: paf::ui::Plane(parent, param)
	{
		paf::graph::DrawStyle style = MakeDrawStyle(0);
		paf::graph::PlaneObj *po = new (ImeGetHeap()) paf::graph::PlaneObj(style);
		paf::common::SharedPtr<paf::graph::DrawObj> sp(
			static_cast<paf::graph::DrawObj *>(po));
		paf::ui::Widget::DrawObjAttr attr(100);
		AddDrawObj(paf::ui::Widget::DrawObjEntry(sp, attr), false);
	}

	virtual ~ImeKeyPreviewPlane()
	{
	}
};

class ImeLangIndicatorPlane : public paf::ui::Plane, public paf::ui::EventListener {
public:
	ImeLangIndicatorPlane(paf::ui::Widget *parent, paf::ui::Widget::CreateParam *param)
		: paf::ui::Plane(parent, param),
		  m_langCount(0)
	{
		m_autodelete = false;
	}

	virtual ~ImeLangIndicatorPlane()
	{
	}

	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		(void)type;
		(void)self;
		(void)e;
		DestroyWidget();
		return 0;
	}

	paf::graph::TextObj *m_labelTextObj;
	uint32_t m_langCount;
};

class ImeKeyboardToggleButton : public paf::ui::Button {
public:
	ImeKeyboardToggleButton(paf::ui::Widget *parent, paf::ui::Widget::CreateParam *param)
		: paf::ui::Button(parent, param),
		  m_labelObj(NULL)
	{
	}

	virtual ~ImeKeyboardToggleButton()
	{
	}

	/* once shown, the button hides itself again after 5 seconds */
	static void OnShown(paf::Timer *t, paf::ui::AnimListener *listener, void *tickContext,
			    void *userContext, void *extraContext)
	{
		(void)t;
		(void)listener;
		(void)tickContext;
		(void)userContext;
		(void)extraContext;
		ImeCandidateView::GetInstance()->HideKeyboardToggleButton(500.0f, 5000.0f);
	}

	/* the label laid out: the button sized to it, centred above the candidates and shown */
	static void OnLabelLayout(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData)
	{
		(void)self;
		(void)e;
		ImeKeyboardToggleButton *button = static_cast<ImeKeyboardToggleButton *>(userData);
		if (button == NULL || type != 0x00100004)
			return;

		paf::graph::TextLayoutCharInfo info;
		paf::wstring label;
		button->m_labelObj->GetString(label);
		button->m_labelObj->GetCharInfo(label.length() - 1, info);
		float width = (info.x + 48.0f) + 20.0f;
		button->m_labelObj->SetSize(paf::math::v3(width, 48.0f, 0.0f));
		SetWidgetSizeZeroTimer(button, width, 48.0f);
		SetWidgetPosZeroTimer(button, (960.0f - width) * 0.5f - 10.0f, -186.0f);
		button->Show(0xff, NULL, OnShown, 0.0f);
		button->m_labelText->DeleteEventCallback(0x00100004, OnLabelLayout, button);
	}

	void SetLabel(const wchar_t *label)
	{
		if (m_labelObj == NULL) {
			m_labelObj = new (ImeGetHeap()) paf::graph::TextObj(MakeDrawStyle(1));
			m_labelText = new (ImeGetHeap()) paf::ui::Text(this, NULL);
			paf::common::SharedPtr<paf::graph::DrawObj> sp(
				static_cast<paf::graph::DrawObj *>(m_labelObj));
			paf::ui::Widget::DrawObjAttr attr(1);
			attr.m_sync_size = false;
			AddDrawObj(paf::ui::Widget::DrawObjEntry(sp, attr), false);

			m_labelObj->SetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, 0, 20.0f);
			m_labelObj->SetStyleAttribute(paf::graph::TextStyleAttribute_Color, 0, 0,
						      paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));
			m_labelObj->SetLayoutAttribute(paf::graph::TextLayoutAttribute_AlignY, 1);
			m_labelObj->SetLayoutAttribute(paf::graph::TextLayoutAttribute_AlignX, 1);
			m_labelObj->SetLayoutAttribute(paf::graph::TextLayoutAttribute_VisiblePos,
						       paf::math::v2(0.0f, 2.0f));
		}
		m_labelText->SetLayoutAttribute(paf::graph::TextLayoutAttribute_LayoutOnly, true);
		m_labelText->AddEventListener(0x00100004, NewEventListener(OnLabelLayout, this), true);
		paf::wstring str;
		str.assign(label, label != NULL ? sce_paf_wcslen(label) : 0);
		m_labelText->SetString(str);
		m_labelObj->SetString(str);
	}

	paf::ui::Text *m_labelText;
	paf::graph::TextObj *m_labelObj;
};

class ImeCandidateButton : public paf::ui::Button {
public:
	ImeCandidateButton(paf::ui::Widget *parent, uint16_t candCap, uint16_t symCap)
		: paf::ui::Button(parent, NULL),
		  m_candCap(candCap),
		  m_symCap(symCap),
		  m_lastTouchPos(0.0f, 0.0f)
	{
		uint32_t total = static_cast<uint32_t>(candCap) + symCap;
		m_slots = ImeAllocPodArray<CandidateButtonSlot>(total, ImeGetHeap());
		sce_paf_memset(m_slots, 0, sizeof(CandidateButtonSlot) * total);

		paf::math::v3 zeroPos(0.0f, 0.0f, 0.0f);
		paf::graph::DrawStyle textStyle = MakeDrawStyle(1);
		ReserveDrawObj(total);

		for (uint32_t i = 0; i < total; ++i) {
			paf::graph::TextObj *textObj = new (ImeGetHeap()) paf::graph::TextObj(textStyle);
			m_slots[i].textObj = textObj;
			if (textObj != NULL) {
				paf::common::SharedPtr<paf::graph::DrawObj> sp(
					static_cast<paf::graph::DrawObj *>(textObj));
				paf::ui::Widget::DrawObjAttr attr(1);
				attr.m_sync_size = false;
				AddDrawObj(paf::ui::Widget::DrawObjEntry(sp, attr), false);

				m_slots[i].textObj->SetStyleAttribute(paf::graph::TextStyleAttribute_Point,
								      0, 0, 26.3f);
				m_slots[i].textObj->SetStyleAttribute(paf::graph::TextStyleAttribute_Color,
								      0, 0, paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));
				m_slots[i].textObj->SetLayoutAttribute(paf::graph::TextLayoutAttribute_AlignY, 1);
				m_slots[i].textObj->SetLayoutAttribute(paf::graph::TextLayoutAttribute_AlignX, 1);
				m_slots[i].textObj->SetLayoutAttribute(paf::graph::TextLayoutAttribute_CondenseX, true);
				m_slots[i].textObj->SetPos(zeroPos);
			}
		}

		paf::graph::DrawObj *baseObj = GetDrawObj(0);
		baseObj->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	}

	virtual ~ImeCandidateButton()
	{
		delete[] m_slots;
	}

	virtual bool IsInherit(const char *type) const
	{
		if (type == ImeCandidateButton::GetTypeName())
			return true;
		return paf::ui::Button::IsInherit(type);
	}

	virtual char *GetTypeName() const
	{
		return const_cast<char *>("ImeCandidateButton");
	}

	virtual int32_t HandleTouchEvent(paf::ui::Event *e)
	{
		uint32_t idx = static_cast<uint8_t>(e->GetDetail());
		paf::ui::HitInfo *hit = NULL;
		if (idx < 8)
			hit = &m_env->m_touch_hit[0][idx];
		if (hit->m_widget == this) {
			paf::math::v4 pos = hit->LocalPos();
			m_lastTouchPos = paf::math::v2(pos.extract_x(), pos.extract_y());
		}
		return paf::ui::ButtonBase::HandleTouchEvent(e);
	}

	__attribute__((noinline)) void HandleHorizontalSwipe(int touchX, int count)
	{
		int32_t total = static_cast<int32_t>(m_candCap) + m_symCap;
		int32_t hitIdx = 0;
		paf::graph::TextObj *movedObjs[16];
		sce_paf_memset(movedObjs, 0, sizeof(movedObjs));
		paf::wstring firstStr;
		paf::math::v2 sz;

		for (hitIdx = 0; hitIdx < count; ++hitIdx) {
			m_slots[hitIdx].textObj->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, sz);
			int32_t left = static_cast<int32_t>(
				(m_slots[hitIdx].textObj->m_pos.extract_x() - sz.extract_x() * 0.5f) - 10.0f);
			if (left < touchX &&
			    touchX < static_cast<int32_t>(
				    m_slots[hitIdx].textObj->m_pos.extract_x() + sz.extract_x() * 0.5f)) {
				for (int32_t i = 0; i < m_symCap; ++i) {
					if (hitIdx > count)
						hitIdx = 0;
					m_slots[hitIdx].textObj->GetString(firstStr);
					if (!firstStr.empty()) {
						int32_t dst = total - (m_symCap - i);
						paf::graph::TextObj *tmp = m_slots[hitIdx].textObj;
						m_slots[hitIdx].textObj = m_slots[dst].textObj;
						m_slots[dst].textObj = tmp;
						movedObjs[i] = tmp;
					}
					++hitIdx;
				}
				break;
			}
		}

		for (int32_t i = 0; i < m_candCap; ++i) {
			m_slots[i].textObj->m_color = 0;
			m_slots[i].textObj->SetLayoutAttribute(paf::graph::TextLayoutAttribute_Ellipsis, false);
			m_slots[i].textObj->SetString(paf::wstring(L"", sce_paf_wcslen(L"")));
			m_slots[i].textObj->SetSize(paf::math::v3(0.0f, 0.0f, 0.0f));
		}
	}

	CandidateButtonSlot *m_slots;
	uint16_t m_candCap;
	uint16_t m_symCap;
	paf::math::v2 m_lastTouchPos;
	float m_focusHighlightY;
};

class ImeScrollView : public paf::ui::ScrollView {
public:
	ImeScrollView(paf::ui::Widget *parent, paf::ui::Widget::CreateParam *param)
		: paf::ui::ScrollView(parent, param),
		  m_viewFocus0(0.0f, 0.0f),
		  m_viewFocus1(0.0f, 0.0f)
	{
	}

	virtual ~ImeScrollView()
	{
	}

	virtual int32_t HandleKeycodeEvent(paf::ui::Event *e)
	{
		if (e != NULL) {
			uint16_t evType = static_cast<uint16_t>(e->m_type);
			if (evType == 17 || evType == 19) {
				switch (static_cast<uint8_t>(e->GetDetail())) {
				case 1:
					DoEvent(0x3000000D, e);
					e->Consume();
					return 0;
				case 2:
					DoEvent(0x3000000C, e);
					e->Consume();
					return 0;
				case 3:
					DoEvent(0x3000000B, e);
					e->Consume();
					return 0;
				case 4:
					DoEvent(0x3000000A, e);
					e->Consume();
					return 0;
				default:
					break;
				}
			}
		}
		return paf::ui::ScrollViewBase::HandleKeycodeEvent(e);
	}

	virtual bool IsInherit(const char *type) const
	{
		if (type == ImeScrollView::GetTypeName())
			return true;
		return paf::ui::ScrollView::IsInherit(type);
	}

	virtual char *GetTypeName() const
	{
		return const_cast<char *>("ImeScrollView");
	}

	virtual bool OnFocusIn(paf::ui::Event *e)
	{
		(void)e;
		return false;
	}

	virtual bool OnFocusLeave(paf::ui::Event *e)
	{
		if (e == NULL || e->m_data[0] == 0)
			return false;

		paf::ui::Widget *w = reinterpret_cast<paf::ui::Widget *>(e->m_data[0]);
		if (reinterpret_cast<uintptr_t>(w->m_user_data[0]) == 3)
			return false;

		if (reinterpret_cast<uintptr_t>(w->m_user_data[0]) == 7) {
			m_viewFocus1.set_x(
				w->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x());
			m_viewFocus1.set_y(
				w->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y());
			DoEvent(0x30000009, e);
			return false;
		}

		if (static_cast<int32_t>(GetSize(0)->extract_x()) < 960) {
			uint32_t tag = reinterpret_cast<uintptr_t>(w->m_user_data[0]);
			if (tag == 2) {
				paf::math::v2 vf(0.0f, 0.0f);
				vf.set_x(GetSize(0)->extract_x() * 0.5f - 100.0f);
				m_viewFocus0 = vf;
			} else if (tag == 47 || tag == 65295 || tag == 64 || tag == 65312 || tag == 65537) {
				m_viewFocus0.set_x(-450.0f);
				m_viewFocus0.set_y(
					w->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y());
			} else {
				m_viewFocus0.set_x(
					w->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x());
				m_viewFocus0.set_y(
					w->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y());
			}
			DoEvent(0x30000008, e);
		} else if (reinterpret_cast<uintptr_t>(w->m_user_data[0]) == 2) {
			m_viewFocus0 = paf::math::v2(-480.0f, 0.0f);
			DoEvent(0x30000008, e);
		}
		return false;
	}

	paf::math::v2 m_viewFocus0;
	paf::math::v2 m_viewFocus1;
};

namespace {

static ImeCandidatePanel *FindSiblingActivePanel(ImeCandidatePanel *self)
{
	paf::ui::Widget *parent = self->m_parent;
	if (parent == NULL)
		return NULL;
	for (int32_t i = 0; i < static_cast<int32_t>(parent->m_children.size()); ++i) {
		if (reinterpret_cast<uintptr_t>(parent->GetChild(i)->m_user_data[0]) == 1 &&
		    parent->GetChild(i) != self) {
			paf::ui::Widget *child = parent->GetChild(i);
			if (child != NULL && child->m_show_a_sum >= 0.02f)
				return static_cast<ImeCandidatePanel *>(child);
		}
	}
	return NULL;
}

static void ReleaseHighlightFocus(ImeCandidatePanel *panel)
{
	if (panel->m_focusHighlightBtn->m_cursor_on) {
		panel->m_focusHighlightBtn->Hide(0.0f, 0.0f);
		panel->m_focusHighlightBtn->ReleaseFocus();
		panel->m_focusIndex = 0;
	}
}

static void OnExpandAnimFinished(paf::Timer *timer, paf::ui::AnimListener *listener,
				 void *tickCtx, void *userData, void *extraCtx)
{
	(void)timer;
	(void)listener;
	(void)tickCtx;
	(void)extraCtx;

	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel != NULL) {
		panel->SetBehind(panel->m_titleWidget);
		panel->m_scrollView->Show(0xff, new paf::Timer(50.0f), NULL, 0.0f);
	}
}

static void OnHideAnimFinished(paf::Timer *timer, paf::ui::AnimListener *listener,
			       void *tickCtx, void *userData, void *extraCtx)
{
	(void)timer;
	(void)listener;
	(void)userData;
	(void)extraCtx;

	paf::ui::Widget *scrollView = static_cast<paf::ui::Widget *>(tickCtx);
	if (scrollView != NULL)
		scrollView->Hide(0xff, new paf::Timer(80.0f), NULL, 0.0f);
}

static void OnScrollFocusReset(paf::Timer *timer, paf::ui::AnimListener *listener,
			       void *tickCtx, void *userData, void *extraCtx)
{
	(void)timer;
	(void)listener;
	(void)tickCtx;
	(void)extraCtx;

	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel != NULL && panel->m_collapseButton != NULL &&
	    panel->m_collapseButton->m_cursor_on) {
		panel->m_focusHighlightBtn->SetFocus(NULL);
	}
}

static void OnScrollBarHideTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userData)
{
	(void)type;
	(void)self;
	(void)e;

	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel != NULL)
		panel->m_scrollBar->Hide(0xff, new paf::Timer(5000.0f), NULL, 0.0f);
}

static inline void ResetPanelSelection(ImeCandidatePanel *panel)
{
	if (panel->m_selectedIndex >= 0) {
		panel->ApplyEntryStyle(0, -1);
		panel->m_selectedIndex = -1;
		panel->m_scrollView->SetViewFocus(paf::math::v2(0.0f, 0.0f), NULL, true, true);
		panel->RebuildLayout();
	}
}

static void OnExpandButtonPressed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData)
{
	(void)type;
	(void)self;
	(void)e;

	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel != NULL) {
		ResetPanelSelection(panel);
		panel->SetDisplayMode(1);
		panel->LayoutExpanded();
	}
}

static void OnExpandButtonKeyEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userData)
{
	(void)self;
	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (type != 0x10001) {
		paf::Framework::Instance()->PlayCommonSE(24, 1.0f, false);
		return;
	}
	if (panel != NULL) {
		int expect = (ImeGetFramework()->QueryState(6) != 0) ? 28 : 27;
		if (static_cast<uint8_t>(e->GetDetail()) == expect) {
			ResetPanelSelection(panel);
			panel->SetDisplayMode(1);
			panel->LayoutExpanded();
		}
	}
}

static void OnCollapseButtonPressed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				    void *userData)
{
	(void)type;
	(void)self;
	(void)e;

	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel != NULL) {
		panel->Collapse();
		panel->m_expandPanel->Hide(0.0f, 0.0f);
	}
}

static void OnCollapseButtonKeyEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userData)
{
	(void)self;
	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (type != 0x10001) {
		paf::Framework::Instance()->PlayCommonSE(24, 1.0f, false);
		return;
	}
	int expect = (ImeGetFramework()->QueryState(6) != 0) ? 28 : 27;
	if (static_cast<uint8_t>(e->GetDetail()) == expect && panel != NULL) {
		panel->Collapse();
		panel->m_expandPanel->Hide(0.0f, 0.0f);
	}
}

static void OnScrollResetTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userData)
{
	(void)type;
	(void)self;
	(void)e;

	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel != NULL) {
		if (panel->m_selectedIndex == 0) {
			panel->m_scrollView->SetViewFocus(
				paf::math::v2(0.0f, 0.0f), NULL, true, true);
		}
		if (panel->m_moreScrollBtn != NULL)
			panel->m_focusHighlightBtn->SetFocus(NULL);
		panel->RebuildLayout();
	}
}

static void OnMoreScrollRevealTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				    void *userData)
{
	(void)type;
	(void)self;
	(void)e;

	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel != NULL && panel->m_moreScrollBtn != NULL) {
		panel->m_focusHighlightBtn->Show(0xff, NULL, NULL, 0.0f);
		panel->m_focusHighlightBtn->SetFocus(NULL);
	}
}

static inline bool IsPanelReady(const ImeCandidatePanel *panel)
{
	if (panel->m_entryCount == 0)
		return true;
	uint32_t effCount = panel->m_isSymbolMode ? panel->m_entryCount * 2 : panel->m_entryCount;
	return effCount == panel->m_measuredCount && !panel->m_needsResetOnShow && panel->m_hasEntries;
}

static void OnScrollViewTouchEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userData)
{
	(void)type;
	(void)self;
	(void)e;

	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel == NULL)
		return;

	if (panel->m_displayMode != 0) {
		panel->m_pressHighlight->Hide(0.0f, 0.0f);
		if (IsPanelReady(panel)) {
			if (panel->m_entryCount != 0)
				panel->m_scrollView->SetSnapTime(-1.0f);
		}

		if (panel->m_displayMode != 1 && !IsPanelReady(panel))
			return;

		if (panel->m_entryCount == 0)
			return;

		if (!panel->m_draggingScrollBar) {
			float halfHPlusTop = panel->m_scrollView->GetSize(0)->extract_y() * 0.5f + 60.0f;
			float panelH = panel->m_buttonsContainer->GetSize(0)->extract_y();
			float extraOffset = 0.0f;
			if (panel->m_scrollBar->m_max_value > panel->m_scrollView->GetSize(0)->extract_y() &&
			    panel->m_scrollBar->GetValue() <= panel->m_scrollBar->m_max_value) {
				if (panel->m_displayMode == 2) {
					float visAmt = panel->m_scrollBar->m_visible_amount;
					float diff = visAmt - panel->m_scrollView->GetSize(0)->extract_y();
					extraOffset = (panel->m_scrollBar->GetValue() /
						       (panel->m_scrollBar->m_max_value * 0.5f)) * diff;
				} else {
					panel->m_scrollBar->Show(0xff, NULL, NULL, 0.0f);
					panel->m_scrollBar->SetTimerListener(
						0x01000001, 500.0f,
						NewEventListener(OnScrollBarHideTimer, panel));
				}
				paf::math::v2 vf = panel->m_scrollView->GetViewFocus();
				float val = (static_cast<float>(-static_cast<int32_t>(vf.extract_y())) -
					     halfHPlusTop - panelH * 0.5f) - extraOffset;
				panel->m_scrollBar->SetValue(val, true);
			}
		}

		if (!panel->m_focusHighlightBtn->m_cursor_on) {
			int32_t idx = panel->FindVisibleCandidateIndex(0);
			if (idx >= 0) {
				paf::graph::TextObj *obj = panel->GetSlotTextObj(idx);
				panel->m_focusIndex = idx;
				paf::math::v4 tmp(obj->m_size.extract_x(), obj->m_size.extract_y(), 0.0f, 0.0f);
				panel->m_focusHighlightBtn->SetSize(tmp, NULL, 0x10004, 0, 0.0f, NULL, NULL);
				tmp = paf::math::v4(obj->m_pos.extract_x(), obj->m_pos.extract_y(), 0.0f, 0.0f);
				panel->m_focusHighlightBtn->SetPos(tmp, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			}
		}
	} else {
		panel->HandleHorizontalDrag();
	}
}

static void OnScrollViewEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			      void *userData)
{
	(void)self;
	(void)e;

	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel == NULL)
		return;

	if (!IsPanelReady(panel)) {
		CandidateFocusQuery query;
		query.dir = 6;
		query.best = NULL;
		ImeForEachPanelButton(g_activePanel, panel, &query);
		if (query.best != NULL) {
			query.best->SetFocus(NULL);
			if (FindSiblingActivePanel(panel) != NULL)
				ReleaseHighlightFocus(FindSiblingActivePanel(panel));
			ReleaseHighlightFocus(panel);
		}
		return;
	}

	switch (type) {
	case 0x30000008:
		if (panel->m_displayMode != 2 || !panel->m_focusHighlightBtn->m_cursor_on)
			panel->HandleFocusEnter();
		break;
	case 0x30000009:
		panel->HandleMoreFocusMove();
		break;
	default:
		break;
	}
}

static void OnScrollViewKeyFocusEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userData)
{
	(void)self;
	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel == NULL || panel->m_entryCount == 0 || panel->m_moreScrollBtn != NULL)
		return;

	if (!IsPanelReady(panel)) {
		CandidateFocusQuery query;
		query.dir = 6;
		query.best = NULL;
		ImeForEachPanelButton(g_activePanel, panel, &query);
		if (query.best != NULL) {
			query.best->SetFocus(NULL);
			if (FindSiblingActivePanel(panel) != NULL)
				ReleaseHighlightFocus(FindSiblingActivePanel(panel));
			ReleaseHighlightFocus(panel);
		}
		return;
	}

	switch (type) {
	case 0x3000000A:
		if (panel->m_displayMode == 0)
			panel->MoveCandidateFocusLinear(false);
		else
			panel->MoveCandidateFocus(false);
		break;
	case 0x3000000B:
		if (panel->m_displayMode == 0)
			panel->MoveCandidateFocusLinear(true);
		else
			panel->MoveCandidateFocus(true);
		break;
	case 0x3000000C:
		if (panel->m_displayMode != 0) {
			panel->MoveRowDown();
		} else {
			ImeCandidatePanel *other = FindSiblingActivePanel(panel);
			if (other != NULL) {
				paf::graph::TextObj *obj = panel->GetSlotTextObj(panel->m_focusIndex);
				float xCenter = obj->m_pos.extract_x() + (890.0f - obj->m_size.extract_x()) * 0.5f;
				paf::math::v2 vf = panel->m_scrollView->GetViewFocus();
				if ((xCenter - vf.extract_x()) - 445.0f + 480.0f < 493.0f) {
					other->m_scrollView->SetFocus(NULL);
				} else {
					panel->ReleaseAllFocus(0);
				}
			} else {
				panel->ReleaseAllFocus(0);
			}
		}
		break;
	case 0x3000000D:
		if (panel->m_displayMode != 0) {
			panel->MoveRowUp();
		} else if ((e->m_type & 0xFFFFU) == 17) {
			ImeFramework *fw = ImeGetFramework();
			if (fw != NULL)
				fw->SendUnitInitEvents(0x10003);
		}
		break;
	default:
		break;
	}
}

static void OnFocusHighlightKeyEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userData)
{
	(void)self;
	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel == NULL)
		return;

	uint8_t expect = (ImeGetFramework()->QueryState(6) != 0) ? 28 : 27;
	if (type != 0x10001 || static_cast<uint8_t>(e->GetDetail()) != expect)
		return;

	paf::Framework::Instance()->PlayCommonSE(24, 1.0f, false);
	paf::wstring label;
	panel->GetSlotTextObj(panel->m_focusIndex)->GetString(label);

	ImeCandidateEntry entry;
	entry.extra = panel->m_buttonsContainer->m_slots[panel->m_focusIndex].extra;
	entry.text.Assign(reinterpret_cast<const uint16_t *>(label.c_str()));
	if (panel->m_listener != NULL)
		panel->m_listener->OnCandidateDecided(panel->m_focusIndex, &entry);
}

static void OnMoreButtonReleaseEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userData)
{
	(void)type;
	(void)self;
	(void)e;

	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel != NULL && panel->m_moreScrollBtn != NULL)
		panel->m_moreScrollBtn->SetFocus(NULL);
}

static void OnScrollBarDragMove(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userData)
{
	(void)type;
	(void)self;
	(void)e;

	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel == NULL || !panel->m_draggingScrollBar || panel->m_displayMode == 1)
		return;

	if (!IsPanelReady(panel))
		return;
	if (panel->m_entryCount == 0)
		return;

	float halfHPlusTop = panel->m_scrollView->GetSize(0)->extract_y() * 0.5f + 60.0f;
	float panelH = panel->m_buttonsContainer->GetSize(0)->extract_y();
	float visAmt = panel->m_scrollBar->m_visible_amount;
	float visMinusViewH = visAmt - panel->m_scrollView->GetSize(0)->extract_y();
	float rate = panel->m_scrollBar->GetValue() / (panel->m_scrollBar->m_max_value * 0.5f);
	float val = panel->m_scrollBar->GetValue();
	float maxVal = panel->m_scrollBar->m_max_value;
	if (val > maxVal)
		rate = 1.0f;
	if (maxVal > panel->m_scrollView->GetSize(0)->extract_y()) {
		ImeScrollView *sv = panel->m_scrollView;
		paf::math::v2 vf = sv->GetViewFocus();
		float fx = vf.extract_x();
		float yOff = (panel->m_scrollBar->GetValue() + halfHPlusTop) + panelH * 0.5f;
		float targetY = -yOff - rate * visMinusViewH;
		sv->SetViewFocus(paf::math::v2(fx, targetY), NULL, true, true);
	}
}

static void OnScrollBarTouchDown(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userData)
{
	(void)type;
	(void)self;
	(void)e;

	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel != NULL) {
		panel->m_draggingScrollBar = true;
		panel->m_scrollBar->ShowGlow(3, true);
	}
}

static void OnScrollBarTouchUp(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userData)
{
	(void)type;
	(void)self;
	(void)e;

	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel != NULL) {
		panel->m_draggingScrollBar = false;
		panel->m_scrollBar->ShowGlow(3, false);
	}
}

static void OnCandidateTouchEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData)
{
	(void)self;
	(void)e;

	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel == NULL)
		return;

	int32_t cap = static_cast<int32_t>(panel->m_candCap + panel->m_symCap);
	if (panel->m_displayMode == 0) {
		panel->m_focusHighlightBtn->Hide(0.0f, 0.0f);
		paf::math::v2 touchPos = panel->m_buttonsContainer->m_lastTouchPos;
		paf::math::v2 sz;
		int32_t prevHit = -1;
		for (int32_t i = 0; i < cap; ++i) {
			paf::graph::TextObj *obj = panel->GetSlotTextObj(static_cast<uint32_t>(i));
			if (obj != NULL) {
				obj->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, sz);
				float cellLeft = obj->m_pos.extract_x() - sz.extract_x() * 0.5f;
				if (cellLeft < panel->m_lastPressPos.extract_x() &&
				    panel->m_lastPressPos.extract_x() < cellLeft + sz.extract_x()) {
					prevHit = i;
					break;
				}
			}
		}
		int32_t curHit = -1;
		paf::graph::TextObj *hitObj = NULL;
		for (int32_t i = 0; i < cap; ++i) {
			paf::graph::TextObj *obj = panel->GetSlotTextObj(static_cast<uint32_t>(i));
			if (obj != NULL) {
				obj->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, sz);
				float cellLeft = obj->m_pos.extract_x() - sz.extract_x() * 0.5f;
				if (cellLeft < touchPos.extract_x() && touchPos.extract_x() < cellLeft + sz.extract_x()) {
					curHit = i;
					hitObj = obj;
					break;
				}
			}
		}
		if (curHit >= 0) {
			uint32_t effCount = panel->m_isSymbolMode ?
					    panel->m_entryCount * 2 : panel->m_entryCount;
			if (static_cast<uint32_t>(curHit) <= effCount) {
				if (type == 0x10000003) {
					paf::Framework::Instance()->PlayCommonSE(24, 1.0f, false);
					panel->m_lastPressPos = touchPos;
					float cellLeft = hitObj->m_pos.extract_x() - sz.extract_x() * 0.5f;
					SetWidgetSizeZeroTimer(panel->m_pressHighlight, sz.extract_x(), 60.0f);
					SetWidgetPosZeroTimer(panel->m_pressHighlight,
							      cellLeft + sz.extract_x() * 0.5f, 0.0f);
					panel->m_pressHighlight->Show(0xff, new paf::Timer(50.0f), NULL, 0.0f);
					panel->m_pressHighlight->SetParent(
						panel->m_pressHighlight->m_parent, NULL, 6);
				} else if (type == 0x10000008 && curHit == prevHit) {
					paf::wstring label;
					hitObj->GetString(label);
					ImeCandidateEntry entry;
					entry.extra = panel->m_buttonsContainer->m_slots[curHit].extra;
					entry.text.Assign(reinterpret_cast<const uint16_t *>(label.c_str()));
					if (panel->m_listener != NULL)
						panel->m_listener->OnCandidateDecided(curHit, &entry);
				}
			}
		}
		return;
	}

	if (panel->m_displayMode == 2) {
		paf::math::v2 vf = panel->m_scrollView->GetViewFocus();
		float yTop = ((panel->m_buttonsContainer->GetSize(0)->extract_y() +
			       panel->m_scrollView->GetSize(0)->extract_y()) * 0.5f + 60.0f) +
			     vf.extract_y();
		if ((yTop - panel->m_scrollView->GetSize(0)->extract_y()) + 6.0f >
		    panel->m_buttonsContainer->m_lastTouchPos.extract_y() -
		    panel->m_buttonsContainer->GetSize(0)->extract_y() * 0.5f)
			return;
	}
	paf::math::v2 touchPos = panel->m_buttonsContainer->m_lastTouchPos;
	paf::math::v2 sz;
	int32_t prevHit = -1;
	for (int32_t i = 0; i < cap; ++i) {
		paf::graph::TextObj *obj = panel->GetSlotTextObj(static_cast<uint32_t>(i));
		if (obj != NULL) {
			obj->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, sz);
			float cellTop = obj->m_pos.extract_y() - 30.0f;
			if (cellTop < touchPos.extract_y() && touchPos.extract_y() < cellTop + 60.0f) {
				float cellLeft = obj->m_pos.extract_x() - sz.extract_x() * 0.5f;
				if (cellLeft < panel->m_lastPressPos.extract_x() &&
				    panel->m_lastPressPos.extract_x() < cellLeft + sz.extract_x()) {
					prevHit = i;
					break;
				}
			}
		}
	}
	int32_t curHit = -1;
	paf::graph::TextObj *hitObj = NULL;
	for (int32_t i = 0; i < cap; ++i) {
		paf::graph::TextObj *obj = panel->GetSlotTextObj(static_cast<uint32_t>(i));
		if (obj != NULL) {
			obj->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, sz);
			float cellTop = obj->m_pos.extract_y() - 30.0f;
			if (cellTop < touchPos.extract_y() && touchPos.extract_y() < cellTop + 60.0f) {
				float cellLeft = obj->m_pos.extract_x() - sz.extract_x() * 0.5f;
				if (cellLeft < touchPos.extract_x() && touchPos.extract_x() < cellLeft + sz.extract_x()) {
					curHit = i;
					hitObj = obj;
					break;
				}
			}
		}
	}
	if (curHit >= 0) {
		uint32_t effCount = panel->m_isSymbolMode ?
				    panel->m_entryCount * 2 : panel->m_entryCount;
		if (static_cast<uint32_t>(curHit) <= effCount) {
			if (type == 0x10000003) {
				float cellLeft = hitObj->m_pos.extract_x() - sz.extract_x() * 0.5f;
				paf::Framework::Instance()->PlayCommonSE(24, 1.0f, false);
				panel->m_lastPressPos = touchPos;
				SetWidgetSizeZeroTimer(panel->m_pressHighlight, sz.extract_x(), 60.0f);
				SetWidgetPosZeroTimer(panel->m_pressHighlight,
						      cellLeft + sz.extract_x() * 0.5f,
						      (hitObj->m_pos.extract_y() - 30.0f) + 30.0f);
				panel->m_pressHighlight->Show(0xff, new paf::Timer(50.0f), NULL, 0.0f);
				panel->m_pressHighlight->SetParent(
					panel->m_pressHighlight->m_parent, NULL, 6);
				panel->m_focusIndex = curHit;
				panel->m_focusHighlightBtn->Hide(0.0f, 0.0f);
				paf::graph::TextObj *slotObj = panel->GetSlotTextObj(static_cast<uint32_t>(curHit));
				panel->m_focusHighlightBtn->SetSize(
					paf::math::v4(slotObj->m_size.extract_x(), slotObj->m_size.extract_y(), 0.0f, 0.0f),
					new (ImeGetHeap()) paf::Timer(100.0f), 0x10004, 2, 0.0f, NULL, NULL);
				panel->m_focusHighlightBtn->SetPos(
					paf::math::v4(slotObj->m_pos.extract_x(), slotObj->m_pos.extract_y(), 0.0f, 0.0f),
					new (ImeGetHeap()) paf::Timer(100.0f), 0x10000, 2, 0.0f, NULL, NULL);
				panel->m_focusHighlightBtn->SetFocus(NULL);
				panel->m_focusHighlightBtn->Show(0xff, NULL, NULL, 0.0f);
			} else if (type == 0x10000008 && curHit == prevHit) {
				paf::wstring label;
				hitObj->GetString(label);
				ImeCandidateEntry entry;
				entry.extra = panel->m_buttonsContainer->m_slots[curHit].extra;
				entry.text.Assign(reinterpret_cast<const uint16_t *>(label.c_str()));
				if (panel->m_listener != NULL)
					panel->m_listener->OnCandidateDecided(curHit, &entry);
			}
		}
	}
}

static void OnCandidateTouchCancel(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userData)
{
	(void)type;
	(void)self;
	(void)e;

	ImeCandidatePanel *panel = static_cast<ImeCandidatePanel *>(userData);
	if (panel != NULL) {
		if (panel->m_pressHighlight != NULL)
			panel->m_pressHighlight->Hide(0xff, new paf::Timer(50.0f), NULL, 0.0f);
		panel->m_focusHighlightBtn->SetFocus(NULL);
	}
}


} // namespace

/* ---------- ImeCandidatePanel implementation ---------- */

ImeCandidatePanel::ImeCandidatePanel(paf::ui::Widget *parent, paf::ui::Widget *titleWidget,
				     uint16_t candCap, uint16_t symCap)
	: paf::ui::Plane(parent, NULL),
	  m_listener(NULL),
	  m_buttonsContainer(NULL),
	  m_scrollView(NULL),
	  m_expandButton(NULL),
	  m_collapseButton(NULL),
	  m_symLeftSep(NULL),
	  m_pressHighlight(NULL),
	  m_expandPanel(NULL),
	  m_scrollBar(NULL),
	  m_lineSepSurface(),
	  m_titleWidget(titleWidget),
	  m_lastPressPos(0.0f, 0.0f),
	  m_pageDirLock(0),
	  m_displayMode(0),
	  m_fadeTimerTicks(-1),
	  m_needsResetOnShow(false),
	  m_isSymbolMode(false),
	  m_hasEntries(false),
	  m_draggingScrollBar(false),
	  m_entryCount(0),
	  m_measuredCount(0),
	  m_selectedIndex(-1),
	  m_candCap(candCap),
	  m_symCap(symCap),
	  m_focusHighlightBtn(NULL),
	  m_focusIndex(0),
	  m_moreScrollBtn(NULL)
{
	ImeResource *res = ImeResource::GetInstance();
	paf::intrusive_ptr<paf::graph::Surface> bgSurf = res->GetTexture(0xE2909835U);
	paf::intrusive_ptr<paf::graph::Surface> arrowSurf = res->GetTexture(0xA1524EAEU);
	bgSurf->SetMagFilter(paf::graph::NEAREST);

	float bgH = static_cast<float>(bgSurf->GetHeight());
	m_user_data[0] = reinterpret_cast<void *>(1);
	SetWidgetSizeZeroTimer(this, 960.0f, bgH);
	float expandH = bgH - 8.0f;
	SetWidgetPosZeroTimer(this, 0.0f, -25.0f - bgH * 0.5f);
	SetTexture(bgSurf, 0, 0);
	SetParent(m_parent, NULL, 5);
	Hide(0.0f, 0.0f);

	bool noSym = (m_symCap == 0);
	paf::ui::Widget::CreateParam btnParam;

	m_expandButton = new (ImeGetHeap()) paf::ui::Button(this, &btnParam);
	if (m_expandButton != NULL) {
		m_expandButton->EnableFocusEvent(false);
		SetWidgetSizeZeroTimer(m_expandButton, 70.0f, expandH);
		SetWidgetPosZeroTimer(m_expandButton, 445.0f, -4.0f);
		m_expandButton->SetTexture(res->GetTexture(0xB3D24CC2U));
		m_expandButton->AddEventListener(
			0x10000008, NewEventListener(OnExpandButtonPressed, this), false);
		m_expandButton->AddEventListener(
			0x10000003, NewEventListener(OnExpandButtonKeyEvent, this), false);
		m_expandButton->AddEventListener(
			0x10001, NewEventListener(OnExpandButtonKeyEvent, this), false);
		m_expandButton->m_user_data[0] = reinterpret_cast<void *>(2);
		m_expandButton->Hide(0.0f, 0.0f);
	}

	m_scrollView = new (ImeGetHeap()) ImeScrollView(this, NULL);
	if (m_scrollView != NULL) {
		m_scrollView->m_user_data[0] = reinterpret_cast<void *>(3);
		SetWidgetSizeZeroTimer(m_scrollView, 890.0f, expandH);
		SetWidgetPosZeroTimer(m_scrollView, -35.0f, -4.0f);
		SetWidgetColorZero(m_scrollView);
		m_scrollView->SetVerticalScrollBar(NULL);
		m_scrollView->SetHorizontalScrollBar(NULL);
		m_scrollView->SetMovableDirOn(2);
		m_scrollView->AddEventListener(
			0x10000001, NewEventListener(OnScrollViewTouchEvent, this), false);
		m_scrollView->m_clip_mode = 1;
		m_scrollView->SetSnapTime(0.0f);
		m_scrollView->AddEventListener(
			0x30000008, NewEventListener(OnScrollViewEvent, this), false);
		m_scrollView->AddEventListener(
			0x30000009, NewEventListener(OnScrollViewEvent, this), false);
		m_scrollView->AddEventListener(
			0x3000000B, NewEventListener(OnScrollViewKeyFocusEvent, this), false);
		m_scrollView->AddEventListener(
			0x3000000A, NewEventListener(OnScrollViewKeyFocusEvent, this), false);
		m_scrollView->AddEventListener(
			0x3000000C, NewEventListener(OnScrollViewKeyFocusEvent, this), false);
		m_scrollView->AddEventListener(
			0x3000000D, NewEventListener(OnScrollViewKeyFocusEvent, this), false);
	}

	paf::ui::Widget *viewParent = m_scrollView->GetViewParent();
	m_buttonsContainer = new (ImeGetHeap()) ImeCandidateButton(viewParent, m_candCap, m_symCap);
	if (m_buttonsContainer != NULL) {
		float totalW = static_cast<float>(600 * (m_candCap + m_symCap));
		SetWidgetSizeZeroTimer(m_buttonsContainer, totalW, expandH);
		SetWidgetPosZeroTimer(m_buttonsContainer, 0.0f, 0.0f);
		m_buttonsContainer->AddEventListener(
			0x10000008, NewEventListener(OnCandidateTouchEvent, this), false);
		m_buttonsContainer->AddEventListener(
			0x10000003, NewEventListener(OnCandidateTouchEvent, this), false);
		m_buttonsContainer->AddEventListener(
			0x10000001, NewEventListener(OnCandidateTouchCancel, this), false);
		m_buttonsContainer->Hide(0.0f, 0.0f);
		m_buttonsContainer->EnableFocusEvent(false);
	}

	if (!noSym) {
		m_symLeftSep = new (ImeGetHeap()) paf::ui::Plane(m_buttonsContainer, NULL);
		if (m_symLeftSep != NULL) {
			m_symLeftSep->SetTexture(res->GetTexture(0xB99AA8D0U));
			SetWidgetSizeZeroTimer(
				m_symLeftSep,
				static_cast<float>(res->GetTexture(0xB99AA8D0U)->GetWidth()),
				expandH);
			SetWidgetPosZeroTimer(m_symLeftSep, 0.0f, 0.0f);
		}
	}

	m_pressHighlight = new (ImeGetHeap()) paf::ui::Plane(m_buttonsContainer, NULL);
	if (m_pressHighlight != NULL) {
		m_pressHighlight->SetTexture(res->GetTexture(0x2F51D711U));
		SetWidgetSizeZeroTimer(m_pressHighlight, 120.0f, expandH);
		m_pressHighlight->Hide(0.0f, 0.0f);
	}

	m_lineSepSurface = res->GetTexture(0x8D5FE1BAU);
	m_lineSepSurface->SetMagFilter(paf::graph::NEAREST);

	float expandedPanelH = expandH + 247.0f + 1.0f;
	float expandedPanelY = ((expandH - expandedPanelH) - 8.0f) * 0.5f;
	m_expandPanel = new (ImeGetHeap()) paf::ui::Plane(this, NULL);
	if (m_expandPanel != NULL) {
		SetWidgetSizeZeroTimer(m_expandPanel, 960.0f, expandedPanelH);
		SetWidgetPosZeroTimer(m_expandPanel, 0.0f, expandedPanelY);
		paf::intrusive_ptr<paf::graph::Surface> expBg = res->GetTexture(0x0EA1292DU);
		expBg->SetMagFilter(paf::graph::NEAREST);
		m_expandPanel->SetTexture(expBg, 0, 0);
		m_expandPanel->Hide(0.0f, 0.0f);
		ScePafWidget_42C5A4D4(m_expandPanel, 0, 0);
		if (ImeGetFramework()->QueryState(6) != 0) {
			ScePafWidget_164BFFA5(m_expandPanel, 32);
			ScePafWidget_21125870(m_expandPanel, 16);
		}
	}

	if (!noSym) {
		m_collapseButton = new (ImeGetHeap()) paf::ui::Button(m_scrollView, &btnParam);
		if (m_collapseButton != NULL) {
			m_collapseButton->EnableFocusEvent(false);
			SetWidgetSizeZeroTimer(m_collapseButton, 70.0f, 60.0f);
			SetWidgetPosZeroTimer(m_collapseButton, 445.0f,
					      (expandedPanelH - 60.0f) * 0.5f);
			m_collapseButton->AddEventListener(
				0x10000008, NewEventListener(OnCollapseButtonPressed, this), false);
			m_collapseButton->AddEventListener(
				0x10000003, NewEventListener(OnCollapseButtonKeyEvent, this), false);
			m_collapseButton->AddEventListener(
				0x10001, NewEventListener(OnCollapseButtonKeyEvent, this), false);
			m_collapseButton->SetTexture(res->GetTexture(0x15A4A3D4U));
			m_collapseButton->Hide(0.0f, 0.0f);
			m_collapseButton->m_cursor_hidden = true;
		}

		paf::ui::Plane *colSep = new (ImeGetHeap()) paf::ui::Plane(m_scrollView, NULL);
		if (colSep != NULL) {
			colSep->SetTexture(m_lineSepSurface, 0, 0);
			SetWidgetSizeZeroTimer(colSep, 70.0f,
					       static_cast<float>(m_lineSepSurface->GetHeight()));
			SetWidgetPosZeroTimer(colSep, 445.0f, expandedPanelH * 0.5f - 60.0f);
			colSep->Hide(0.0f, 0.0f);
			colSep->m_user_data[0] = reinterpret_cast<void *>(4);
		}

		paf::ui::Plane *topBarShadow = new (ImeGetHeap()) paf::ui::Plane(m_scrollView, NULL);
		if (topBarShadow != NULL) {
			topBarShadow->SetTexture(res->GetTexture(0x4ED2C25FU));
			float shH = static_cast<float>(res->GetTexture(0x4ED2C25FU)->GetHeight());
			SetWidgetSizeZeroTimer(topBarShadow, 960.0f, shH);
			SetWidgetPosZeroTimer(topBarShadow, 0.0f, (expandedPanelH - shH) * 0.5f);
			topBarShadow->Hide(0.0f, 0.0f);
			topBarShadow->m_user_data[0] = reinterpret_cast<void *>(5);
		}
	}

	m_scrollBar = new (ImeGetHeap()) paf::ui::ScrollBarTouch(m_expandPanel, NULL);
	if (m_scrollBar != NULL) {
		float sbH = (expandedPanelH - 60.0f) - 20.0f;
		SetWidgetSizeZeroTimer(m_scrollBar, 70.0f, sbH);
		SetWidgetPosZeroTimer(m_scrollBar, 445.0f, -35.0f);
		m_scrollBar->SetScrollType(paf::ui::ScrollBar::SCROLL_TYPE_VERTICAL);
		m_scrollBar->AddEventListener(
			0x10000000, NewEventListener(OnScrollBarDragMove, this), false);
		m_scrollBar->AddEventListener(
			0x10000001, NewEventListener(OnScrollBarTouchDown, this), false);
		m_scrollBar->AddEventListener(
			0x10000002, NewEventListener(OnScrollBarTouchUp, this), false);
		m_scrollBar->SetTexture(arrowSurf, 0, 0);
		paf::graph::DrawObj *trackDrawObj = m_scrollBar->GetDrawObj(0);
		trackDrawObj->SetSize(paf::math::v3(static_cast<float>(arrowSurf->GetWidth()),
						    sbH, 0.0f));
		m_scrollBar->SetTexture(res->GetTexture(0xF2B44458U), 1, 0);
		m_scrollBar->SetSliderSize(
			paf::math::v4(static_cast<float>(arrowSurf->GetWidth()), sbH, 0.0f, 0.0f));
		m_scrollBar->SetMaxValue(0.0f);
		m_scrollBar->SetVisibleAmount(0.0f);
		m_scrollBar->SetValue(0.0f, false);
		m_scrollBar->SetPageScrollMode(
			static_cast<paf::ui::ScrollBarTouch::PageScrollMode>(0));
		for (int32_t i = 0; i < static_cast<int32_t>(m_scrollBar->m_children.size()); ++i)
			m_scrollBar->GetChild(i)->DisableEvent(0xE0);
	}

	m_focusHighlightBtn = new (ImeGetHeap()) paf::ui::Button(m_buttonsContainer, NULL);
	if (m_focusHighlightBtn != NULL) {
		m_focusHighlightBtn->m_user_data[0] = reinterpret_cast<void *>(7);
		SetWidgetColorZero(m_focusHighlightBtn);
		m_focusHighlightBtn->Hide(0.0f, 0.0f);
		SetWidgetPosZeroTimer(m_focusHighlightBtn, 0.0f, 0.0f);
		SetWidgetSizeZeroTimer(m_focusHighlightBtn, 120.0f, 60.0f);
		m_focusHighlightBtn->AddEventListener(
			0x10000008, NewEventListener(OnFocusHighlightKeyEvent, this), false);
		m_focusHighlightBtn->AddEventListener(
			0x10001, NewEventListener(OnFocusHighlightKeyEvent, this), false);
		m_focusHighlightBtn->m_cursor_hidden = true;
		m_focusHighlightBtn->m_hit_detect_b_mode = 3;
		m_focusHighlightBtn->m_hit_detect_mode = 3;
	}

	if (noSym) {
		paf::ui::Plane *leftFade = new (ImeGetHeap()) paf::ui::Plane(m_scrollView, NULL);
		if (leftFade != NULL) {
			paf::intrusive_ptr<paf::graph::Surface> s = res->GetTexture(0x7DA767EFU);
			leftFade->SetTexture(s, 0, 0);
			SetWidgetSizeZeroTimer(leftFade, 493.0f, static_cast<float>(s->GetHeight()));
			SetWidgetPosZeroTimer(leftFade, 0.0f, 0.0f);
			leftFade->m_hit_detect_b_mode = 2;
			leftFade->m_hit_detect_mode = 2;
			leftFade->Hide(0.0f, 0.0f);
			leftFade->m_user_data[0] = reinterpret_cast<void *>(8);
		}
		paf::ui::Plane *rightFade = new (ImeGetHeap()) paf::ui::Plane(m_scrollView, NULL);
		if (rightFade != NULL) {
			paf::intrusive_ptr<paf::graph::Surface> s = res->GetTexture(0x35035496U);
			rightFade->SetTexture(s, 0, 0);
			SetWidgetSizeZeroTimer(rightFade, 493.0f, static_cast<float>(s->GetHeight()));
			SetWidgetPosZeroTimer(rightFade, 0.0f, 0.0f);
			rightFade->m_hit_detect_b_mode = 2;
			rightFade->m_hit_detect_mode = 2;
			rightFade->Hide(0.0f, 0.0f);
			rightFade->m_user_data[0] = reinterpret_cast<void *>(9);
		}
	}
}

ImeCandidatePanel::~ImeCandidatePanel()
{
}

void ImeCandidatePanel::EnableFocusEvent(bool on_off)
{
	m_scrollView->EnableFocusEvent(on_off);
	m_focusHighlightBtn->EnableFocusEvent(on_off);
	m_expandButton->EnableFocusEvent(on_off);
	if (m_collapseButton != NULL)
		m_collapseButton->EnableFocusEvent(on_off);

	if (vshSblAimgrIsDolce() == 1) {
		if (on_off)
			SetTexture(ImeResource::GetInstance()->GetTexture(0xE2909835U));
		else
			SetTexture(ImeResource::GetInstance()->GetTexture(0x1042E6BFU));
	}
}

bool ImeCandidatePanel::IsInherit(const char *type) const
{
	if (type == ImeCandidatePanel::GetTypeName())
		return true;
	return paf::ui::Plane::IsInherit(type);
}

char *ImeCandidatePanel::GetTypeName() const
{
	return const_cast<char *>("ImeCandidateScrollViewWidget");
}

paf::graph::TextObj *ImeCandidatePanel::GetSlotTextObj(uint32_t idx) const
{
	uint32_t maxIdx = static_cast<uint32_t>(m_buttonsContainer->m_candCap) +
			  m_buttonsContainer->m_symCap - 1;
	if (idx > maxIdx)
		idx = maxIdx;
	return m_buttonsContainer->m_slots[idx].textObj;
}

uint32_t ImeCandidatePanel::GetSlotExtra(uint32_t idx) const
{
	uint32_t maxIdx = static_cast<uint32_t>(m_buttonsContainer->m_candCap) +
			  m_buttonsContainer->m_symCap - 1;
	if (idx > maxIdx)
		idx = maxIdx;
	return m_buttonsContainer->m_slots[idx].extra;
}

void ImeCandidatePanel::ShowBarOnly()
{
	Show(0xff, NULL, NULL, 0.0f);
	SetParent(m_parent, NULL, 6);
	m_expandPanel->Show(0xff, NULL, NULL, 0.0f);
	m_expandPanel->SetParent(m_expandPanel->m_parent, NULL, 6);
}

void ImeCandidatePanel::HideWithSlide()
{
	SetParent(m_parent, NULL, 5);
	if (m_listener != NULL)
		m_listener->OnCandidateModeChanged(false);
	m_hasEntries = false;
	m_needsResetOnShow = false;
	if (m_displayMode == 0) {
		float baseY = ComputePanelBaseY();
		float h = m_scrollView->GetSize(0)->extract_y() + 8.0f;
		m_scrollView->Hide(0.0f, 0.0f);
		SetPos(paf::math::v4(0.0f, baseY - h * 0.5f, 0.0f, 0.0f),
		       new (ImeGetHeap()) paf::Timer(80.0f), 0x10000, 2, 0.0f,
		       OnHideAnimFinished, m_scrollView);
	}
}

void ImeCandidatePanel::ShowWithSlide()
{
	float baseY = ComputePanelBaseY();
	float h = m_scrollView->GetSize(0)->extract_y() + 8.0f;
	SetPos(paf::math::v4(0.0f, baseY + h * 0.5f, 0.0f, 0.0f),
	       new (ImeGetHeap()) paf::Timer(80.0f), 0x10000, 2, 0.0f,
	       OnExpandAnimFinished, this);
	Show(0xff, new paf::Timer(80.0f), NULL, 0.0f);
}

void ImeCandidatePanel::AddCandidate(const ImeCandidateEntry &entry)
{
	if (m_entryCount >= m_candCap)
		return;

	uint32_t cap = static_cast<uint32_t>(m_buttonsContainer->m_candCap) +
		       m_buttonsContainer->m_symCap;
	if (m_entryCount < cap)
		m_buttonsContainer->m_slots[m_entryCount].extra = entry.extra;

	paf::graph::TextObj *obj = GetSlotTextObj(m_entryCount);
	if (obj != NULL) {
		const wchar_t *wstr = reinterpret_cast<const wchar_t *>(entry.text.Data());
		paf::wstring pstr;
		pstr.assign(wstr, wstr != NULL ? sce_paf_wcslen(wstr) : 0);
		obj->SetString(pstr);
	}
	if (m_entryCount == 0)
		m_needsResetOnShow = true;
	++m_entryCount;
}

int32_t ImeCandidatePanel::LayoutRows(bool wrap, bool applyPos)
{
	float totalH;
	if (!wrap)
		totalH = m_scrollView->GetSize(0)->extract_y();
	else
		totalH = m_scrollBar->m_max_value;
	float rowW = 960.0f;
	float sbW = -m_scrollBar->GetSize(0)->extract_x();
	if (m_displayMode == 2) {
		rowW = 493.0f;
		sbW = 0.0f;
		totalH -= 10.0f;
	}
	float cursorX = (m_displayMode == 2) ? 0.0f : -2.5f;

	int32_t rowIdx = 0;
	paf::wstring tmpStr;
	paf::math::v2 sz;
	for (uint32_t i = 0; i < m_entryCount; ++i) {
		paf::graph::TextObj *obj = GetSlotTextObj(i);
		obj->GetString(tmpStr);
		if (!tmpStr.empty()) {
			if (!wrap && rowIdx > 0)
				sbW = 0.0f;
			obj->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, sz);
			if (cursorX + sz.extract_x() > sbW + rowW) {
				cursorX = (m_displayMode == 2) ? 0.0f : -2.5f;
				++rowIdx;
			}
			if (applyPos) {
				float posY = (totalH - 60.0f) * 0.5f + static_cast<float>(-rowIdx) * 60.0f;
				float posX = cursorX + (sz.extract_x() - rowW) * 0.5f;
				paf::math::v3 pos(posX, posY, 0.0f);
				obj->SetPos(pos);
				if (m_focusHighlightBtn->m_show_a_sum >= 0.02f && i == 0) {
					SetWidgetPosZeroTimer(m_focusHighlightBtn, posX, posY);
					SetWidgetSizeZeroTimer(m_focusHighlightBtn,
							       obj->m_size.extract_x(),
							       obj->m_size.extract_y());
				}
			}
			cursorX += sz.extract_x();
		}
	}
	return rowIdx;
}

void ImeCandidatePanel::UpdateRowSeparators(float totalH)
{
	float sbMaxH = m_scrollBar->m_max_value;
	bool sbVisible = (sbMaxH >= m_scrollView->GetSize(0)->extract_y());
	float rowW = 960.0f;
	float targetRows = (totalH / 60.0f) - 1.0f;
	float sbW = m_scrollBar->GetSize(0)->extract_x();
	if (m_displayMode == 2) {
		rowW = 493.0f;
		sbW = 0.0f;
	}

	int32_t sepCount = 0;
	for (int32_t i = 0; i < static_cast<int32_t>(m_buttonsContainer->m_children.size()); ++i) {
		if (reinterpret_cast<uintptr_t>(m_buttonsContainer->GetChild(i)->m_user_data[0]) == 6) {
			int32_t nextIdx = sepCount + 1;
			if (!sbVisible && sepCount > 0)
				sbW = 0.0f;
			paf::ui::Widget *child = m_buttonsContainer->GetChild(i);
			SetWidgetSizeZeroTimer(child, rowW - sbW,
					       static_cast<float>(m_lineSepSurface->GetHeight()));
			if (!sbVisible) {
				child = m_buttonsContainer->GetChild(i);
				SetWidgetPosZeroTimer(child, sbW * -0.5f,
						      m_expandPanel->GetSize(0)->extract_y() * 0.5f -
						      static_cast<float>(nextIdx) * 60.0f);
			} else {
				child = m_buttonsContainer->GetChild(i);
				SetWidgetPosZeroTimer(child, sbW * -0.5f,
						      totalH * 0.5f - static_cast<float>(nextIdx) * 60.0f);
			}
			sepCount = nextIdx;
		}
	}

	if (static_cast<float>(sepCount) != targetRows) {
		while (static_cast<float>(sepCount) < targetRows) {
			int32_t nextIdx = sepCount + 1;
			if (!sbVisible && sepCount > 0)
				sbW = 0.0f;
			paf::ui::Plane *sep = new (ImeGetHeap()) paf::ui::Plane(m_buttonsContainer, NULL);
			if (sep != NULL) {
				sep->m_user_data[0] = reinterpret_cast<void *>(6);
				sep->SetTexture(m_lineSepSurface, 0, 0);
				SetWidgetSizeZeroTimer(sep, rowW - sbW,
						       static_cast<float>(m_lineSepSurface->GetHeight()));
				if (!sbVisible) {
					SetWidgetPosZeroTimer(sep, sbW * -0.5f,
							      m_expandPanel->GetSize(0)->extract_y() * 0.5f -
							      static_cast<float>(nextIdx) * 60.0f);
				} else {
					SetWidgetPosZeroTimer(sep, sbW * -0.5f,
							      totalH * 0.5f - static_cast<float>(nextIdx) * 60.0f);
				}
			}
			sepCount = nextIdx;
		}
	}
}

void ImeCandidatePanel::SyncScrollBarMetrics(float totalH)
{
	m_scrollBar->SetMaxValue(totalH);
	m_scrollBar->SetVisibleAmount((m_displayMode == 2) ? (totalH * 0.5f)
							   : m_scrollView->GetSize(0)->extract_y());
	m_scrollBar->SetValue(0.0f, false);

	float viewH = m_scrollView->GetSize(0)->extract_y();
	if (static_cast<int32_t>(totalH) < static_cast<int32_t>(viewH) && m_displayMode != 2)
		m_scrollBar->Hide(0.0f, 0.0f);

	if (m_displayMode == 2) {
		paf::graph::DrawObj *trackObj = m_scrollBar->GetDrawObj(1);
		paf::graph::DrawObj *glowObj = m_scrollBar->GetDrawObj(3);
		glowObj->SetSize(paf::math::v3(trackObj->m_size.extract_x() - 6.0f,
					       trackObj->m_size.extract_y() - 6.0f, 0.0f));
	}
}

void ImeCandidatePanel::RebuildLayout()
{
	m_pressHighlight->Hide(0xff, new paf::Timer(50.0f), NULL, 0.0f);

	if (m_displayMode != 0) {
		ShowBarOnly();
		m_buttonsContainer->SetAlign(m_buttonsContainer->m_align_x, 2,
					     m_buttonsContainer->m_align_z, NULL);

		bool wrap = true;
		float extraPad = (m_displayMode == 2) ? 10.0f : 0.0f;
		float contH = m_buttonsContainer->GetSize(0)->extract_y();
		if (contH <= m_scrollView->GetSize(0)->extract_y())
			wrap = false;
		int32_t lastRow = LayoutRows(wrap, false);
		if (static_cast<float>(lastRow + 1) * 60.0f > m_scrollView->GetSize(0)->extract_y() && !wrap) {
			wrap = true;
			lastRow = LayoutRows(true, false);
		}
		float rowsH = static_cast<float>(lastRow + 1) * 60.0f;
		SyncScrollBarMetrics(rowsH + extraPad);
		UpdateRowSeparators(rowsH);
		int32_t finalRows = LayoutRows(wrap, true);
		float newH = wrap ? (static_cast<float>(finalRows + 1) * 60.0f + extraPad)
				  : m_scrollView->GetSize(0)->extract_y();
		float newW = 960.0f;
		float newX = 0.0f;
		if (m_displayMode == 2) {
			newW = 493.0f;
			newX = -467.0f;
		}
		paf::math::v4 v(newW, newH, 0.0f, 0.0f);
		m_buttonsContainer->SetSize(v, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		v = paf::math::v4(newX, (newH * -0.5f) - 60.0f, 0.0f, 0.0f);
		m_buttonsContainer->SetPos(v, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	} else if (m_symLeftSep != NULL) {
		m_pageDirLock = 0;
		paf::wstring str;
		float svW = m_scrollView->GetSize(0)->extract_x();
		float sepHalfW = m_symLeftSep->GetSize(0)->extract_x() * 0.5f;
		float cursorX = svW * -0.5f - sepHalfW;
		SetWidgetPosZeroTimer(m_symLeftSep, cursorX, 0.0f);

		for (int32_t i = 0; i < m_candCap; ++i) {
			paf::graph::TextObj *obj = GetSlotTextObj(static_cast<uint32_t>(i));
			if (obj != NULL) {
				obj->GetString(str);
				if (!str.empty()) {
					paf::math::v2 sz;
					obj->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, sz);
					obj->SetPos(paf::math::v3(cursorX + sz.extract_x() * 0.5f, 0.0f, 0.0f));
					cursorX += sz.extract_x();
				}
			}
		}
	}
}

int32_t ImeCandidatePanel::LayoutExpanded()
{
	float extraPad = (m_displayMode == 2) ? 10.0f : 0.0f;
	bool wrap = true;
	m_buttonsContainer->SetAlign(m_buttonsContainer->m_align_x, 2,
				     m_buttonsContainer->m_align_z, NULL);
	ShowBarOnly();

	float rows = static_cast<float>(LayoutRows(true, false) + 1);
	if (rows * 60.0f < m_scrollView->GetSize(0)->extract_y())
		wrap = false;
	SyncScrollBarMetrics((rows + extraPad) * 60.0f);

	float rowsH = static_cast<float>(LayoutRows(wrap, true) + 1) * 60.0f;
	float newH = rowsH + extraPad;
	SyncScrollBarMetrics(newH);
	UpdateRowSeparators(rowsH);
	if (!wrap)
		newH = m_scrollView->GetSize(0)->extract_y();
	SetWidgetSizeZeroTimer(m_buttonsContainer, 960.0f, newH);
	SetWidgetPosZeroTimer(m_buttonsContainer, 0.0f, (newH * -0.5f) - 60.0f);
	if (m_symLeftSep != NULL)
		m_symLeftSep->Hide(0.0f, 0.0f);
	return 0;
}

void ImeCandidatePanel::ApplyEntryStyle(int styleKind, int32_t index)
{
	float pt;
	uint32_t col;
	if (styleKind == 1) {
		pt = 24.3f;
		col = 0xBBBBBBBBU;
	} else if (styleKind == 2) {
		pt = 30.3f;
		col = 0xFFFFFFFFU;
		if (index != -1) {
			paf::graph::TextObj *obj = GetSlotTextObj(static_cast<uint32_t>(index));
			if (obj != NULL && obj->m_size.extract_x() > 240.0f)
				pt = 27.3f;
		}
	} else {
		pt = 26.3f;
		col = 0xFFFFFFFFU;
	}

	if (index >= 0) {
		paf::graph::TextObj *obj = GetSlotTextObj(static_cast<uint32_t>(index));
		if (obj != NULL) {
			obj->SetStyleAttribute(
				paf::graph::TextStyleAttribute_Point, 0, 0, pt);
			obj->m_color = col;
		}
	} else {
		for (int i = 0; i < m_candCap; ++i) {
			paf::graph::TextObj *obj = GetSlotTextObj(static_cast<uint32_t>(i));
			if (obj != NULL) {
				obj->SetStyleAttribute(
					paf::graph::TextStyleAttribute_Point, 0, 0, pt);
				obj->m_color = col;
			}
		}
	}
}

__attribute__((noinline)) void ImeCandidatePanel::HideExpandPanel()
{
	m_expandPanel->Hide(0.0f, 0.0f);
}

__attribute__((noinline)) bool ImeCandidatePanel::HasEntries() const
{
	return m_hasEntries;
}

__attribute__((noinline)) bool ImeCandidatePanel::HasSelection() const
{
	return m_selectedIndex != -1;
}

__attribute__((noinline)) void ImeCandidatePanel::ResetSelection()
{
	ResetPanelSelection(this);
}

void ImeCandidatePanel::ReleaseAllFocus(int mode)
{
	CandidateFocusQuery query;
	query.dir = mode;
	query.best = NULL;
	ImeForEachPanelButton(g_activePanel, this, &query);
	if (query.best == NULL)
		return;

	query.best->SetFocus(NULL);
	if ((FindSiblingActivePanel(this) != NULL && mode == 1) || mode == 6)
		ReleaseHighlightFocus(FindSiblingActivePanel(this));
	ReleaseHighlightFocus(this);
}

void ImeCandidatePanel::ClearAll()
{
	if (m_displayMode == 2) {
		if (m_listener != NULL)
			m_listener->OnCandidateModeChanged(false);
		m_expandPanel->Hide(0.0f, 0.0f);
	} else {
		m_displayMode = 0;
		m_fadeTimerTicks = -1;
		m_pageDirLock = 0;
		HideWithSlide();
		if (m_focusHighlightBtn->m_cursor_on)
			ReleaseAllFocus(0);
	}

	m_hasEntries = false;
	m_needsResetOnShow = false;
	m_pressHighlight->Hide(0.0f, 0.0f);
	int32_t total = static_cast<int32_t>(m_candCap) + m_symCap;
	m_entryCount = 0;
	m_measuredCount = 0;
	m_isSymbolMode = false;

	for (int32_t i = 0; i < total; ++i) {
		paf::graph::TextObj *obj = GetSlotTextObj(static_cast<uint32_t>(i));
		if (obj != NULL) {
			obj->SetLayoutAttribute(paf::graph::TextLayoutAttribute_Ellipsis, false);
			obj->SetString(paf::wstring(L""));
			obj->SetSize(paf::math::v3(0.0f, 0.0f, 0.0f));
			obj->SetPos(paf::math::v3(0.0f, 0.0f, 0.0f));
		}
	}

	ResetPanelSelection(this);
}

void ImeCandidatePanel::TrimDuplicateSymbols()
{
	paf::wstring firstStr;
	paf::wstring curStr;
	GetSlotTextObj(0)->GetString(firstStr);

	int32_t total = static_cast<int32_t>(m_candCap) + m_symCap;
	for (uint32_t i = m_entryCount; static_cast<int32_t>(i) < total; ++i) {
		paf::graph::TextObj *obj = GetSlotTextObj(i);
		if (obj == NULL)
			return;
		obj->GetString(curStr);
		if (firstStr[0] == curStr[0] &&
		    sce_paf_wcscmp(firstStr.c_str(), curStr.c_str()) == 0) {
			for (uint32_t j = i; j < m_candCap; ++j) {
				paf::graph::TextObj *o = GetSlotTextObj(j);
				o->SetString(paf::wstring(L""));
				o->SetLayoutAttribute(
					paf::graph::TextLayoutAttribute_Size,
					paf::math::v2(0.0f, 0.0f));
			}
			break;
		}
	}
}

void ImeCandidatePanel::DuplicateHalfCandidates()
{
	if (m_displayMode != 0)
		return;

	paf::wstring str;
	uint32_t srcIdx = 0;
	int32_t total = static_cast<int32_t>(m_candCap) + m_symCap;
	for (uint32_t i = m_entryCount; static_cast<int32_t>(i) < total; ++i) {
		if (srcIdx > m_entryCount - 1)
			break;
		paf::graph::TextObj *dstObj = GetSlotTextObj(i);
		if (dstObj == NULL)
			break;
		dstObj->GetString(str);
		if (str.empty()) {
			paf::graph::TextObj *srcObj = GetSlotTextObj(srcIdx);
			srcObj->GetString(str);
			paf::math::v2 sz;
			srcObj->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, sz);
			dstObj->SetString(str);
			dstObj->SetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, sz);
			++srcIdx;
		}
	}
	m_isSymbolMode = true;
}

void ImeCandidatePanel::SetDisplayMode(int mode)
{
	m_displayMode = static_cast<uint8_t>(mode);
	if (m_entryCount == 0)
		return;

	if (mode == 0) {
		float expandH = GetSize(0)->extract_y() - 8.0f;
		int32_t baseOffset = (ImeGetCandidateView()->GetLayoutMode() == 3) ? 0 : 247;
		float expH = static_cast<float>(baseOffset) + expandH + 1.0f;

		m_scrollView->SetParent(this, NULL, 0);
		SetWidgetSizeZeroTimer(m_scrollView, 890.0f, expandH);
		SetWidgetPosZeroTimer(m_scrollView, -35.0f, -4.0f);
		m_scrollView->SetSnapTime(0.0f);
		m_scrollView->SetViewFocus(paf::math::v2(0.0f, 0.0f), NULL, true, true);
		m_scrollView->SetMovableDirOn(2);

		if (m_collapseButton != NULL)
			m_collapseButton->Hide(0.0f, 0.0f);

		for (int32_t i = 0; i < static_cast<int32_t>(m_scrollView->m_children.size()); ++i) {
			paf::ui::Widget *child = m_scrollView->GetChild(i);
			uint32_t tag = reinterpret_cast<uintptr_t>(child->m_user_data[0]);
			if (tag == 4)
				child->Hide(0.0f, 0.0f);
			if (tag == 5) {
				child->Hide(0.0f, 0.0f);
				paf::math::v4 tmp(960.0f, child->GetSize(0)->extract_y(), 0.0f, 0.0f);
				child->SetSize(tmp, NULL, 0x10004, 0, 0.0f, NULL, NULL);
				tmp = paf::math::v4(0.0f, (expH - child->GetSize(0)->extract_y()) * 0.5f,
						    0.0f, 0.0f);
				child->SetPos(tmp, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			}
		}

		if (m_entryCount != 0)
			ShowWithSlide();
		if (m_symLeftSep != NULL)
			m_symLeftSep->Show(0xff, NULL, NULL, 0.0f);
		if (m_isSymbolMode)
			DuplicateHalfCandidates();
	} else if (mode == 1) {
		m_scrollView->SetSnapTime(0.0f);
		m_scrollView->SetParent(m_expandPanel, NULL, 0);
		SetWidgetSizeZeroTimer(m_scrollView, 960.0f, m_expandPanel->GetSize(0)->extract_y());
		SetWidgetPosZeroTimer(m_scrollView, 0.0f, 0.0f);
		m_scrollView->SetMovableDirOn(1);

		if (m_collapseButton != NULL)
			m_collapseButton->Show(0xff, NULL, NULL, 0.0f);

		for (int32_t i = 0; i < static_cast<int32_t>(m_scrollView->m_children.size()); ++i) {
			paf::ui::Widget *child = m_scrollView->GetChild(i);
			uint32_t tag = reinterpret_cast<uintptr_t>(child->m_user_data[0]);
			if (tag == 4 || tag == 5)
				child->Show(0xff, NULL, NULL, 0.0f);
		}
		if (m_isSymbolMode)
			TrimDuplicateSymbols();
	}
}

int ImeCandidatePanel::Collapse()
{
	if (m_displayMode == 1) {
		SetBehind(m_titleWidget);
		m_scrollBar->Hide(0.0f, 0.0f);
		if (m_focusHighlightBtn->m_cursor_on)
			ReleaseAllFocus(1);
		SetDisplayMode(0);
		m_buttonsContainer->SetAlign(m_buttonsContainer->m_align_x, 0,
					     m_buttonsContainer->m_align_z, NULL);
		SetWidgetSizeZeroTimer(m_buttonsContainer,
				       static_cast<float>(600 * (m_candCap + m_symCap)), 60.0f);
		SetWidgetPosZeroTimer(m_buttonsContainer, 0.0f, 0.0f);
		RebuildLayout();

		for (int32_t i = 0; i < static_cast<int32_t>(m_buttonsContainer->m_children.size()); ++i) {
			if (reinterpret_cast<uintptr_t>(m_buttonsContainer->GetChild(i)->m_user_data[0]) == 6)
				m_buttonsContainer->GetChild(i)->DestroyWidget();
		}
	}
	return 0;
}

void ImeCandidatePanel::HideAndClear()
{
	if (m_displayMode == 1) {
		Collapse();
		m_expandPanel->Hide(0.0f, 0.0f);
	} else {
		if (m_listener != NULL)
			m_listener->OnCandidateModeChanged(false);
		for (int32_t i = 0; i < static_cast<int32_t>(m_buttonsContainer->m_children.size()); ++i) {
			if (reinterpret_cast<uintptr_t>(m_buttonsContainer->GetChild(i)->m_user_data[0]) == 6)
				m_buttonsContainer->GetChild(i)->DestroyWidget();
		}
		m_hasEntries = false;
	}
	m_scrollBar->SetValue(0.0f, false);
	m_scrollBar->Hide(0.0f, 0.0f);
}

void ImeCandidatePanel::ResetEntriesImmediate()
{
	if (m_displayMode == 0) {
		if (m_focusHighlightBtn->m_cursor_on) {
			if (FindSiblingActivePanel(this) != NULL) {
				paf::graph::TextObj *obj = GetSlotTextObj(m_focusIndex);
				int32_t cx = static_cast<int32_t>(
					obj->m_pos.extract_x() + (890.0f - obj->m_size.extract_x()) * 0.5f);
				paf::math::v2 vf = m_scrollView->GetViewFocus();
				if (static_cast<float>(static_cast<int32_t>(
					(static_cast<float>(cx) - vf.extract_x()) - 445.0f) + 480) < 493.0f) {
					FindSiblingActivePanel(this)->m_scrollView->SetFocus(NULL);
					ReleaseHighlightFocus(this);
				} else {
					ReleaseAllFocus(0);
				}
			} else {
				ReleaseAllFocus(0);
			}
		}

		uint32_t effCount = m_isSymbolMode ? m_entryCount * 2 : m_entryCount;
		if (m_measuredCount != effCount && !m_hasEntries) {
			for (int32_t i = 0; i < m_candCap; ++i) {
				GetSlotTextObj(static_cast<uint32_t>(i))->m_color = 0;
				GetSlotTextObj(static_cast<uint32_t>(i))->SetLayoutAttribute(
					paf::graph::TextLayoutAttribute_Ellipsis, false);
				GetSlotTextObj(static_cast<uint32_t>(i))->SetString(paf::wstring(L""));
				GetSlotTextObj(static_cast<uint32_t>(i))->SetSize(paf::math::v3(0.0f, 0.0f, 0.0f));
			}
		}

		float vfX = m_scrollView->GetViewFocus().extract_x();
		float svW = m_scrollView->GetSize(0)->extract_x();
		m_buttonsContainer->HandleHorizontalSwipe(
			static_cast<int>(vfX - svW * 0.5f),
			static_cast<int>(m_isSymbolMode ? m_entryCount * 2 : m_entryCount));

		if (m_fadeTimerTicks < 0)
			m_fadeTimerTicks = 0;
		paf::ui::Widget *sv = m_scrollView;
		sv->m_hit_detect_b_mode = 3;
		sv->m_hit_detect_mode = 3;
		m_pressHighlight->Hide(0.0f, 0.0f);
		paf::ui::Widget *eb = m_expandButton;
		eb->m_hit_detect_mode = 3;
		eb->m_hit_detect_b_mode = 3;
		m_displayMode = 0;
	} else {
		if (m_focusHighlightBtn->m_cursor_on)
			ReleaseAllFocus(0);
		m_fadeTimerTicks = -1;
		m_scrollView->SetSnapTime(0.0f);
		m_scrollView->SetViewFocus(paf::math::v2(0.0f, 0.0f), NULL, true, true);
		m_buttonsContainer->Hide(0.0f, 0.0f);
		int32_t total = static_cast<int32_t>(m_candCap) + m_symCap;
		for (int32_t i = 0; i < total; ++i) {
			GetSlotTextObj(static_cast<uint32_t>(i))->m_color = 0;
			GetSlotTextObj(static_cast<uint32_t>(i))->SetLayoutAttribute(
				paf::graph::TextLayoutAttribute_Ellipsis, false);
			GetSlotTextObj(static_cast<uint32_t>(i))->SetString(paf::wstring(L""));
			GetSlotTextObj(static_cast<uint32_t>(i))->SetSize(paf::math::v3(0.0f, 0.0f, 0.0f));
		}
		for (int32_t i = 0; i < static_cast<int32_t>(m_buttonsContainer->m_children.size()); ++i) {
			if (reinterpret_cast<uintptr_t>(m_buttonsContainer->GetChild(i)->m_user_data[0]) == 6)
				m_buttonsContainer->GetChild(i)->DestroyWidget();
		}
	}

	m_entryCount = 0;
	m_measuredCount = 0;
	m_isSymbolMode = false;
	m_hasEntries = false;
	m_needsResetOnShow = false;
	m_pageDirLock = 0;

	ResetPanelSelection(this);
}

int32_t ImeCandidatePanel::ScrollToCandidate(int32_t index, int dir)
{
	if (index < 0 && static_cast<uint32_t>(index) >= m_entryCount)
		return -1;

	float containerH = m_buttonsContainer->GetSize(0)->extract_y();
	paf::graph::TextObj *obj = GetSlotTextObj(static_cast<uint32_t>(index));
	paf::math::v2 vf = m_scrollView->GetViewFocus();
	int32_t result = -1;

	if (m_displayMode != 0) {
		if (index == 0) {
			float targetY = -((containerH + m_expandPanel->GetSize(0)->extract_y()) * 0.5f) - 60.0f;
			m_scrollView->SetViewFocus(paf::math::v2(vf.extract_x(), targetY),
						   new (ImeGetHeap()) paf::Timer(100.0f, 4), true, true);
		} else {
			if (m_buttonsContainer->GetSize(0)->extract_y() > m_expandPanel->GetSize(0)->extract_y()) {
				float itemTop = (obj->m_pos.extract_y() - containerH) - 60.0f;
				float topBound = (vf.extract_y() + m_expandPanel->GetSize(0)->extract_y() * 0.5f) - 20.0f;
				float botBound = (vf.extract_y() - m_expandPanel->GetSize(0)->extract_y() * 0.5f) + 20.0f;
				if (topBound < itemTop) {
					float targetY = itemTop - ((m_expandPanel->GetSize(0)->extract_y() - 60.0f) * 0.5f);
					m_scrollView->SetViewFocus(
						paf::math::v2(vf.extract_x(), targetY),
						new (ImeGetHeap()) paf::Timer(100.0f, 4), true, true);
				} else if (botBound > itemTop) {
					float targetY = (itemTop + 60.0f) - 2.5f;
					m_scrollView->SetViewFocus(
						paf::math::v2(vf.extract_x(), targetY),
						new (ImeGetHeap()) paf::Timer(100.0f, 4), true, true);
				}
			}
		}
		return -1;
	}

	float itemW = obj->m_size.extract_x();
	if (index == 0) {
		m_scrollView->SetViewFocus(paf::math::v2(0.0f, 0.0f),
					   new (ImeGetHeap()) paf::Timer(100.0f, 4), true, true);
		m_scrollView->SetTimerListener(
			0x1000000, 100.0f,
			NewEventListener(OnScrollResetTimer, this));
		result = 1;
	} else {
		float center = obj->m_pos.extract_x() + (890.0f - itemW) * 0.5f;
		paf::math::v2 curVf = m_scrollView->GetViewFocus();
		if (m_scrollView->m_clip_children) {
			bool needScroll = (center < curVf.extract_x()) ||
				(curVf.extract_x() + m_scrollView->GetSize(0)->extract_x() < center + itemW);
			if (needScroll) {
				float targetX = 0.0f;
				if (dir == 0 || dir == 2)
					targetX = center;
				else if (dir == 1)
					targetX = (center + itemW) - m_scrollView->GetSize(0)->extract_x();
				m_scrollView->SetViewFocus(
					paf::math::v2(targetX, 0.0f),
					new (ImeGetHeap()) paf::Timer(100.0f, 4), true, true);
				m_scrollView->SetTimerListener(
					0x1000000, 100.0f,
					NewEventListener(OnMoreScrollRevealTimer, this));
				result = 1;
			}
		}
	}

	if (m_moreScrollBtn != NULL) {
		if (result <= 0)
			m_focusHighlightBtn->SetFocus(NULL);
		paf::math::v3 pos = obj->m_pos;
		float x = pos.extract_x();
		if (index == 0) {
			float svW = m_scrollView->GetSize(0)->extract_x();
			float sepW = m_symLeftSep->GetSize(0)->extract_x();
			x = (-svW * 0.5f - sepW * 0.5f) + obj->m_size.extract_x() * 0.5f;
		}
		SetWidgetPosZeroTimer(m_focusHighlightBtn, x, pos.extract_y());
		SetWidgetSizeZeroTimer(m_focusHighlightBtn,
				       obj->m_size.extract_x(), obj->m_size.extract_y());
	}
	return result;
}

void ImeCandidatePanel::MoveSelection(int dir, const paf::wstring *prefix)
{
	if (GetSlotTextObj(0)->m_color == 0)
		return;
	if (m_scrollView->m_map_t_listener.find(0x1000000) !=
	    m_scrollView->m_map_t_listener.end())
		return;

	float contH = m_buttonsContainer->GetSize(0)->extract_y();
	int32_t prevSel = m_selectedIndex;

	if (prevSel < 0) {
		if (dir != 2) {
			RebuildLayout();
			m_scrollView->SetViewFocus(paf::math::v2(0.0f, 0.0f), NULL, true, true);
			ApplyEntryStyle(1, -1);
			ApplyEntryStyle(2, 0);
			m_selectedIndex = 0;
			if (m_displayMode != 0)
				m_scrollView->SetSnapTime(0.0f);
			return;
		}
		m_selectedIndex = 0;
		prevSel = 0;
	}

	if (!IsPanelReady(this) && dir == 1)
		return;

	float svW = m_scrollView->GetSize(0)->extract_x();
	ImeCandidateButton *btn = m_buttonsContainer;
	if (dir == 0) {
		uint32_t nextIdx = static_cast<uint32_t>(m_selectedIndex + 1);
		m_selectedIndex = static_cast<int32_t>(nextIdx);
		if (nextIdx > m_entryCount - 1) {
			m_selectedIndex = 0;
			paf::ui::ScrollViewBase *sv = m_scrollView;
			float totalW = 0.0f;
			for (uint32_t i = 0; i < m_entryCount; ++i) {
				uint32_t maxIdx = static_cast<uint32_t>(btn->m_candCap) + btn->m_symCap - 1;
				uint32_t ci = (i > maxIdx) ? maxIdx : i;
				totalW += btn->m_slots[ci].textObj->m_size.extract_x();
			}
			if (sv->m_clip_children) {
				if (m_displayMode != 0) {
					paf::math::v2 vf = m_scrollView->GetViewFocus();
					float targetY = -((contH + m_expandPanel->GetSize(0)->extract_y()) * 0.5f) - 60.0f;
					sv->SetViewFocus(paf::math::v2(vf.extract_x(), targetY),
							 new (ImeGetHeap()) paf::Timer(100.0f, 4), true, true);
				} else {
					sv->SetViewFocus(
						paf::math::v2(totalW + svW * 0.5f, 0.0f),
						new (ImeGetHeap()) paf::Timer(100.0f, 4), true, true);
					m_scrollView->SetTimerListener(
						0x1000000, 100.0f,
						NewEventListener(OnScrollResetTimer, this));
				}
			}
			ApplyEntryStyle(1, prevSel);
			ApplyEntryStyle(2, m_selectedIndex);
			return;
		}
	} else if (dir == 1) {
		--m_selectedIndex;
		if (m_selectedIndex < 0) {
			paf::ui::ScrollViewBase *sv = m_scrollView;
			m_selectedIndex = static_cast<int32_t>(m_entryCount) - 1;
			if (sv->m_clip_children) {
				float totalW = 0.0f;
				for (uint32_t i = 0; i < m_entryCount; ++i) {
					uint32_t maxIdx = static_cast<uint32_t>(btn->m_candCap) + btn->m_symCap - 1;
					uint32_t ci = (i > maxIdx) ? maxIdx : i;
					totalW += btn->m_slots[ci].textObj->m_size.extract_x();
				}
				if (m_displayMode != 0) {
					paf::math::v2 vf = sv->GetViewFocus();
					float targetY = -((contH + m_expandPanel->GetSize(0)->extract_y()) * 0.5f) - 60.0f;
					sv->SetViewFocus(paf::math::v2(vf.extract_x(), targetY),
							 new (ImeGetHeap()) paf::Timer(100.0f, 4), true, true);
				} else {
					sv->SetViewFocus(
						paf::math::v2(totalW - svW, 0.0f),
						new (ImeGetHeap()) paf::Timer(100.0f, 4), true, true);
					m_scrollView->SetTimerListener(
						0x1000000, 100.0f,
						NewEventListener(OnScrollResetTimer, this));
				}
			}
			ApplyEntryStyle(1, prevSel);
			ApplyEntryStyle(2, m_selectedIndex);
			return;
		}
	} else if (dir == 2) {
		if (prefix == NULL)
			return;
		int32_t foundIdx = -1;
		for (uint32_t i = 0; i < m_entryCount; ++i) {
			paf::graph::TextObj *obj = GetSlotTextObj(i);
			if (obj != NULL) {
				paf::wstring label;
				obj->GetString(label);
				if (sce_paf_wcscmp(prefix->c_str(), label.c_str()) == 0) {
					foundIdx = static_cast<int32_t>(i);
					break;
				}
			}
		}
		if (foundIdx == -1)
			return;
		m_selectedIndex = foundIdx;
		for (uint32_t j = 0; j < m_entryCount; ++j)
			ApplyEntryStyle(1, static_cast<int32_t>(j));
	}

	ScrollToCandidate(m_selectedIndex, dir);
	ApplyEntryStyle(1, prevSel);
	ApplyEntryStyle(2, m_selectedIndex);
}

void ImeCandidatePanel::DecideSelected()
{
	if (static_cast<uint32_t>(m_selectedIndex) >= m_entryCount)
		return;

	paf::graph::TextObj *obj = GetSlotTextObj(static_cast<uint32_t>(m_selectedIndex));
	if (obj != NULL) {
		paf::wstring label;
		ImeCandidateEntry entry;
		obj->GetString(label);
		entry.text.Assign(reinterpret_cast<const uint16_t *>(label.c_str()));
		entry.extra = m_buttonsContainer->m_slots[m_selectedIndex].extra;
		if (m_listener != NULL)
			m_listener->OnCandidateDecided(m_selectedIndex, &entry);
	}
	ResetPanelSelection(this);
}

void ImeCandidatePanel::ApplyModeAndExpand(int mode)
{
	int32_t baseOffset = (ImeGetCandidateView()->GetLayoutMode() == 3) ? 0 : 247;
	float panelTop = (static_cast<float>(baseOffset) + (-272.0f)) - (GetSize(0)->extract_y() * 0.5f);
	int32_t baseOffset2 = (ImeGetCandidateView()->GetLayoutMode() == 3) ? 0 : 247;
	ImeResource *res = ImeResource::GetInstance();
	paf::intrusive_ptr<paf::graph::Surface> curSurf;
	float expandedH = static_cast<float>(baseOffset2) + 60.0f + 1.0f;

	if (mode == 1) {
		m_lineSepSurface = res->GetTexture(0xA1B97E43U);
		m_scrollView->SetViewPadding(
			paf::math::v4(0.0f, -5.0f, 0.0f, 5.0f));
		Hide(0.0f, 0.0f);
		SetSize(paf::math::v4(493.0f, GetSize(0)->extract_y(), 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		SetPos(paf::math::v4(-163.5f, panelTop, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		SetWidgetColorZero(this);
		m_expandButton->Hide(0.0f, 0.0f);
		m_scrollView->SetParent(m_expandPanel, NULL, 0);
		m_buttonsContainer->SetSize(paf::math::v4(493.0f, 184.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		m_expandPanel->SetSize(paf::math::v4(493.0f, 184.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		m_expandPanel->SetPos(paf::math::v4(0.0f, (GetSize(0)->extract_y() - 184.0f) * 0.5f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		ScePafWidget_42C5A4D4(m_expandPanel, 2, 0);
		if (ImeGetFramework()->QueryState(6) != 0) {
			ScePafWidget_164BFFA5(m_expandPanel, 32);
			ScePafWidget_21125870(m_expandPanel, 16);
		}
		m_expandPanel->SetTexture(res->GetTexture(0xC5225EBCU));
		SetWidgetColorZero(m_expandPanel);
		m_scrollView->m_clip_children = true;
		m_scrollView->m_hit_detect_mode = 0;
		m_scrollView->m_hit_detect_b_mode = 0;
		m_scrollView->SetSnapTime(0.0f);
		m_scrollView->SetSize(paf::math::v4(493.0f, 184.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		m_scrollView->SetPos(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		m_scrollView->SetMovableDirOn(1);

		m_scrollBar->SetSize(paf::math::v4(70.0f, 144.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		m_scrollBar->SetPos(paf::math::v4(-281.5f, 10.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		curSurf = res->GetTexture(0x9C5E1CFCU);
		m_scrollBar->SetTexture(curSurf, 0, 0);
		m_scrollBar->GetDrawObj(0)->SetSize(
			paf::math::v3(static_cast<float>(curSurf->GetWidth()), 142.0f, 0.0f));
		m_scrollBar->CreateSliderGlow();
		paf::graph::DrawObj *glowObj = m_scrollBar->GetDrawObj(3);
		glowObj->SetTexture(res->GetTexture(0xA5A1A5E9U), 0);
		glowObj->SetSize(
			paf::math::v3(static_cast<float>(curSurf->GetWidth()), 144.0f, 0.0f));
		m_scrollBar->ShowGlow(3, false);
		curSurf = res->GetTexture(0xEB25831EU);
		m_scrollBar->SetTexture(curSurf, 1, 0);
		m_scrollBar->SetSliderSize(
			paf::math::v4(static_cast<float>(curSurf->GetWidth()), 144.0f, 0.0f, 0.0f));
		for (int32_t i = 0; i < static_cast<int32_t>(m_scrollBar->m_children.size()); ++i)
			m_scrollBar->GetChild(i)->EnableEvent(0xE0);
		if (m_collapseButton != NULL)
			m_collapseButton->Hide(0.0f, 0.0f);
		if (m_symLeftSep != NULL)
			m_symLeftSep->Hide(0.0f, 0.0f);
		for (int32_t i = 0; i < static_cast<int32_t>(m_scrollView->m_children.size()); ++i) {
			paf::ui::Widget *child = m_scrollView->GetChild(i);
			switch (reinterpret_cast<uintptr_t>(child->m_user_data[0])) {
			case 4:
			case 5:
				child->Hide(0.0f, 0.0f);
				break;
			case 8:
				child->SetPos(paf::math::v4(0.0f, (184.0f - child->GetSize(0)->extract_y()) * 0.5f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
				child->Show(0xff, NULL, NULL, 0.0f);
				break;
			case 9:
				child->SetPos(paf::math::v4(0.0f, (child->GetSize(0)->extract_y() - 184.0f) * 0.5f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
				child->Show(0xff, NULL, NULL, 0.0f);
				break;
			default:
				break;
			}
		}
	} else {
		m_displayMode = 1;
		SetSize(paf::math::v4(960.0f, GetSize(0)->extract_y(), 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		SetPos(paf::math::v4(0.0f, panelTop, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		Collapse();
		ScePafWidget_42C5A4D4(m_expandPanel, 0, 0);
		if (ImeGetFramework()->QueryState(6) != 0) {
			ScePafWidget_164BFFA5(m_expandPanel, 32);
			ScePafWidget_21125870(m_expandPanel, 16);
		}
		m_expandPanel->SetSize(paf::math::v4(960.0f, expandedH, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		m_expandPanel->SetPos(paf::math::v4(0.0f, ((60.0f - expandedH) - 8.0f) * 0.5f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		m_expandPanel->Hide(0.0f, 0.0f);
		float sbH = (expandedH - 60.0f) - 20.0f;
		m_scrollBar->SetSize(paf::math::v4(70.0f, sbH, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		m_scrollBar->SetPos(paf::math::v4(445.0f, -35.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		curSurf = res->GetTexture(0xA1524EAEU);
		m_scrollBar->SetTexture(curSurf, 0, 0);
		m_scrollBar->GetDrawObj(0)->SetSize(
			paf::math::v3(static_cast<float>(curSurf->GetWidth()), sbH, 0.0f));
		m_scrollBar->SetTexture(res->GetTexture(0xF2B44458U), 1, 0);
		m_scrollBar->SetSliderSize(
			paf::math::v4(static_cast<float>(curSurf->GetWidth()), sbH, 0.0f, 0.0f));
		for (int32_t i = 0; i < static_cast<int32_t>(m_scrollBar->m_children.size()); ++i)
			m_scrollBar->GetChild(i)->DisableEvent(0xE0);
	}
}

void ImeCandidatePanel::SetOverlayMode(int mode)
{
	if (mode == 1) {
		m_displayMode = 2;
		ApplyModeAndExpand(1);
		if (GetSlotTextObj(0)->m_color != 0)
			RebuildLayout();
		return;
	}

	m_displayMode = 1;
	ApplyModeAndExpand(0);
	if (GetSlotTextObj(0)->m_color == 0)
		return;

	int32_t totalW = 0;
	paf::wstring str;
	paf::graph::TextLayoutCharInfo charInfo;
	for (uint32_t i = 0; i < m_entryCount; ++i) {
		bool isEllipsis;
		GetSlotTextObj(i)->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Ellipsis, isEllipsis);
		if (isEllipsis) {
			GetSlotTextObj(i)->GetString(str);
			GetSlotTextObj(i)->GetCharInfo(str.length(), charInfo);
			if (static_cast<float>(static_cast<int32_t>(charInfo.x)) < 890.0f) {
				GetSlotTextObj(i)->SetLayoutAttribute(
					paf::graph::TextLayoutAttribute_Ellipsis, false);
				GetSlotTextObj(i)->SetLayoutAttribute(
					paf::graph::TextLayoutAttribute_Size,
					paf::math::v2(charInfo.x + 50.0f, 60.0f));
			}
		}
		totalW = static_cast<int32_t>(static_cast<float>(totalW) + GetSlotTextObj(i)->m_size.extract_x());
	}

	if (totalW > 960) {
		uint32_t effCount = m_isSymbolMode ? m_entryCount * 2 : m_entryCount;
		if (effCount < 8)
			DuplicateHalfCandidates();
		paf::ui::Widget *sv = m_scrollView;
		sv->m_hit_detect_mode = 0;
		sv->m_hit_detect_b_mode = 0;
		m_scrollView->m_clip_children = true;
		paf::ui::Widget *eb = m_expandButton;
		eb->m_hit_detect_mode = 0;
		eb->m_hit_detect_b_mode = 0;
		m_expandButton->Show(0xff, NULL, NULL, 0.0f);
	} else {
		paf::ui::Widget *sv = m_scrollView;
		sv->m_hit_detect_b_mode = 2;
		sv->m_hit_detect_mode = 2;
		m_scrollView->m_clip_children = false;
		m_expandButton->Hide(0.0f, 0.0f);
	}
	RebuildLayout();
	ShowWithSlide();
	m_buttonsContainer->Show(0xff, NULL, NULL, 0.0f);
}

int32_t ImeCandidatePanel::FindVisibleCandidateIndex(int mode)
{
	if (m_entryCount == 0)
		return -1;

	paf::math::v2 vf = m_scrollView->GetViewFocus();
	int32_t vx = static_cast<int32_t>(vf.extract_x());
	int32_t bestDelta = (mode == 0) ? 960 : 0;
	int32_t bestIdx = -1;

	if (m_displayMode == 0) {
		bestIdx = 0;
		for (uint32_t i = 0; i < m_entryCount; ++i) {
			paf::graph::TextObj *obj = GetSlotTextObj(i);
			float posX = obj->m_pos.extract_x();
			int32_t itemX = static_cast<int32_t>(posX + m_scrollView->GetSize(0)->extract_x() * 0.5f);
			if (itemX > vx &&
			    (m_scrollView->GetSize(0)->extract_x() + static_cast<float>(vx)) >
			    (static_cast<float>(itemX) + obj->m_size.extract_x())) {
				if (mode == 0) {
					if (bestDelta > sce_paf_abs(vx - itemX)) {
						bestDelta = sce_paf_abs(vx - itemX);
						bestIdx = static_cast<int32_t>(i);
					}
				} else if (bestDelta < sce_paf_abs(vx - itemX)) {
					int32_t avx = sce_paf_abs(vx);
					int32_t aix = sce_paf_abs(itemX);
					bestDelta = sce_paf_abs(avx - aix);
					bestIdx = static_cast<int32_t>(i);
				}
			}
		}
	} else {
		if (m_scrollBar->m_max_value <= m_scrollView->GetSize(0)->extract_y())
			return 0;

		paf::graph::TextObj *lastObj = GetSlotTextObj(m_entryCount - 1);
		float lastPosY = lastObj->m_pos.extract_y();
		float lastY = (lastPosY - m_buttonsContainer->GetSize(0)->extract_y() * 0.5f) +
			      lastObj->m_size.extract_y() * 0.5f;
		paf::math::v2 vf2 = m_scrollView->GetViewFocus();
		float vfY = vf2.extract_y();
		float contH = m_buttonsContainer->GetSize(0)->extract_y();
		float topBound = ((contH + m_scrollView->GetSize(0)->extract_y()) * 0.5f +
				  60.0f) + vfY;
		if (lastY > topBound)
			topBound = lastY;

		for (uint32_t i = 0; i < m_entryCount; ++i) {
			paf::graph::TextObj *obj = GetSlotTextObj(i);
			float posY = obj->m_pos.extract_y();
			float y = (posY - m_buttonsContainer->GetSize(0)->extract_y() * 0.5f) +
				  obj->m_size.extract_y() * 0.5f;
			if (mode == 0) {
				if (y <= topBound) {
					bestIdx = static_cast<int32_t>(i);
					break;
				}
			} else {
				if ((topBound - m_scrollView->GetSize(0)->extract_y()) > (y - 60.0f)) {
					bestIdx = static_cast<int32_t>(i);
					break;
				}
				if ((y - 60.0f) < lastY) {
					bestIdx = static_cast<int32_t>(i);
					break;
				}
			}
		}
	}
	return bestIdx;
}

void ImeCandidatePanel::HandleFocusEnter()
{
	if (m_moreScrollBtn != NULL) {
		m_focusHighlightBtn->Show(0xff, NULL, NULL, 0.0f);
		m_focusHighlightBtn->SetFocus(NULL);
		m_moreScrollBtn->DestroyWidget();
		m_moreScrollBtn = NULL;
		return;
	}

	float vfX = m_scrollView->m_viewFocus0.extract_x();
	float vfY = m_scrollView->m_viewFocus0.extract_y();
	int32_t targetIdx = 0;
	ImeCandidateButton *btn = m_buttonsContainer;

	if (m_displayMode == 0) {
		int32_t limitX = static_cast<int32_t>(vfX + 480.0f);
		m_scrollView->GetViewFocus();
		if (m_scrollView->m_clip_children && static_cast<float>(limitX) > 890.0f) {
			m_expandButton->SetFocus(NULL);
			return;
		}
		int32_t startIdx = FindVisibleCandidateIndex(0);
		if (startIdx < 0)
			return;
		btn = m_buttonsContainer;
		int32_t accW = 0;
		for (uint32_t n = 0; n < m_entryCount; ++n) {
			if (!m_scrollView->m_clip_children &&
			    static_cast<uint32_t>(startIdx) + n >= m_entryCount)
				break;
			uint32_t idx = (static_cast<uint32_t>(startIdx) + m_entryCount + n) % m_entryCount;
			uint32_t maxIdx = static_cast<uint32_t>(btn->m_candCap) + btn->m_symCap - 1;
			if (idx > maxIdx)
				idx = maxIdx;
			accW = static_cast<int32_t>(
				static_cast<float>(accW) + btn->m_slots[idx].textObj->m_size.extract_x());
			if (static_cast<float>(accW) < 890.0f) {
				if (accW > limitX) {
					targetIdx = static_cast<int32_t>(
						(static_cast<uint32_t>(startIdx) + m_entryCount + n) %
						m_entryCount);
					break;
				}
				targetIdx = static_cast<int32_t>(
					(static_cast<uint32_t>(startIdx) + m_entryCount + n) %
					m_entryCount);
			}
		}
	} else if (m_displayMode == 2) {
		float limX = vfX + 480.0f;
		if (limX > 493.0f) {
			float viewH = m_scrollView->GetSize(0)->extract_y();
			if (vfY < -viewH) {
				ReleaseAllFocus(5);
				return;
			}
		}
		paf::math::v2 vf = m_scrollView->GetViewFocus();
		float curVfY = vf.extract_y();
		float contH = m_buttonsContainer->GetSize(0)->extract_y();
		int32_t topBoundInt = static_cast<int32_t>(
			((contH + m_scrollView->GetSize(0)->extract_y()) * 0.5f +
			 60.0f) + curVfY);
		int32_t startIdx = FindVisibleCandidateIndex(0);
		if (startIdx < 0)
			return;
		int32_t panelY = static_cast<int32_t>(
			GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y());
		float prevRowY = 0.0f;
		float topBound = static_cast<float>(topBoundInt);
		for (uint32_t i = static_cast<uint32_t>(startIdx); i < m_entryCount;) {
			float svH = m_scrollView->GetSize(0)->extract_y();
			uint32_t nextI = i + 1;
			if ((topBound - svH) <= (prevRowY - 60.0f)) {
				paf::graph::TextObj *obj = GetSlotTextObj(i);
				paf::graph::TextObj *nextObj = GetSlotTextObj(
					(nextI + m_entryCount) % m_entryCount);
				float centerX = obj->m_pos.extract_x() + (m_scrollView->GetSize(0)->extract_x() + obj->m_size.extract_x()) * 0.5f;
				prevRowY = (obj->m_pos.extract_y() - m_buttonsContainer->GetSize(0)->extract_y() * 0.5f) +
					   obj->m_size.extract_y() * 0.5f;
				if (limX <= 493.0f || obj->m_pos.extract_y() == nextObj->m_pos.extract_y()) {
					if (centerX > limX && (vfY + 30.0f) <= static_cast<float>(panelY) &&
					    (vfY + 30.0f) >= (static_cast<float>(panelY) - 60.0f)) {
						targetIdx = static_cast<int32_t>(i);
						break;
					}
				} else {
					if ((vfY - 30.0f) <= static_cast<float>(panelY) &&
					    (vfY - 30.0f) >= (static_cast<float>(panelY) - 60.0f)) {
						targetIdx = static_cast<int32_t>(i);
						break;
					}
					targetIdx = static_cast<int32_t>(i);
				}
				if (obj->m_pos.extract_y() != nextObj->m_pos.extract_y())
					panelY = static_cast<int32_t>(static_cast<float>(panelY) - obj->m_size.extract_y());
				if (i == m_entryCount - 1 && targetIdx == 0)
					targetIdx = static_cast<int32_t>(i);
			}
			i = nextI;
		}
		btn = m_buttonsContainer;
	}

	m_focusIndex = targetIdx;
	uint32_t ti = static_cast<uint32_t>(targetIdx);
	uint32_t tmax = static_cast<uint32_t>(btn->m_candCap) + btn->m_symCap - 1;
	if (ti > tmax)
		ti = tmax;
	paf::graph::TextObj *focusObj = btn->m_slots[ti].textObj;
	paf::math::v2 focusSz(0.0f, 0.0f);
	focusObj->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, focusSz);
	paf::math::v4 tmp(focusSz.extract_x(), focusSz.extract_y(), 0.0f, 0.0f);
	m_focusHighlightBtn->SetSize(tmp, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	tmp = paf::math::v4(focusObj->m_pos.extract_x(), focusObj->m_pos.extract_y(), 0.0f, 0.0f);
	m_focusHighlightBtn->SetPos(tmp, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	m_focusHighlightBtn->Show(0xff, NULL, NULL, 0.0f);
	m_focusHighlightBtn->SetFocus(NULL);

	ImeCandidatePanel *sibling = FindSiblingActivePanel(this);
	if (sibling != NULL)
		ReleaseHighlightFocus(sibling);
}

__attribute__((noinline)) void ImeCandidatePanel::SyncExpandedFocus()
{
	if (m_expandButton->m_show_a_sum >= 0.02f) {
		m_expandButton->SetFocus(NULL);
	} else if (m_entryCount != 0) {
		HandleFocusEnter();
	}
}

__attribute__((noinline)) void ImeCandidatePanel::FocusFirstOrReturn()
{
	if (m_scrollView != NULL && m_scrollView->m_show_a_sum >= 0.02f)
		m_scrollView->SetFocus(NULL);
}

int ImeCandidatePanel::CountRowsBefore(int index) const
{
	int rows = 1;
	if (index < static_cast<int>(m_entryCount)) {
		for (int i = 0; i < index; ++i) {
			if (GetSlotTextObj(static_cast<uint32_t>(i))->m_pos.extract_y() !=
			    GetSlotTextObj(static_cast<uint32_t>(i + 1))->m_pos.extract_y()) {
				++rows;
			}
		}
	}
	return rows;
}

void ImeCandidatePanel::HandleMoreFocusMove()
{
	paf::math::v2 vf1 = m_scrollView->m_viewFocus1;
	ImeCandidatePanel *sibling = FindSiblingActivePanel(this);
	if (sibling == NULL)
		return;
	if (sibling->m_focusHighlightBtn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x() !=
	    vf1.extract_x() ||
	    sibling->m_focusHighlightBtn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y() !=
	    vf1.extract_y())
		return;

	int32_t startIdx = FindVisibleCandidateIndex(0);
	if (startIdx < 0)
		return;

	int32_t targetIdx = startIdx;
	ImeCandidateButton *container = m_buttonsContainer;
	if (m_displayMode == 2) {
		for (uint32_t i = static_cast<uint32_t>(startIdx); i < m_entryCount; ++i) {
			uint32_t maxIdx = static_cast<uint32_t>(container->m_candCap) + container->m_symCap - 1;
			uint32_t ci = (i > maxIdx) ? maxIdx : i;
			paf::graph::TextObj *obj = container->m_slots[ci].textObj;
			uint32_t si = (static_cast<uint32_t>(startIdx) > maxIdx) ? maxIdx : static_cast<uint32_t>(startIdx);
			paf::graph::TextObj *startObj = container->m_slots[si].textObj;
			if (obj->m_pos.extract_y() != startObj->m_pos.extract_y()) {
				targetIdx = static_cast<int32_t>(i) - 1;
				break;
			}
			float cx = obj->m_pos.extract_x() +
				   (m_scrollView->GetSize(0)->extract_x() + obj->m_size.extract_x()) * 0.5f;
			paf::math::v2 sibVf = sibling->m_scrollView->GetViewFocus();
			container = m_buttonsContainer;
			if (((vf1.extract_x() + 385.0f - sibVf.extract_x()) - 445.0f + 445.0f) < cx) {
				targetIdx = static_cast<int32_t>(i);
				break;
			}
		}
	} else if (m_displayMode == 0) {
		float accW = 0.0f;
		for (uint32_t n = 0; n < m_entryCount; ++n) {
			if (!m_scrollView->m_clip_children &&
			    static_cast<uint32_t>(startIdx) + n >= m_entryCount)
				break;
			uint32_t idx = (static_cast<uint32_t>(startIdx) + m_entryCount + n) % m_entryCount;
			uint32_t maxIdx = static_cast<uint32_t>(container->m_candCap) + container->m_symCap - 1;
			if (idx > maxIdx)
				idx = maxIdx;
			accW += container->m_slots[idx].textObj->m_size.extract_x();
			if (accW < 890.0f) {
				if (accW > vf1.extract_x() + 287.0f) {
					targetIdx = static_cast<int32_t>(
						(static_cast<uint32_t>(startIdx) + m_entryCount + n) %
						m_entryCount);
					break;
				}
				targetIdx = static_cast<int32_t>(
					(static_cast<uint32_t>(startIdx) + m_entryCount + n) %
					m_entryCount);
			}
		}
	}

	m_focusIndex = targetIdx;
	uint32_t ti = static_cast<uint32_t>(targetIdx);
	uint32_t tmax = static_cast<uint32_t>(container->m_candCap) + container->m_symCap - 1;
	if (ti > tmax)
		ti = tmax;
	paf::graph::TextObj *obj = container->m_slots[ti].textObj;
	paf::math::v4 tmp(obj->m_size.extract_x(), obj->m_size.extract_y(), 0.0f, 0.0f);
	m_focusHighlightBtn->SetSize(tmp, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	tmp = paf::math::v4(obj->m_pos.extract_x(), obj->m_pos.extract_y(), 0.0f, 0.0f);
	m_focusHighlightBtn->SetPos(tmp, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	m_focusHighlightBtn->Show(0xff, NULL, NULL, 0.0f);
	m_focusHighlightBtn->SetFocus(NULL);
	if (sibling != NULL)
		ReleaseHighlightFocus(sibling);
}

void ImeCandidatePanel::MoveRowUp()
{
	paf::graph::TextObj *curObj = GetSlotTextObj(static_cast<uint32_t>(m_focusIndex));
	if (m_focusHighlightBtn->GetSize(0)->extract_x() <= 70.0f)
		return;

	float curY = curObj->m_pos.extract_y();
	ImeCandidatePanel *sibling = FindSiblingActivePanel(this);
	if (CountRowsBefore(m_focusIndex) == 1) {
		if (m_displayMode == 2 && sibling != NULL) {
			sibling->m_scrollView->SetFocus(NULL);
			ReleaseHighlightFocus(this);
		}
		return;
	}

	uint32_t targetIdx = 0;
	for (uint32_t i = 0; i < m_entryCount; ++i) {
		if (static_cast<float>(static_cast<int32_t>(curY + 60.0f)) >=
		    GetSlotTextObj(i)->m_pos.extract_y() &&
		    curObj->m_pos.extract_x() <
		    (GetSlotTextObj(i)->m_pos.extract_x() + GetSlotTextObj(i)->m_size.extract_x() * 0.5f)) {
			targetIdx = i;
			break;
		}
	}

	m_focusIndex = static_cast<int32_t>(targetIdx);
	ScrollToCandidate(m_focusIndex, 1);
	paf::graph::TextObj *dstObj = GetSlotTextObj(static_cast<uint32_t>(m_focusIndex));
	m_focusHighlightBtn->SetSize(
		paf::math::v4(dstObj->m_size.extract_x(), dstObj->m_size.extract_y(), 0.0f, 0.0f),
		new (ImeGetHeap()) paf::Timer(100.0f), 0x10004, 2, 0.0f, NULL, NULL);
	m_focusHighlightBtn->SetPos(
		paf::math::v4(dstObj->m_pos.extract_x(), dstObj->m_pos.extract_y(), 0.0f, 0.0f),
		new (ImeGetHeap()) paf::Timer(100.0f), 0x10000, 2, 0.0f, NULL, NULL);
	m_focusHighlightBtn->SetFocus(NULL);
}

void ImeCandidatePanel::MoveRowDown()
{
	paf::graph::TextObj *curObj = GetSlotTextObj(static_cast<uint32_t>(m_focusIndex));
	if (m_focusHighlightBtn->GetSize(0)->extract_x() <= 70.0f)
		return;

	if (m_collapseButton != NULL && m_collapseButton->m_cursor_on) {
		paf::math::v2 vf = m_scrollView->GetViewFocus();
		float vfY = vf.extract_y();
		float contH = m_buttonsContainer->GetSize(0)->extract_y();
		int32_t topY = static_cast<int32_t>(
			vfY + (contH + m_scrollView->GetSize(0)->extract_y()) * 0.5f);
		for (int32_t i = static_cast<int32_t>(m_entryCount) - 1; i >= 0; --i) {
			paf::graph::TextObj *obj = GetSlotTextObj(static_cast<uint32_t>(i));
			float posY = obj->m_pos.extract_y();
			int32_t rowTop = static_cast<int32_t>(
				posY - (m_buttonsContainer->GetSize(0)->extract_y() + 60.0f) * 0.5f);
			if (rowTop <= topY && static_cast<float>(topY) < (rowTop + 120.0f)) {
				m_focusIndex = i;
				paf::graph::TextObj *selObj = GetSlotTextObj(static_cast<uint32_t>(i));
				m_focusHighlightBtn->Show(0xff, NULL, NULL, 0.0f);
				paf::math::v4 tmp(selObj->m_size.extract_x(), selObj->m_size.extract_y(), 0.0f, 0.0f);
				m_focusHighlightBtn->SetSize(
					tmp, new (ImeGetHeap()) paf::Timer(100.0f), 0x10004, 2, 0.0f, NULL, NULL);
				tmp = paf::math::v4(selObj->m_pos.extract_x(), selObj->m_pos.extract_y(), 0.0f, 0.0f);
				m_focusHighlightBtn->SetPos(
					tmp, new (ImeGetHeap()) paf::Timer(100.0f), 0x10000, 2, 0.0f,
					OnScrollFocusReset, this);
				return;
			}
		}
	}

	int32_t totalRows = static_cast<int32_t>(m_scrollBar->m_max_value / 60.0f);
	float targetY = curObj->m_pos.extract_y() - 60.0f;
	if (totalRows == CountRowsBefore(m_focusIndex)) {
		if (m_displayMode == 2 && m_focusHighlightBtn->m_cursor_on)
			ReleaseAllFocus(4);
		return;
	}

	uint32_t targetIdx = 0;
	for (uint32_t i = 0; i < m_entryCount; ++i) {
		float rowY = GetSlotTextObj(i)->m_pos.extract_y();
		float rightEdge = GetSlotTextObj(i)->m_pos.extract_x() + GetSlotTextObj(i)->m_size.extract_x() * 0.5f;
		if (targetY >= rowY) {
			if (curObj->m_pos.extract_x() < rightEdge) {
				targetIdx = i;
				break;
			}
			if (i == m_entryCount - 1) {
				targetIdx = m_entryCount - 1;
				break;
			}
		}
	}

	m_focusIndex = static_cast<int32_t>(targetIdx);
	ScrollToCandidate(m_focusIndex, 0);
	paf::graph::TextObj *dstObj = GetSlotTextObj(static_cast<uint32_t>(m_focusIndex));
	m_focusHighlightBtn->SetSize(
		paf::math::v4(dstObj->m_size.extract_x(), dstObj->m_size.extract_y(), 0.0f, 0.0f),
		new (ImeGetHeap()) paf::Timer(100.0f), 0x10004, 2, 0.0f, NULL, NULL);
	m_focusHighlightBtn->SetPos(
		paf::math::v4(dstObj->m_pos.extract_x(), dstObj->m_pos.extract_y(), 0.0f, 0.0f),
		new (ImeGetHeap()) paf::Timer(100.0f), 0x10000, 2, 0.0f, NULL, NULL);
	m_focusHighlightBtn->SetFocus(NULL);
}

void ImeCandidatePanel::MoveCandidateFocus(bool prev)
{
	paf::math::v2 vf = m_scrollView->GetViewFocus();
	int32_t topY = static_cast<int32_t>(
		vf.extract_y() + (m_buttonsContainer->GetSize(0)->extract_y() + m_scrollView->GetSize(0)->extract_y()) * 0.5f);
	uint32_t nextIdx;

	if (!prev) {
		nextIdx = (static_cast<uint32_t>(m_focusIndex) + m_entryCount + 1) % m_entryCount;
		if (static_cast<int32_t>(GetSlotTextObj(static_cast<uint32_t>(m_focusIndex))->m_pos.extract_y()) !=
		    static_cast<int32_t>(GetSlotTextObj(nextIdx)->m_pos.extract_y())) {
			if (m_displayMode == 2) {
				ReleaseAllFocus(2);
				return;
			}
			int32_t rowTop = static_cast<int32_t>(
				GetSlotTextObj(static_cast<uint32_t>(m_focusIndex))->m_pos.extract_y() -
				(m_buttonsContainer->GetSize(0)->extract_y() + 60.0f) * 0.5f);
			if (rowTop <= topY && static_cast<float>(topY) < (rowTop + 60.0f) &&
			    m_collapseButton != NULL && !m_collapseButton->m_cursor_on) {
				m_collapseButton->SetFocus(NULL);
			}
			nextIdx = static_cast<uint32_t>(m_focusIndex);
		}
	} else {
		if (m_displayMode == 2 && (static_cast<int32_t>(m_focusIndex) % 6) == 0) {
			ReleaseAllFocus(3);
			return;
		}
		nextIdx = (static_cast<uint32_t>(m_focusIndex) + m_entryCount - 1) % m_entryCount;
		if (m_collapseButton != NULL && m_collapseButton->m_cursor_on) {
			for (int32_t i = static_cast<int32_t>(m_entryCount) - 1; i >= 0; --i) {
				int32_t rowTop = static_cast<int32_t>(
					GetSlotTextObj(static_cast<uint32_t>(i))->m_pos.extract_y() -
					(m_buttonsContainer->GetSize(0)->extract_y() + 60.0f) * 0.5f);
				if (rowTop <= topY && static_cast<float>(topY) < (rowTop + 60.0f)) {
					m_focusIndex = i;
					paf::graph::TextObj *obj = GetSlotTextObj(static_cast<uint32_t>(i));
					m_focusHighlightBtn->Show(0xff, NULL, NULL, 0.0f);
					m_focusHighlightBtn->SetSize(
						paf::math::v4(obj->m_size.extract_x(), obj->m_size.extract_y(), 0.0f, 0.0f),
						new (ImeGetHeap()) paf::Timer(100.0f), 0x10004, 2, 0.0f, NULL, NULL);
					m_focusHighlightBtn->SetPos(
						paf::math::v4(obj->m_pos.extract_x(), obj->m_pos.extract_y(), 0.0f, 0.0f),
						new (ImeGetHeap()) paf::Timer(100.0f), 0x10000, 2, 0.0f,
						OnScrollFocusReset, this);
					return;
				}
			}
		} else {
			if (GetSlotTextObj(static_cast<uint32_t>(m_focusIndex))->m_pos.extract_y() !=
			    GetSlotTextObj(nextIdx)->m_pos.extract_y())
				nextIdx = static_cast<uint32_t>(m_focusIndex);
		}
	}

	m_focusIndex = static_cast<int32_t>(nextIdx);
	ScrollToCandidate(m_focusIndex, prev);
	paf::graph::TextObj *obj = GetSlotTextObj(static_cast<uint32_t>(m_focusIndex));
	m_focusHighlightBtn->Show(0xff, NULL, NULL, 0.0f);
	paf::math::v2 sz;
	obj->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, sz);
	m_focusHighlightBtn->SetSize(
		paf::math::v4(sz.extract_x(), sz.extract_y(), 0.0f, 0.0f),
		new (ImeGetHeap()) paf::Timer(100.0f), 0x10004, 2, 0.0f, NULL, NULL);
	m_focusHighlightBtn->SetPos(
		paf::math::v4(obj->m_pos.extract_x(), obj->m_pos.extract_y(), 0.0f, 0.0f),
		new (ImeGetHeap()) paf::Timer(100.0f), 0x10000, 2, 0.0f, NULL, NULL);
}

void ImeCandidatePanel::MoveCandidateFocusLinear(bool prev)
{
	if (m_scrollView->m_map_t_listener.find(0x1000000) !=
	    m_scrollView->m_map_t_listener.end())
		return;

	paf::ui::Widget::CreateParam cp;
	cp.m_create_drawobj = false;
	if (!prev) {
		++m_focusIndex;
		if (static_cast<uint32_t>(m_focusIndex) >= m_entryCount) {
			m_focusIndex = 0;
			if (m_scrollView->m_clip_children) {
				if (m_moreScrollBtn != NULL) {
					m_moreScrollBtn->DestroyWidget();
					m_moreScrollBtn = NULL;
				}
				m_moreScrollBtn = new (ImeGetHeap()) paf::ui::Button(this, &cp);
				if (m_moreScrollBtn != NULL) {
					m_moreScrollBtn->SetSize(
						paf::math::v4(GetSlotTextObj(static_cast<uint32_t>(m_focusIndex))->m_size.extract_x(),
							      GetSlotTextObj(static_cast<uint32_t>(m_focusIndex))->m_size.extract_y(),
							      0.0f, 0.0f),
						NULL, 0x10004, 0, 0.0f, NULL, NULL);
					m_moreScrollBtn->SetPos(
						paf::math::v4((GetSlotTextObj(static_cast<uint32_t>(m_focusIndex))->m_size.extract_x() -
							       GetSize(0)->extract_x()) * 0.5f,
							      -4.0f, 0.0f, 0.0f),
						NULL, 0x10000, 0, 0.0f, NULL, NULL);
					m_moreScrollBtn->Show(0xff, NULL, NULL, 0.0f);
					m_moreScrollBtn->SetFocus(NULL);
					m_moreScrollBtn->AddEventListener(
						0x40008, NewEventListener(OnMoreButtonReleaseEvent, this), false);
				}
				ScrollToCandidate(m_focusIndex, prev);
				return;
			}
		}
	} else {
		--m_focusIndex;
		if (m_focusIndex < 0) {
			m_focusIndex = static_cast<int32_t>(m_entryCount) - 1;
			if (m_scrollView->m_clip_children) {
				if (m_moreScrollBtn != NULL) {
					m_moreScrollBtn->DestroyWidget();
					m_moreScrollBtn = NULL;
				}
				m_moreScrollBtn = new (ImeGetHeap()) paf::ui::Button(this, &cp);
				if (m_moreScrollBtn != NULL) {
					m_moreScrollBtn->SetSize(
						paf::math::v4(GetSlotTextObj(static_cast<uint32_t>(m_focusIndex))->m_size.extract_x(),
							      GetSlotTextObj(static_cast<uint32_t>(m_focusIndex))->m_size.extract_y(),
							      0.0f, 0.0f),
						NULL, 0x10004, 0, 0.0f, NULL, NULL);
					m_moreScrollBtn->SetPos(
						paf::math::v4(((GetSize(0)->extract_x() -
								GetSlotTextObj(static_cast<uint32_t>(m_focusIndex))->m_size.extract_x()) -
							       70.0f) * 0.5f,
							      -4.0f, 0.0f, 0.0f),
						NULL, 0x10000, 0, 0.0f, NULL, NULL);
					m_moreScrollBtn->Show(0xff, NULL, NULL, 0.0f);
					m_moreScrollBtn->SetFocus(NULL);
					m_moreScrollBtn->AddEventListener(
						0x40007, NewEventListener(OnMoreButtonReleaseEvent, this), false);
				}
				ScrollToCandidate(m_focusIndex, prev);
				return;
			}
		}
	}

	paf::graph::TextObj *obj = GetSlotTextObj(static_cast<uint32_t>(m_focusIndex));
	int32_t scrolled = ScrollToCandidate(m_focusIndex, prev);
	m_focusHighlightBtn->Show(0xff, NULL, NULL, 0.0f);
	paf::math::v2 sz;
	obj->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, sz);
	if (scrolled < 0) {
		m_focusHighlightBtn->SetSize(
			paf::math::v4(sz.extract_x(), sz.extract_y(), 0.0f, 0.0f),
			new (ImeGetHeap()) paf::Timer(100.0f), 0x10004, 0, 0.0f, NULL, NULL);
		m_focusHighlightBtn->SetPos(
			paf::math::v4(obj->m_pos.extract_x(), obj->m_pos.extract_y(), 0.0f, 0.0f),
			new (ImeGetHeap()) paf::Timer(100.0f), 0x10000, 0, 0.0f, NULL, NULL);
	} else {
		m_focusHighlightBtn->SetSize(
			paf::math::v4(sz.extract_x(), sz.extract_y(), 0.0f, 0.0f),
			NULL, 0x10004, 0, 0.0f, NULL, NULL);
		m_focusHighlightBtn->SetPos(
			paf::math::v4(obj->m_pos.extract_x(), obj->m_pos.extract_y(), 0.0f, 0.0f),
			NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
}

void ImeCandidatePanel::UpdateSeparatorCenter()
{
	paf::math::v2 vf = m_scrollView->GetViewFocus();
	if (static_cast<int32_t>(vf.extract_x()) < 0) {
		paf::graph::TextObj *firstObj = GetSlotTextObj(0);
		float leftX = firstObj->m_pos.extract_x() - firstObj->m_size.extract_x() * 0.5f;
		float sepW = m_symLeftSep->GetSize(0)->extract_x();
		SetWidgetPosZeroTimer(m_symLeftSep, leftX - sepW * 0.5f, 0.0f);
	} else if (static_cast<int32_t>(vf.extract_x()) > 0) {
		paf::graph::TextObj *lastObj = GetSlotTextObj(m_entryCount - 1);
		float rightX = lastObj->m_pos.extract_x() + lastObj->m_size.extract_x() * 0.5f;
		float sepW = m_symLeftSep->GetSize(0)->extract_x();
		SetWidgetPosZeroTimer(m_symLeftSep, rightX - sepW * 0.5f, 0.0f);
	}
}

int ImeCandidatePanel::WrapHorizontalScroll()
{
	if (m_scrollView->m_map_t_listener.find(0x1000000) !=
	    m_scrollView->m_map_t_listener.end())
		return 0;

	paf::math::v2 vf = m_scrollView->GetViewFocus();
	int32_t vx = static_cast<int32_t>(vf.extract_x());
	if (m_pageDirLock == 0) {
		if (vx == 0)
			return 0;
		if (vx > 0)
			m_pageDirLock = 1;
		else if (vx < 0)
			m_pageDirLock = 2;
	}
	if (m_pageDirLock == 1) {
		if (vx < 0) {
			m_scrollView->SetViewFocus(paf::math::v2(0.0f, 0.0f), NULL, true, true);
			RebuildLayout();
			return 1;
		}
	} else if (m_pageDirLock == 2) {
		if (vx > 0) {
			m_scrollView->SetViewFocus(paf::math::v2(0.0f, 0.0f), NULL, true, true);
			RebuildLayout();
			return 1;
		}
	}
	return 0;
}

void ImeCandidatePanel::HandleHorizontalDrag()
{
	m_pressHighlight->Hide(0xff, new paf::Timer(50.0f), NULL, 0.0f);
	if (m_displayMode != 0 || !m_scrollView->m_clip_children)
		return;

	paf::math::v2 vf = m_scrollView->GetViewFocus();
	int32_t vx = static_cast<int32_t>(vf.extract_x());
	paf::math::v4 svSz = *m_scrollView->GetSize(0);
	int32_t svW = static_cast<int32_t>(svSz.extract_x());

	uint32_t maxIdx = 0;
	uint32_t minIdx = 0;
	int32_t totalW = 0;
	paf::wstring str;
	paf::math::v2 sz;

	for (uint32_t i = 0; i < (m_isSymbolMode ? m_entryCount * 2 : m_entryCount); ++i) {
		GetSlotTextObj(i)->GetString(str);
		if (!str.empty()) {
			GetSlotTextObj(i)->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, sz);
			totalW += static_cast<int32_t>(sz.extract_x());
			int32_t maxPos = static_cast<int32_t>(GetSlotTextObj(maxIdx)->m_pos.extract_x());
			int32_t minPos = static_cast<int32_t>(GetSlotTextObj(minIdx)->m_pos.extract_x());
			int32_t curPos = static_cast<int32_t>(GetSlotTextObj(i)->m_pos.extract_x());
			if (maxPos < curPos)
				maxIdx = i;
			if (curPos < minPos)
				minIdx = i;
		}
	}

	if (maxIdx == minIdx || totalW < 960)
		return;

	if (m_isSymbolMode)
		totalW /= 2;
	if (vx > totalW || vx < -totalW) {
		m_scrollView->SetViewFocus(paf::math::v2(0.0f, 0.0f), NULL, true, true);
		RebuildLayout();
		return;
	}

	if (WrapHorizontalScroll() > 0)
		return;

	paf::math::v2 maxSz;
	paf::math::v2 minSz;
	GetSlotTextObj(maxIdx)->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, maxSz);
	GetSlotTextObj(minIdx)->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, minSz);

	float rightEdge = GetSlotTextObj(maxIdx)->m_pos.extract_x() + maxSz.extract_x() * 0.5f;
	float leftEdge = GetSlotTextObj(minIdx)->m_pos.extract_x() - minSz.extract_x() * 0.5f;
	float viewRight = static_cast<float>(vx + svW / 2);
	float viewLeft = static_cast<float>(vx - svW / 2);

	while (true) {
		if (static_cast<int32_t>(minIdx) < 0) {
			maxIdx = 0;
			minIdx = (m_isSymbolMode ? m_entryCount * 2 : m_entryCount) - 1;
		} else if (static_cast<int32_t>(maxIdx) < 0) {
			minIdx = 0;
			maxIdx = (m_isSymbolMode ? m_entryCount * 2 : m_entryCount) - 1;
		}
		paf::graph::TextObj *minObj = GetSlotTextObj(minIdx);
		paf::graph::TextObj *maxObj = GetSlotTextObj(maxIdx);
		if (minObj == NULL || maxObj == NULL)
			return;

		maxObj->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, maxSz);
		minObj->GetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, minSz);
		if (maxSz.extract_x() < 120.0f || minSz.extract_x() < 120.0f)
			return;

		if (rightEdge < viewRight) {
			GetSlotTextObj(minIdx)->SetPos(paf::math::v3(rightEdge + minSz.extract_x() * 0.5f, 0.0f, 0.0f));
			maxIdx = minIdx++;
			rightEdge += minSz.extract_x();
			leftEdge -= maxSz.extract_x();
			continue;
		}
		if (leftEdge > viewLeft) {
			GetSlotTextObj(maxIdx)->SetPos(paf::math::v3(leftEdge - maxSz.extract_x() * 0.5f, 0.0f, 0.0f));
			minIdx = maxIdx--;
			leftEdge -= maxSz.extract_x();
			rightEdge += minSz.extract_x();
			continue;
		}
		break;
	}
	UpdateSeparatorCenter();
}

int32_t ImeCandidatePanel::MeasureCandidateSlots(uint32_t targetCount)
{
	paf::graph::TextLayoutCharInfo charInfo;
	paf::wstring str;

	for (uint32_t i = m_measuredCount; i < targetCount; ++i) {
		paf::graph::TextObj *obj = GetSlotTextObj(i);
		if (obj->m_flags.m_prepare)
			return -1;
		obj->GetString(str);
		obj->GetCharInfo(str.length(), charInfo);
		if (str.length() != 0) {
			if (m_displayMode == 2) {
				obj->SetLayoutAttribute(
					paf::graph::TextLayoutAttribute_Size,
					paf::math::v2(81.0f, 60.0f));
				obj->SetStyleAttribute(
					paf::graph::TextStyleAttribute_Bold, 0, 0, true);
				obj->SetStyleAttribute(
					paf::graph::TextStyleAttribute_Point, 0, 0, 30.3f);
			} else if ((static_cast<float>(static_cast<int32_t>(charInfo.x)) + 50.0f) >
				   890.0f) {
				obj->SetLayoutAttribute(
					paf::graph::TextLayoutAttribute_Ellipsis, true);
				obj->SetLayoutAttribute(
					paf::graph::TextLayoutAttribute_Size,
					paf::math::v2(890.0f, 60.0f));
			} else if ((charInfo.x + 50.0f) > 120.0f) {
				obj->SetLayoutAttribute(
					paf::graph::TextLayoutAttribute_Size,
					paf::math::v2(charInfo.x + 50.0f, 60.0f));
			} else {
				obj->SetLayoutAttribute(
					paf::graph::TextLayoutAttribute_Size,
					paf::math::v2(120.0f, 60.0f));
			}
			++m_measuredCount;
		}
	}
	return 0;
}

void ImeCandidatePanel::PrepareHiddenSlots()
{
	int32_t total = static_cast<int32_t>(m_candCap) + m_symCap;
	for (int32_t i = 0; i < total; ++i) {
		paf::graph::TextObj *obj = GetSlotTextObj(static_cast<uint32_t>(i));
		obj->m_color = 0;
		if (i >= static_cast<int32_t>(m_candCap)) {
			obj->SetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, 0, 26.3f);
			obj->SetLayoutAttribute(paf::graph::TextLayoutAttribute_Ellipsis, false);
			obj->SetString(paf::wstring(L""));
			obj->SetLayoutAttribute(
				paf::graph::TextLayoutAttribute_Size,
				paf::math::v2(0.0f, 0.0f));
			obj->SetPos(paf::math::v3(-1060.0f, 0.0f, 0.0f));
		}
	}
	for (int32_t i = 0; i < 8; ++i)
		GetSlotTextObj(static_cast<uint32_t>(i))->m_color = 0xFFFFFFFFU;
}

void ImeCandidatePanel::FinalizeReveal(bool scrollable)
{
	if (m_displayMode == 0) {
		m_scrollView->SetViewFocus(paf::math::v2(0.0f, 0.0f), NULL, true, true);
		ShowWithSlide();
		if (scrollable) {
			m_expandButton->Show(0xff, NULL, NULL, 0.0f);
			m_scrollView->m_clip_children = true;
			paf::ui::Widget *eb = m_expandButton;
			eb->m_hit_detect_b_mode = 0;
			eb->m_hit_detect_mode = 0;
			paf::ui::Widget *sv = m_scrollView;
			sv->m_hit_detect_mode = 0;
			sv->m_hit_detect_b_mode = 0;
		} else {
			m_expandButton->Hide(0.0f, 0.0f);
			m_scrollView->m_clip_children = false;
			paf::ui::Widget *sv = m_scrollView;
			sv->m_hit_detect_b_mode = 2;
			sv->m_hit_detect_mode = 2;
		}
	} else {
		ShowBarOnly();
		m_scrollView->m_clip_children = true;
		paf::ui::Widget *sv = m_scrollView;
		sv->m_hit_detect_b_mode = 0;
		sv->m_hit_detect_mode = 0;
		m_expandButton->Hide(0.0f, 0.0f);
	}

	m_hasEntries = true;
	m_buttonsContainer->Show(0xff, NULL, NULL, 0.0f);
	m_fadeTimerTicks = -1;
	if (m_selectedIndex == -1)
		PrepareHiddenSlots();
	if (m_listener != NULL)
		m_listener->OnCandidateModeChanged(true);
}

void ImeCandidatePanel::Update()
{
	if (m_fadeTimerTicks > 15) {
		m_buttonsContainer->Hide(0.0f, 0.0f);
		m_fadeTimerTicks = -1;
	} else if (m_fadeTimerTicks >= 0) {
		++m_fadeTimerTicks;
	}

	if (m_entryCount != 0) {
		uint32_t effCount = m_isSymbolMode ? m_entryCount * 2 : m_entryCount;
		if (effCount == m_measuredCount && !m_needsResetOnShow && m_hasEntries)
			return;

		if (m_measuredCount < 8) {
			if (MeasureCandidateSlots(8) == -1)
				return;
			RebuildLayout();
			if (!m_needsResetOnShow && (m_isSymbolMode ? m_entryCount * 2 : m_entryCount) == m_measuredCount) {
				int32_t totalW = 0;
				paf::math::v2 sz;
				for (uint32_t i = 0; i < m_measuredCount; ++i) {
					GetSlotTextObj(i)->GetLayoutAttribute(
						paf::graph::TextLayoutAttribute_Size, sz);
					totalW += static_cast<int32_t>(sz.extract_x());
				}
				if (totalW != 0) {
					if (totalW > 960) {
						DuplicateHalfCandidates();
						RebuildLayout();
						FinalizeReveal(true);
						for (uint32_t i = 8; i < (m_isSymbolMode ? m_entryCount * 2 : m_entryCount); ++i)
							GetSlotTextObj(i)->m_color = 0xFFFFFFFFU;
						m_measuredCount = m_isSymbolMode ? m_entryCount * 2 : m_entryCount;
					} else {
						RebuildLayout();
						FinalizeReveal(false);
					}
				}
				return;
			}
		}

		if (m_measuredCount == 8) {
			for (int32_t i = 0; i < 8; ++i) {
				if (GetSlotTextObj(static_cast<uint32_t>(i))->m_flags.m_prepare)
					return;
			}
			if (!m_hasEntries)
				FinalizeReveal(true);
		}

		if (m_measuredCount >= 8) {
			MeasureCandidateSlots(m_entryCount);
			RebuildLayout();
			for (uint32_t i = 8; i < (m_isSymbolMode ? m_entryCount * 2 : m_entryCount); ++i) {
				paf::graph::TextObj *obj = GetSlotTextObj(i);
				if (m_selectedIndex == -1)
					obj->m_color = 0xFFFFFFFFU;
				else if (m_selectedIndex == static_cast<int32_t>(i))
					ApplyEntryStyle(2, m_selectedIndex);
				else
					ApplyEntryStyle(1, static_cast<int32_t>(i));
			}
		}
	}
}


/* the focus search visits each candidate button through here: the button comes in the type slot
 * and the query in the handler slot */
void ImeCandidatePanel::Visit(ImeButton *btn, void *userData)
{
	CandidateFocusQuery *q = static_cast<CandidateFocusQuery *>(userData);
	if (q == NULL || btn == NULL)
		return;

	paf::graph::TextObj *obj = GetSlotTextObj(static_cast<uint32_t>(m_focusIndex));
	paf::math::v2 vf = m_scrollView->GetViewFocus();
	paf::math::v2 vf0 = m_scrollView->m_viewFocus0;

	switch (q->dir) {
	case 0: {
		float cx = (obj->m_pos.extract_x() + (890.0f - obj->m_size.extract_x()) * 0.5f - vf.extract_x()) - 445.0f;
		float panelY = GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y();
		float limY = (panelY - m_scrollView->GetSize(0)->extract_y()) - obj->m_size.extract_y() * 0.5f;
		if (limY < static_cast<float>(static_cast<int32_t>(
			    btn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y()))) {
			if (q->best == NULL ||
			    sce_paf_abs(static_cast<int32_t>((cx + obj->m_size.extract_x() * 0.5f) -
				    btn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x())) <
			    sce_paf_abs(static_cast<int32_t>((cx + obj->m_size.extract_x() * 0.5f) -
				    q->best->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x()))) {
				q->best = btn;
			}
		}
		break;
	}
	case 1:
		if (q->best == NULL ||
		    q->best->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x() <=
			    btn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x() ||
		    q->best->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y() >=
			    btn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y()) {
			q->best = btn;
		}
		break;
	case 2: {
		uint32_t kc = btn->m_desc.keyCode;
		if (kc == 49 || kc == 52 || kc == 55 || kc == 65297 || kc == 65300 || kc == 65303) {
			float tx = (obj->m_pos.extract_x() + (m_scrollView->GetSize(0)->extract_x() + obj->m_size.extract_x()) * 0.5f) - 480.0f;
			float relY = (obj->m_pos.extract_y() - m_buttonsContainer->GetSize(0)->extract_y() * 0.5f) +
				     obj->m_size.extract_y() * 0.5f;
			float topY = (((m_buttonsContainer->GetSize(0)->extract_y() + m_scrollView->GetSize(0)->extract_y()) * 0.5f +
				       60.0f) + m_scrollView->GetViewFocus().extract_y());
			float ty = (relY - topY) + GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y();
			if (q->best == NULL ||
			    (sce_paf_abs(static_cast<int32_t>(tx - q->best->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x())) >=
			     sce_paf_abs(static_cast<int32_t>(tx - btn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x())) &&
			     sce_paf_abs(static_cast<int32_t>(ty - q->best->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y())) >=
			     sce_paf_abs(static_cast<int32_t>(ty - btn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y())))) {
				q->best = btn;
			}
		}
		break;
	}
	case 3: {
		uint32_t kc = btn->m_desc.keyCode;
		if (kc == 65537 || kc == 47 || kc == 65295 || kc == 64 || kc == 65312) {
			float btnBot = btn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y() -
				       btn->GetSize(0)->extract_y() * 0.5f;
			float relY = (obj->m_pos.extract_y() - m_buttonsContainer->GetSize(0)->extract_y() * 0.5f) +
				     obj->m_size.extract_y() * 0.5f;
			float topY = (((m_buttonsContainer->GetSize(0)->extract_y() + m_scrollView->GetSize(0)->extract_y()) * 0.5f +
				       60.0f) + m_scrollView->GetViewFocus().extract_y());
			float ty = (relY - topY) + GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y();
			if (q->best == NULL ||
			    sce_paf_abs(static_cast<int32_t>(ty - btnBot)) <
			    sce_paf_abs(static_cast<int32_t>(q->best->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y() - btnBot))) {
				q->best = btn;
			}
		}
		break;
	}
	case 4: {
		float tx = (obj->m_pos.extract_x() + (m_scrollView->GetSize(0)->extract_x() + obj->m_size.extract_x()) * 0.5f) - 480.0f;
		float relY = (obj->m_pos.extract_y() - m_buttonsContainer->GetSize(0)->extract_y() * 0.5f) +
			     obj->m_size.extract_y() * 0.5f;
		float topY = (((m_buttonsContainer->GetSize(0)->extract_y() + m_scrollView->GetSize(0)->extract_y()) * 0.5f +
			       60.0f) + m_scrollView->GetViewFocus().extract_y());
		float ty = (relY - topY) + GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y();
		if (q->best == NULL ||
		    (sce_paf_abs(static_cast<int32_t>(tx - q->best->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x())) >=
		     sce_paf_abs(static_cast<int32_t>(tx - btn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x())) &&
		     sce_paf_abs(static_cast<int32_t>(ty - q->best->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y())) >=
		     sce_paf_abs(static_cast<int32_t>(ty - btn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y())))) {
			q->best = btn;
		}
		break;
	}
	case 5:
		if (btn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x() < vf0.extract_x() &&
		    vf0.extract_y() > (btn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y() -
				       btn->GetSize(0)->extract_y() * 0.5f)) {
			if (q->best == NULL ||
			    btn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x() >
				    q->best->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x()) {
				q->best = btn;
			}
		}
		break;
	case 6:
		if (q->best == NULL ||
		    vf0.extract_x() != q->best->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x() ||
		    vf0.extract_y() != q->best->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y()) {
			q->best = btn;
		}
		break;
	default:
		break;
	}
}

/* ---------- ImeCandidateView implementation ---------- */

ImeCandidateView *ImeCandidateView::s_instance = NULL;

ImeCandidateView *ImeCandidateView::Create(paf::ui::Widget *scene,
					   paf::ui::EventListener *listener)
{
	if (s_instance == NULL) {
		ImeCandidateView *view = new (ImeGetHeap()) ImeCandidateView();
		if (view != NULL) {
			view->m_sourceList = NULL;
			view->m_langIndicator = NULL;
			view->m_eventListener = listener;
			view->m_panel = NULL;
			view->m_symbolPanel = NULL;
			view->m_kbdToggleBtn = NULL;
			view->m_scene = NULL;
			view->m_headerText = NULL;
			view->m_keyPreview = NULL;
			view->m_titleText = NULL;
			view->m_modeTexId = 0;
			view->m_subHeaderText = NULL;
			view->m_layoutMode = 0;
			view->m_unitListener = NULL;
			view->m_openCloseState = 3;
		}
		s_instance = view;
		view->InitScene(scene);
	}
	return s_instance;
}

void ImeCandidateView::Destroy()
{
	ImeCandidateView *inst = s_instance;
	if (inst != NULL) {
		paf::common::MainThreadCallList::Unregister(MainThreadPollCallback, inst);
		for (int i = 0; i < 6; ++i) {
			inst->m_titleText->DeleteEventListener(
				s_titleListenerEvents[i], inst->m_eventListener);
		}
		inst->m_headerText = NULL;
		inst->m_keyPreview = NULL;
		inst->m_titleText = NULL;
		inst->m_subHeaderText = NULL;
		inst->m_panel = NULL;
		inst->m_symbolPanel = NULL;
		delete s_instance;
		s_instance = NULL;
	}
}

ImeCandidateView *ImeCandidateView::GetInstance()
{
	return s_instance;
}

ImeCandidateView::~ImeCandidateView()
{
}

__attribute__((noinline)) void ImeCandidateView::CreateKeyPreview(paf::ui::Widget *scene)
{
	paf::intrusive_ptr<paf::graph::Surface> kpSurf =
		ImeResource::GetInstance()->GetTexture(0x1583CFC3U);
	ImeKeyPreviewPlane *plane = new (ImeGetHeap()) ImeKeyPreviewPlane(scene, NULL);
	m_keyPreview = plane;
	plane->SetTexture(kpSurf);
	SetWidgetColorWhite(m_keyPreview);
	SetWidgetSizeZeroTimer(m_keyPreview,
			       static_cast<float>(kpSurf->GetWidth()),
			       static_cast<float>(kpSurf->GetHeight()));
	m_keyPreview->SetParent(m_keyPreview->m_parent, NULL, 6);
	m_keyPreview->Hide(0.0f, 0.0f);
	m_keyPreview->m_hit_detect_b_mode = 2;
	m_keyPreview->m_hit_detect_mode = 2;
}

void ImeCandidateView::InitScene(paf::ui::Widget *scene)
{
	m_scene = scene;
	m_headerText = new (ImeGetHeap()) paf::ui::Text(scene, NULL);
	m_subHeaderText = new (ImeGetHeap()) paf::ui::Text(scene, NULL);
	paf::ui::Text *title = new (ImeGetHeap()) paf::ui::Text(scene, NULL);
	m_titleText = title;

	title->SetForward(m_subHeaderText);
	m_modeTexId = 0x4BDAA672U;
	for (int i = 0; i < 6; ++i) {
		title->AddEventListener(
			s_titleListenerEvents[i], m_eventListener, false);
	}
	title->m_hit_detect_b_mode = 2;
	title->m_hit_detect_mode = 2;

	paf::graph::DrawObj *titleObj = title->GetDrawObj(0);
	paf::graph::DrawStyle ds = titleObj->m_draw_style;
	ds.lighting = 0;
	titleObj->m_draw_style = ds;
	paf::graph::DrawObj *subObj = m_subHeaderText->GetDrawObj(0);
	paf::graph::DrawStyle subDs = subObj->m_draw_style;
	ds.blend = subDs.blend;
	ds.depth = subDs.depth;
	ds.lighting = subDs.lighting;
	ds.face_cull = subDs.face_cull;
	ds.scissor = subDs.scissor;
	ds.deepen_color = subDs.deepen_color;
	ds.reduce_transparency = subDs.reduce_transparency;
	ds.surface_draw = subDs.surface_draw;
	ds.lighting = 0;
	subObj->m_draw_style.m_value = (subObj->m_draw_style.m_value & ~0x3FFFFU) | (ds.m_value & 0x3FFFFU);

	ApplyLayout(0);

	CreateKeyPreview(scene);

	ImeCandidatePanel *panel = new (ImeGetHeap()) ImeCandidatePanel(scene, m_titleText, 100, 16);
	m_panel = panel;
	panel->Hide(0.0f, 0.0f);

	ImeCandidatePanel *symPanel = new (ImeGetHeap()) ImeCandidatePanel(scene, m_titleText, 73, 0);
	m_symbolPanel = symPanel;
	symPanel->SetOverlayMode(1);
	m_symbolPanel->Hide(0.0f, 0.0f);

	m_panel->SetForward(m_headerText);
	m_subHeaderText->SetForward(m_panel);
	m_titleText->SetForward(m_subHeaderText);

	paf::common::MainThreadCallList::Register(MainThreadPollCallback, this);
}

void ImeCandidateView::ApplyLayout(int mode)
{
	paf::ui::Text *title = m_titleText;
	paf::ui::Text *sub = m_subHeaderText;
	uint32_t texId = 0x7FAE9132U;
	if (mode != 1)
		texId = (mode == 0) ? 0x4BDAA672U : 0xCA9F32F8U;

	paf::intrusive_ptr<paf::graph::Surface> modeSurf =
		ImeResource::GetInstance()->GetTexture(texId);
	if (mode == 3) {
		SetWidgetColorZero(m_titleText);
		m_subHeaderText->Hide(0.0f, 0.0f);
		SetWidgetSizeZeroTimer(m_titleText, 960.0f, 544.0f);
		m_titleText->SetPos(paf::math::v4(0.0f, 0.0f, 0.0f, 1.0f),
				    NULL, 0x10000, 0, 0.0f, NULL, NULL);
	} else {
		SetWidgetColorWhite(m_titleText);
		m_subHeaderText->Show(0xff, NULL, NULL, 0.0f);
		SetWidgetSizeZeroTimer(m_titleText, 960.0f,
				       static_cast<float>(modeSurf->GetHeight()));
		m_titleText->SetPos(
			paf::math::v4(0.0f, static_cast<float>(modeSurf->GetHeight() - 544) * 0.5f,
				      0.0f, 1.0f),
			NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}

	modeSurf->SetMagFilter(paf::graph::NEAREST);
	paf::intrusive_ptr<paf::graph::Surface> prevSurf =
		ImeResource::GetInstance()->GetTexture(m_modeTexId);
	if (prevSurf.get() != NULL) {
		sub->SetTexture(prevSurf);
		sub->SetPos(
			paf::math::v4(0.0f, static_cast<float>(prevSurf->GetHeight() - 544) * 0.5f,
				      0.0f, 1.0f),
			NULL, 0x10000, 0, 0.0f, NULL, NULL);
		SetWidgetSizeZeroTimer(sub, 960.0f,
				       static_cast<float>(prevSurf->GetHeight()));
		sub->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	}

	title->SetTexture(modeSurf);
	title->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	title->SetMetaAlpha(1.0f, new (ImeGetHeap()) paf::Timer(200.0f, 4),
			    0x10003, 0, 0.0f, NULL, NULL);
	m_modeTexId = texId;
	m_layoutMode = mode;
}

int ImeCandidateView::GetLayoutMode()
{
	return m_layoutMode;
}

paf::job::JobQueue *ImeCandidateView::GetPredictionJobQueue()
{
	return ImeGetFramework()->GetPredictionJobQueue();
}

void ImeCandidateView::SetPredictionPriority(int mode)
{
	if (mode == 1)
		GetPredictionJobQueue()->ChangePriority(0x1000010A);
	else
		GetPredictionJobQueue()->ChangePriority(0x100000F5);
}

paf::job::JobQueue *ImeCandidateView::GetSetupJobQueue()
{
	return ImeGetFramework()->GetSetupJobQueue();
}

void ImeCandidateView::SetMode(int mode)
{
	m_openCloseState = mode;
}

int ImeCandidateView::GetOpenCloseState()
{
	return m_openCloseState;
}

int ImeCandidateView::GetAnimState()
{
	if (!ImeGetFramework()->IsAssistanceEnabled())
		return 0;
	if (m_panel != NULL && m_panel->m_entryCount != 0 && m_panel->HasEntries())
		return 1;
	return 0;
}

ImeCandidateListener *ImeCandidateView::SetCandidateListener(ImeCandidateListener *listener)
{
	ImeCandidateListener *prev = NULL;
	if (m_panel != NULL) {
		prev = m_panel->m_listener;
		m_panel->m_listener = listener;
	}
	if (m_symbolPanel != NULL)
		m_symbolPanel->m_listener = listener;
	return prev;
}

void ImeCandidateView::ShowCandidates()
{
	if (m_panel != NULL) {
		if (m_panel->m_displayMode == 1) {
			m_panel->HideAndClear();
			m_panel->HideExpandPanel();
		}
		m_panel->ResetEntriesImmediate();
	}
}

void ImeCandidateView::ClearEntries()
{
	if (m_panel != NULL) {
		ShowButtonGroup(0);
		m_panel->HideAndClear();
		m_panel->ClearAll();
		m_sourceList = NULL;
	}
}

void ImeCandidateView::SelectNext()
{
	if (m_panel != NULL) {
		m_panel->MoveSelection(0, NULL);
		ShowButtonGroup(1);
	}
}

void ImeCandidateView::SelectPrev()
{
	if (m_panel != NULL) {
		m_panel->MoveSelection(1, NULL);
		ShowButtonGroup(1);
	}
}

void ImeCandidateView::JumpToPrefix(const paf::wstring *prefix)
{
	if (m_panel != NULL)
		m_panel->MoveSelection(2, prefix);
}

void ImeCandidateView::DecideCurrent()
{
	if (m_panel != NULL)
		m_panel->DecideSelected();
}

void ImeCandidateView::ClearCandidateSelection()
{
	if (m_panel != NULL)
		m_panel->ResetSelection();
}

bool ImeCandidateView::HasCandidateSelection()
{
	if (m_panel != NULL)
		return m_panel->HasSelection();
	return false;
}

void ImeCandidateView::SetSourceList(ImeCandidateList *list)
{
	if (!ImeGetFramework()->IsAssistanceEnabled())
		return;

	ShowButtonGroup(1);
	m_panel->m_needsResetOnShow = true;
	if (m_panel->m_displayMode == 1) {
		m_panel->HideAndClear();
		m_panel->HideExpandPanel();
	}
	m_panel->ResetEntriesImmediate();
	m_sourceList = list;
	list->ResetSentCount();
	list->FlushToView();
}

void ImeCandidateView::OpenSymbolList(const uint16_t *symbols, int count)
{
	if (m_symbolPanel == NULL)
		return;

	m_symbolPanel->ResetEntriesImmediate();
	uint16_t singleBuf[2];
	uint16_t pairBuf[4];
	singleBuf[1] = 0;
	pairBuf[2] = 0;

	const uint16_t *p = symbols;
	for (int i = 0; i < count; ) {
		ImeCandidateEntry entry(2);
		singleBuf[0] = *p;
		entry.text.Assign(singleBuf);
		m_symbolPanel->AddCandidate(entry);

		int nextIdx = i + 1;
		const uint16_t *nextP = p + 1;
		if (nextIdx < count && nextIdx > 0) {
			for (int k = 0; k < nextIdx; ++k) {
				if (symbols[k] == p[1]) {
					pairBuf[0] = p[1];
					pairBuf[1] = p[2];
					entry.text.Assign(pairBuf);
					m_symbolPanel->AddCandidate(entry);
					nextP = p + 3;
					nextIdx = i + 3;
					break;
				}
			}
		}
		i = nextIdx;
		p = nextP;
	}
	m_symbolPanel->m_needsResetOnShow = false;
}

void ImeCandidateView::CloseSymbolList()
{
	if (m_symbolPanel != NULL) {
		m_symbolPanel->ClearAll();
		m_symbolPanel->Hide(0.0f, 0.0f);
	}
}

void ImeCandidateView::AddEntry(const ImeCandidateEntry &entry)
{
	if (m_panel != NULL)
		m_panel->AddCandidate(entry);
}

void ImeCandidateView::SyncExpandedFocus()
{
	if (m_panel != NULL)
		m_panel->SyncExpandedFocus();
}

void ImeCandidateView::ResetPage()
{
	if (m_symbolPanel != NULL)
		m_symbolPanel->FocusFirstOrReturn();
}

void ImeCandidateView::ShowKeyPreview(int previewAnchor,
				      const paf::intrusive_ptr<paf::graph::Surface> &surf,
				      float x, float y)
{
	(void)previewAnchor;
	ImeResource *res = ImeResource::GetInstance();
	if (m_keyPreview == NULL || res == NULL)
		return;

	m_keyPreview->SetParent(m_keyPreview->m_parent, NULL, 6);
	paf::intrusive_ptr<paf::graph::Surface> bgSurf = res->GetTexture(0x1583CFC3U);
	m_keyPreview->SetTexture(bgSurf);
	m_keyPreview->SetPos(
		paf::math::v4(x, y + 15.0f, 0.0f, 1.0f),
		NULL, 0x10000, 0, 0.0f, NULL, NULL);

	paf::graph::DrawObj *fgObj = m_keyPreview->GetDrawObj(100);
	fgObj->SetPos(paf::math::v3(0.0f, 20.0f, 0.0f));
	fgObj->SetTexture(surf, 0);
	fgObj->SetSize(paf::math::v3(
		static_cast<float>(surf->GetWidth()),
		static_cast<float>(surf->GetHeight()), 0.0f));
	m_keyPreview->Show(0xff, NULL, NULL, 0.0f);
	m_keyPreview->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
}

void ImeCandidateView::HideKeyPreview()
{
	if (m_keyPreview != NULL)
		m_keyPreview->SetMetaAlpha(0.0f, new (ImeGetHeap()) paf::Timer(100.0f, 2),
					   0x10003, 0, 0.0f, NULL, NULL);
}

void ImeCandidateView::SetActive(bool active)
{
	if (ScePafWidget_A1193AAB(m_headerText, active, true) != 0)
		ImeFailAbort();
}

void ImeCandidateView::ShowLanguageIndicator(uint32_t count)
{
	if (m_langIndicator == NULL) {
		ImeLangIndicatorPlane *indNew =
			new (ImeGetHeap()) ImeLangIndicatorPlane(m_scene, NULL);
		m_langIndicator = indNew;
		indNew->Hide(0.0f, 0.0f);
		m_langIndicator->SetParent(m_langIndicator->m_parent, NULL, 6);
	}

	m_langIndicator->Show(0xff, new paf::Timer(300.0f), NULL, 0.0f);
	{
		ImeLangIndicatorPlane *ind = m_langIndicator;
		ImeResource *res = ImeResource::GetInstance();
		ind->m_langCount = count;

		int32_t baseX = (-20 * static_cast<int32_t>(count)) / 2 + 10;

		paf::graph::DrawStyle style = MakeDrawStyle(0);
		ind->ReserveDrawObj(count + 2);

		paf::graph::PlaneObj *bgObj = new (ImeGetHeap()) paf::graph::PlaneObj(style);
		paf::common::SharedPtr<paf::graph::DrawObj> bgSp(
			static_cast<paf::graph::DrawObj *>(bgObj));
		paf::ui::Widget::DrawObjAttr bgAttr(count);
		ind->AddDrawObj(paf::ui::Widget::DrawObjEntry(bgSp, bgAttr), false);
		paf::intrusive_ptr<paf::graph::Surface> bgSurf =
			ImeResource::GetInstance()->GetTexture(0xE2909835U);
		bgSurf->SetMagFilter(paf::graph::NEAREST);
		bgObj->SetTexture(bgSurf, 0);
		paf::math::v3 bgSize(960.0f, static_cast<float>(bgSurf->GetHeight()), 0.0f);
		bgObj->SetSize(bgSize);
		bgObj->SetPos(paf::math::v3(0.0f, static_cast<float>(bgSurf->GetHeight() / 2 - 25),
					    0.0f));

		paf::graph::TextObj *txtObj = new (ImeGetHeap()) paf::graph::TextObj(style);
		paf::common::SharedPtr<paf::graph::DrawObj> txtSp(
			static_cast<paf::graph::DrawObj *>(txtObj));
		paf::ui::Widget::DrawObjAttr txtAttr(0x80);
		ind->AddDrawObj(paf::ui::Widget::DrawObjEntry(txtSp, txtAttr), false);
		txtObj->SetSize(bgSize);
		txtObj->SetPos(paf::math::v3(0.0f, -8.0f, 0.0f));
		txtObj->SetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, 0, 24.0f);
		txtObj->SetLayoutAttribute(paf::graph::TextLayoutAttribute_AlignY, 1);
		txtObj->SetLayoutAttribute(paf::graph::TextLayoutAttribute_AlignX, 1);
		ind->m_labelTextObj = txtObj;

		for (uint32_t i = 0; i < count; ++i) {
			paf::graph::PlaneObj *dotObj = new (ImeGetHeap()) paf::graph::PlaneObj(style);
			paf::common::SharedPtr<paf::graph::DrawObj> dotSp(
				static_cast<paf::graph::DrawObj *>(dotObj));
			paf::ui::Widget::DrawObjAttr dotAttr(i + 100);
			ind->AddDrawObj(paf::ui::Widget::DrawObjEntry(dotSp, dotAttr), false);
			paf::intrusive_ptr<paf::graph::Surface> dotSurf =
				res->GetTexture(0x499C8072U);
			dotObj->SetTexture(dotSurf, 0);
			dotObj->SetPos(paf::math::v3(static_cast<float>(baseX), 19.0f, 0.0f));
			dotObj->SetSize(paf::math::v3(static_cast<float>(dotSurf->GetWidth()),
						      static_cast<float>(dotSurf->GetHeight()), 0.0f));
			baseX += 20;
		}
	}

	ShowButtonGroup(1);
	m_titleText->m_hit_detect_mode = 0;
	m_titleText->m_hit_detect_b_mode = 0;
}

void ImeCandidateView::HideLanguageIndicator()
{
	ImeLangIndicatorPlane *ind = m_langIndicator;
	if (ind != NULL) {
		ind->SetTimerListener(
			0x01000004, 300.0f,
			static_cast<paf::ui::EventListener *>(ind));
		ind->Hide(0xff, new paf::Timer(300.0f), NULL, 0.0f);
		m_langIndicator = NULL;
	}
	ShowButtonGroup(0);
	m_titleText->m_hit_detect_b_mode = 2;
	m_titleText->m_hit_detect_mode = 2;
}

void ImeCandidateView::SetHeaderTitle(const uint16_t *title, int highlightIdx)
{
	if (m_langIndicator == NULL)
		return;

	{
		paf::graph::TextObj *lbl = m_langIndicator->m_labelTextObj;
		paf::wstring wtitle;
		const wchar_t *wstr = reinterpret_cast<const wchar_t *>(title);
		wtitle.assign(wstr, wstr != NULL ? sce_paf_wcslen(wstr) : 0);
		lbl->SetString(wtitle);
	}

	ImeLangIndicatorPlane *ind = m_langIndicator;
	ImeResource *res = ImeResource::GetInstance();
	for (uint32_t i = 0; i < ind->m_langCount; ++i) {
		paf::graph::DrawObj *dotObj = ind->GetDrawObj(i + 100);
		if (dotObj != NULL) {
			uint32_t texId = (static_cast<int>(i) == highlightIdx) ?
					 0xEB4DC73CU : 0x499C8072U;
			paf::intrusive_ptr<paf::graph::Surface> dotSurf = res->GetTexture(texId);
			dotObj->SetTexture(dotSurf, 0);
			dotObj->SetSize(paf::math::v3(static_cast<float>(dotSurf->GetWidth()),
						      static_cast<float>(dotSurf->GetHeight()), 0.0f));
		}
	}
}

bool ImeCandidateView::CanClosePanel()
{
	if (m_panel != NULL && m_panel->m_displayMode == 1) {
		m_panel->SetOverlayMode(0);
		return true;
	}
	return false;
}

void ImeCandidateView::ShowKeyboardToggleButton(const uint16_t *label)
{
	ImeKeyboardToggleButton *old = m_kbdToggleBtn;
	ImeResource *res = ImeResource::GetInstance();
	if (old != NULL) {
		if (old->m_show_a_sum >= 0.02f)
			return;
		delete old;
		m_kbdToggleBtn = NULL;
	}

	ImeKeyboardToggleButton *btn = new (ImeGetHeap()) ImeKeyboardToggleButton(m_scene, NULL);
	m_kbdToggleBtn = btn;
	btn->SetTexture(res->GetTexture(0xD5954255U));
	m_kbdToggleBtn->EnableFocusEvent(false);
	if (label != NULL)
		m_kbdToggleBtn->SetLabel(reinterpret_cast<const wchar_t *>(label));
	else
		m_kbdToggleBtn->SetLabel(res->GetString(0xCC1F4158U));
}

void ImeCandidateView::HideKeyboardToggleButton(float duration, float delay)
{
	if (m_kbdToggleBtn != NULL)
		m_kbdToggleBtn->Hide(duration, delay);
}

__attribute__((noinline)) void ImeCandidateView::UpdateRect(uint32_t *outRect, int mode)
{
	int32_t baseH = 247;
	uint16_t width = static_cast<uint16_t>(m_titleText->GetSize(0)->extract_x());
	if (GetLayoutMode() == 3)
		baseH = 0;
	int32_t y;
	uint32_t h;
	switch (mode) {
	case 0:
		h = static_cast<uint32_t>(baseH);
		y = 544 - baseH;
		break;
	case 1:
		h = static_cast<uint32_t>(baseH + 60);
		y = 544 - static_cast<int32_t>(h);
		break;
	default:
		y = 0;
		h = 544;
		break;
	}
	outRect[0] = 0;
	outRect[1] = static_cast<uint32_t>(y);
	outRect[2] = width;
	outRect[3] = h;
}

void ImeCandidateView::ShowButtonGroup(int mode)
{
	uint32_t rect[4];
	UpdateRect(rect, mode);
	SetWidgetSizeZeroTimer(m_headerText,
			       static_cast<float>(rect[2]),
			       static_cast<float>(rect[3]));
	SetWidgetPosZeroTimer(m_headerText,
			      0.0f,
			      static_cast<float>(static_cast<int32_t>(rect[3]) - 544) * 0.5f);
	m_headerText->Show(0xff, NULL, NULL, 0.0f);
	if (mode == 0 && ImeGetFramework()->IsAssistanceEnabled()) {
		rect[3] += 60;
		rect[1] -= 60;
	}
	ImeGetFramework()->UpdateCursorPos(rect);
}

void ImeCandidateView::SetKeyboardActive(bool active)
{
	if (!ImeGetFramework()->IsAssistanceEnabled())
		return;
	m_panel->EnableFocusEvent(active);
}
