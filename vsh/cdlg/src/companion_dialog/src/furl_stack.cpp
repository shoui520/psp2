/*
 * SceCompanionDialogPlugin: FurlStack implementation.
 */
#include "furl_stack.h"
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/core/environment.h>
#include <widget/core/animlistener.h>
#include <timer/timer.h>
#include <timer/timerqueue.h>

extern "C" {
SceInt32 ScePafWidget_29BCC252(paf::ui::Environment *env, SceInt32 *outWidth, SceInt32 *outHeight, SceInt32 opt);
}

static const SceUInt32 kFurlAnimMove = 0x10000;
static const SceUInt32 kFurlAnimRot = 0x10007;
static const SceUInt32 kFurlAnimAlpha = 0x10003;
static const SceUInt32 kFurlAnimPivot = 0x10008;
static const SceInt32 kOverlayFadeTimerId = 0x0100A4F5;

static paf::IDParam s_overlayButtonId("furl_stack_overlay_button");

static bool IsWidgetShowHeld(paf::ui::Widget *widget)
{
	if (widget->m_show_hold != 0)
		return true;
	if (widget->m_parent != widget && widget->m_parent != 0)
		return IsWidgetShowHeld(widget->m_parent);
	return false;
}

class FurlFadeTimerListener : public paf::ui::EventListener {
public:
	FurlFadeTimerListener() {}
	virtual ~FurlFadeTimerListener() {}
	virtual int32_t Do(int32_t id, paf::ui::Handler *handler, paf::ui::Event *event)
	{
		(void)id;
		(void)event;
		if (m_killed)
			return -1;
		paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(handler);
		if (IsWidgetShowHeld(widget))
			ScePafWidget_A96A0B4A(widget, -1);
		return 0;
	}
};

