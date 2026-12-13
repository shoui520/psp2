#include "ime_ui.h"

#include <framework.h>
#include <graphics/drawobj/plane_obj.h>
#include <graphics/surface/surface.h>
#include <kernel.h>
#include <math/ngp/v3.h>
#include <math/ngp/v4.h>
#include <memory/heap_allocator.h>
#include <std/math.h>
#include <stdlib.h>
#include <string.h>
#include <timer/timer.h>
#include <vshbridge/vshbridge.h>
#include <widget/core/animlistener.h>
#include <widget/core/environment.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>

#include "ime_candidate_widget.h"
#include "ime_framework.h"
#include "ime_resource.h"
#include "ime_touch.h"
#include "ime_unit_pool.h"

PAF_VECTOR_NOINLINE_PUSH_BACK(paf::ui::Widget::DrawObjEntry,
			      paf::allocator<paf::ui::Widget::DrawObjEntry>)

namespace {

static const float s_unitPanelOffsetX[3] = { -960.0f, 0.0f, 960.0f };

struct ImePressedTexPair {
	uint32_t normalTexId;
	uint32_t pressedTexId;
};

static const ImePressedTexPair s_pressedKeyTexPairs[2] = {
	{ 0x26AB1F0DU, 0x011A9F18U },
	{ 0xD3A7C15BU, 0xD1B8DD29U },
};

static void PullHandleFocusResetAnimCB(paf::Timer *timer, paf::ui::AnimListener *listener,
					void *tickCtx, void *userData, void *extraCtx)
{
	(void)timer;
	(void)listener;
	(void)tickCtx;
	(void)extraCtx;

	ImeUiController *ctrl = static_cast<ImeUiController *>(userData);
	if (ctrl->m_pullHandleBtn != NULL) {
		ctrl->m_pullHandleBtn->SetFocus(
			static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
	}
}

static float ComputeTimerProgress(const paf::Timer *timer)
{
	float rate = 0.0f;
	if (timer->m_state != paf::Timer::State_Standby)
		rate = timer->m_curr * timer->m_total_inv;
	return rate;
}

static paf::graph::PlaneObj *GetButtonPlaneObj(ImeButton *btn, int32_t slot)
{
	if (btn->GetDrawObj(slot) != NULL &&
	    btn->GetDrawObj(slot)->IsInherit(paf::graph::PlaneObj::DrawObjType()))
		return static_cast<paf::graph::PlaneObj *>(btn->GetDrawObj(slot));
	return NULL;
}

class ImeButtonFadeInAnimListener : public paf::ui::AnimListener {
public:
	ImeButtonFadeInAnimListener(paf::Timer *timer, paf::ui::Widget *widget,
				    float targetAlpha)
		: paf::ui::AnimListener(timer, widget, NULL, NULL, NULL),
		  m_targetAlpha(targetAlpha)
	{
	}

	virtual ~ImeButtonFadeInAnimListener()
	{
	}

	virtual void OnTick(void *tickCtx, void *userCtx)
	{
		(void)tickCtx;
		(void)userCtx;
		float t = ComputeTimerProgress(m_timer);
		ImeButton *btn = NULL;
		if (m_widget != NULL && m_widget->IsInherit(ImeButton::TypeName()))
			btn = static_cast<ImeButton *>(m_widget);
		paf::graph::PlaneObj *obj = GetButtonPlaneObj(btn, 2);
		btn->ApplySubImageScale(t);
		obj->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, m_targetAlpha * t));
	}

	virtual void OnFinish(void *tickCtx, void *userCtx)
	{
		(void)tickCtx;
		(void)userCtx;
		ImeButton *btn = NULL;
		if (m_widget != NULL && m_widget->IsInherit(ImeButton::TypeName()))
			btn = static_cast<ImeButton *>(m_widget);
		paf::graph::PlaneObj *obj = GetButtonPlaneObj(btn, 2);
		btn->ApplySubImageScale(1.0f);
		obj->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, m_targetAlpha));
	}

	float m_targetAlpha;
};

class ImeButtonPulseAnimListener : public paf::ui::AnimListener {
public:
	ImeButtonPulseAnimListener(paf::Timer *timer, paf::ui::Widget *widget)
		: paf::ui::AnimListener(timer, widget, NULL, NULL, NULL)
	{
	}

	virtual ~ImeButtonPulseAnimListener()
	{
	}

	virtual void OnTick(void *tickCtx, void *userCtx)
	{
		(void)tickCtx;
		(void)userCtx;
		float t = ComputeTimerProgress(m_timer);
		float s = sce_paf_sinf(t * 6.283184f);
		float alpha = (s + 1.0f) * 0.5f;
		ImeButton *btn = NULL;
		if (m_widget != NULL && m_widget->IsInherit(ImeButton::TypeName()))
			btn = static_cast<ImeButton *>(m_widget);
		paf::graph::PlaneObj *obj = GetButtonPlaneObj(btn, 3);
		if (obj != NULL)
			obj->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, alpha));
	}

	virtual void OnFinish(void *tickCtx, void *userCtx)
	{
		(void)tickCtx;
		(void)userCtx;
		ImeButton *btn = NULL;
		if (m_widget != NULL && m_widget->IsInherit(ImeButton::TypeName()))
			btn = static_cast<ImeButton *>(m_widget);
		paf::graph::PlaneObj *obj = GetButtonPlaneObj(btn, 3);
		if (obj != NULL)
			obj->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 0.0f));
	}
};

class ImeButtonSwapTexAnimListener : public paf::ui::AnimListener {
public:
	ImeButtonSwapTexAnimListener(paf::Timer *timer, paf::ui::Widget *widget,
				     uint32_t texId)
		: paf::ui::AnimListener(timer, widget, NULL, NULL, NULL),
		  m_texId(texId)
	{
	}

	virtual ~ImeButtonSwapTexAnimListener()
	{
	}

	virtual void OnTick(void *tickCtx, void *userCtx)
	{
		(void)tickCtx;
		(void)userCtx;
	}

	virtual void OnFinish(void *tickCtx, void *userCtx)
	{
		(void)tickCtx;
		(void)userCtx;
		ImeButton *btn = NULL;
		if (m_widget != NULL && m_widget->IsInherit(ImeButton::TypeName()))
			btn = static_cast<ImeButton *>(m_widget);
		paf::intrusive_ptr<paf::graph::Surface> surf =
			ImeResource::GetInstance()->GetTexture(m_texId);
		btn->SetTexture(surf, 1, 0);
	}

	uint32_t m_texId;
};

