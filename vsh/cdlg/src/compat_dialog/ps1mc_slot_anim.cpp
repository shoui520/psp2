/*
 * SceCompatDialogPlugin: PS1 memory card block grid & card-roll animations
 * (0x8103467C..0x8103B7F8).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string>
#include <std/string.h>
#include <common/char_encoding.h>
#include <std/memory>
#include <graphics/surface/surface.h>
#include <math/math.h>
#include <timer/timer.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <widget/core/animlistener.h>
#include <widget/core/handler.h>
#include <widget/core/show_held.h>
#include <widget/core/widget.h>
#include <widget/w_button_base.h>
#include <widget/w_text.h>
#include "compat_dialog_plugin.h"
#include "ps1mc_menu.h"
#include "ps1mc_slot_anim.h"

using namespace paf;

static const SceInt32 kSlotAnimTimerIcon = 0x02001814;		/* 33560596 */
static const SceInt32 kSlotAnimTimerMove = 0x02001815;		/* 33560597 */
static const SceInt32 kAnimIdSelectPulse = 0x0001000D;		/* 65549 */
static const SceInt32 kAnimIdSelectPulseQueue = 0x1001000D;	/* 268501005 */
static const SceInt32 kAnimIdBlockDelete = 0x0001000E;		/* 65550 */
static const SceUInt32 kSoundParamButton = 0x20413274u;		/* 541143668 */
static const SceInt32 kEventDecide = 0x10000008;		/* 268435464 */
static const SceInt32 kEventRepeat = 0x10000005;		/* 268435461 */
static const SceInt32 kEventFocusIn = 0x00040001;		/* 262145 */
static const SceInt32 kEventTextLayout = 0x00100004;		/* 1048580 */

static const float kFrameIntervalMs = 16.715109f;		/* 0x4185B88B */
static const float kIconAnimIntervalMs = 175.948532f;		/* 0x432FF2D3 */

static SceInt16 s_iconFrame2 = 0;				/* word_8105F110 */
static SceInt16 s_iconFrame3 = 0;				/* word_8105F112 */
static Ps1McBlockView *s_slotBlockViews[2][kPs1McMaxBlocks];	/* unk_8105F114 */
static Ps1McBlockView *s_moveBlockViews[kPs1McMaxBlocks];	/* unk_8105F18C */

static Ps1McSlotAnim::MoveFinishCallback s_moveFinishCb = NULL;		/* off_8105DE64 */
static Ps1McSlotAnim::BlockTouchCallback s_blockTouchCb = NULL;		/* off_8105DE68 */
static Ps1McSlotAnim::BlockFocusCallback s_blockFocusCb = NULL;		/* off_8105DE6C */
static Ps1McSlotAnim::ArrowTouchCallback s_arrowTouchCb = NULL;		/* off_8105DE70 */
static Ps1McSlotAnim::ArrowFocusCallback s_arrowFocusCb = NULL;		/* off_8105DE74 */
static Ps1McSlotAnim::RollSwapCallback s_rollSwapCb = NULL;		/* off_8105DE78 */
static Ps1McSlotAnim::CardSwapCallback s_cardSwapCb = NULL;		/* off_8105DE7C */

/* 0x8103B7A8 (__sti) */
static const string s_slotAnimEmptyStr("");

