/*
 * SceCompanionDialogPlugin: FurlStack implementation (0x8100BA40..0x8100C764).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <math/math.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/animlistener.h>
#include <widget/core/event.h>
#include <widget/core/show_held.h>
#include <widget/w_button.h>
#include <widget/w_scene.h>
#include "furl_stack.h"

using namespace paf;

static const SceInt32 kFurlEventButtonDecide = 0x10000008;
static const SceInt32 kFurlHoldTimerId = 0x0100A3F5;
static const IDParam kOverlayButtonId("furl_stack_overlay_button");

class FurlHoldTimerListener : public ui::EventListener {
public:
	FurlHoldTimerListener()
	{
		m_autodelete = true;
	}

	virtual ~FurlHoldTimerListener() {}

	virtual int32_t Do(int32_t type, ui::Handler *handler, ui::Event *event)
	{
		(void)type;
		(void)event;
		if (m_killed)
			return -1;
		ui::Widget *w = static_cast<ui::Widget *>(handler);
		if (ui::IsShowHeld(w))
			ScePafWidget_A96A0B4A(w, -1);
		return 0;
	}
};

static inline float GetSceneHalfWidthNeg(ui::Widget *widget)
{
	if (widget != NULL && widget->m_scene != NULL) {
		int32_t width = 0;
		int32_t height = 0;
		ScePafWidget_29BCC252(widget->m_scene, &width, &height);
		return (float)(-width / 2);
	}
	return 0.0f;
}

static inline void HoldWidget(ui::Widget *widget)
{
	widget->KillTimer(kFurlHoldTimerId);
	if (!ui::IsShowHeld(widget))
		ScePafWidget_A96A0B4A(widget, 1);
}

static inline void ReleaseWidgetAfter(ui::Widget *widget, float delayMs)
{
	widget->KillTimer(kFurlHoldTimerId);
	if (ui::IsShowHeld(widget)) {
		if (delayMs == 0.0f) {
			ScePafWidget_A96A0B4A(widget, -1);
		} else {
			widget->SetTimerListener(kFurlHoldTimerId, delayMs,
				new FurlHoldTimerListener());
		}
	}
}

/* 0x8100BA40 */
FurlStackEntry::FurlStackEntry(ui::Widget *w)
	: widget(w)
{
	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	initialPos = w->GetPos(1, NULL, zero);
	math::quaternion ident(0.0f, 0.0f, 0.0f, 1.0f);
	initialQuat = w->GetQuat(1, NULL, ident);

	ui::AnimQueue *alphaAnim = w->FindAnim(ui::Widget::ANIM_META_ALPHA);
	if (alphaAnim != NULL) {
		math::v4 *target = (alphaAnim->m_queue[0] != NULL)
			? alphaAnim->m_queue[0]->GetTargetV4() : NULL;
		initialAlpha = target->extract_x();
	} else {
		initialAlpha = w->m_meta_alpha;
	}

	savedAlignX = w->m_align_x;
	layerState = FURL_STATE_TOP;

	int32_t sceneW = 0;
	int32_t sceneH = 0;
	ScePafWidget_29BCC252(w->m_scene, &sceneW, &sceneH);

	math::v4 centerPos = w->GetPosCenter(1, NULL, zero);
	uint32_t alignY = w->m_align_y;
	uint32_t alignZ = w->m_align_z;
	math::v4 offset = w->GetAlignOffsetToCenter(1);
	offset.set_x((float)sceneW * 0.5f);
	w->SetAlignOffset(offset, NULL, ui::Widget::ANIM_ALIGN, 0, 0.0f, NULL, NULL);
	w->SetAlign(w->m_align_x, alignY, w->m_align_z, NULL);
	w->SetAlign(w->m_align_x, w->m_align_y, alignZ, NULL);
	w->SetPosCenter(centerPos);

	furlPos = w->GetPos(1, NULL, zero);
}