class ImeButtonGlowFadeOutAnimListener : public paf::ui::AnimListener {
public:
	ImeButtonGlowFadeOutAnimListener(paf::Timer *timer, paf::ui::Widget *widget)
		: paf::ui::AnimListener(timer, widget, NULL, NULL, NULL)
	{
	}

	virtual ~ImeButtonGlowFadeOutAnimListener()
	{
	}

	virtual void OnTick(void *tickCtx, void *userCtx)
	{
		(void)tickCtx;
		(void)userCtx;
		float t = ComputeTimerProgress(m_timer);
		float alpha = 1.0f - __builtin_sqrtf(1.0f - (t - 1.0f) * (t - 1.0f));
		ImeButton *btn = NULL;
		if (m_widget != NULL && m_widget->IsInherit(ImeButton::TypeName()))
			btn = static_cast<ImeButton *>(m_widget);
		paf::graph::PlaneObj *obj = GetButtonPlaneObj(btn, 3);
		obj->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, alpha));
	}

	virtual void OnFinish(void *tickCtx, void *userCtx)
	{
		(void)tickCtx;
		(void)userCtx;
		ImeButton *btn = NULL;
		if (m_widget != NULL && m_widget->IsInherit(ImeButton::TypeName()))
			btn = static_cast<ImeButton *>(m_widget);
		paf::graph::PlaneObj *obj = GetButtonPlaneObj(btn, 3);
		obj->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 0.0f));
		obj->SetVisible(false);
	}
};

class ImeButtonGlowScaleAnimListener : public paf::ui::AnimListener {
public:
	ImeButtonGlowScaleAnimListener(paf::Timer *timer, paf::ui::Widget *widget,
				       ImeButton::GlowCurve curve)
		: paf::ui::AnimListener(timer, widget, NULL, NULL, NULL),
		  m_curve(curve)
	{
		ApplyLevel();
	}

	virtual ~ImeButtonGlowScaleAnimListener()
	{
	}

	virtual void OnTick(void *tickCtx, void *userCtx)
	{
		(void)tickCtx;
		(void)userCtx;
		ApplyLevel();
	}

	virtual void OnFinish(void *tickCtx, void *userCtx)
	{
		(void)tickCtx;
		(void)userCtx;
		ImeButton *btn = NULL;
		if (m_widget != NULL && m_widget->IsInherit(ImeButton::TypeName()))
			btn = static_cast<ImeButton *>(m_widget);
		paf::graph::PlaneObj *obj = GetButtonPlaneObj(btn, 3);
		float level = m_curve(1.0f);
		obj->SetColor(paf::math::v4(level, level, level, level));
	}

	void ApplyLevel()
	{
		float level = m_curve(ComputeTimerProgress(m_timer));
		ImeButton *btn = NULL;
		if (m_widget != NULL && m_widget->IsInherit(ImeButton::TypeName()))
			btn = static_cast<ImeButton *>(m_widget);
		paf::graph::PlaneObj *obj = GetButtonPlaneObj(btn, 3);
		obj->SetColor(paf::math::v4(level, level, level, level));
	}

	ImeButton::GlowCurve m_curve;
};

static inline float AbsF(float value)
{
	return (value > 0.0f) ? value : -value;
}

static paf::Timer *NewAnimTimer(float totalTime, int funcType)
{
	return new (ImeGetHeap()) paf::Timer(totalTime, funcType, 0, -1, NULL);
}

static paf::Timer *NewEaseTimer(float totalTime, int funcType)
{
	return new (ImeGetHeap()) paf::Timer(totalTime, funcType, 1, -1, NULL);
}

static paf::Timer *NewSlideTimer()
{
	return NewAnimTimer(150.0f, 4);
}

static paf::ui::EventCBListener *NewEventCB(paf::ui::HandlerCB cb, void *userdata)
{
	return new paf::ui::EventCBListener(cb, userdata);
}

} // namespace

int g_bestFocusScore = 0x7FFFFFFF;
int g_focusTargetChar = 0;
SceUInt32 g_focusTargetKeyCode = 0;

ImeUiController::ImeUiController(ImeUnitPool *pool, ImeFramework *framework)
	: m_touchStart(0.0f, 0.0f),
	  m_touchLast(0.0f, 0.0f),
	  m_touchMoveTime(0),
	  m_currentUnit(NULL),
	  m_open(false),
	  m_pullHandleBtn(NULL),
	  m_unitPool(pool),
	  m_framework(framework)
{
	m_units[0] = NULL;
	m_units[1] = NULL;
	m_units[2] = NULL;
}

ImeUiController::~ImeUiController()
{
}

void ImeUiController::Close()
{
	if (!m_open)
		return;

	m_open = false;
	for (int i = 0; i < 3; ++i) {
		ImeUnit *unit = m_units[i];
		if (unit != NULL) {
			unit->m_ui->m_root->KillAnimType(0x10000);
			unit->m_ui->m_root->SetPos(paf::math::v4(s_unitPanelOffsetX[i], 0.0f, 0.0f, 1.0f),
				     NewSlideTimer(), 0x10000, 0, 0.0f, NULL, NULL);
			unit->SwitchCandidatePanel(false, NewSlideTimer(), NULL, NULL);
		}
	}

	if (m_units[0] != NULL)
		m_units[0]->BindCandidateEvents(false);
	if (m_units[2] != NULL)
		m_units[2]->BindCandidateEvents(false);

	m_framework->SwitchUnit(m_currentUnit);

	ImeCandidateView *cand = ImeGetCandidateView();
	cand->ApplyLayout(0);
	cand->HideLanguageIndicator();

	if (m_pullHandleBtn != NULL) {
		ImeCandidateView *view = ImeCandidateView::GetInstance();
		if (view != NULL && view->m_headerText != NULL) {
			paf::ui::Widget *found = view->m_headerText->FindChild(m_pullHandleBtn, 2);
			if (found != NULL)
				found->DestroyWidget();
		}
		m_pullHandleBtn = NULL;
	}
}