static void OnBlockTouchEvent(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnBlockFocusEvent(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnArrowTouchEvent(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnArrowFocusEvent(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnTrayRevealAnimDone(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt);
static void OnTrayFinishAnimDone(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt);
static void OnRollStartLayoutReady(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnCardSwapStartLayoutReady(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);

static void RevealHiddenBlocks(void);
static void OnIconAnimTick(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnMoveAnimTick(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);

/* 0x81034CF6 */
static __attribute__((noinline)) string BuildSlotBlockWidgetName(SceInt32 slotIdx, SceInt16 blockIdx)
{
	char blockBuf[10];
	char slotBuf[10];
	sce_paf_snprintf(blockBuf, sizeof(blockBuf), "%02d", blockIdx);
	sce_paf_snprintf(slotBuf, sizeof(slotBuf), "%02d", slotIdx);
	string name("ps1mc_slot_");
	name += slotBuf;
	name += "_block_";
	name += blockBuf;
	return name;
}

/* 0x81034FE4 */
static __attribute__((noinline)) string BuildMoveBlockWidgetName(SceInt16 blockIdx)
{
	char blockBuf[10];
	sce_paf_snprintf(blockBuf, sizeof(blockBuf), "%02d", blockIdx);
	string name("ps1mc_slot_moveanim_block_");
	name += blockBuf;
	return name;
}

/* 0x81035E16 */
static __attribute__((noinline)) string BuildCardIconTexName(SceInt32 cardType)
{
	char buf[10];
	sce_paf_snprintf(buf, sizeof(buf), "%02d", cardType);
	string suffix(buf);
	if (cardType == 3)
		suffix = "pocket";
	string name("tex_cardicon_");
	name += suffix.c_str();
	return name;
}

/* =========================================================================
 * Ps1McBlockView
 * ========================================================================= */

Ps1McBlockView::Ps1McBlockView(ui::Widget *widget)
	: m_widget(widget)
{
	if (m_widget != NULL) {
		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		m_basePos = m_widget->GetPos(0, NULL, zero);
	}
	Reset();
}

/* 0x810347C8 */
__attribute__((noinline)) Ps1McBlockView::~Ps1McBlockView()
{
	for (SceInt32 i = 0; i < kPs1McIconFrames; ++i)
		m_icons[i].clear();
	m_widget = NULL;
}

/* 0x8103467C */
void Ps1McBlockView::Reset(void)
{
	m_moving = 0;
	m_animType = 0;
	m_offset = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	if (m_widget != NULL) {
		intrusive_ptr<graph::Surface> tex =
			g_compatPlugin->GetTexture(IDParam("tex_icon_non"));
		m_icons[0] = tex;
		m_icons[1] = tex;
		m_icons[2] = tex;
		m_widget->SetTexture(m_icons[0]);
		m_widget->SetPos(m_basePos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}
}

/* 0x81034808 */
__attribute__((noinline)) void Ps1McBlockView::UpdateIconFrame(void)
{
	if (m_widget == NULL)
		return;

	if (m_animType == 0)
		return;
	if (m_animType == 1)
		m_widget->SetTexture(m_icons[s_iconFrame2]);
	else
		m_widget->SetTexture(m_icons[s_iconFrame3]);
}

/* 0x81034A98 */
void Ps1McBlockView::StepMove(void)
{
	float ox = m_offset.extract_x();
	float oy = m_offset.extract_y();

	if (ox > 0.0f) {
		ox -= 4.0f;
		if (ox < 0.0f)
			ox = 0.0f;
		m_offset.set_x(ox);
	} else if (ox < 0.0f) {
		ox += 4.0f;
		if (ox > 0.0f)
			ox = 0.0f;
		m_offset.set_x(ox);
	} else if (oy > 0.0f) {
		oy -= 4.0f;
		if (oy < 0.0f)
			oy = 0.0f;
		m_offset.set_y(oy);
	} else if (oy < 0.0f) {
		oy += 4.0f;
		if (oy > 0.0f)
			oy = 0.0f;
		m_offset.set_y(oy);
	}

	math::v4 pos = m_basePos + m_offset;
	if (m_widget != NULL)
		m_widget->SetPos(pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	if (m_offset.extract_x() == 0.0f && m_offset.extract_y() == 0.0f &&
	    m_offset.extract_z() == 0.0f && m_offset.extract_w() == 0.0f) {
		m_moving = 0;
	}
}

/* 0x81035524 */
void Ps1McBlockView::SetIcons(intrusive_ptr<graph::Surface> *icons, SceInt32 animType)
{
	Reset();
	m_animType = animType;
	for (SceInt32 i = 0; i < kPs1McIconFrames; ++i) {
		m_icons[i] = icons[i];
		m_icons[i]->SetMinFilter(static_cast<graph::TextureFilter>(0));
		m_icons[i]->SetMagFilter(static_cast<graph::TextureFilter>(0));
	}
	if (m_widget != NULL)
		m_widget->SetTexture(m_icons[0]);
	UpdateIconFrame();
}

/* 0x8103558C */
void Ps1McBlockView::CopyFrom(const Ps1McBlockView &other)
{
	for (SceInt32 i = 0; i < kPs1McIconFrames; ++i)
		m_icons[i] = other.m_icons[i];
	m_widget->SetTexture(m_icons[0]);
	m_moving = other.m_moving;
	m_hiddenPending = other.m_hiddenPending;
	m_animType = other.m_animType;
}

/* 0x810355EC */
void Ps1McBlockView::StartSlideFrom(const math::v4 &fromWorldPos)
{
	if (m_widget != NULL) {
		math::v4 curWorld = m_widget->GetWorldMatrix().w();
		m_offset = fromWorldPos - curWorld;
	}
	if (m_widget != NULL) {
		(void)m_widget->GetWorldMatrix();
		math::v4 pos = m_basePos + m_offset;
		m_widget->SetPos(pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		m_widget->SetParent(m_widget->m_parent, NULL, 6);
	}
	m_moving = 1;
}

/* =========================================================================
 * Ps1McBlockEntry
 * ========================================================================= */

/* 0x810358A4 */
Ps1McBlockEntry::Ps1McBlockEntry(const string &name, const string &title,
	SceInt16 blockCount,
	intrusive_ptr<graph::Surface> icon0,
	intrusive_ptr<graph::Surface> icon1,
	intrusive_ptr<graph::Surface> icon2,
	SceInt32 animType, SceUInt8 isPocketStation)
	: m_name(name), m_title(title), m_blockCount(blockCount),
	  m_animType(animType), m_isPocketStation(isPocketStation)
{
	m_icons[0] = icon0;
	m_icons[1] = icon1;
	m_icons[2] = icon2;
}

/* 0x8103595A */
string Ps1McBlockEntry::GetName(void) const
{
	return m_name;
}

/* 0x81035970 */
string Ps1McBlockEntry::GetTitle(void) const
{
	return m_title;
}

/* 0x81035988 */
SceInt16 Ps1McBlockEntry::GetBlockCount(void) const
{
	return m_blockCount;
}

/* 0x8103598E */
intrusive_ptr<graph::Surface> *Ps1McBlockEntry::GetIcons(void)
{
	return m_icons;
}

/* 0x81035992 */
SceInt32 Ps1McBlockEntry::GetAnimType(void) const
{
	return m_animType;
}

/* =========================================================================
 * Static timer / animation helpers
 * ========================================================================= */

/* 0x8103485C */
static void OnIconAnimTick(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	++s_iconFrame3;
	if (s_iconFrame3 >= 3)
		s_iconFrame3 = 0;
	++s_iconFrame2;
	if (s_iconFrame2 >= 2)
		s_iconFrame2 = 0;

	for (SceInt32 s = 0; s < 2; ++s) {
		for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
			if (s_slotBlockViews[s][i] != NULL)
				s_slotBlockViews[s][i]->UpdateIconFrame();
		}
	}
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (s_moveBlockViews[i] != NULL)
			s_moveBlockViews[i]->UpdateIconFrame();
	}
}

/* 0x810348E0 */
static __attribute__((noinline)) void RevealHiddenBlocks(void)
{
	for (SceInt32 s = 0; s < 2; ++s) {
		for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
			Ps1McBlockView *view = s_slotBlockViews[s][i];
			if (view != NULL && view->m_hiddenPending != 0) {
				view->m_hiddenPending = 0;
				view->m_widget->Show(0xff, NULL, NULL, 0.0f);
			}
		}
	}
}

/* 0x81034C88 */
static void OnMoveAnimTick(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	SceBool anyMoving = SCE_FALSE;
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (s_moveBlockViews[i] != NULL && s_moveBlockViews[i]->m_moving != 0) {
			s_moveBlockViews[i]->StepMove();
			anyMoving = SCE_TRUE;
		}
	}

	if (!anyMoving) {
		g_ps1McRootWidget->KillTimer(kSlotAnimTimerMove);
		Ps1McSlotAnim::SetMoveContainerVisible(SCE_FALSE);
		for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
			if (s_moveBlockViews[i] != NULL)
				s_moveBlockViews[i]->Reset();
		}
		RevealHiddenBlocks();
		if (s_moveFinishCb != NULL)
			s_moveFinishCb();
	}
}

/* 0x81038148 */
static void OnSelectPulseFadeOut(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)listener;
	(void)usrdata;
	(void)opt;
	ui::Widget *w = static_cast<ui::Widget *>(widget);
	if (w != NULL) {
		float alpha = (1.0f - timer->m_mapped_x) * 0.5f;
		w->SetMetaAlpha(alpha, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}
}

/* 0x81038182 */
static void OnSelectPulseFadeIn(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)listener;
	(void)usrdata;
	(void)opt;
	ui::Widget *w = static_cast<ui::Widget *>(widget);
	if (w != NULL) {
		float alpha = timer->m_mapped_x * 0.5f;
		w->SetMetaAlpha(alpha, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}
}

/* 0x8103A808 */
static void OnBlockDeleteAnimStep(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)listener;
	(void)usrdata;
	(void)opt;
	ui::Widget *w = static_cast<ui::Widget *>(widget);
	float progress = timer->m_mapped_x;
	float inv = 1.0f - progress;
	w->SetMetaAlpha(inv, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	math::v4 sc(inv, inv, 1.0f, 1.0f);
	w->SetScale(sc, NULL, ui::Widget::ANIM_SCALE, 0, 0.0f, NULL, NULL);
	if (progress == 1.0f) {
		w->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		w->Hide(0xff, NULL, NULL, 0.0f);
		math::v4 one(1.0f, 1.0f, 1.0f, 1.0f);
		w->SetScale(one, NULL, ui::Widget::ANIM_SCALE, 0, 0.0f, NULL, NULL);
	}
}

/* 0x8103853A */
static void OnArrowTouchEvent(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	SceInt32 code = reinterpret_cast<SceInt32>(userdata);
	if (s_arrowTouchCb != NULL)
		s_arrowTouchCb(code / 256, code % 256);
}

/* 0x81038560 */
static void OnArrowFocusEvent(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	SceInt32 code = reinterpret_cast<SceInt32>(userdata);
	if (s_arrowFocusCb != NULL)
		s_arrowFocusCb(code / 256, code % 256);
}

/* 0x8103988E */
static void OnBlockTouchEvent(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	SceBool cursorOn = SCE_FALSE;
	if (self != NULL) {
		ui::Widget *w = static_cast<ui::Widget *>(self);
		cursorOn = w->m_cursor_on ? SCE_TRUE : SCE_FALSE;
	}
	SceInt32 code = reinterpret_cast<SceInt32>(userdata);
	if (s_blockTouchCb != NULL)
		s_blockTouchCb(code / 256, code % 256, cursorOn);
}

/* 0x810398CC */
static void OnBlockFocusEvent(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	SceInt32 code = reinterpret_cast<SceInt32>(userdata);
	if (s_blockFocusCb != NULL)
		s_blockFocusCb(code / 256, code % 256);
}

/* 0x81038610 */
static void OnTrayRevealAnimDone(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)timer;
	(void)listener;
	(void)widget;
	(void)opt;
	SceInt32 slotIdx = reinterpret_cast<SceInt32>(usrdata);
	Ps1McSlotAnim *slot = Ps1McMenu::Instance()->GetSlot(slotIdx);
	slot->m_animState = 3;
	slot->SetBlocksVisible(SCE_TRUE);
	Ps1McSlotAnim::SetMoveContainerVisible(SCE_FALSE);
	slot->m_titleLoc->Show(0xff, NULL, NULL, 0.0f);
	slot->m_titleAnimLoc->Hide(0xff, NULL, NULL, 0.0f);
	slot->m_titleAnimName->StopAutoScroll();
}

/* 0x810386C0 */
static void OnTrayFinishAnimDone(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)timer;
	(void)listener;
	(void)widget;
	(void)opt;
	SceInt32 slotIdx = reinterpret_cast<SceInt32>(usrdata);
	Ps1McSlotAnim *slot = Ps1McMenu::Instance()->GetSlot(slotIdx);
	slot->m_animState = 0;
	slot->SetTouchEnabled(SCE_TRUE);
	Ps1McSlotAnim::AttachMoveContainer(0);
}

/* 0x8103ABEE */
static void OnRollStartLayoutReady(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	SceInt32 slotIdx = reinterpret_cast<SceInt32>(userdata);
	Ps1McSlotAnim *slot = Ps1McMenu::Instance()->GetSlot(slotIdx);
	float dirSign = (slot->m_rollDir == 1) ? -1.0f : 1.0f;

	intrusive_ptr<graph::Surface> iconTex = slot->LoadCardIconTexture(slot->m_cardType);
	slot->m_titleIcon->SetTexture(iconTex);

	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	slot->m_savedTrayPos = slot->m_trayLoc->GetPos(0, NULL, zero);
	slot->m_animState = 2;

	math::v4 phaseOnePos = slot->m_savedTrayPos + math::v4(dirSign * 0.0f, 0.0f, 0.0f, 0.0f);
	slot->m_trayLoc->SetPos(phaseOnePos, new Timer(150.0f, 1), ui::Widget::ANIM_MOVE, 2, 0.0f,
		OnTrayRevealAnimDone, userdata);
	slot->m_trayLoc->SetMetaAlpha(0.0f, new Timer(150.0f, 1), ui::Widget::ANIM_META_ALPHA,
		0, 0.0f, NULL, NULL);

	math::v4 phaseTwoPos = slot->m_savedTrayPos + math::v4(dirSign * 30.0f, 0.0f, 0.0f, 0.0f);
	slot->m_trayLoc->SetPos(phaseTwoPos, new Timer(13.3f, 0), ui::Widget::ANIM_MOVE, 0, 0.0f,
		NULL, NULL);
	slot->m_trayLoc->SetMetaAlpha(0.0f, new Timer(13.3f, 0), ui::Widget::ANIM_META_ALPHA,
		0, 0.0f, NULL, NULL);

	slot->m_trayLoc->SetPos(slot->m_savedTrayPos, new Timer(200.0f, 1), ui::Widget::ANIM_MOVE,
		0, 0.0f, OnTrayFinishAnimDone, userdata);
	slot->m_trayLoc->SetMetaAlpha(1.0f, new Timer(200.0f, 1), ui::Widget::ANIM_META_ALPHA,
		0, 0.0f, NULL, NULL);
}

/* 0x8103A95E */
static __attribute__((noinline)) void DispatchRollSwapAndWaitLayout(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	SceInt32 slotIdx = reinterpret_cast<SceInt32>(userdata);
	Ps1McSlotAnim *slot = Ps1McMenu::Instance()->GetSlot(slotIdx);

	slot->m_titleAnimLoc->Show(0xff, NULL, NULL, 0.0f);
	slot->m_titleLoc->Hide(0xff, NULL, NULL, 0.0f);
	slot->m_titleName->Invalidate();
	if (s_rollSwapCb != NULL)
		s_rollSwapCb(slotIdx, slot->m_rollParam);

	slot->m_titleName->AddEventListener(kEventTextLayout,
		new ui::EventCBListener(OnRollStartLayoutReady, userdata), 1);
}

/* 0x8103B2E0 */
static void OnCardSwapStartLayoutReady(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	SceInt32 slotIdx = reinterpret_cast<SceInt32>(userdata);
	Ps1McSlotAnim *slot = Ps1McMenu::Instance()->GetSlot(slotIdx);

	intrusive_ptr<graph::Surface> iconTex = slot->LoadCardIconTexture(slot->m_cardType);
	slot->m_titleIcon->SetTexture(iconTex);

	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	slot->m_savedTrayPos = slot->m_trayLoc->GetPos(0, NULL, zero);
	slot->m_animState = 2;

	math::v4 phaseOnePos = slot->m_savedTrayPos + zero;
	slot->m_trayLoc->SetPos(phaseOnePos, new Timer(150.0f, 2), ui::Widget::ANIM_MOVE, 2, 0.0f,
		OnTrayRevealAnimDone, userdata);
	slot->m_trayLoc->SetMetaAlpha(0.0f, new Timer(150.0f, 2), ui::Widget::ANIM_META_ALPHA,
		0, 0.0f, NULL, NULL);
	math::v4 shrinkScale(0.9f, 0.9f, 0.0f, 0.0f);
	slot->m_trayLoc->SetScale(shrinkScale, new Timer(150.0f, 1), ui::Widget::ANIM_SCALE,
		0, 0.0f, NULL, NULL);

	math::v4 phaseTwoPos = slot->m_savedTrayPos + math::v4(0.0f, -30.0f, 0.0f, 0.0f);
	slot->m_trayLoc->SetPos(phaseTwoPos, new Timer(13.3f, 0), ui::Widget::ANIM_MOVE, 0, 0.0f,
		NULL, NULL);
	slot->m_trayLoc->SetMetaAlpha(0.0f, new Timer(13.3f, 0), ui::Widget::ANIM_META_ALPHA,
		0, 0.0f, NULL, NULL);
	math::v4 normalScale(1.0f, 1.0f, 0.0f, 0.0f);
	slot->m_trayLoc->SetScale(normalScale, new Timer(13.3f, 0), ui::Widget::ANIM_SCALE,
		0, 0.0f, NULL, NULL);

	slot->m_trayLoc->SetPos(slot->m_savedTrayPos, new Timer(200.0f, 1), ui::Widget::ANIM_MOVE,
		0, 0.0f, OnTrayFinishAnimDone, userdata);
	slot->m_trayLoc->SetMetaAlpha(1.0f, new Timer(200.0f, 1), ui::Widget::ANIM_META_ALPHA,
		0, 0.0f, NULL, NULL);
}

/* 0x8103AFE8 */
static __attribute__((noinline)) void DispatchCardSwapAndWaitLayout(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	SceInt32 slotIdx = reinterpret_cast<SceInt32>(userdata);
	Ps1McSlotAnim *slot = Ps1McMenu::Instance()->GetSlot(slotIdx);

	slot->m_titleAnimLoc->Show(0xff, NULL, NULL, 0.0f);
	slot->m_titleLoc->Hide(0xff, NULL, NULL, 0.0f);
	wstring empty;
	slot->m_titleName->SetString(empty, 0);
	if (s_cardSwapCb != NULL)
		s_cardSwapCb(slotIdx, slot->m_cardSwapParam);

	slot->m_titleName->AddEventListener(kEventTextLayout,
		new ui::EventCBListener(OnCardSwapStartLayoutReady, userdata), 1);
}

/* =========================================================================
 * Ps1McSlotAnim static methods
 * ========================================================================= */

/* 0x81035128 */
void Ps1McSlotAnim::SetMoveFinishCallback(MoveFinishCallback cb)
{
	s_moveFinishCb = cb;
}

/* 0x81035134 */
void Ps1McSlotAnim::ResetBlockViewArrays(void)
{
	for (SceInt32 s = 0; s < 2; ++s) {
		for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i)
			s_slotBlockViews[s][i] = NULL;
	}
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i)
		s_moveBlockViews[i] = NULL;
}