FurlStackEntry::FurlStackEntry(paf::ui::Widget *targetWidget)
	: widget(targetWidget)
	, alignGuard(0)
	, initialPos(0.0f, 0.0f, 0.0f, 0.0f)
	, initialRot()
	, initialAlpha(1.0f)
	, savedAnchorX(0)
	, furlPos(0.0f, 0.0f, 0.0f, 0.0f)
	, layerState(FURL_STATE_TOP)
	, tailGuard(0)
{
	paf::math::v4 zeroVec(0.0f, 0.0f, 0.0f, 0.0f);
	initialPos = targetWidget->GetPos(1, 0, zeroVec);
	initialRot = targetWidget->GetQuat(1, 0, paf::math::quaternion::Identity());

	paf::ui::AnimQueue *alphaAnim = targetWidget->FindAnim(kFurlAnimAlpha);
	if (alphaAnim != 0) {
		paf::math::v4 *target = (alphaAnim->m_queue[0] != 0) ? alphaAnim->m_queue[0]->GetTargetV4() : 0;
		initialAlpha = (target != 0) ? target->extract_x() : 0.0f;
	} else {
		initialAlpha = targetWidget->m_meta_alpha;
	}

	SceUInt32 alignX = targetWidget->m_align_x;
	SceUInt32 alignY = targetWidget->m_align_y;
	SceUInt32 alignZ = targetWidget->m_align_z;
	savedAnchorX = alignX;
	layerState = FURL_STATE_TOP;

	SceInt32 envWidth = 0;
	SceInt32 envHeight = 0;
	ScePafWidget_29BCC252(targetWidget->m_env, &envWidth, &envHeight, 0);

	paf::math::v4 centerPos = targetWidget->GetPosCenter(1, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	paf::math::v4 alignOff = targetWidget->GetAlignOffsetToCenter(1);
	alignOff.set_x((float)envWidth * 0.5f);
	targetWidget->SetAlignOffset(alignOff, 0, kFurlAnimPivot, 0, 0.0f, 0, 0);
	targetWidget->SetAlign(targetWidget->m_align_x, alignY, targetWidget->m_align_z, 0);
	targetWidget->SetAlign(targetWidget->m_align_x, targetWidget->m_align_y, alignZ, 0);
	targetWidget->SetPosCenter(centerPos);
	furlPos = targetWidget->GetPos(1, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
}

FurlStack::FurlStack(bool useOverlay)
	: m_alignGuard(0)
	, m_enterOffsetX(960.0f)
	, m_enterOffsetY(330.0f)
	, m_enterRotY(-0.78539819f)
	, m_enterRotZ(0.0f)
	, m_secondOffsetX(-270.0f)
	, m_secondOffsetY(-330.0f)
	, m_secondRotY(1.57079637f)
	, m_secondAlpha(0.15f)
	, m_bgOffsetX(-270.0f)
	, m_bgOffsetY(-330.0f)
	, m_bgRotY(1.85004902f)
	, m_bgAlpha(0.0f)
	, m_notifyCb(0)
	, m_notifyUserData(0)
	, m_overlayFadeMs(500.0f)
	, m_useOverlay(useOverlay)
{
}

FurlStack::~FurlStack()
{
	Clear();
}

void FurlStack::OnOverlayClicked()
{
	if (m_notifyCb != 0)
		m_notifyCb(this, m_notifyUserData);
}

void FurlStack::SetNotifyCallback(FurlStackNotifyCallback cb, void *userData)
{
	m_notifyCb = cb;
	m_notifyUserData = userData;
}

void FurlStack::AnimateWidget(paf::ui::Widget *widget, const paf::math::v4 &pos,
	const paf::math::quaternion &rot, float alpha, float durationMs)
{
	widget->KillAnim(kFurlAnimMove);
	widget->KillAnim(kFurlAnimRot);
	widget->KillAnim(kFurlAnimAlpha);

	paf::Timer *posTimer = (durationMs == 0.0f) ? 0
		: new paf::Timer(durationMs, paf::Timer::FUNC_QUART_OUT);
	widget->SetPos(pos, posTimer, kFurlAnimMove, 0, 0.0f, 0, 0);

	paf::Timer *rotTimer = (durationMs == 0.0f) ? 0
		: new paf::Timer(durationMs, paf::Timer::FUNC_QUART_OUT);
	widget->SetQuat(rot, rotTimer, kFurlAnimRot, 0, 0.0f, 0, 0);

	paf::Timer *alphaTimer = (durationMs == 0.0f) ? 0
		: new paf::Timer(durationMs * 0.8f, paf::Timer::FUNC_LINEAR);
	widget->SetMetaAlpha(alpha, alphaTimer, kFurlAnimAlpha, 0, 0.0f, 0, 0);
}

void FurlStack::OnWidgetDestroyed(paf::ui::Widget *widget, void *userData)
{
	FurlStack *self = static_cast<FurlStack *>(userData);
	if (self == 0)
		return;
	for (paf::vector<FurlStackEntry>::iterator it = self->m_entries.begin();
		it != self->m_entries.end(); ++it) {
		if (it->widget == widget) {
			self->RemoveEntry(it, true);
			break;
		}
	}
}

void FurlStack::OnOverlayButtonEvent(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	FurlStack *self = static_cast<FurlStack *>(userData);
	if (self != 0)
		self->OnOverlayClicked();
}

void FurlStack::Push(paf::ui::Widget *widget)
{
	if (widget == 0)
		return;

	widget->AddDeleteCB(OnWidgetDestroyed, this);
	FurlStackEntry entry(widget);
	m_entries.push_back(entry);

	if (m_entries.size() >= 2) {
		FurlStackEntry &top = m_entries[m_entries.size() - 1];
		float halfWidth = 0.0f;
		if (top.widget != 0 && top.widget->m_env != 0) {
			SceInt32 envW = 0;
			SceInt32 envH = 0;
			ScePafWidget_29BCC252(top.widget->m_env, &envW, &envH, 0);
			halfWidth = (float)((envW > 0 ? (1 - envW) : -envW) >> 1);
		}
		paf::math::v4 enterPos(halfWidth + m_enterOffsetX, top.furlPos.extract_y(), m_enterOffsetY, 0.0f);
		paf::math::quaternion enterRot = paf::math::quaternion::FromEulerAnglesYXZ(
			paf::math::v3(0.0f, m_enterRotY, m_enterRotZ));
		AnimateWidget(top.widget, enterPos, enterRot, 1.0f, 0.0f);
		AnimateWidget(top.widget, top.furlPos, top.initialRot, top.initialAlpha, 300.0f);
		if (m_useOverlay) {
			top.widget->KillTimer(kOverlayFadeTimerId);
			if (!IsWidgetShowHeld(top.widget))
				ScePafWidget_A96A0B4A(top.widget, 1);
			top.widget->KillTimer(kOverlayFadeTimerId);
			if (IsWidgetShowHeld(top.widget)) {
				if (m_overlayFadeMs == 0.0f)
					ScePafWidget_A96A0B4A(top.widget, -1);
				else
					top.widget->SetTimerListener(kOverlayFadeTimerId, m_overlayFadeMs,
						new FurlFadeTimerListener());
			}
		}
	}
	Layout(false);
}

void FurlStack::RemoveEntry(paf::vector<FurlStackEntry>::iterator it, bool destroying)
{
	if (it == m_entries.end())
		return;
	if (!destroying && it->widget != 0) {
		paf::ui::Widget *overlay = it->widget->FindChild(s_overlayButtonId, 2);
		if (overlay != 0)
			overlay->DestroyWidget();
		if (m_useOverlay) {
			it->widget->KillTimer(kOverlayFadeTimerId);
			if (IsWidgetShowHeld(it->widget))
				ScePafWidget_A96A0B4A(it->widget, -1);
		}
		it->widget->RemoveDeleteCB(OnWidgetDestroyed, this);
		it->widget->KillAnim(kFurlAnimMove);
		it->widget->KillAnim(kFurlAnimRot);
		it->widget->KillAnim(kFurlAnimAlpha);
		paf::math::v4 centerPos = it->widget->GetPosCenter(0, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		it->widget->SetAlign(it->savedAnchorX, it->widget->m_align_y, it->widget->m_align_z, 0);
		it->widget->SetPosCenter(centerPos);
	}
	m_entries.erase(it);
}

void FurlStack::Pop()
{
	if (m_entries.size() == 0)
		return;
	paf::vector<FurlStackEntry>::iterator last = m_entries.end();
	--last;
	RemoveEntry(last, false);
	Layout(false);
}

void FurlStack::Clear()
{
	while (m_entries.size() > 0) {
		paf::vector<FurlStackEntry>::iterator last = m_entries.end();
		--last;
		RemoveEntry(last, false);
		Layout(false);
	}
}

void FurlStack::Layout(bool immediate)
{
	SceSize count = m_entries.size();
	float dur = immediate ? 0.0f : 300.0f;

	if (count >= 3) {
		for (SceSize idx = 0; idx + 2 < count; ++idx) {
			FurlStackEntry &entry = m_entries[idx];
			if (immediate || entry.layerState != FURL_STATE_BACKGROUND) {
				entry.layerState = FURL_STATE_BACKGROUND;
				paf::math::v4 pos(m_bgOffsetX, entry.furlPos.extract_y(), m_bgOffsetY, 0.0f);
				paf::math::quaternion rot = paf::math::quaternion::FromEulerAnglesYXZ(
					paf::math::v3(0.0f, m_bgRotY, 0.0f));
				AnimateWidget(entry.widget, pos, rot, m_bgAlpha, dur);
			}
		}
	}

	if (count >= 2) {
		FurlStackEntry &second = m_entries[count - 2];
		if (immediate || second.layerState != FURL_STATE_SECOND) {
			second.layerState = FURL_STATE_SECOND;
			paf::math::v4 pos(m_secondOffsetX, second.furlPos.extract_y(), m_secondOffsetY, 0.0f);
			paf::math::quaternion rot = paf::math::quaternion::FromEulerAnglesYXZ(
				paf::math::v3(0.0f, m_secondRotY, 0.0f));
			AnimateWidget(second.widget, pos, rot, m_secondAlpha, dur);
		}
	}

	if (count >= 1) {
		FurlStackEntry &top = m_entries[count - 1];
		if (immediate || top.layerState != FURL_STATE_TOP) {
			top.layerState = FURL_STATE_TOP;
			AnimateWidget(top.widget, top.furlPos, top.initialRot, top.initialAlpha, dur);
		}
	}
}