void ImeUiController::SwitchTo(ImeLanguageDescriptor *lang)
{
	ImeUnitPair pair;
	ImeLanguageDescriptor target = *lang;
	m_unitPool->SwitchToLanguage(&pair, target);
	ImeUnit *unit = m_unitPool->GetOrCreateUnit(*lang);
	unit->Deactivate();

	if (pair.primary != NULL) {
		pair.primary->BindCandidateEvents(true);
		pair.primary->Deactivate();
	}
	if (pair.secondary != NULL) {
		pair.secondary->BindCandidateEvents(true);
		pair.secondary->Deactivate();
	}

	m_units[0] = pair.primary;
	m_units[1] = unit;
	m_units[2] = pair.secondary;
	m_currentUnit = unit;

	ImeCandidateView *cand = ImeGetCandidateView();
	cand->ApplyLayout(2);

	uint16_t title[256];
	sce_paf_memset(title, 0, sizeof(title));
	m_currentUnit->m_ui->GetLanguageName(title, 255);
	cand->SetHeaderTitle(title, pair.activeIndex);

	for (int i = 0; i < 3; ++i) {
		if (m_units[i] != NULL) {
			m_units[i]->SwitchCandidatePanel(
				true, NewAnimTimer(300.0f, 4),
				(i == 1) ? PullHandleFocusResetAnimCB : NULL, this);
		}
	}

	if (m_pullHandleBtn != NULL) {
		m_pullHandleBtn->SetFocus(
			static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
	}
}

void ImeUiController::SlideSwitch(int fromIdx, int toIdx, float offset)
{
	ImeUnit *target = m_units[toIdx];
	if (target == NULL)
		return;

	if (m_units[fromIdx] != NULL)
		m_units[fromIdx]->BindCandidateEvents(false);

	ImeLanguageDescriptor nextLang = m_units[toIdx]->m_ui->m_lang;
	SwitchTo(&nextLang);

	for (int i = 0; i < 3; ++i) {
		ImeUnit *unit = m_units[i];
		if (unit != NULL) {
			int shift = (toIdx == 2) ? 960 : -960;
			paf::math::v4 startPos(s_unitPanelOffsetX[i] + offset + shift,
					       -20.0f, -180.0f, 1.0f);
			unit->m_ui->m_root->SetPos(startPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);

			if (i == 1) {
				unit->m_ui->m_root->SetPos(
					paf::math::v4(s_unitPanelOffsetX[i], -20.0f, -180.0f, 1.0f),
					NewAnimTimer(300.0f, 4), 0x10000, 0, 0.0f,
					PullHandleFocusResetAnimCB, this);
			} else {
				unit->m_ui->m_root->SetPos(
					paf::math::v4(s_unitPanelOffsetX[i], -20.0f, -180.0f, 1.0f),
					NewAnimTimer(300.0f, 4), 0x10000, 0, 0.0f, NULL, NULL);
			}
		}
	}

	if (m_pullHandleBtn != NULL) {
		m_pullHandleBtn->SetFocus(
			static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
	}
}

int32_t ImeUiController::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)self;
	if (!m_open)
		return 0;

	uint32_t detail = static_cast<uint8_t>(e->GetDetail());
	if (type == 0x10001) {
		if (detail == 28 && ImeGetFramework()->QueryState(6) != 0)
			Close();
		return 0;
	}

	switch (detail) {
	case 3:
		SlideSwitch(2, 0, 0.0f);
		return 0;
	case 4:
		SlideSwitch(0, 2, 0.0f);
		return 0;
	case 27:
		Close();
		return 0;
	default:
		break;
	}

	if (detail == 0) {
		paf::ui::Environment *env = m_currentUnit->m_ui->m_root->m_env;
		paf::ui::TouchInfo *touch = NULL;
		if (detail < 8) {
			touch = &env->m_touch_state[0][detail];
			touch->m_port = 0;
			touch->m_id = detail;
		}
		paf::math::v4 pos = touch->m_line_end;
		float posX = pos.extract_x();
		float posY = pos.extract_y();

		bool checkTap = false;
		switch (type) {
		case 0x1000B:
		case 0x1000E:
			m_touchStart = paf::math::v2(posX, posY);
			m_touchLast = paf::math::v2(posX, posY);
			m_touchMoveTime = sceKernelGetProcessTimeWide();
			break;

		case 0x1000D: {
			if (AbsF(m_touchLast.extract_x() - posX) > 2.0f ||
			    AbsF(m_touchLast.extract_y() - posY) > 2.0f)
				m_touchMoveTime = sceKernelGetProcessTimeWide();

			float startX = m_touchStart.extract_x();
			m_touchLast = paf::math::v2(posX, posY);
			float dx = posX - startX;
			if (m_units[0] == NULL && dx > 0.0f)
				dx = 0.0f;
			if (m_units[2] == NULL && dx < 0.0f)
				dx = 0.0f;

			for (int i = 0; i < 3; ++i) {
				if (m_units[i] != NULL) {
					m_units[i]->m_ui->m_root->SetPos(
						paf::math::v4(s_unitPanelOffsetX[i] + dx,
							      -20.0f, -180.0f, 1.0f),
						NULL, 0x10000, 0, 0.0f, NULL, NULL);
				}
			}
			break;
		}

		case 0x1000C:
		case 0x1000F: {
			if (AbsF(m_touchLast.extract_x() - posX) > 2.0f ||
			    AbsF(m_touchLast.extract_y() - posY) > 2.0f)
				m_touchMoveTime = sceKernelGetProcessTimeWide();

			float dx = posX - m_touchStart.extract_x();
			SceUInt64 elapsed = sceKernelGetProcessTimeWide() - m_touchMoveTime;
			ImeResource::GetInstance()->PurgeUnusedTextures();

			if (dx < -480.0f || (dx < -2.0f && elapsed < 50000ULL)) {
				SlideSwitch(0, 2, dx);
			} else if (dx > 480.0f || (dx > 2.0f && elapsed < 50000ULL)) {
				SlideSwitch(2, 0, dx);
			} else {
				for (int i = 0; i < 3; ++i) {
					if (m_units[i] != NULL) {
						m_units[i]->m_ui->m_root->SetPos(
							paf::math::v4(s_unitPanelOffsetX[i],
								      -20.0f, -180.0f, 1.0f),
							NewAnimTimer(300.0f, 4), 0x10000,
							0, 0.0f, NULL, NULL);
					}
				}
			}
			checkTap = true;
			break;
		}

		case 0x20004:
			checkTap = true;
			break;

		default:
			break;
		}

		if (checkTap) {
			if (AbsF(posX - m_touchStart.extract_x()) < 4.0f &&
			    AbsF(posY - m_touchStart.extract_y()) < 4.0f)
				Close();
		}
	}
	return 0;
}