/* 0x81035416 */
ui::Widget *Ps1McBlockView::GetWidget(void) const
{
	return m_widget;
}

/* 0x8103AFCC */
void Ps1McSlotAnim::InitStaticState(void)
{
}

/* 0x8103518A */
void Ps1McSlotAnim::InitBlockViews(void)
{
	if (g_ps1McRootWidget != NULL) {
		for (SceInt32 s = 0; s < 2; ++s) {
			for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
				if (s_slotBlockViews[s][i] != NULL)
					delete s_slotBlockViews[s][i];
				string name = BuildSlotBlockWidgetName(s, static_cast<SceInt16>(i));
				ui::Widget *w = g_ps1McRootWidget->FindChild(IDParam(name), 0);
				s_slotBlockViews[s][i] = new Ps1McBlockView(w);
			}
		}
		for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
			if (s_moveBlockViews[i] != NULL)
				delete s_moveBlockViews[i];
			string name = BuildMoveBlockWidgetName(static_cast<SceInt16>(i));
			ui::Widget *w = g_ps1McRootWidget->FindChild(IDParam(name), 0);
			s_moveBlockViews[i] = new Ps1McBlockView(w);
		}
	}
	SetMoveContainerVisible(SCE_FALSE);
}

/* 0x810353A2 */
void Ps1McSlotAnim::TermBlockViews(void)
{
	for (SceInt32 s = 0; s < 2; ++s) {
		for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
			if (s_slotBlockViews[s][i] != NULL) {
				delete s_slotBlockViews[s][i];
				s_slotBlockViews[s][i] = NULL;
			}
		}
	}
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (s_moveBlockViews[i] != NULL) {
			delete s_moveBlockViews[i];
			s_moveBlockViews[i] = NULL;
		}
	}
}