/* 0x8100BBFE */
void FurlStack::AnimateWidget(ui::Widget *widget, const math::v4 &pos,
	const math::quaternion &quat, float alpha, float durationMs)
{
	widget->KillAnim(ui::Widget::ANIM_MOVE);
	widget->KillAnim(ui::Widget::ANIM_QUAT);
	widget->KillAnim(ui::Widget::ANIM_META_ALPHA);

	Timer *posTimer = (durationMs == 0.0f) ? NULL
		: new Timer(durationMs, 23, false, -1, NULL);
	widget->SetPos(pos, posTimer, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	Timer *quatTimer = (durationMs == 0.0f) ? NULL
		: new Timer(durationMs, 23, false, -1, NULL);
	widget->SetQuat(quat, quatTimer, ui::Widget::ANIM_QUAT, 0, 0.0f, NULL, NULL);

	Timer *alphaTimer = (durationMs == 0.0f) ? NULL
		: new Timer(durationMs * 0.8f, 0, false, -1, NULL);
	widget->SetMetaAlpha(alpha, alphaTimer, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
}

/* 0x8100BDC2 */
void FurlStack::Push(ui::Widget *widget)
{
	widget->AddDeleteCB(OnWidgetDestroyed, this);

	FurlStackEntry entry(widget);
	m_entries.push_back(entry);

	if (m_entries.size() >= 2) {
		FurlStackEntry &top = m_entries[m_entries.size() - 1];
		float halfW = GetSceneHalfWidthNeg(top.widget);
		math::v4 enterPos(halfW + m_layers[0].offsetX, top.furlPos.extract_y(),
			m_layers[0].offsetZ, 0.0f);
		math::quaternion enterQuat = math::quaternion::FromEulerAnglesYXZ(
			math::v3(0.0f, m_layers[0].rotY, 0.0f));
		AnimateWidget(top.widget, enterPos, enterQuat, m_layers[0].alpha, 0.0f);
		AnimateWidget(top.widget, top.furlPos, top.initialQuat, top.initialAlpha,
			m_animDurationMs);

		if (m_useOverlay) {
			HoldWidget(top.widget);
			ReleaseWidgetAfter(top.widget, m_animDurationMs * 0.7f);
		}
	}

	Layout(false);
}

/* 0x8100BFE8 */
void FurlStack::RemoveEntry(vector<FurlStackEntry>::iterator it, bool destroying)
{
	ui::Widget *widget = it->widget;
	if (!destroying && widget->m_hold_count <= 0) {
		ui::Widget *overlay = widget->FindChild(kOverlayButtonId, 2);
		if (overlay != NULL)
			overlay->DestroyWidget();

		if (m_useOverlay) {
			widget->KillTimer(kFurlHoldTimerId);
			if (ui::IsShowHeld(widget))
				ScePafWidget_A96A0B4A(widget, -1);
		}

		widget->RemoveDeleteCB(OnWidgetDestroyed, this);
		widget->KillAnim(ui::Widget::ANIM_MOVE);
		widget->KillAnim(ui::Widget::ANIM_QUAT);
		widget->KillAnim(ui::Widget::ANIM_META_ALPHA);

		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		math::v4 centerPos = widget->GetPosCenter(0, NULL, zero);
		widget->SetAlign(it->savedAlignX, widget->m_align_y, widget->m_align_z, NULL);
		widget->SetPosCenter(centerPos);
	}

	vector<FurlStackEntry>::iterator next = it + 1;
	m_entries.erase(it, next);
}

ui::Widget *FurlStack::Pop()
{
	if (m_entries.empty())
		return NULL;

	vector<FurlStackEntry>::iterator last = m_entries.begin() + (m_entries.size() - 1);
	ui::Widget *widget = last->widget;
	RemoveEntry(last, false);
	Layout(false);
	return widget;
}

#ifdef FURL_STACK_REMOVE
/* app_settings' copy only: one widget's entry removed (name ours) */
void FurlStack::Remove(ui::Widget *widget)
{
	for (vector<FurlStackEntry>::iterator it = m_entries.begin(); it != m_entries.end(); ++it) {
		if (it->widget == widget) {
			RemoveEntry(it, false);
			Layout(false);
			break;
		}
	}
}
#endif

/* 0x8100C13A */
void FurlStack::Clear()
{
	while (!m_entries.empty()) {
		RemoveEntry(m_entries.begin() + (m_entries.size() - 1), false);
		Layout(false);
	}
}

SceSize FurlStack::GetCount() const
{
	return m_entries.size();
}

ui::Widget *FurlStack::GetWidget(SceUInt32 index) const
{
	if (index >= m_entries.size())
		return NULL;
	return m_entries.at(index).widget;
}

void FurlStack::SetLayerParam(SceUInt32 layerIdx, float offsetX, float rotY, float alpha)
{
	if (layerIdx <= 2) {
		FurlLayerParam &layer = m_layers[layerIdx];
		float offsetZ = layer.offsetZ;
		layer.offsetX = offsetX;
		layer.rotY = rotY;
		layer.alpha = alpha;
		layer.offsetZ = offsetZ;
	}
}

void FurlStack::SetAnimDuration(float durationMs)
{
	if (durationMs < 0.0f)
		durationMs = 500.0f;
	m_animDurationMs = durationMs;
}

void FurlStack::SetUseOverlay(bool useOverlay)
{
	m_useOverlay = useOverlay;
	Layout(false);
}

/* 0x8100C18E / 0x8100C200 */
FurlStack::~FurlStack()
{
	while (!m_entries.empty()) {
		RemoveEntry(m_entries.begin() + (m_entries.size() - 1), false);
		Layout(false);
	}
}

/* 0x8100C210 */
FurlStack::FurlStack(bool useOverlay)
	: m_entries(),
	  m_notifyCb(NULL),
	  m_notifyUserData(NULL),
	  m_animDurationMs(500.0f),
	  m_useOverlay(useOverlay)
{
	m_layers[0].offsetX = 960.0f;
	m_layers[0].offsetZ = 330.0f;
	m_layers[0].rotY = -1.57079637f;
	m_layers[0].alpha = 0.0f;
	m_layers[1].offsetX = -116.0f;
	m_layers[1].offsetZ = -150.0f;
	m_layers[1].rotY = 1.57079637f;
	m_layers[1].alpha = 0.15f;
	m_layers[2].offsetX = -116.0f;
	m_layers[2].offsetZ = -150.0f;
	m_layers[2].rotY = 1.85353959f;
	m_layers[2].alpha = 0.0f;
}

/* 0x8100C2B4 */
void FurlStack::OnWidgetDestroyed(ui::Widget *widget, void *userData)
{
	FurlStack *self = static_cast<FurlStack *>(userData);
	for (vector<FurlStackEntry>::iterator it = self->m_entries.begin();
	     it != self->m_entries.end(); ++it) {
		if (it->widget == widget) {
			self->RemoveEntry(it, true);
			break;
		}
	}
}

/* 0x8100C306 */
void FurlStack::OnOverlayButtonEvent(SceInt32 eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	static_cast<FurlStack *>(userData)->OnOverlayClicked();
}

/* 0x8100C312 */
void FurlStack::OnOverlayClicked()
{
	if (m_notifyCb != NULL)
		m_notifyCb(this, m_notifyUserData);
}

/* 0x8100C320 */
void FurlStack::Layout(bool immediate)
{
	SceSize count = m_entries.size();

	if (count >= 3) {
		vector<FurlStackEntry>::iterator endBg = m_entries.begin() + (count - 2);
		for (vector<FurlStackEntry>::iterator it = m_entries.begin(); it != endBg; ++it) {
			if (immediate || it->layerState != FURL_STATE_BACKGROUND) {
				float halfW = GetSceneHalfWidthNeg(it->widget);
				it->layerState = FURL_STATE_BACKGROUND;
				math::v4 pos(halfW + m_layers[2].offsetX, it->furlPos.extract_y(),
					m_layers[2].offsetZ, 0.0f);
				math::quaternion quat = math::quaternion::FromEulerAnglesYXZ(
					math::v3(0.0f, m_layers[2].rotY, 0.0f));
				AnimateWidget(it->widget, pos, quat, m_layers[2].alpha, m_animDurationMs);
				if (m_useOverlay)
					HoldWidget(it->widget);
			}
		}
	}

	if (count >= 2) {
		FurlStackEntry &second = m_entries[count - 2];
		if (immediate || second.layerState != FURL_STATE_SECOND) {
			float halfW = GetSceneHalfWidthNeg(second.widget);
			second.layerState = FURL_STATE_SECOND;
			math::v4 pos(halfW + m_layers[1].offsetX, second.furlPos.extract_y(),
				m_layers[1].offsetZ, 0.0f);
			math::quaternion quat = math::quaternion::FromEulerAnglesYXZ(
				math::v3(0.0f, m_layers[1].rotY, 0.0f));
			AnimateWidget(second.widget, pos, quat, m_layers[1].alpha, m_animDurationMs);
			if (m_useOverlay)
				HoldWidget(second.widget);
		}

		if (second.widget->FindChild(kOverlayButtonId, 2) == NULL) {
			ui::Button *overlay = new ui::Button(second.widget, NULL);
			overlay->m_name = kOverlayButtonId;
			overlay->SetSize(*second.widget->GetSize(0), NULL,
				ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
			overlay->SetAdjust(1, 1, 1);
			overlay->SetColor(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL,
				ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
			overlay->AddEventListener(kFurlEventButtonDecide,
				new ui::EventCBListener(OnOverlayButtonEvent, this), true);
		}
	}

	if (!m_entries.empty()) {
		FurlStackEntry &top = m_entries[count - 1];
		if (immediate || top.layerState != FURL_STATE_TOP) {
			top.layerState = FURL_STATE_TOP;
			AnimateWidget(top.widget, top.furlPos, top.initialQuat,
				top.initialAlpha, m_animDurationMs);
			if (m_useOverlay)
				ReleaseWidgetAfter(top.widget, m_animDurationMs * 0.7f);
		}

		ui::Widget *overlay = top.widget->FindChild(kOverlayButtonId, 2);
		if (overlay != NULL)
			overlay->DestroyWidget();
	}
}
