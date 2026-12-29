/*
 * SceSaveDataDialogPlugin: FurlStack implementation (0x810129E4..0x81013724).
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

#ifdef FURL_STACK_OUTLINE_NOTIFY
void FurlStack::SetNotifyCallback(FurlStackNotifyCallback cb, void *userData)
{
	m_notifyCb = cb;
	m_notifyUserData = userData;
}
#endif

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

/* 0x810129E4 */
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

/* 0x81012BA2 */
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
		: new Timer(durationMs, 0, false, -1, NULL);
	widget->SetMetaAlpha(alpha, alphaTimer, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
}

/* 0x81012D66 */
void FurlStack::Push(ui::Widget *widget)
{
	widget->AddDeleteCB(OnWidgetDestroyed, this);

	FurlStackEntry entry(widget);
	m_entries.push_back(entry);

	if (m_entries.size() >= 2) {
		FurlStackEntry &top = m_entries[m_entries.size() - 1];
		float halfW = GetSceneHalfWidthNeg(top.widget);
		math::v4 enterPos(halfW + m_enterOffsetX, top.furlPos.extract_y(),
			m_enterOffsetZ, 0.0f);
		math::quaternion enterQuat = math::quaternion::FromEulerAnglesYXZ(
			math::v3(0.0f, m_enterRotY, 0.0f));
		AnimateWidget(top.widget, enterPos, enterQuat, m_enterAlpha, 0.0f);
		AnimateWidget(top.widget, top.furlPos, top.initialQuat, top.initialAlpha,
			m_animDurationMs);

		if (m_useOverlay) {
			HoldWidget(top.widget);
			ReleaseWidgetAfter(top.widget, m_animDurationMs);
		}
	}

	Layout(false);
}

/* 0x81012F8C */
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

/* 0x810130DC */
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

/* 0x81013134 */
SceSize FurlStack::GetCount() const
{
	return m_entries.size();
}

/* 0x8101313A */
void FurlStack::SetUseOverlay(bool useOverlay)
{
	m_useOverlay = useOverlay;
	Layout(false);
}

/* 0x8101314E / 0x810131C0 */
FurlStack::~FurlStack()
{
	while (!m_entries.empty()) {
		RemoveEntry(m_entries.begin() + (m_entries.size() - 1), false);
		Layout(false);
	}
}

/* 0x810131D0 */
FurlStack::FurlStack(bool useOverlay)
	: m_entries(),
	  m_enterOffsetX(960.0f),
	  m_enterOffsetZ(330.0f),
	  m_enterRotY(-1.57079637f),
	  m_enterAlpha(0.0f),
	  m_secondOffsetX(-116.0f),
	  m_secondOffsetZ(-150.0f),
	  m_secondRotY(1.57079637f),
	  m_secondAlpha(0.15f),
	  m_bgOffsetX(-116.0f),
	  m_bgOffsetZ(-150.0f),
	  m_bgRotY(1.85353959f),
	  m_bgAlpha(0.0f),
	  m_notifyCb(NULL),
	  m_notifyUserData(NULL),
	  m_animDurationMs(500.0f),
	  m_useOverlay(useOverlay)
{
}

/* 0x81013274 */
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

/* 0x810132C6 */
void FurlStack::OnOverlayButtonEvent(SceInt32 eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	static_cast<FurlStack *>(userData)->OnOverlayClicked();
}

/* 0x810132D2 */
void FurlStack::OnOverlayClicked()
{
	if (m_notifyCb != NULL)
		m_notifyCb(this, m_notifyUserData);
}

/* 0x810132E0 */
void FurlStack::Layout(bool immediate)
{
	SceSize count = m_entries.size();

	if (count >= 3) {
		vector<FurlStackEntry>::iterator endBg = m_entries.begin() + (count - 2);
		for (vector<FurlStackEntry>::iterator it = m_entries.begin(); it != endBg; ++it) {
			if (immediate || it->layerState != FURL_STATE_BACKGROUND) {
				float halfW = GetSceneHalfWidthNeg(it->widget);
				it->layerState = FURL_STATE_BACKGROUND;
				math::v4 pos(halfW + m_bgOffsetX, it->furlPos.extract_y(),
					m_bgOffsetZ, 0.0f);
				math::quaternion quat = math::quaternion::FromEulerAnglesYXZ(
					math::v3(0.0f, m_bgRotY, 0.0f));
				AnimateWidget(it->widget, pos, quat, m_bgAlpha, m_animDurationMs);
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
			math::v4 pos(halfW + m_secondOffsetX, second.furlPos.extract_y(),
				m_secondOffsetZ, 0.0f);
			math::quaternion quat = math::quaternion::FromEulerAnglesYXZ(
				math::v3(0.0f, m_secondRotY, 0.0f));
			AnimateWidget(second.widget, pos, quat, m_secondAlpha, m_animDurationMs);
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
				ReleaseWidgetAfter(top.widget, m_animDurationMs);
		}

		ui::Widget *overlay = top.widget->FindChild(kOverlayButtonId, 2);
		if (overlay != NULL)
			overlay->DestroyWidget();
	}
}