/* 0x81035408 */
Ps1McBlockView *Ps1McSlotAnim::GetMoveBlockView(SceInt32 idx)
{
	return s_moveBlockViews[idx];
}

/* 0x8103541A */
void Ps1McSlotAnim::StartIconAnimTimer(void)
{
	if (g_ps1McRootWidget != NULL) {
		g_ps1McRootWidget->KillTimer(kSlotAnimTimerIcon);
		g_ps1McRootWidget->SetTimerListener(kSlotAnimTimerIcon, kIconAnimIntervalMs,
			new ui::EventCBListener(OnIconAnimTick, NULL));
	}
}

/* 0x81035494 */
void Ps1McSlotAnim::StopIconAnimTimer(void)
{
	if (g_ps1McRootWidget != NULL)
		g_ps1McRootWidget->KillTimer(kSlotAnimTimerIcon);
}

/* 0x810354B0 */
void Ps1McSlotAnim::StartMoveAnimTimer(void)
{
	g_ps1McRootWidget->KillTimer(kSlotAnimTimerMove);
	g_ps1McRootWidget->SetTimerListener(kSlotAnimTimerMove, kFrameIntervalMs,
		new ui::EventCBListener(OnMoveAnimTick, NULL));
	SetMoveContainerVisible(SCE_TRUE);
}

/* 0x8103495E */
void Ps1McSlotAnim::SetMoveContainerVisible(SceBool visible)
{
	if (g_ps1McRootWidget == NULL)
		return;
	ui::Widget *w = g_ps1McRootWidget->FindChild(IDParam("ps1mc_slot_moveanim_blocksloc"), 0);
	if (w != NULL) {
		if (visible)
			w->Show(0xff, NULL, NULL, 0.0f);
		else
			w->Hide(0xff, NULL, NULL, 0.0f);
	}
}

/* 0x8103569A */
void Ps1McSlotAnim::AttachMoveContainer(SceInt32 target)
{
	string attachName("ps1mc_slot_moveanim_blockattachpoint");
	if (target == 1)
		attachName = "ps1mc_slot_00_blockattachpoint";
	else if (target == 2)
		attachName = "ps1mc_slot_01_blockattachpoint";

	ui::Widget *attachPt = g_ps1McRootWidget->FindChild(IDParam(attachName), 0);
	ui::Widget *moveLoc =
		g_ps1McRootWidget->FindChild(IDParam("ps1mc_slot_moveanim_blocksloc"), 0);
	moveLoc->SetParent(attachPt, NULL, 0);
	moveLoc->SetParent(moveLoc->m_parent, NULL, 6);

	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i)
		s_moveBlockViews[i]->Reset();
}

/* 0x810398F2 */
void Ps1McSlotAnim::SetBlockTouchCallback(BlockTouchCallback cb)
{
	s_blockTouchCb = cb;
}

/* 0x810398FE */
void Ps1McSlotAnim::SetBlockFocusCallback(BlockFocusCallback cb)
{
	s_blockFocusCb = cb;
}

/* 0x8103990A */
void Ps1McSlotAnim::SetArrowTouchCallback(ArrowTouchCallback cb)
{
	s_arrowTouchCb = cb;
}

/* 0x81039916 */
void Ps1McSlotAnim::SetArrowFocusCallback(ArrowFocusCallback cb)
{
	s_arrowFocusCb = cb;
}

/* 0x81039922 */
void Ps1McSlotAnim::SetRollSwapCallback(RollSwapCallback cb)
{
	s_rollSwapCb = cb;
}

/* 0x8103AFD0 */
void Ps1McSlotAnim::SetCardSwapCallback(CardSwapCallback cb)
{
	s_cardSwapCb = cb;
}

/* =========================================================================
 * Ps1McSlotAnim widget name helpers
 * ========================================================================= */

/* 0x81035998 */
string Ps1McSlotAnim::BuildTouchWidgetName(SceInt16 idx) const
{
	char buf[10];
	sce_paf_snprintf(buf, sizeof(buf), "%02d", idx);
	string name("ps1mc_slot_");
	name += m_slotPrefix.c_str();
	name += "_touch_";
	name += buf;
	return name;
}

/* 0x81036056 */
string Ps1McSlotAnim::BuildRootLocName(void) const
{
	string name("ps1mc_slot_");
	name += m_slotPrefix.c_str();
	name += "_rootloc";
	return name;
}

/* 0x81036490 */
string Ps1McSlotAnim::BuildSelectionWidgetName(SceInt16 idx) const
{
	char buf[10];
	sce_paf_snprintf(buf, sizeof(buf), "%02d", idx);
	string name("ps1mc_slot_");
	name += m_slotPrefix.c_str();
	name += "_selection_";
	name += buf;
	return name;
}

/* 0x81036754 */
string Ps1McSlotAnim::BuildTrayLocName(void) const
{
	string name("ps1mc_slot_");
	name += m_slotPrefix.c_str();
	name += "_trayloc";
	return name;
}

/* 0x81036918 */
string Ps1McSlotAnim::BuildRollUiLocName(void) const
{
	string name("ps1mc_slot_");
	name += m_slotPrefix.c_str();
	name += "_rolluiloc";
	return name;
}

/* 0x81036A9E */
string Ps1McSlotAnim::BuildRollArrowName(SceInt32 dir) const
{
	if (dir != 0)
		return string("ps1mc_slot_") + m_slotPrefix + "_rollarrowright";
	return string("ps1mc_slot_") + m_slotPrefix + "_rollarrowleft";
}

/* 0x81036DFC */
string Ps1McSlotAnim::BuildRollArrowShadowName(SceInt32 dir) const
{
	if (dir != 0)
		return string("ps1mc_slot_") + m_slotPrefix + "_rollarrowright_shadow";
	return string("ps1mc_slot_") + m_slotPrefix + "_rollarrowleft_shadow";
}

/* 0x8103715A */
string Ps1McSlotAnim::BuildBlocksLocName(void) const
{
	string name("ps1mc_slot_");
	name += m_slotPrefix.c_str();
	name += "_blocksloc";
	return name;
}

/* 0x8103731E */
string Ps1McSlotAnim::BuildTitleLocName(void) const
{
	string name("ps1mc_slot_");
	name += m_slotPrefix.c_str();
	name += "_titleloc";
	return name;
}

/* 0x810374E2 */
string Ps1McSlotAnim::BuildTitleAnimLocName(void) const
{
	string name("ps1mc_slot_");
	name += m_slotPrefix.c_str();
	name += "_titleforanimloc";
	return name;
}

/* 0x810376A6 */
string Ps1McSlotAnim::BuildTitleNameWidgetName(void) const
{
	string name("ps1mc_slot_");
	name += m_slotPrefix.c_str();
	name += "_titlename";
	return name;
}

/* 0x8103786A */
string Ps1McSlotAnim::BuildTitleIconWidgetName(void) const
{
	string name("ps1mc_slot_");
	name += m_slotPrefix.c_str();
	name += "_titleicon";
	return name;
}

/* 0x81037A2E */
string Ps1McSlotAnim::BuildTitleAnimNameWidgetName(void) const
{
	string name("ps1mc_slot_");
	name += m_slotPrefix.c_str();
	name += "_titlenameforanim";
	return name;
}

/* 0x81037BF2 */
string Ps1McSlotAnim::BuildTitleAnimIconWidgetName(void) const
{
	string name("ps1mc_slot_");
	name += m_slotPrefix.c_str();
	name += "_titleiconforanim";
	return name;
}

/* 0x81035F82 */
__attribute__((noinline)) intrusive_ptr<graph::Surface> Ps1McSlotAnim::LoadCardIconTexture(SceInt32 cardType)
{
	string texName = BuildCardIconTexName(cardType);
	return g_compatPlugin->GetTexture(IDParam(texName));
}

/* =========================================================================
 * Ps1McSlotAnim constructor / destructor
 * ========================================================================= */