void ImeUiController::EnsurePullHandleButton()
{
	ImeCandidateView *cand = ImeCandidateView::GetInstance();
	if (cand == NULL)
		return;
	paf::ui::Widget *panel = cand->m_headerText;
	if (panel == NULL || m_pullHandleBtn != NULL)
		return;

	m_pullHandleBtn = new (ImeGetHeap()) paf::ui::Button(
		panel, static_cast<paf::ui::Widget::CreateParam *>(NULL));

	{
		paf::math::v4 pos(0.0f, -56.0f, -150.0f, 0.0f);
		m_pullHandleBtn->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
	uint16x8_t rgba = vmovl_u8(vreinterpret_u8_u32(vdup_n_u32(0)));
	paf::math::v4 color(sce::Vectormath::Simd::Aos::Vector4(
		vmulq_f32(vcvtq_f32_u32(vmovl_u16(vget_low_u16(rgba))),
			  vdupq_n_f32(1.0f / 255.0f))));
	m_pullHandleBtn->SetColor(color, NULL, 0, 0, 0.0f, NULL, NULL);
	m_pullHandleBtn->SetParent(m_pullHandleBtn->m_parent, NULL, 6);
	m_pullHandleBtn->m_hit_detect_b_mode = 2;
	m_pullHandleBtn->m_hit_detect_mode = 2;
	if (!m_pullHandleBtn->m_drag_begun)
		m_pullHandleBtn->m_focus_target = false;

	paf::ui::FocusShape shape;
	shape.m_offset = paf::math::v3(0.0f, 10.0f, 0.0f);
	shape.m_size = paf::math::v2(935.0f, 247.0f);
	::ScePafWidget_13B246E0(m_pullHandleBtn, &shape);

	m_pullHandleBtn->Show(0xff, NULL, NULL, 0.0f);
	m_pullHandleBtn->m_cursor_hidden = true;

	m_pullHandleBtn->AddEventListener(0x10000008, this, false);
	m_pullHandleBtn->AddEventListener(0x10001, this, false);
	m_pullHandleBtn->AddEventListener(0x40007, this, false);
	m_pullHandleBtn->AddEventListener(0x40008, this, false);

	m_pullHandleBtn->SetFocusDirectionWidget(1, m_pullHandleBtn);
	m_pullHandleBtn->SetFocusDirectionWidget(2, m_pullHandleBtn);
	m_pullHandleBtn->SetFocusDirectionWidget(3, m_pullHandleBtn);
	m_pullHandleBtn->SetFocusDirectionWidget(0, m_pullHandleBtn);
	m_pullHandleBtn->SetFocus(
		static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
}

void ImeUiController::Open(ImeUnit *unit)
{
	m_currentUnit = unit;
	m_open = true;

	ImeCandidateView *cand = ImeGetCandidateView();
	int count = m_unitPool->GetUnitCount();
	cand->ShowLanguageIndicator(static_cast<uint32_t>(count));
	cand->ApplyLayout(2);
	EnsurePullHandleButton();

	ImeLanguageDescriptor lang = m_currentUnit->m_ui->m_lang;
	SwitchTo(&lang);

	for (int i = 0; i < 3; ++i) {
		ImeUnit *u = m_units[i];
		if (u != NULL) {
			u->m_ui->m_root->SetPos(paf::math::v4(s_unitPanelOffsetX[i], 0.0f, 0.0f, 1.0f),
				     NULL, 0x10000, 0, 0.0f, NULL, NULL);
			u->m_ui->m_root->SetPos(paf::math::v4(s_unitPanelOffsetX[i], -20.0f, -180.0f, 1.0f),
				     NewAnimTimer(300.0f, 4), 0x10000, 0, 0.0f, NULL, NULL);
		}
	}

	if (m_pullHandleBtn != NULL) {
		m_pullHandleBtn->SetFocus(
			static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
	}
}

void ImeButton::ApplySubImageScale(float scale)
{
	if ((m_desc.flags & 0xF000U) == 0)
		return;

	paf::graph::PlaneObj *subImg = GetButtonPlaneObj(this, 2);
	if ((m_desc.bits.attrFlags & 0x40U) != 0)
		subImg->SetScaleValue(paf::math::v3(scale * 0.6f, scale * 0.5f, scale * 0.5f));
	if ((m_desc.bits.attrFlags & 0x20U) != 0) {
		float s = scale * 0.4f;
		subImg->SetScaleValue(paf::math::v3(s, s, s));
	} else {
		float s = scale * 0.5f;
		subImg->SetScaleValue(paf::math::v3(s, s, s));
	}
}

int ImeButton::InitFromKeyDesc(const ImeKeyDesc *desc, ImeTextureLoadJob *loadJob)
{
	ImeResource *res = ImeResource::GetInstance();
	paf::graph::PlaneObj *glowObj = GetButtonPlaneObj(this, 3);
	paf::math::v3 glowSize;
	if (glowObj != NULL)
		glowSize = glowObj->m_size;

	paf::graph::PlaneObj *shadowObj = GetButtonPlaneObj(this, 0);
	paf::math::v3 shadowSize;
	if (shadowObj != NULL)
		shadowSize = shadowObj->m_size;

	bool hasTex = res->HasTexture(desc->bgTexId);
	loadJob->m_pending.push_back(this);
	if (!hasTex)
		++loadJob->m_pendingCount;

	m_desc = *desc;

	paf::intrusive_ptr<paf::graph::Surface> bgSurf = res->GetTexture(desc->labelTexId);
	if (bgSurf.get() != NULL) {
		SetTexture(bgSurf, 1, 0);
	} else {
		paf::graph::PlaneObj *bgObj = GetButtonPlaneObj(this, 1);
		if (bgObj != NULL)
			bgObj->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	}

	SetTexture(paf::intrusive_ptr<paf::graph::Surface>(), 2, 0);

	if (desc->keyCode == 0x10003U && desc->width <= 64) {
		SetSize(paf::math::v4(50.0f, static_cast<float>(desc->height), 0.0f, 0.0f),
			NULL, 0x10004, 0, 0.0f, NULL, NULL);
		SetPos(paf::math::v4(-445.0f, static_cast<float>(desc->y), 0.0f, 1.0f),
		       NULL, 0x10000, 0, 0.0f, NULL, NULL);
	} else {
		SetSize(paf::math::v4(static_cast<float>(desc->width),
				      static_cast<float>(desc->height), 0.0f, 0.0f),
			NULL, 0x10004, 0, 0.0f, NULL, NULL);
		SetPos(paf::math::v4(static_cast<float>(desc->x),
				     static_cast<float>(desc->y), 0.0f, 1.0f),
		       NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}

	if (glowObj != NULL)
		glowObj->SetSize(glowSize);
	if (shadowObj != NULL)
		shadowObj->SetSize(shadowSize);

	return 0;
}

static inline paf::graph::DrawStyle MakePlaneDrawStyle()
{
	paf::graph::DrawStyle style;
	style.blend = 1;
	style.depth = 1;
	style.lighting = 0;
	style.face_cull = 0;
	style.scissor = 0;
	style.deepen_color = 0;
	style.reduce_transparency = 0;
	style.surface_draw = 0;
	style.unused_bits = 0;
	return style;
}

void ImeButton::EnsurePlaneObjs(bool hasAltGlow, bool hasShadow, bool hasIcon)
{
	paf::graph::DrawStyle style = MakePlaneDrawStyle();

	uint32_t count = 2;
	if (hasShadow)
		++count;
	if (hasAltGlow)
		++count;
	if (hasIcon)
		++count;
	ReserveDrawObj(count);

	if (hasShadow) {
		paf::graph::PlaneObj *obj = new (ImeGetHeap()) paf::graph::PlaneObj(style);
		paf::common::SharedPtr<paf::graph::DrawObj> sp(obj);
		paf::ui::Widget::DrawObjEntry entry(sp, 0);
		m_drawobjs.push_back(entry);
	}

	{
		paf::graph::PlaneObj *obj = new (ImeGetHeap()) paf::graph::PlaneObj(style);
		paf::common::SharedPtr<paf::graph::DrawObj> sp(obj);
		paf::ui::Widget::DrawObjEntry entry(sp, 1);
		m_drawobjs.push_back(entry);
	}

	{
		paf::graph::PlaneObj *obj = new (ImeGetHeap()) paf::graph::PlaneObj(style);
		paf::common::SharedPtr<paf::graph::DrawObj> sp(obj);
		paf::ui::Widget::DrawObjEntry entry(sp, 2);
		m_drawobjs.push_back(entry);
		obj->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 0.0f));
		obj->SetVisible(true);
	}

	if (hasAltGlow) {
		paf::graph::PlaneObj *obj = new (ImeGetHeap()) paf::graph::PlaneObj(style);
		paf::common::SharedPtr<paf::graph::DrawObj> sp(obj);
		paf::ui::Widget::DrawObjEntry entry(sp, 3);
		m_drawobjs.push_back(entry);
	}

	if (hasIcon) {
		paf::graph::PlaneObj *obj = new (ImeGetHeap()) paf::graph::PlaneObj(style);
		paf::common::SharedPtr<paf::graph::DrawObj> sp(obj);
		paf::ui::Widget::DrawObjEntry entry(sp, 4);
		m_drawobjs.push_back(entry);
	}
}

uint32_t ImeButton::GetKeyIconTexture() const
{
	return 0;
}

static uint32_t ResolveDolceKeyIconTexture(const ImeKeyDesc *desc)
{
	uint32_t texId = 0;
	if (vshSblAimgrIsDolce() == 0)
		return texId;

	switch (static_cast<int>(desc->keyCode)) {
	case 0x20:
		texId = 0xF24482B6U;
		break;
	case 0x3000:
		texId = 0xF24482B6U;
		break;
	case 0x10001:
		texId = 0xCF9AF846U;
		break;
	case 0x10002:
		texId = 0xA97841DEU;
		break;
	case 0x1000A:
		texId = 0xA97841DEU;
		break;
	case 0x10005:
		texId = 0x6CE1E50DU;
		break;
	case 0x10006:
		texId = 0x733C2E42U;
		break;
	case 0x10007:
		texId = 0x475A748FU;
		break;
	case 0x10008:
		texId = 0x8D11333FU;
		break;
	case 0x10009:
		texId = 0x0B0E4BDCU;
		break;
	case 0x10201:
		texId = 0x6CE1E50DU;
		break;
	case 0x10202:
		texId = 0x6CE1E50DU;
		break;
	case 0x10301:
		texId = 0x6CE1E50DU;
		break;
	case 0x10302:
		texId = 0x6CE1E50DU;
		break;
	case 0x10303:
		texId = 0x6CE1E50DU;
		break;
	case 0x10304:
		texId = 0x6CE1E50DU;
		break;
	case 0x10305:
		texId = 0x6CE1E50DU;
		break;
	case 0x10306:
		texId = 0x6CE1E50DU;
		break;
	case 0x10401:
		texId = 0x6CE1E50DU;
		break;
	case 0x10501:
		texId = 0x6CE1E50DU;
		break;
	default:
		break;
	}
	return texId;
}

int ImeButton::ScoreInitialFocusButton() const
{
	int score = 0x7FFFFFFF;
	paf::math::v4 center =
		const_cast<ImeButton *>(this)->GetHitBoxCenter() - g_lastFocusBoxCenter;
	paf::math::v4 sizeDiff =
		const_cast<ImeButton *>(this)->GetHitBoxSize(0) - g_lastFocusBoxSize;

	float dx = __builtin_fabsf(center.extract_x());
	if (dx < 150.0f) {
		float dy = __builtin_fabsf(center.extract_y());
		if (dy < 30.0f) {
			float dh = __builtin_fabsf(sizeDiff.extract_y());
			if (dh < 10.0f)
				score = static_cast<int>(dx + dy + dh);
		}
	}

	int code = static_cast<int>(m_desc.keyCode);
	if (code >= 'a' && code <= 'z')
		code -= 32;
	if (code == g_focusTargetChar)
		return static_cast<int>(0x80000000U);
	return score;
}

bool ImeButton::IsInherit(const char *type) const
{
	if (type == TypeName())
		return true;
	return paf::ui::Button::IsInherit(type);
}

char *ImeButton::GetTypeName() const
{
	return const_cast<char *>(TypeName());
}

const char *ImeButton::TypeName()
{
	return "imeButton";
}

void ImeButton::SetPressedVisual(bool pressed)
{
	uint32_t texId = m_desc.labelTexId;
	const ImePressedTexPair *pair = s_pressedKeyTexPairs;
	for (unsigned int i = 0; i < 2; ++i, ++pair) {
		if (texId == pair->normalTexId) {
			if (pressed) {
				SetTexture(ImeResource::GetInstance()->GetTexture(
						   pair->pressedTexId),
					   1, 0);
			} else {
				SetTexture(ImeResource::GetInstance()->GetTexture(
						   pair->normalTexId),
					   1, 0);
			}
			return;
		}
	}

	if (texId == 0xA5E52B9CU) {
		paf::graph::PlaneObj *glow = GetButtonPlaneObj(this, 3);
		glow->ChangeVisible(pressed);
	}
}

void ImeButton::HandleKeyEvent(const ImeUnitEvent *ev)
{
	ImeResource *res = ImeResource::GetInstance();
	ImeCandidateView *cand = ImeGetCandidateView();
	uint8_t evMode = ev->mode;
	if (res == NULL || cand == NULL)
		return;

	cand->HideKeyPreview();

	if (ev->state != 1) {
		g_lastFocusBoxCenter = GetHitBoxCenter();
		g_lastFocusBoxSize = GetHitBoxSize(0);
		g_focusTargetKeyCode = ev->type;
		g_focusTargetChar = 0;
		SetFocus(static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
	} else {
		const int navCodes[15] = {
			0x10002, 0x10001, 0x1000A, 0x10005, 0x10007,
			0x10202, 0x10201, 0x10501, 0x10401, 0x10306,
			0x10305, 0x10302, 0x10301, 0x10304, 0x10303,
		};
		bool handledFocus = false;
		for (unsigned int matchIdx = 0; matchIdx < 15; ++matchIdx) {
			if (static_cast<int>(ev->type) == navCodes[matchIdx]) {
				paf::ui::Widget *focused = m_env->m_focus_cursor.m_target;
				if (focused != NULL) {
					g_lastFocusBoxCenter = focused->GetHitBoxCenter();
					g_lastFocusBoxSize = focused->GetHitBoxSize(0);
					g_focusTargetKeyCode = 0;
					if (focused->IsInherit(TypeName())) {
						ImeButton *focusedBtn =
							static_cast<ImeButton *>(focused);
						g_focusTargetChar =
							static_cast<int>(focusedBtn->m_desc.keyCode);
						if (g_focusTargetChar >= 'a' &&
						    g_focusTargetChar <= 'z')
							g_focusTargetChar -= 32;
					} else {
						g_focusTargetChar = 0;
					}
					handledFocus = true;
				}
				break;
			}
		}
		if (!handledFocus && evMode == 1) {
			g_lastFocusBoxCenter = GetHitBoxCenter();
			g_lastFocusBoxSize = GetHitBoxSize(0);
			g_focusTargetKeyCode = ev->type;
			g_focusTargetChar = 0;
		}
	}

	if (evMode == 1) {
		SetPressedVisual(true);
		if (ev->flags != 0 && m_desc.bits.seId != -1) {
			paf::Framework *pafFw = paf::Framework::Instance();
			pafFw->PlayCommonSE(m_desc.bits.seId, 1.0f, false);
		}
		if ((m_desc.flags & 0xF000U) != 0 && ev->state == 0) {
			float yOffset;
			switch (m_desc.labelTexId) {
			case 0x25D176B7U:
				yOffset = 85.0f;
				break;
			case 0x98BD035CU:
				yOffset = 92.0f;
				break;
			default:
				yOffset = 92.0f;
				break;
			}
			int previewAnchor = static_cast<int>((m_desc.flags & 0xFFFFU) >> 12);
			cand->ShowKeyPreview(previewAnchor, res->GetTexture(m_desc.bgTexId),
					     static_cast<float>(m_desc.x),
					     static_cast<float>(m_desc.y) + yOffset);
		}
		if (m_desc.labelTexId == 0x26AB1F0DU) {
			SetTexture(res->GetTexture(0x011A9F18U), 1, 0);
		} else if (m_desc.labelTexId == 0xD3A7C15BU) {
			SetTexture(res->GetTexture(0xD1B8DD29U), 1, 0);
		} else if (m_desc.labelTexId == 0xA5E52B9CU) {
			paf::graph::PlaneObj *glow = GetButtonPlaneObj(this, 3);
			glow->SetVisible(true);
		}
	} else if (evMode == 4) {
		SetPressedVisual(false);
	} else if (evMode == 2) {
		if (m_desc.labelTexId == 0x26AB1F0DU || m_desc.labelTexId == 0xD3A7C15BU) {
			ImeButtonSwapTexAnimListener *anim =
				new (ImeGetHeap()) ImeButtonSwapTexAnimListener(
					NewAnimTimer(100.0f, 0), this, m_desc.labelTexId);
			SetAnimListener(0x01000003, anim, 0);
		}
		SetPressedVisual(false);
	}
}

void ImeButton::ApplyDeferredTexture(bool animate)
{
	paf::intrusive_ptr<paf::graph::Surface> surf = m_deferredSurface;
	if (surf.get() != NULL) {
		SetTexture(surf, 2, 0);
		paf::graph::PlaneObj *subImg = GetButtonPlaneObj(this, 2);
		if (subImg != NULL) {
			subImg->SetScaleMode(paf::graph::PlaneObj::SCALE_SURFACE,
					     paf::graph::PlaneObj::SCALE_SURFACE);

			float targetAlpha = 1.0f;
			if ((m_desc.flags & 0xF000U) == 0x1000U) {
				targetAlpha = 0.72f;
			} else if (m_desc.keyCode == 0x10003U &&
				   ImeGetFramework()->IsFirstSubmit()) {
				targetAlpha = 0.25f;
			}

			if (animate) {
				ImeButtonFadeInAnimListener *anim =
					new (ImeGetHeap()) ImeButtonFadeInAnimListener(
						NewAnimTimer(80.0f, 4), this, targetAlpha);
				SetAnimListener(0x01000002, anim, 0);
			} else {
				subImg->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, targetAlpha));
			}

			int iw = surf->GetWidth();
			int ih = surf->GetHeight();
			float w = static_cast<float>(iw);
			float h = static_cast<float>(ih);
			subImg->SetTexRegion(paf::math::v4(1.0f / w, 1.0f / h,
							   static_cast<float>(iw - 2) / w,
							   static_cast<float>(ih - 2) / h));
		}
	} else {
		paf::graph::PlaneObj *subImg = GetButtonPlaneObj(this, 2);
		if (subImg != NULL)
			subImg->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	}
}

void ImeButton::PlayPressGlowAnim(const paf::intrusive_ptr<paf::graph::Surface> &surf,
				  GlowCurve curve, float duration)
{
	paf::graph::PlaneObj *glow = GetButtonPlaneObj(this, 3);
	if (glow == NULL)
		return;

	KillAnim(0x1000D);
	if (surf.get() != NULL) {
		if (m_desc.labelTexId == 0xB8A10D0DU) {
			glow->SetSize(paf::math::v3(static_cast<float>(surf->GetWidth()),
						    static_cast<float>(surf->GetHeight()),
						    0.0f));
		} else {
			glow->SetSize(paf::math::v3(static_cast<float>(m_desc.width + 20),
						    static_cast<float>(m_desc.height + 20),
						    0.0f));
		}
		glow->SetTexture(surf, 0);

		ImeButtonGlowScaleAnimListener *anim =
			new (ImeGetHeap()) ImeButtonGlowScaleAnimListener(
				NewAnimTimer(duration, 0), this, curve);
		SetAnimListener(0x1000D, anim, 0);
		glow->SetVisible(true);
	} else {
		ImeButtonGlowFadeOutAnimListener *anim =
			new (ImeGetHeap()) ImeButtonGlowFadeOutAnimListener(
				NewAnimTimer(80.0f, 0), this);
		SetAnimListener(0x1000D, anim, 0);
	}
}

ImeButton::~ImeButton()
{
}

paf::ui::Widget *ImeCreateKeyWidget(paf::ui::Widget *parent, const ImeKeyDesc *desc,
				    ImePanelKeyHandler *handler, ImeTextureLoadJob *loadJob)
{
	(void)handler;
	if ((desc->flags & 0xF00U) != 0) {
		if ((desc->flags & 0xF00U) != 0x100U)
			return NULL;

		paf::ui::Plane *plane = new (ImeGetHeap()) paf::ui::Plane(
			parent, static_cast<paf::ui::Widget::CreateParam *>(NULL));
		paf::intrusive_ptr<paf::graph::Surface> surf =
			ImeResource::GetInstance()->GetTexture(desc->bgTexId);
		plane->SetTexture(surf);
		if (surf->GetDivideMode() != 0) {
			plane->SetSize(paf::math::v4(static_cast<float>(desc->width),
						     static_cast<float>(desc->height),
						     0.0f, 0.0f),
				       NULL, 0x10004, 0, 0.0f, NULL, NULL);
		} else {
			plane->SetSize(paf::math::v4(static_cast<float>(surf->GetWidth()),
						     static_cast<float>(surf->GetHeight()),
						     0.0f, 0.0f),
				       NULL, 0x10004, 0, 0.0f, NULL, NULL);
		}
		plane->SetPos(paf::math::v4(static_cast<float>(desc->x),
					    static_cast<float>(desc->y), 0.0f, 1.0f),
			      NULL, 0x10000, 0, 0.0f, NULL, NULL);
		return plane;
	}

	paf::ui::Widget::CreateParam param;
	param.m_create_drawobj = false;

	bool hasAltGlow = (desc->labelTexId == 0xB8A10D0DU ||
			   desc->labelTexId == 0xA5E52B9CU ||
			   desc->labelTexId == 0xB1B8E234U ||
			   desc->labelTexId == 0xE67DAF48U ||
			   desc->labelTexId == 0x7CE71C88U ||
			   desc->labelTexId == 0x9A7C387BU);
	bool hasShadow = (desc->bits.attrFlags & 8U) != 0;
	uint32_t iconTexId = ResolveDolceKeyIconTexture(desc);

	ImeButton *btn = new (ImeGetHeap()) ImeButton(
		parent, &param, hasAltGlow, hasShadow, iconTexId != 0);

	ImeKeyDesc localDesc = *desc;
	bool checkDefaultFocus = (g_focusTargetKeyCode >= 192 && g_focusTargetKeyCode <= 380 &&
				  g_focusTargetKeyCode != 215 && g_focusTargetKeyCode != 247);
	bool pulseEnterHint = (desc->keyCode == 0x10003U) &&
			       ImeGetFramework()->IsFirstSubmit();

	if (hasAltGlow) {
		paf::graph::PlaneObj *glow = GetButtonPlaneObj(btn, 3);
		paf::intrusive_ptr<paf::graph::Surface> glowSurf;
		glow->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));
		glow->m_draw_style = paf::graph::PlaneObjStyle();
		glow->SetVisible(true);

		if (desc->labelTexId == 0xA5E52B9CU) {
			glowSurf = ImeResource::GetInstance()->GetTexture(0x25EC1567U);
			glow->SetSize(paf::math::v3(static_cast<float>(glowSurf->GetWidth()),
						    static_cast<float>(glowSurf->GetHeight()),
						    0.0f));
			if (pulseEnterHint) {
				ImeButtonPulseAnimListener *anim =
					new (ImeGetHeap()) ImeButtonPulseAnimListener(
						NewEaseTimer(1500.0f, 0), btn);
				btn->SetAnimListener(0x01000004, anim, 0);
			} else {
				glow->SetVisible(false);
			}
		} else if (desc->labelTexId == 0xB8A10D0DU ||
			   desc->labelTexId == 0xE67DAF48U ||
			   desc->labelTexId == 0x7CE71C88U ||
			   desc->labelTexId == 0x9A7C387BU) {
			glow->m_draw_style.blend = 2;
			glowSurf = ImeResource::GetInstance()->GetTexture(0x5FD2B4D9U);
			glow->SetVisible(false);
		}
		btn->SetTexture(glowSurf, 3, 0);
	}

	if (hasShadow) {
		paf::graph::PlaneObj *shadow = GetButtonPlaneObj(btn, 0);
		shadow->SetPos(paf::math::v3(0.0f, -5.0f, 0.0f));
		shadow->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 0.7f));
		paf::intrusive_ptr<paf::graph::Surface> shadowSurf =
			ImeResource::GetInstance()->GetTexture(0xF239E45CU);
		shadow->SetTexture(shadowSurf, 0);
		shadow->SetSize(paf::math::v3(static_cast<float>(desc->width + 20),
					      static_cast<float>(desc->height + 20), 0.0f));
	}

	if (iconTexId != 0) {
		paf::graph::PlaneObj *icon = GetButtonPlaneObj(btn, 4);
		icon->SetScaleMode(paf::graph::PlaneObj::SCALE_SURFACE,
				   paf::graph::PlaneObj::SCALE_SURFACE);
		if (iconTexId == 0x0B0E4BDCU) {
			icon->SetAlign(paf::graph::PlaneObj::ALIGN_RIGHT,
				       paf::graph::PlaneObj::ALIGN_BOTTOM);
			icon->SetPos(paf::math::v3(-7.0f, -7.0f, 0.0f));
		} else if (iconTexId == 0x6CE1E50DU) {
			icon->SetAlign(paf::graph::PlaneObj::ALIGN_CENTER,
				       paf::graph::PlaneObj::ALIGN_BOTTOM);
			icon->SetPos(paf::math::v3(-0.0f, 0.0f, 0.0f));
		} else {
			icon->SetAlign(paf::graph::PlaneObj::ALIGN_CENTER,
				       paf::graph::PlaneObj::ALIGN_BOTTOM);
			float x = (iconTexId == 0x475A748FU) ? 0.0f : 7.0f;
			float y = (iconTexId == 0x475A748FU) ? 0.0f : -7.0f;
			icon->SetPos(paf::math::v3(x, y, 0.0f));
		}
		paf::intrusive_ptr<paf::graph::Surface> iconSurf =
			ImeResource::GetInstance()->GetTexture(iconTexId);
		icon->SetTexture(iconSurf, 0);
	}

	btn->InitFromKeyDesc(&localDesc, loadJob);
	btn->ApplySubImageScale(1.0f);

	if (localDesc.keyCode == 0x10001U || localDesc.keyCode == 0x10008U ||
	    localDesc.keyCode == 0x10009U) {
		btn->EnableRepeat(400, 40);
		btn->m_pad_tap_on_press = false;
		btn->AddEventListener(0x10000008, NewEventCB(ImeButtonEventHandler, btn), false);
		btn->AddEventListener(0x10001, NewEventCB(ImeButtonEventHandler, btn), false);
		btn->AddEventListener(0x10003, NewEventCB(ImeButtonEventHandler, btn), false);
	} else {
		btn->AddEventListener(0x10000008, NewEventCB(ImeButtonEventHandler, btn), false);
		btn->AddEventListener(0x10001, NewEventCB(ImeButtonEventHandler, btn), false);
	}

	paf::ui::FocusShape focusShape;
	focusShape.m_size = paf::math::v2(btn->GetSize(0)->extract_x() - 6.0f,
					  btn->GetSize(0)->extract_y() - 6.0f);
	::ScePafWidget_13B246E0(btn, &focusShape);

	if (checkDefaultFocus && localDesc.keyCode == 0x10005U) {
		btn->SetFocus(static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
		g_bestFocusScore = 0;
	} else {
		int score = btn->ScoreInitialFocusButton();
		if (g_bestFocusScore > score) {
			g_bestFocusScore = score;
			btn->SetFocus(static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
		}
	}

	if (desc->bgTexId != 0) {
		if (iconTexId == 0x475A748FU)
			btn->GetDrawObj(2)->SetPos(paf::math::v3(0.0f, -6.0f, 0.0f));
	} else {
		btn->GetDrawObj(2)->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	}

	return btn;
}

ImeUnitPanel::~ImeUnitPanel()
{
	if (m_loadJob.get() != NULL) {
		m_loadJob->Cancel();
		m_loadJob.reset();
	}
	m_ownerUi->RemovePanel(this);
	if (m_nextPanel != NULL)
		delete m_nextPanel;
	m_nextPanel = NULL;
	if (m_rootWidget != NULL) {
		m_rootWidget->DestroyWidget();
		m_rootWidget = NULL;
	}
}

inline ImeUnitPanel::ImeUnitPanel(ImeUnitUi *ownerUi, ImePanelKeyHandler *keyHandler,
				  uint32_t keyCount, const ImeKeyDesc *keys, uint32_t layoutId,
				  ImeUnitPanel *nextPanel)
	: m_rootWidget(NULL), m_parentWidget(NULL), m_ownerUi(ownerUi), m_layoutId(layoutId),
	  m_keyCount(keyCount), m_keyHandler(keyHandler), m_keys(keys), m_filter(NULL),
	  m_nextPanel(nextPanel)
{
	g_touchTracker.Reset();
	m_parentWidget = ownerUi->GetRoot();
	ownerUi->AddPanel(this);
}

ImeUnitPanel *ImeAddSubPanel(ImeUnitUi *ownerUi, ImePanelKeyHandler *keyHandler,
			     const ImeKeyTable *keys, uint32_t layoutId)
{
	return new (ImeGetHeap())
		ImeUnitPanel(ownerUi, keyHandler, keys->count, keys->keys, layoutId, NULL);
}

ImeUnitPanel *ImeAddLayeredPanel(ImeUnitUi *ownerUi, ImePanelKeyHandler *keyHandler,
				 const ImeKeyTable *primaryKeys,
				 const ImeKeyTable *overlayKeys, uint32_t layoutId)
{
	ImeUnitPanel *subPanel = ImeAddSubPanel(ownerUi, keyHandler, primaryKeys, layoutId);
	return new (ImeGetHeap()) ImeUnitPanel(ownerUi, keyHandler, overlayKeys->count,
					       overlayKeys->keys, layoutId, subPanel);
}

void ImeUiInitialize()
{
}

void ImeUiFinalize()
{
}

/* the panel widget's child at the index where it is a key button */
static ImeButton *GetPanelButton(ImeUnitPanel *panel, int32_t index)
{
	if (panel->m_rootWidget->GetChild(index) != NULL &&
	    panel->m_rootWidget->GetChild(index)->IsInherit(ImeButton::TypeName()))
		return static_cast<ImeButton *>(panel->m_rootWidget->GetChild(index));
	return NULL;
}

SceUInt32 ImeFindButtonAtPoint(ImeUnitPanel *panel, float x, float y)
{
	int32_t childCount = static_cast<int32_t>(panel->m_rootWidget->m_children.size());
	for (int32_t i = 0; i < childCount; ++i) {
		ImeButton *btn = GetPanelButton(panel, i);
		if (btn != NULL) {
			float left = static_cast<float>(btn->m_desc.x - btn->m_desc.width / 2);
			float top = static_cast<float>(btn->m_desc.y - btn->m_desc.height / 2);
			float right = left + static_cast<float>(btn->m_desc.width);
			float bottom = top + static_cast<float>(btn->m_desc.height);

			if ((left - (-480.0f)) < 10.0f)
				left = -480.0f;
			if ((480.0f - right) < 10.0f)
				right = 480.0f;
			if ((top - (-272.0f)) < 10.0f)
				top = -272.0f;
			if ((272.0f - bottom) < 10.0f)
				bottom = 272.0f;

			if (x >= left && x <= right && y >= top && y <= bottom)
				return btn->m_desc.keyCode;
		}
	}

	if (panel->m_nextPanel != NULL)
		return ImeFindButtonAtPoint(panel->m_nextPanel, x, y);
	return 0;
}

ImeButton *ImeFindPanelButton(ImeUnitPanel *panel, int keyCode)
{
	if (panel->m_rootWidget == NULL)
		return NULL;

	int32_t childCount = static_cast<int32_t>(panel->m_rootWidget->m_children.size());
	for (int32_t i = 0; i < childCount; ++i) {
		ImeButton *btn = GetPanelButton(panel, i);
		if (btn != NULL && static_cast<int>(btn->m_desc.keyCode) == keyCode)
			return btn;
	}

	if (panel->m_nextPanel != NULL)
		return ImeFindPanelButton(panel->m_nextPanel, keyCode);
	return NULL;
}

bool ImeDispatchPanelKeyEvent(ImeUnitPanel *panel, const ImeUnitEvent *ev)
{
	ImeButton *btn = ImeFindPanelButton(panel, static_cast<int>(ev->type));
	if (btn != NULL) {
		btn->HandleKeyEvent(ev);
		return true;
	}
	if (panel->m_nextPanel != NULL)
		return ImeDispatchPanelKeyEvent(panel->m_nextPanel, ev);
	return false;
}