/* 0x81038A4C */
Ps1McSlotAnim::Ps1McSlotAnim(SceInt32 slotIndex, const string &cardName,
	const string &gameId, SceInt32 cardType)
	: m_slotIndex(slotIndex), m_cardType(cardType),
	  m_rootLoc(NULL), m_trayLoc(NULL), m_animState(0)
{
	char prefixBuf[10];
	sce_paf_snprintf(prefixBuf, sizeof(prefixBuf), "%02d", slotIndex);
	m_slotPrefix = prefixBuf;

	m_rollArrowBtn[0] = NULL;
	m_rollArrowBtn[1] = NULL;
	m_rollArrowShadow[0] = NULL;
	m_rollArrowShadow[1] = NULL;

	ui::WidgetSoundParam::Sound *sounds = NULL;
	uint32_t soundNum = 0;
	ScePafToplevel_DA3D4AF0(g_compatPlugin, IDParam(kSoundParamButton), &sounds, &soundNum);

	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		string selName = BuildSelectionWidgetName(static_cast<SceInt16>(i));
		m_selectionWidgets[i] = g_ps1McRootWidget->FindChild(IDParam(selName), 0);

		string touchName = BuildTouchWidgetName(static_cast<SceInt16>(i));
		m_touchButtons[i] = static_cast<ui::ButtonBase *>(
			g_ps1McRootWidget->FindChild(IDParam(touchName), 0));
		if (m_touchButtons[i] != NULL) {
			void *tag = reinterpret_cast<void *>((m_slotIndex << 8) + i);
			m_touchButtons[i]->DeleteEventCallback(kEventDecide, OnBlockTouchEvent, tag);
			m_touchButtons[i]->AddEventListener(kEventDecide,
				new ui::EventCBListener(OnBlockTouchEvent, tag), 0);
			m_touchButtons[i]->DeleteEventCallback(kEventFocusIn, OnBlockFocusEvent, tag);
			m_touchButtons[i]->AddEventListener(kEventFocusIn,
				new ui::EventCBListener(OnBlockFocusEvent, tag), 0);

			m_touchButtons[i]->m_sound_num = static_cast<uint8_t>(soundNum);
			m_touchButtons[i]->m_sounds = sounds;

			ui::FocusShape shape;
			shape.m_shape = 2;
			math::v4 *sz = m_touchButtons[i]->GetSize(1);
			shape.m_size = math::v2(sz->extract_x(), sz->extract_y());
			ScePafWidget_13B246E0(m_touchButtons[i], &shape);
		}
	}

	m_trayLoc = g_ps1McRootWidget->FindChild(IDParam(BuildTrayLocName()), 0);
	m_rollUiLoc = g_ps1McRootWidget->FindChild(IDParam(BuildRollUiLocName()), 0);
	SetRollUiVisible(SCE_FALSE);

	for (SceInt32 dir = 0; dir < 2; ++dir) {
		void *tag = reinterpret_cast<void *>((m_slotIndex << 8) + dir);
		m_rollArrowBtn[dir] = static_cast<ui::ButtonBase *>(
			g_ps1McRootWidget->FindChild(IDParam(BuildRollArrowName(dir)), 0));
		if (m_rollArrowBtn[dir] != NULL) {
			m_rollArrowBtn[dir]->DeleteEventCallback(kEventDecide, OnArrowTouchEvent, tag);
			m_rollArrowBtn[dir]->DeleteEventCallback(kEventFocusIn, OnArrowFocusEvent, tag);
			m_rollArrowBtn[dir]->DeleteEventCallback(kEventRepeat, OnArrowTouchEvent, tag);
			m_rollArrowBtn[dir]->EnableRepeat(300, 5);

			m_rollArrowBtn[dir]->AddEventListener(kEventDecide,
				new ui::EventCBListener(OnArrowTouchEvent, tag), 0);
			m_rollArrowBtn[dir]->AddEventListener(kEventFocusIn,
				new ui::EventCBListener(OnArrowFocusEvent, tag), 0);
			m_rollArrowBtn[dir]->AddEventListener(kEventRepeat,
				new ui::EventCBListener(OnArrowTouchEvent, tag), 0);

			m_rollArrowBtn[dir]->m_sound_mask &= ~0x10u;
			m_rollArrowBtn[dir]->m_sound_num = static_cast<uint8_t>(soundNum);
			m_rollArrowBtn[dir]->m_sounds = sounds;
		}
		m_rollArrowShadow[dir] = g_ps1McRootWidget->FindChild(
			IDParam(BuildRollArrowShadowName(dir)), 0);
	}

	m_blocksLoc = g_ps1McRootWidget->FindChild(IDParam(BuildBlocksLocName()), 0);
	m_titleLoc = g_ps1McRootWidget->FindChild(IDParam(BuildTitleLocName()), 0);
	m_titleLoc->Show(0xff, NULL, NULL, 0.0f);
	m_titleName = static_cast<ui::Text *>(
		g_ps1McRootWidget->FindChild(IDParam(BuildTitleNameWidgetName()), 0));
	m_titleIcon = g_ps1McRootWidget->FindChild(IDParam(BuildTitleIconWidgetName()), 0);
	m_titleAnimLoc = g_ps1McRootWidget->FindChild(IDParam(BuildTitleAnimLocName()), 0);
	m_titleAnimLoc->Hide(0xff, NULL, NULL, 0.0f);
	m_titleAnimName = static_cast<ui::Text *>(
		g_ps1McRootWidget->FindChild(IDParam(BuildTitleAnimNameWidgetName()), 0));
	{
		wstring empty;
		m_titleAnimName->SetString(empty, 0);
	}
	m_titleAnimIcon = g_ps1McRootWidget->FindChild(IDParam(BuildTitleAnimIconWidgetName()), 0);

	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i)
		m_entries[i] = NULL;

	ResetCard(cardName, gameId, cardType);

	/* Focus left edge -> rollarrowleft, right edge -> rollarrowright */
	static const SceInt32 kLeftEdgeIdx[5] = { 12, 11, 6, 5, 0 };
	static const SceInt32 kRightEdgeIdx[5] = { 14, 9, 8, 3, 2 };
	for (SceInt32 i = 0; i < 5; ++i) {
		m_touchButtons[kLeftEdgeIdx[i]]->SetFocusDirection(2, IDParam(BuildRollArrowName(0)));
	}
	for (SceInt32 i = 0; i < 5; ++i) {
		m_touchButtons[kRightEdgeIdx[i]]->SetFocusDirection(3, IDParam(BuildRollArrowName(1)));
	}
}

/* 0x81039798 */
Ps1McSlotAnim::~Ps1McSlotAnim()
{
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (m_entries[i] != NULL) {
			delete m_entries[i];
			m_entries[i] = NULL;
		}
	}
	m_titleName = NULL;
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (m_selectionWidgets[i] != NULL)
			m_selectionWidgets[i] = NULL;
		if (m_touchButtons[i] != NULL)
			m_touchButtons[i] = NULL;
	}
}

/* =========================================================================
 * Card state, selection, visibility & data load/export
 * ========================================================================= */

/* 0x8103603E */
void Ps1McSlotAnim::SetTitleAutoScroll(SceBool enable)
{
	if (enable)
		m_titleName->StartAutoScroll(static_cast<ui::Text::ScrollType>(1));
	else
		m_titleName->StopAutoScroll();
}

/* 0x81035C5C */
void Ps1McSlotAnim::SetTouchEnabled(SceBool enabled)
{
	if (enabled) {
		for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
			if (m_blockToEntry[i] != -1 && m_touchButtons[i] != NULL) {
				m_touchButtons[i]->Enable(false);
				m_touchButtons[i]->EnableFocusEvent(true);
			}
		}
	} else {
		for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
			if (m_touchButtons[i] != NULL) {
				m_touchButtons[i]->Disable(false);
				m_touchButtons[i]->EnableFocusEvent(true);
			}
		}
	}

	if (m_slotIndex == 1) {
		math::v4 dimColor(1.0f, 1.0f, 1.0f, 0.5f);
		for (SceInt32 e = 0; e < kPs1McMaxBlocks; ++e) {
			if (m_entries[e] != NULL && m_entries[e]->m_isPocketStation != 0) {
				for (SceInt32 b = 0; b < kPs1McMaxBlocks; ++b) {
					if (m_blockToEntry[b] == e) {
						if (m_touchButtons[b] != NULL)
							m_touchButtons[b]->Disable(false);
						if (m_blockViews[b] != NULL) {
							m_blockViews[b]->m_widget->SetColor(dimColor, NULL,
								ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
						}
					}
				}
				m_touchButtons[e]->EnableFocusEvent(true);
			}
		}
	}
}

/* 0x81035D8E */
SceInt32 Ps1McSlotAnim::ClearSelection(void)
{
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (m_selectionWidgets[i] != NULL) {
			m_selectionWidgets[i]->Hide(0xff, NULL, NULL, 0.0f);
			m_selectionWidgets[i]->KillAnim(kAnimIdSelectPulse);
		}
		if (m_touchButtons[i] != NULL)
			m_touchButtons[i]->ReleaseFocus();
	}
	return -1;
}

/* 0x8103621A */
void Ps1McSlotAnim::ResetCard(const string &cardName, const string &gameId, SceInt32 cardType)
{
	m_cardName = cardName;
	m_gameId = gameId;
	m_cardType = cardType;
	m_rootLoc = g_ps1McRootWidget->FindChild(IDParam(BuildRootLocName()), 0);

	wstring wideCardName;
	common::Utf8ToUtf16(cardName, &wideCardName, 0);
	m_titleName->SetString(wideCardName, 0);
	m_titleName->StopAutoScroll();
	m_titleName->StartAutoScroll(static_cast<ui::Text::ScrollType>(1));

	intrusive_ptr<graph::Surface> cardTex = LoadCardIconTexture(cardType);
	m_titleIcon->SetTexture(cardTex);

	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (m_entries[i] != NULL) {
			delete m_entries[i];
			m_entries[i] = NULL;
		}
	}

	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		m_blockViews[i] = s_slotBlockViews[m_slotIndex][i];
		m_blockViews[i]->Reset();
	}

	ClearSelection();

	math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (m_touchButtons[i] != NULL)
			m_touchButtons[i]->Enable(false);
		if (m_blockViews[i] != NULL) {
			m_blockViews[i]->m_widget->SetColor(white, NULL,
				ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
		}
	}

	SetTouchEnabled(SCE_FALSE);
	m_rootLoc->Show(0xff, NULL, NULL, 0.0f);
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i)
		m_blockToEntry[i] = -1;
}

/* 0x810386E2 */
void Ps1McSlotAnim::LoadSlotData(const Ps1McSlotData &data)
{
	ResetCard(data.title, data.id, data.flag);

	math::v4 dimColor(1.0f, 1.0f, 1.0f, 0.5f);
	for (SceInt32 i = 0; i < data.blockCount; ++i) {
		intrusive_ptr<graph::Surface> icon0 = data.blockIcons[i][0];
		intrusive_ptr<graph::Surface> icon1 = data.blockIcons[i][1];
		intrusive_ptr<graph::Surface> icon2 = data.blockIcons[i][2];
		AddEntry(data.blockNames[i], data.blockTitles[i], data.blockSizes[i],
			&icon0, &icon1, &icon2, data.blockAnimType[i], data.isPocketStation[i]);

		if (m_slotIndex == 1 && data.isPocketStation[i] != 0) {
			for (SceInt32 b = 0; b < kPs1McMaxBlocks; ++b) {
				if (m_blockToEntry[b] == i) {
					if (m_touchButtons[b] != NULL)
						m_touchButtons[b]->Disable(false);
					if (m_blockViews[b] != NULL) {
						m_blockViews[b]->m_widget->SetColor(dimColor, NULL,
							ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
					}
				}
			}
		}
	}
}

/* 0x81039BF8 */
SceInt32 Ps1McSlotAnim::ExportSlotData(Ps1McSlotData &outData)
{
	outData.title = m_cardName;
	outData.id = m_gameId;
	outData.flag = m_cardType;

	SceInt32 count = 0;
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (m_entries[i] == NULL)
			break;
		outData.blockNames[i] = m_entries[i]->GetName();
		outData.blockTitles[i] = m_entries[i]->GetTitle();
		outData.blockSizes[i] = m_entries[i]->m_blockCount;
		outData.isPocketStation[i] = m_entries[i]->m_isPocketStation;
		for (SceInt32 f = 0; f < kPs1McIconFrames; ++f)
			outData.blockIcons[i][f] = m_entries[i]->m_icons[f];
		++count;
	}
	outData.blockCount = static_cast<SceInt16>(count);
	return 0;
}

/* 0x81038904 */
void Ps1McSlotAnim::SetRollUiVisible(SceBool visible)
{
	if (visible)
		m_rollUiLoc->Show(0, new Timer(300.0f, 2), NULL, 0.0f);
	else
		m_rollUiLoc->Hide(0, new Timer(300.0f, 2), NULL, 0.0f);
}

/* 0x81038586 */
void Ps1McSlotAnim::SetBlocksVisible(SceBool visible)
{
	if (visible)
		m_blocksLoc->Show(0xff, NULL, NULL, 0.0f);
	else
		m_blocksLoc->Hide(0xff, NULL, NULL, 0.0f);
}

/* 0x8103A918 */
void Ps1McSlotAnim::SetInputHold(SceBool hold)
{
	if (hold) {
		if (!ui::IsShowHeld(m_rootLoc))
			ScePafWidget_A96A0B4A(m_rootLoc, 1);
	} else {
		SceInt32 guard = 10;
		while (ui::IsShowHeld(m_rootLoc) && guard-- > 0)
			ScePafWidget_A96A0B4A(m_rootLoc, -1);
	}
}

/* 0x81039880 */
ui::Widget *Ps1McSlotAnim::GetRootLoc(void) const
{
	return m_rootLoc;
}

/* 0x81039886 */
Ps1McBlockEntry *Ps1McSlotAnim::GetEntry(SceInt32 idx) const
{
	return m_entries[idx];
}

/* 0x8103A098 */
Ps1McBlockView *Ps1McSlotAnim::GetBlockView(SceInt32 idx) const
{
	return m_blockViews[idx];
}

/* 0x8103992E */
SceInt16 Ps1McSlotAnim::GetBlockEntryIndex(SceInt32 blockIdx) const
{
	return m_blockToEntry[blockIdx];
}

/* 0x810381B4 */
SceInt32 Ps1McSlotAnim::GetFreeBlockCount(void) const
{
	SceInt32 freeCount = 0;
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (m_blockToEntry[i] == -1)
			++freeCount;
	}
	return freeCount;
}

/* 0x81039938 */
void Ps1McSlotAnim::SelectEntry(SceInt32 entryIdx)
{
	m_selectedEntry = static_cast<SceInt16>(entryIdx);
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		ui::Widget *sel = m_selectionWidgets[i];
		if (sel == NULL)
			continue;
		if (m_blockToEntry[i] == entryIdx) {
			sel->Show(0xff, NULL, NULL, 0.0f);
			sel->SetMetaAlpha(0.5f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			sel->KillAnim(kAnimIdSelectPulse);
			sel->SetAnimListener(kAnimIdSelectPulseQueue,
				new ui::AnimListener(new Timer(1000.0f, 0), sel,
					OnSelectPulseFadeOut, NULL, NULL), 0);
			sel->SetAnimListener(kAnimIdSelectPulseQueue,
				new ui::AnimListener(new Timer(1000.0f, 0), sel,
					OnSelectPulseFadeIn, NULL, NULL), 0);
		} else {
			sel->Hide(0xff, NULL, NULL, 0.0f);
		}
	}
}

/* 0x81039B4E */
SceInt16 Ps1McSlotAnim::GetSelectedEntry(void) const
{
	return m_selectedEntry;
}

/* 0x81039B54 */
SceInt32 Ps1McSlotAnim::FindEntryByName(SceInt32 *outIdx, const string &name) const
{
	*outIdx = -1;
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (m_entries[i] != NULL) {
			string entryName = m_entries[i]->GetName();
			if (entryName == name) {
				*outIdx = i;
				return 0;
			}
		}
	}
	return (-2147483647);
}

/* 0x81037E56 */
SceInt32 Ps1McSlotAnim::FindFirstBlockOfEntry(SceInt32 *outBlockIdx, SceInt16 entryIdx) const
{
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (m_blockToEntry[i] == entryIdx) {
			*outBlockIdx = i;
			return 0;
		}
	}
	return (-2147483647);
}

/* =========================================================================
 * Block entry manipulation & animations
 * ========================================================================= */

/* 0x81037DB8 */
void Ps1McSlotAnim::RemoveEntryAt(SceInt32 entryIdx)
{
	if (m_entries[entryIdx] != NULL) {
		delete m_entries[entryIdx];
		m_entries[entryIdx] = NULL;
	}
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (m_blockToEntry[i] == entryIdx) {
			m_blockToEntry[i] = -1;
			m_blockViews[i]->Reset();
			m_touchButtons[i]->Disable(false);
		}
	}
}

/* 0x81037E86 */
void Ps1McSlotAnim::AllocateBlocksForEntry(SceInt16 entryIdx, SceInt16 count,
	intrusive_ptr<graph::Surface> *icons, SceInt32 animType, SceUInt8 hideBlocks)
{
	SceInt32 slot = 0;
	for (SceInt32 i = 0; i < count; ++i) {
		for (SceInt32 j = 0; j < kPs1McMaxBlocks; ++j) {
			if (m_blockToEntry[j] == -1) {
				slot = j;
				break;
			}
		}
		m_blockToEntry[slot] = entryIdx;
		m_blockViews[slot]->SetIcons(icons, animType);
		m_touchButtons[slot]->Enable(false);
		m_blockViews[slot]->m_widget->Show(0xff, NULL, NULL, 0.0f);
		if (hideBlocks != 0) {
			m_blockViews[slot]->m_hiddenPending = 1;
			if (m_blockViews[slot]->m_widget != NULL)
				m_blockViews[slot]->m_widget->Hide(0xff, NULL, NULL, 0.0f);
		}
	}
}

/* 0x81037F9A */
void Ps1McSlotAnim::AllocateBlocksForOverwrite(SceInt16 entryIdx, SceInt16 oldCount,
	SceInt16 newCount, intrusive_ptr<graph::Surface> *icons, SceInt32 animType)
{
	SceInt32 extra = newCount - oldCount;
	if (extra < 0)
		extra = 0;
	SceInt32 keepCount = newCount - extra;
	SceInt32 slot = 0;

	for (SceInt32 i = 0; i < keepCount; ++i) {
		for (SceInt32 j = 0; j < kPs1McMaxBlocks; ++j) {
			if (m_blockToEntry[j] == -1) {
				slot = j;
				break;
			}
		}
		m_blockToEntry[slot] = entryIdx;
		m_blockViews[slot]->SetIcons(icons, animType);
		m_touchButtons[slot]->Enable(false);
		m_blockViews[slot]->m_widget->Show(0xff, NULL, NULL, 0.0f);
	}
	for (SceInt32 i = 0; i < extra; ++i) {
		for (SceInt32 j = 0; j < kPs1McMaxBlocks; ++j) {
			if (m_blockToEntry[j] == -1) {
				slot = j;
				break;
			}
		}
		m_blockToEntry[slot] = entryIdx;
		m_blockViews[slot]->SetIcons(icons, animType);
		m_touchButtons[slot]->Enable(false);
		m_blockViews[slot]->m_widget->Show(0xff, NULL, NULL, 0.0f);
		m_blockViews[slot]->m_hiddenPending = 1;
		if (m_blockViews[slot]->m_widget != NULL)
			m_blockViews[slot]->m_widget->Hide(0xff, NULL, NULL, 0.0f);
	}
}

/* 0x810381D0 */
SceInt32 Ps1McSlotAnim::AddEntry(const string &name, const string &title, SceInt16 blockCount,
	intrusive_ptr<graph::Surface> *icon0,
	intrusive_ptr<graph::Surface> *icon1,
	intrusive_ptr<graph::Surface> *icon2,
	SceInt32 animType, SceUInt8 isPocketStation)
{
	if (GetFreeBlockCount() < blockCount)
		return (-2147483647);

	SceInt32 freeEntry = -1;
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (m_entries[i] == NULL) {
			freeEntry = i;
			break;
		}
	}
	if (freeEntry < 0)
		return (-2147483647);

	m_entries[freeEntry] = new Ps1McBlockEntry(name, title, blockCount,
		*icon0, *icon1, *icon2, animType, isPocketStation);
	AllocateBlocksForEntry(static_cast<SceInt16>(freeEntry), blockCount,
		m_entries[freeEntry]->GetIcons(), animType, 0);
	return 0;
}

/* 0x8103837C */
SceInt32 Ps1McSlotAnim::AddEntryCopy(const Ps1McBlockEntry &src, SceUInt8 hideNewBlocks)
{
	SceInt32 freeEntry = -1;
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (m_entries[i] == NULL) {
			freeEntry = i;
			break;
		}
	}
	if (freeEntry < 0)
		return (-2147483647);

	intrusive_ptr<graph::Surface> nullIcon;
	m_entries[freeEntry] = new Ps1McBlockEntry(s_slotAnimEmptyStr, s_slotAnimEmptyStr,
		0, nullIcon, nullIcon, nullIcon, 0, 0);
	*m_entries[freeEntry] = src;
	AllocateBlocksForEntry(static_cast<SceInt16>(freeEntry), src.m_blockCount,
		m_entries[freeEntry]->GetIcons(), src.m_animType, hideNewBlocks);
	return 0;
}

/* 0x81039D44 */
SceInt32 Ps1McSlotAnim::OverwriteEntry(const Ps1McBlockEntry &src, SceBool useNewIcons)
{
	string targetName = src.GetName();
	SceInt32 idx = -1;
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (m_entries[i] != NULL && m_entries[i]->GetName() == targetName) {
			idx = i;
			break;
		}
	}
	if (idx < 0)
		return (-2147483647);

	SceInt16 oldCount = m_entries[idx]->m_blockCount;
	SceInt32 oldAnimType = m_entries[idx]->m_animType;
	intrusive_ptr<graph::Surface> oldIcons[kPs1McIconFrames];
	for (SceInt32 f = 0; f < kPs1McIconFrames; ++f)
		oldIcons[f] = m_entries[idx]->m_icons[f];

	RemoveEntryAt(idx);

	intrusive_ptr<graph::Surface> nullIcon;
	m_entries[idx] = new Ps1McBlockEntry(s_slotAnimEmptyStr, s_slotAnimEmptyStr,
		0, nullIcon, nullIcon, nullIcon, 0, 0);
	*m_entries[idx] = src;

	if (useNewIcons) {
		AllocateBlocksForOverwrite(static_cast<SceInt16>(idx), oldCount, src.m_blockCount,
			m_entries[idx]->GetIcons(), src.m_animType);
	} else {
		AllocateBlocksForOverwrite(static_cast<SceInt16>(idx), oldCount, src.m_blockCount,
			oldIcons, oldAnimType);
	}
	return 0;
}

/* 0x81039FC4 */
SceInt32 Ps1McSlotAnim::CopyOrOverwriteEntry(const Ps1McBlockEntry &src)
{
	string targetName = src.GetName();
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (m_entries[i] != NULL && m_entries[i]->GetName() == targetName)
			return OverwriteEntry(src, SCE_TRUE);
	}
	return AddEntryCopy(src, 1);
}

/* 0x8103A09E */
void Ps1McSlotAnim::CompactBlocksLeft(void)
{
	for (SceInt32 dst = 0; dst < kPs1McMaxBlocks; ++dst) {
		if (m_blockToEntry[dst] != -1)
			continue;
		SceInt32 src = -1;
		for (SceInt32 j = dst + 1; j < kPs1McMaxBlocks; ++j) {
			if (m_blockToEntry[j] != -1) {
				src = j;
				break;
			}
		}
		if (src < 0)
			continue;

		m_blockToEntry[dst] = m_blockToEntry[src];
		m_blockToEntry[src] = -1;
		m_blockViews[dst]->CopyFrom(*m_blockViews[src]);
		if (m_touchButtons[src]->IsButtonEnabled())
			m_touchButtons[dst]->Enable(false);
		else
			m_touchButtons[dst]->Disable(false);

		math::v4 srcWorld = m_blockViews[src]->m_widget->GetWorldMatrix().w();
		s_moveBlockViews[dst]->SetIcons(m_blockViews[src]->m_icons, m_blockViews[src]->m_animType);
		s_moveBlockViews[dst]->StartSlideFrom(srcWorld);

		m_blockViews[dst]->m_hiddenPending = 1;
		if (m_blockViews[dst]->m_widget != NULL)
			m_blockViews[dst]->m_widget->Hide(0xff, NULL, NULL, 0.0f);
		s_moveBlockViews[dst]->m_widget->Show(0xff, NULL, NULL, 0.0f);

		m_blockViews[src]->Reset();
		m_touchButtons[src]->Disable(false);
	}
}

/* 0x8103A276 */
SceInt32 Ps1McSlotAnim::DeleteEntryAndCompact(SceInt32 entryIdx)
{
	if (entryIdx < 0)
		return (-2147483647);

	SetTouchEnabled(SCE_FALSE);
	RemoveEntryAt(entryIdx);

	for (SceInt32 i = entryIdx; i < kPs1McMaxBlocks - 1; ++i)
		m_entries[i] = m_entries[i + 1];
	m_entries[kPs1McMaxBlocks - 1] = NULL;

	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		if (m_blockToEntry[i] > entryIdx)
			m_blockToEntry[i] = static_cast<SceInt16>(m_blockToEntry[i] - 1);
	}

	CompactBlocksLeft();
	StartMoveAnimTimer();
	SetTouchEnabled(SCE_TRUE);
	return 0;
}

/* 0x8103A350 */
SceInt32 Ps1McSlotAnim::ShiftBlocksRightAfter(SceInt32 entryIdx, SceInt32 shiftCount)
{
	SceInt32 freeCount = GetFreeBlockCount();
	SceInt32 startDst = (kPs1McMaxBlocks - 1) - (freeCount - shiftCount);
	if (startDst >= kPs1McMaxBlocks)
		return (-2147483647);

	for (SceInt32 dst = startDst; dst >= 0; --dst) {
		if (m_blockToEntry[dst] != -1)
			continue;
		SceInt32 src = -1;
		for (SceInt32 j = dst - 1; j >= 0; --j) {
			if (m_blockToEntry[j] > entryIdx) {
				src = j;
				break;
			}
		}
		if (src < 0)
			continue;

		m_blockToEntry[dst] = m_blockToEntry[src];
		m_blockToEntry[src] = -1;
		m_blockViews[dst]->CopyFrom(*m_blockViews[src]);
		if (m_touchButtons[src]->IsButtonEnabled())
			m_touchButtons[dst]->Enable(false);
		else
			m_touchButtons[dst]->Disable(false);

		math::v4 srcWorld = m_blockViews[src]->m_widget->GetWorldMatrix().w();
		s_moveBlockViews[dst]->SetIcons(m_blockViews[src]->m_icons, m_blockViews[src]->m_animType);
		s_moveBlockViews[dst]->StartSlideFrom(srcWorld);

		m_blockViews[dst]->m_hiddenPending = 1;
		if (m_blockViews[dst]->m_widget != NULL)
			m_blockViews[dst]->m_widget->Hide(0xff, NULL, NULL, 0.0f);
		s_moveBlockViews[dst]->m_widget->Show(0xff, NULL, NULL, 0.0f);

		m_blockViews[src]->Reset();
		m_touchButtons[src]->Disable(false);
	}

	SetTouchEnabled(SCE_TRUE);
	return 0;
}

/* 0x8103A570 */
SceInt32 Ps1McSlotAnim::StartShrinkExcessBlocksAnim(SceInt32 entryIdx, SceInt32 count)
{
	if (entryIdx >= 0) {
		SceInt32 rem = count;
		for (SceInt32 i = kPs1McMaxBlocks - 1; i >= 0 && rem > 0; --i) {
			if (m_blockToEntry[i] == entryIdx) {
				math::v4 srcWorld =
					m_blockViews[i]->m_widget->GetWorldMatrix().w();
				s_moveBlockViews[i]->SetIcons(m_blockViews[i]->m_icons,
					m_blockViews[i]->m_animType);
				s_moveBlockViews[i]->StartSlideFrom(srcWorld);

				ui::Widget *mw = s_moveBlockViews[i]->m_widget;
				mw->Show(0xff, NULL, NULL, 0.0f);
				mw->KillAnim(kAnimIdBlockDelete);
				mw->SetAnimListener(kAnimIdBlockDelete,
					new ui::AnimListener(new Timer(1000.0f, 0), mw,
						OnBlockDeleteAnimStep, NULL, NULL), 0);
				--rem;
			}
		}
	}
	return (-2147483647);
}

/* 0x8103A722 */
SceInt32 Ps1McSlotAnim::StartDeleteEntryAnim(SceInt32 entryIdx)
{
	if (entryIdx >= 0) {
		for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
			if (m_blockToEntry[i] == entryIdx) {
				ui::Widget *w = m_blockViews[i]->m_widget;
				w->KillAnim(kAnimIdBlockDelete);
				w->SetAnimListener(kAnimIdBlockDelete,
					new ui::AnimListener(new Timer(1000.0f, 0), w,
						OnBlockDeleteAnimStep, NULL, NULL), 0);
			}
		}
	}
	return (-2147483647);
}

/* 0x8103AA58 */
SceBool Ps1McSlotAnim::StartRollAnim(SceInt32 dir, SceInt32 param)
{
	if (m_animState != 0)
		return SCE_FALSE;

	m_rollArrowBtn[0]->m_sound_mask |= 0x10u;
	ScePafWidget_2B1A1493(m_rollArrowBtn[0], 4);
	m_rollArrowBtn[0]->m_sound_mask &= ~0x10u;

	m_rollDir = dir;
	m_rollParam = param;
	m_animState = 1;

	AttachMoveContainer(m_slotIndex != 0 ? 2 : 1);
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		math::v4 col = m_blockViews[i]->m_widget->GetColor();
		s_moveBlockViews[i]->Reset();
		s_moveBlockViews[i]->SetIcons(m_blockViews[i]->m_icons, m_blockViews[i]->m_animType);
		s_moveBlockViews[i]->m_widget->SetColor(col, NULL,
			ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	}

	SetMoveContainerVisible(SCE_TRUE);
	SetBlocksVisible(SCE_FALSE);

	intrusive_ptr<graph::Surface> curIcon;
	m_titleIcon->GetTexture(curIcon);
	m_titleAnimIcon->SetTexture(curIcon);

	ui::Widget *tmpLoc = m_titleLoc;
	ui::Text *tmpName = m_titleName;
	ui::Widget *tmpIcon = m_titleIcon;
	m_titleLoc = m_titleAnimLoc;
	m_titleName = m_titleAnimName;
	m_titleIcon = m_titleAnimIcon;
	m_titleAnimLoc = tmpLoc;
	m_titleAnimName = tmpName;
	m_titleAnimIcon = tmpIcon;

	DispatchRollSwapAndWaitLayout(0, NULL, NULL, reinterpret_cast<void *>(m_slotIndex));
	return SCE_TRUE;
}

/* 0x8103B150 */
SceBool Ps1McSlotAnim::StartCardSwapAnim(SceInt32 param)
{
	if (m_animState != 0)
		return SCE_FALSE;

	m_rollArrowBtn[0]->m_sound_mask |= 0x10u;
	ScePafWidget_2B1A1493(m_rollArrowBtn[0], 4);
	m_rollArrowBtn[0]->m_sound_mask &= ~0x10u;

	m_cardSwapParam = param;
	m_animState = 1;

	AttachMoveContainer(m_slotIndex != 0 ? 2 : 1);
	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		math::v4 col = m_blockViews[i]->m_widget->GetColor();
		s_moveBlockViews[i]->Reset();
		s_moveBlockViews[i]->SetIcons(m_blockViews[i]->m_icons, m_blockViews[i]->m_animType);
		s_moveBlockViews[i]->m_widget->SetColor(col, NULL,
			ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	}

	SetMoveContainerVisible(SCE_TRUE);
	SetBlocksVisible(SCE_FALSE);

	intrusive_ptr<graph::Surface> curIcon;
	m_titleIcon->GetTexture(curIcon);
	m_titleAnimIcon->SetTexture(curIcon);

	ui::Widget *tmpLoc = m_titleLoc;
	ui::Text *tmpName = m_titleName;
	ui::Widget *tmpIcon = m_titleIcon;
	m_titleLoc = m_titleAnimLoc;
	m_titleName = m_titleAnimName;
	m_titleIcon = m_titleAnimIcon;
	m_titleAnimLoc = tmpLoc;
	m_titleAnimName = tmpName;
	m_titleAnimIcon = tmpIcon;

	DispatchCardSwapAndWaitLayout(0, NULL, NULL, reinterpret_cast<void *>(m_slotIndex));
	return SCE_TRUE;
}

/* 0x8103AFDC */
SceBool Ps1McSlotAnim::IsIdle(void) const
{
	return (m_animState == 0) ? SCE_TRUE : SCE_FALSE;
}
