/*
 * SceCompatDialogPlugin: PS1 memory card manager menu (TU 7,
 * 0x810290A2..0x8103467C).
 */
#include <stddef.h>
#include <stdlib.h>
#include <scetypes.h>
#include <std/string>
#include <std/string.h>
#include <common/char_encoding.h>
#include <std/memory>
#include <graphics/surface/surface.h>
#include <math/math.h>
#include <math/rect.h>
#include <timer/timer.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <widget/core/animlistener.h>
#include <widget/core/environment.h>
#include <widget/core/handler.h>
#include <widget/core/show_held.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_corner_button.h>
#include <widget/w_group.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#define COMMON_GUI_DIALOG_DIRECT_BASE_INIT
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "compat_dialog_plugin.h"
#include "compat_menu_root.h"
#include "compat_pocketstation.h"
#include "ps1mc_data_manager.h"
#include "ps1mc_menu.h"
#include "ps1mc_slot_anim.h"

using namespace paf;

static const SceUInt32 kStrPocketToCard = 0xDC5D73BAu;		/* -597855302 */
static const SceUInt32 kStrCardToPocket = 0x0B8E9ABDu;		/* 193895101 */
static const SceUInt32 kStrCopy = 0x6DA73638u;			/* 1839674936 */
static const SceUInt32 kStrDelete = 0xF1811D32u;		/* -243196622 */
static const SceUInt32 kStrCopyOk = 0x3F2E6408u;		/* 1060004872 */
static const SceUInt32 kSoundButton = 0x20413274u;		/* 541143668 */
static const SceUInt32 kStrPocketHeader = 0x16FE7B5Eu;		/* 385776478 */
static const SceUInt32 kStrMcHeader = 0xD65F6E3Du;		/* -698388931 */
static const SceUInt32 kStrReadError = 0x18FFFC08u;		/* 419429384 */
static const SceUInt32 kStrCopyError = 0x20932BA7u;		/* 546515879 */
static const SceUInt32 kStrNoFreeBlocks = 0x832192AFu;		/* -2094951761 */
static const SceUInt32 kStrOverwriteConfirm = 0x5DA6CA98u;	/* 1571211928 */
static const SceUInt32 kStrDeleteConfirm = 0xEFD60057u;		/* -271187881 */
static const SceUInt32 kStrDeleteError = 0x73F8B20Bu;		/* 1945678347 */
static const SceUInt32 kStrOverwriteYes = 0xA060AED9u;		/* -1604276519 */
static const SceUInt32 kStrOverwriteNo = 0x18A9DA04u;		/* 413784580 */
static const SceUInt32 kTexMcNormal = 0x7E7BF007u;		/* 2122051591 */
static const SceUInt32 kTexMcPocket = 0x45425516u;		/* 1161975062 */

static const SceInt32 kEventDecide = 0x10000008;		/* 268435464 */
static const SceInt32 kEventFocusIn = 0x00040001;		/* 262145 */
static const SceInt32 kEventDelete = 0x00100002;		/* 1048578 */
static const SceInt32 kEventTextLayout = 0x00100004;		/* 1048580 */

static const SceInt32 kTimerIdInputHold = 0x01001816;		/* 16783382 */
static const SceInt32 kTimerIdFocusRestore = 0x01001817;	/* 16783383 */
static const SceInt32 kTimerIdShadowClip = 0x0200D556;		/* 33609046 */
static const SceInt32 kTimerIdMoveCleanup = 0x02001815;		/* 33560597 */

static const SceInt32 kAnimIdSequence = 0x0001000C;		/* 65548 */
static const SceInt32 kAnimIdCopyArrow = 0x00010011;		/* 65553 */
static const SceInt32 kAnimIdCopyArrowLoop = 0x10010011;	/* 268501009 */

static const float kFrameIntervalMs = 16.715109f;		/* 0x4185B88B */

static Ps1McMenu *s_ps1McMenu = NULL;				/* off_8105DE58 */
ui::Widget *g_ps1McPageWidget = NULL;				/* dword_8105DE5C */
ui::Widget *g_ps1McRootWidget = NULL;				/* off_8105DE60 */

static SceInt32 s_shrinkBlockCount = 0;				/* dword_8105F0D8 */
static const math::v4 s_colorEnabled(1.0f, 1.0f, 1.0f, 1.0f);	/* unk_8105F0E0 */
static const math::v4 s_colorDisabled(0.5f, 0.5f, 0.5f, 1.0f);	/* unk_8105F0F0 */

/* 0x810345FE (__sti) */
static const string s_ps1McMenuEmptyStr("");

/* Forward declarations of callbacks */
static void OnFocusRestoreTimer(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnInputHoldTimer(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnBlockTouchCb(SceInt32 slotIdx, SceInt32 blockIdx, SceBool cursorOn);
static void OnBlockFocusCb(SceInt32 slotIdx, SceInt32 blockIdx);
static void OnMoveFinishCb(void);
static void OnArrowFocusCb(SceInt32 slotIdx, SceInt32 dir);
static void OnArrowTouchCb(SceInt32 slotIdx, SceInt32 dir);
static void OnCardSwapDataCb(SceInt32 slotIdx, SceInt32 param);
static void OnCopyOkTextLayout(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnUiButtonFocus(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnShadowClipTimer(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnPocketCardSwapMid(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt);
static void OnPocketCardSwapDone(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt);
static void OnPocketTextFadeOutDone(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt);
static void OnPocketBtnPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnCopyOkPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnNaviMenuPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnBackButtonPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnPageWidgetDeleted(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnRootWidgetDeleted(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);

/* =========================================================================
 * Helpers
 * ========================================================================= */

static inline wstring GetResWString(SceUInt32 hash)
{
	const wchar_t *raw = g_compatPlugin->GetString(IDParam(hash));
	wstring res;
	if (raw != NULL)
		res.assign(raw, sce_paf_wcslen(raw));
	return res;
}

#define FindTypedChild(root, name, typeName) \
	(((root) != NULL && (root)->FindChild(IDParam((name)), 0) != NULL && \
	  (root)->FindChild(IDParam((name)), 0)->IsInherit((typeName))) \
		 ? (root)->FindChild(IDParam((name)), 0) \
		 : NULL)

static inline void SetWidgetClipRect(ui::Widget *w, const math::rect &r)
{
	math::rect copy(r);
	if (w->m_layout_rect == NULL)
		w->m_layout_rect = new math::rect();
	*w->m_layout_rect = copy;
}

static inline void SetWidgetInputHold(ui::Widget *w, SceBool hold)
{
	if (w == NULL)
		return;
	if (hold) {
		if (!ui::IsShowHeld(w))
			ScePafWidget_A96A0B4A(w, 1);
	} else {
		SceInt32 guard = 10;
		while (ui::IsShowHeld(w) && guard-- > 0)
			ScePafWidget_A96A0B4A(w, -1);
	}
}

/* =========================================================================
 * CommonGuiDialog handlers (0x81049FC4..0x8104A3C4)
 * ========================================================================= */

/* 0x8105C060 / 0x81049FE8 */
class Ps1McNoFreeBlocksHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		if (s_ps1McMenu != NULL && s_ps1McMenu->m_activeDialogId != -1) {
			SceCommonGuiDialog_BC311DC0(s_ps1McMenu->m_activeDialogId);
			s_ps1McMenu->m_activeDialogId = -1;
		}
	}
};

/* 0x8105C074 / 0x8104A030 */
class Ps1McOverwriteConfirmHandler : public CommonGuiDialogHandler {
public:
	explicit Ps1McOverwriteConfirmHandler(SceInt32 srcEntryIdx)
		: m_srcEntryIdx(srcEntryIdx)
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (s_ps1McMenu != NULL && s_ps1McMenu->m_activeDialogId != -1) {
			SceCommonGuiDialog_BC311DC0(s_ps1McMenu->m_activeDialogId);
			s_ps1McMenu->m_activeDialogId = -1;
		}
		if (button == 2)
			Ps1McMenu::ExecuteOverwriteTransfer(m_srcEntryIdx);
	}

	SceInt32 m_srcEntryIdx;
};

/* 0x8105C088 / 0x8104A084 */
class Ps1McOverwriteConfirmOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	virtual void operator()(SceInt32 dialogId)
	{
		if (g_compatMenuRoot == NULL)
			return;
		ui::Widget *btn12 = SceCommonGuiDialog_8947FC23(dialogId, 12);
		if (btn12 != NULL) {
			const wchar_t *raw = CompatGetPluginString(IDParam(kStrOverwriteYes));
			wstring label;
			if (raw != NULL)
				label.assign(raw, sce_paf_wcslen(raw));
			btn12->SetString(label, 0);
		}
		ui::Widget *btn13 = SceCommonGuiDialog_8947FC23(dialogId, 13);
		if (btn13 != NULL) {
			const wchar_t *raw = CompatGetPluginString(IDParam(kStrOverwriteNo));
			wstring label;
			if (raw != NULL)
				label.assign(raw, sce_paf_wcslen(raw));
			btn13->SetString(label, 0);
		}
	}
};

/* 0x8105C09C / 0x8104A24C */
class Ps1McDeleteConfirmHandler : public CommonGuiDialogHandler {
public:
	explicit Ps1McDeleteConfirmHandler(SceInt32 entryIdx)
		: m_entryIdx(entryIdx)
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (s_ps1McMenu != NULL && s_ps1McMenu->m_activeDialogId != -1) {
			SceCommonGuiDialog_BC311DC0(s_ps1McMenu->m_activeDialogId);
			s_ps1McMenu->m_activeDialogId = -1;
		}
		if (button == 2 && s_ps1McMenu != NULL)
			s_ps1McMenu->ConfirmDeleteEntry(m_entryIdx);
	}

	SceInt32 m_entryIdx;
};

/* 0x8105C0B0 / 0x8104A2B0 */
class Ps1McCopyErrorHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		if (s_ps1McMenu != NULL && s_ps1McMenu->m_activeDialogId != -1) {
			SceCommonGuiDialog_BC311DC0(s_ps1McMenu->m_activeDialogId);
			s_ps1McMenu->m_activeDialogId = -1;
		}
	}
};

/* 0x8105C0D8 / 0x8104A340 */
class Ps1McReadErrorHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		if (s_ps1McMenu != NULL && s_ps1McMenu->m_activeDialogId != -1) {
			SceCommonGuiDialog_BC311DC0(s_ps1McMenu->m_activeDialogId);
			s_ps1McMenu->m_activeDialogId = -1;
		}
		Ps1McMenu::CloseForPocketStation();
	}
};

/* 0x8105C0C4 / 0x8104A2F8 */
class Ps1McDeleteErrorHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		if (s_ps1McMenu != NULL && s_ps1McMenu->m_activeDialogId != -1) {
			SceCommonGuiDialog_BC311DC0(s_ps1McMenu->m_activeDialogId);
			s_ps1McMenu->m_activeDialogId = -1;
		}
	}
};

/* =========================================================================
 * Constructor / Destructor / Singleton
 * ========================================================================= */

/* 0x810290A2 */
__attribute__((noinline)) Ps1McMenu::Ps1McMenu()
	: m_copyArrowLoc(NULL), m_naviText(NULL), m_closeBtn(NULL),
	  m_activeDialogId(-1), m_copyOverwritePending(0)
{
	m_copyArrows[0] = NULL;
	m_copyArrows[1] = NULL;
	m_copyArrows[2] = NULL;
	m_slots[0] = NULL;
	m_slots[1] = NULL;
}

Ps1McMenu::~Ps1McMenu()
{
	Cleanup();
}

/* 0x8102C3B0 */
Ps1McMenu *Ps1McMenu::Instance(void)
{
	return s_ps1McMenu;
}

/* 0x81032E72 */
void Ps1McMenu::Create(void)
{
	Ps1McSlotAnim::ResetBlockViewArrays();
	if (s_ps1McMenu == NULL)
		s_ps1McMenu = new Ps1McMenu();
}

/* 0x81032EA4 */
void Ps1McMenu::Destroy(void)
{
	if (s_ps1McMenu != NULL) {
		delete s_ps1McMenu;
		s_ps1McMenu = NULL;
	}
}

/* 0x810325D2 */
Ps1McSlotAnim *Ps1McMenu::GetSlot(SceInt32 index) const
{
	return m_slots[index];
}

/* 0x81033A76 */
SceInt32 Ps1McMenu::CloseForPocketStation(void)
{
	if (s_ps1McMenu != NULL) {
		if (s_ps1McMenu->m_activeDialogId != -1) {
			SceCommonGuiDialog_BC311DC0(s_ps1McMenu->m_activeDialogId);
			s_ps1McMenu->m_activeDialogId = -1;
		}
		if (g_ps1McPageWidget != NULL) {
			s_ps1McMenu->m_origBackCb(kEventDecide, NULL, NULL,
				s_ps1McMenu->m_origBackArg);
			if (g_ps1McRootWidget != NULL && g_ps1McRootWidget->m_env != NULL)
				ScePafWidget_B4A4660B(g_ps1McRootWidget->m_env, true, -1, true);
		}
	}
	return 0;
}

/* =========================================================================
 * Setup & Cleanup
 * ========================================================================= */

/* 0x81029106 */
void Ps1McMenu::RestoreBackButton(void)
{
	ui::Widget *backBtn = FindTypedChild(g_ps1McPageWidget, "corner_button_back",
		ui::CornerButton::TypeName());
	if (backBtn != NULL) {
		backBtn->DeleteEventCallback(kEventFocusIn, OnUiButtonFocus, NULL);
		backBtn->DeleteEventCallback(kEventDecide, OnBackButtonPressed, NULL);
		backBtn->AddEventListener(kEventDecide,
			new ui::EventCBListener(m_origBackCb, m_origBackArg), 0);
	}
}

/* 0x8102935A */
void Ps1McMenu::Cleanup(void)
{
	if (m_state == 4)
		return;

	m_state = 4;
	if (m_closeBtn != NULL)
		m_closeBtn->DeleteEventCallback(kEventFocusIn, OnUiButtonFocus, NULL);

	Ps1McSlotAnim::TermBlockViews();
	for (SceInt32 i = 0; i < 2; ++i) {
		if (m_slots[i] != NULL) {
			delete m_slots[i];
			m_slots[i] = NULL;
		}
	}
	if (g_ps1McRootWidget != NULL) {
		Ps1McSlotAnim::StopIconAnimTimer();
		g_ps1McRootWidget->DestroyWidget();
		g_ps1McRootWidget = NULL;
	}
	RestoreBackButton();
	if (CompatPocketStationIsAvailable()) {
		if (m_bigShadowBase != NULL) {
			m_bigShadowBase->KillTimer(kTimerIdMoveCleanup);
			m_bigShadowBase = NULL;
		}
		m_pocketLoc = NULL;
		m_pocketBtn = NULL;
		m_pocketText = NULL;
	}
}

/* 0x8102F46E */
void Ps1McMenu::SetupBackButton(void)
{
	if (g_ps1McPageWidget == NULL)
		return;
	if (m_closeBtn != NULL)
		ScePafWidget_164BFFA5(m_closeBtn, 32);

	ui::Widget *backBtn = FindTypedChild(g_ps1McPageWidget, "corner_button_back",
		ui::CornerButton::TypeName());
	if (backBtn != NULL) {
		backBtn->DeleteEventCallback(kEventDecide, m_origBackCb, m_origBackArg);
		backBtn->AddEventListener(kEventDecide,
			new ui::EventCBListener(OnBackButtonPressed, NULL), 0);
		ScePafWidget_21125870(backBtn, 32);
		backBtn->DeleteEventCallback(kEventFocusIn, OnUiButtonFocus, NULL);
		backBtn->AddEventListener(kEventFocusIn,
			new ui::EventCBListener(OnUiButtonFocus, NULL), 0);
	}
}

/* 0x8102D490 */
void Ps1McMenu::InitBigCardWidgets(void)
{
	if (!CompatPocketStationIsAvailable()) {
		for (SceInt32 i = 0; i < 5; ++i)
			m_bigWidgets[i] = NULL;
		m_bigShadowBase = NULL;
		return;
	}

	m_bigLoc = FindTypedChild(g_ps1McPageWidget, "ps1mc_big_loc", ui::Group::TypeName());
	m_bigWidgets[0] = m_bigLoc;
	m_bigWidgets[1] = FindTypedChild(g_ps1McPageWidget, "ps1mc_big_playstation",
		ui::Plane::TypeName());
	m_bigWidgets[2] = FindTypedChild(g_ps1McPageWidget, "ps1mc_big_stage_base",
		ui::Plane::TypeName());
	{
		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		math::v4 pos = m_bigWidgets[2]->GetPos(0, NULL, zero);
		math::v4 *sz = m_bigWidgets[2]->GetSize(0);
		math::rect r(math::v2(pos.extract_x(), pos.extract_y()),
			math::v2(sz->extract_x(), sz->extract_y()));
		m_bigWidgets[2]->m_clip_mode = 1;
		m_bigWidgets[2]->m_draw_target |= 0; /* clip flags set in PAF */
		SetWidgetClipRect(m_bigWidgets[2], r);
	}
	m_bigWidgets[3] = FindTypedChild(g_ps1McPageWidget, "ps1mc_big_memorycard1",
		ui::Plane::TypeName());
	m_bigWidgets[4] = FindTypedChild(g_ps1McPageWidget, "ps1mc_big_memorycard2",
		ui::Plane::TypeName());

	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	for (SceInt32 i = 0; i < 5; ++i) {
		m_bigWidgetsCopy[i] = m_bigWidgets[i];
		m_bigOrigPos[i] = m_bigWidgets[i]->GetPos(0, NULL, zero);
	}

	m_card1Textures[0] = g_compatPlugin->GetTexture(IDParam(kTexMcNormal));
	m_card1Textures[1] = g_compatPlugin->GetTexture(IDParam(kTexMcPocket));

	SceInt32 isPocket = (CompatPocketStationGetSlot() != 0) ? 1 : 0;
	m_bigWidgetsCopy[3]->SetTexture(m_card1Textures[isPocket]);
	SetBigPartVisible(3, SCE_TRUE, SCE_FALSE);

	m_bigShadowBase = FindTypedChild(g_ps1McPageWidget, "ps1mc_big_stage_shadow_l_base",
		ui::Plane::TypeName());
	{
		math::v4 sp = m_bigShadowBase->GetPos(0, NULL, zero);
		math::v4 *ss = m_bigShadowBase->GetSize(0);
		m_shadowClipRect = math::rect(sp.extract_x(),
			sp.extract_y() + ss->extract_y() * 0.5f,
			ss->extract_x(), ss->extract_y());
		m_bigShadowBase->m_clip_mode = 1;
		SetWidgetClipRect(m_bigShadowBase, m_shadowClipRect);
	}
	UpdateShadowClip();
}

/* 0x8102E264 */
void Ps1McMenu::InitPocketWidgets(void)
{
	if (!CompatPocketStationIsAvailable()) {
		m_pocketLoc = NULL;
		m_pocketBtn = NULL;
		m_pocketText = NULL;
		return;
	}

	m_pocketLoc = FindTypedChild(g_ps1McPageWidget, "ps1mc_pocketloc", ui::Group::TypeName());
	m_pocketBtn = static_cast<ui::ButtonBase *>(
		FindTypedChild(g_ps1McPageWidget, "ps1mc_pocket_pocket_btn",
			ui::Button::TypeName()));
	m_pocketText = static_cast<ui::Text *>(
		FindTypedChild(g_ps1McPageWidget, "ps1mc_pocket_text", ui::Text::TypeName()));

	SceUInt32 hash = CompatPocketStationIsSlot(1)
		? kStrPocketToCard : kStrCardToPocket;
	wstring label = GetResWString(hash);
	m_pocketText->SetString(label, 0);

	m_pocketBtn->AddEventListener(kEventDecide,
		new ui::EventCBListener(OnPocketBtnPressed, NULL), 0);
}

/* 0x8102E980 */
void Ps1McMenu::InitPocketStationSection(void)
{
	if (CompatPocketStationIsAvailable()) {
		Plugin::TemplateOpenParam openParam;
		g_compatPlugin->TemplateOpen(g_ps1McPageWidget,
			IDParam("ps1mc_pocketstation_root_template"), openParam);

		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		math::v4 pos = m_naviMenuLoc->GetPos(0, NULL, zero);
		pos.set_y(pos.extract_y() - 122.0f);
		m_naviMenuLoc->SetPos(pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}
	InitPocketWidgets();
	InitBigCardWidgets();
}

/* 0x8102EAB4 */
void Ps1McMenu::InitNaviWidgets(void)
{
	ui::WidgetSoundParam::Sound *sounds = NULL;
	uint32_t soundNum = 0;
	ScePafToplevel_DA3D4AF0(g_compatPlugin, IDParam(kSoundButton), &sounds, &soundNum);

	m_naviText = static_cast<ui::Text *>(
		g_ps1McRootWidget->FindChild(IDParam("ps1mc_navi_txt"), 0));
	if (m_naviText != NULL) {
		wstring empty;
		m_naviText->SetString(empty, 0);
	}

	m_copyArrowLoc = g_ps1McRootWidget->FindChild(IDParam("ps1mc_navi_copyarrowloc"), 0);
	m_copyArrows[0] = g_ps1McRootWidget->FindChild(IDParam("ps1mc_navi_copyarrow00"), 0);
	m_copyArrows[1] = g_ps1McRootWidget->FindChild(IDParam("ps1mc_navi_copyarrow01"), 0);
	m_copyArrows[2] = g_ps1McRootWidget->FindChild(IDParam("ps1mc_navi_copyarrow02"), 0);
	m_naviMenuLoc = g_ps1McRootWidget->FindChild(IDParam("ps1mc_navi_menuloc"), 0);

	for (SceInt32 i = 0; i < 2; ++i) {
		ui::ButtonBase *btn = GetNaviMenuButton(i);
		if (btn == NULL)
			continue;

		void *arg = reinterpret_cast<void *>(i);
		btn->DeleteEventCallback(kEventDecide, OnNaviMenuPressed, arg);
		btn->AddEventListener(kEventDecide,
			new ui::EventCBListener(OnNaviMenuPressed, arg), 0);
		btn->DeleteEventCallback(kEventFocusIn, OnUiButtonFocus, NULL);
		btn->AddEventListener(kEventFocusIn,
			new ui::EventCBListener(OnUiButtonFocus, NULL), 0);

		btn->Show(0xff, new Timer(400.0f, 0), NULL, 0.0f);

		ui::Text *txt = GetNaviMenuText(i);
		if (txt != NULL) {
			wstring label = GetResWString(i != 0 ? kStrDelete : kStrCopy);
			txt->SetString(label, 0);
		}
		btn->m_sounds = sounds;
		btn->m_sound_num = static_cast<uint8_t>(soundNum);
	}

	SetNaviMenuButtonEnabled(0, SCE_TRUE, SCE_FALSE);

	m_naviCopyUiLoc = g_ps1McRootWidget->FindChild(IDParam("ps1mc_navi_copyuiloc"), 0);
	m_copyOkText = static_cast<ui::Text *>(
		m_naviCopyUiLoc->FindChild(IDParam("ps1mc_navi_copyui_ok_txt"), 0));
	if (m_copyOkText != NULL) {
		wstring label = GetResWString(kStrCopyOk);
		m_copyOkText->SetString(label, 0);
		m_copyOkText->AddEventListener(kEventTextLayout,
			new ui::EventCBListener(OnCopyOkTextLayout, NULL), 1);
	}

	m_copyOkBtn = static_cast<ui::ButtonBase *>(
		m_naviCopyUiLoc->FindChild(IDParam("ps1mc_navi_copyui_ok_btn"), 0));
	if (m_copyOkBtn != NULL) {
		m_copyOkBtn->DeleteEventCallback(kEventDecide, OnCopyOkPressed, NULL);
		m_copyOkBtn->AddEventListener(kEventDecide,
			new ui::EventCBListener(OnCopyOkPressed, NULL), 0);
		m_copyOkBtn->DeleteEventCallback(kEventFocusIn, OnUiButtonFocus, NULL);
		m_copyOkBtn->AddEventListener(kEventFocusIn,
			new ui::EventCBListener(OnUiButtonFocus, NULL), 0);
		m_copyOkBtnInitSize = *m_copyOkBtn->GetSize(0);
		m_copyOkBtn->m_sounds = sounds;
		m_copyOkBtn->m_sound_num = static_cast<uint8_t>(soundNum);
	}

	m_copyArrowLoc->Hide(0xff, NULL, NULL, 0.0f);
	m_naviMenuLoc->Hide(0xff, NULL, NULL, 0.0f);
	m_naviCopyUiLoc->Hide(0xff, NULL, NULL, 0.0f);
}

/* 0x8102F72C */
void Ps1McMenu::InitPage(PageHistoryEntry *entry, const string &gameId, ui::HandlerCB backCb)
{
	(void)gameId;
	m_state = 1;
	g_ps1McPageWidget = entry->widget;
	(void)g_ps1McPageWidget->FindChild(IDParam("plane_top_menu_header"), 0);
	m_closeBtn = static_cast<ui::ButtonBase *>(
		g_ps1McPageWidget->FindChild(IDParam("button_close_psp_menu"), 0));
	m_origBackCb = backCb;
	m_origBackArg = entry;

	SetupBackButton();
	g_ps1McPageWidget->AddEventListener(kEventDelete,
		new ui::EventCBListener(OnPageWidgetDeleted, NULL), 0);

	Plugin::TemplateOpenParam openParam;
	g_compatPlugin->TemplateOpen(g_ps1McPageWidget, IDParam("ps1mc_root_template"), openParam);
	g_ps1McRootWidget = g_ps1McPageWidget->FindChild(IDParam("ps1mc_root_in_master_xml"), 0);

	Ps1McSlotAnim::StartIconAnimTimer();
	g_ps1McRootWidget->AddEventListener(kEventDelete,
		new ui::EventCBListener(OnRootWidgetDeleted, NULL), 0);

	ui::Widget *bg = g_ps1McPageWidget->FindChild(IDParam("ps1mc_bg"), 0);
	if (bg != NULL && m_closeBtn != NULL) {
		m_closeBtn->SetParent(bg, NULL, 0);
		m_closeBtn->SetParent(m_closeBtn->m_parent, NULL, 6);
		m_closeBtn->DeleteEventCallback(kEventFocusIn, OnUiButtonFocus, NULL);
		m_closeBtn->AddEventListener(kEventFocusIn,
			new ui::EventCBListener(OnUiButtonFocus, NULL), 0);
	}

	Ps1McSlotAnim::InitStaticState();
	Ps1McSlotAnim::InitBlockViews();

	ui::Widget *cornerBr = g_ps1McRootWidget->FindChild(IDParam("corner_br"), 0);
	if (cornerBr != NULL)
		cornerBr->Hide(0xff, NULL, NULL, 0.0f);

	for (SceInt32 i = 0; i < 2; ++i) {
		m_slots[i] = new Ps1McSlotAnim(i, s_ps1McMenuEmptyStr, s_ps1McMenuEmptyStr, 0);
		m_slots[i]->GetRootLoc()->Hide(0xff, NULL, NULL, 0.0f);
	}

	Ps1McSlotAnim::SetBlockTouchCallback(OnBlockTouchCb);
	Ps1McSlotAnim::SetBlockFocusCallback(OnBlockFocusCb);
	Ps1McSlotAnim::SetArrowTouchCallback(OnArrowTouchCb);
	Ps1McSlotAnim::SetArrowFocusCallback(OnArrowFocusCb);
	Ps1McSlotAnim::SetRollSwapCallback(OnCardSwapDataCb);
	Ps1McSlotAnim::SetCardSwapCallback(OnCardSwapDataCb);
	Ps1McSlotAnim::SetMoveFinishCallback(OnMoveFinishCb);

	InitNaviWidgets();
	InitPocketStationSection();
	SetInputHoldMask(SCE_TRUE, 0x3F);
}

/* 0x81032E06 */
void Ps1McMenu::Start(PageHistoryEntry *entry, ui::HandlerCB backCb)
{
	if (entry == NULL)
		return;
	string gameId = Ps1McDataManager::Instance()->GetCurrentGameId();
	InitPage(entry, gameId, backCb);
	EnterMainModeInitial();
}

/* =========================================================================
 * Visibility, Focus, and Layout Controls
 * ========================================================================= */

/* 0x810293F6 */
void Ps1McMenu::SetCopyArrowVisible(SceBool visible)
{
	if (g_ps1McPageWidget == NULL)
		return;
	if (visible)
		m_copyArrowLoc->Show(0, new Timer(300.0f, 2), NULL, 0.0f);
	else
		m_copyArrowLoc->Hide(0, new Timer(300.0f, 2), NULL, 0.0f);
}

/* 0x8102954C */
void Ps1McMenu::SetBackButtonVisible(SceBool visible)
{
	if (g_ps1McPageWidget == NULL)
		return;
	ui::Widget *backBtn = g_ps1McPageWidget->FindChild(IDParam("corner_button_back"), 0);
	if (visible) {
		ScePafWidget_44B22ACA(backBtn, static_cast<common::transition::Type>(13),
			400.0f, NULL, NULL);
	} else {
		ScePafWidget_F1176ACC(backBtn, static_cast<common::transition::Type>(13),
			400.0f, NULL, NULL);
	}
}

/* 0x810296B2 */
void Ps1McMenu::SetSlotVisible(SceInt32 slotIdx, SceBool visible)
{
	ui::Widget *rootLoc = m_slots[slotIdx]->GetRootLoc();
	if (rootLoc != NULL) {
		if (visible) {
			float dur = ScePafCommon_6CF3A3C8(0.0f, rootLoc,
				static_cast<common::transition::Type>(1), false, false);
			rootLoc->SetMetaAlpha(1.0f, new Timer(dur, 2),
				ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		} else {
			float dur = ScePafCommon_B48C9BDC(0.0f, rootLoc,
				static_cast<common::transition::Type>(1), false, false);
			rootLoc->SetMetaAlpha(0.0f, new Timer(dur, 2),
				ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		}
	}
	m_slots[slotIdx]->SetTouchEnabled(visible);
}

/* 0x81029826 */
void Ps1McMenu::SetNaviMenuVisible(SceBool visible)
{
	if (visible)
		m_naviMenuLoc->Show(0, new Timer(300.0f, 2), NULL, 0.0f);
	else
		m_naviMenuLoc->Hide(0, new Timer(300.0f, 2), NULL, 0.0f);
}

/* 0x8102FE4C */
void Ps1McMenu::SetCopyUiVisible(SceBool visible)
{
	if (visible)
		m_naviCopyUiLoc->Show(0, new Timer(300.0f, 2), NULL, 0.0f);
	else
		m_naviCopyUiLoc->Hide(0, new Timer(300.0f, 2), NULL, 0.0f);
}

/* 0x8102FCE0 */
void Ps1McMenu::SetPocketVisible(SceBool visible, SceBool animated)
{
	if (!CompatPocketStationIsAvailable() || m_pocketLoc == NULL)
		return;
	float dur = animated ? 300.0f : 0.0f;
	if (visible)
		m_pocketBtn->Show(0, new Timer(dur, 2), NULL, 0.0f);
	else
		m_pocketBtn->Hide(0, new Timer(dur, 2), NULL, 0.0f);
}

/* 0x8102CACC */
void Ps1McMenu::SetBigPartVisible(SceInt32 partIdx, SceBool visible, SceBool animated)
{
	if (!CompatPocketStationIsAvailable() || m_bigLoc == NULL)
		return;

	float dur = animated ? 300.0f : 0.0f;
	if (visible) {
		switch (partIdx) {
		case 0: {
			float offsetY = m_bigWidgetsCopy[1]->GetSize(0)->extract_y() +
				m_bigWidgetsCopy[3]->GetSize(0)->extract_y();
			math::v4 offPos = m_bigOrigPos[0] + math::v4(0.0f, offsetY, 0.0f, 0.0f);
			m_bigWidgetsCopy[0]->SetPos(offPos, NULL, ui::Widget::ANIM_MOVE, 0,
				0.0f, NULL, NULL);
			m_bigWidgetsCopy[0]->Show(0xff, NULL, NULL, 0.0f);
			m_bigWidgetsCopy[0]->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0,
				0.0f, NULL, NULL);

			m_bigWidgetsCopy[0]->SetPos(offPos, new Timer(dur, 1),
				ui::Widget::ANIM_MOVE, 1, 0.0f, NULL, NULL);
			m_bigWidgetsCopy[0]->SetMetaAlpha(0.0f, new Timer(dur, 1),
				ui::Widget::ANIM_META_ALPHA, 1, 0.0f, NULL, NULL);
			m_bigWidgetsCopy[0]->SetPos(m_bigOrigPos[0], new Timer(dur, 1),
				ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			m_bigWidgetsCopy[0]->SetMetaAlpha(1.0f, new Timer(dur, 1),
				ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			break;
		}
		case 1:
		case 2:
		case 3:
		case 4:
			m_bigWidgets[partIdx]->Show(0, new Timer(dur, 2), NULL, 0.0f);
			break;
		default:
			break;
		}
	} else {
		switch (partIdx) {
		case 0: {
			float halfDur = dur * 0.5f;
			m_bigWidgetsCopy[0]->SetPos(m_bigOrigPos[0], NULL, ui::Widget::ANIM_MOVE,
				0, 0.0f, NULL, NULL);
			m_bigWidgetsCopy[0]->Hide(0, new Timer(halfDur, 2), NULL, 0.0f);
			float offsetY = m_bigWidgetsCopy[1]->GetSize(0)->extract_y() +
				m_bigWidgetsCopy[3]->GetSize(0)->extract_y();
			math::v4 offPos = m_bigOrigPos[0] + math::v4(0.0f, offsetY, 0.0f, 0.0f);
			m_bigWidgetsCopy[0]->SetPos(offPos, new Timer(dur, 2),
				ui::Widget::ANIM_MOVE, 1, 0.0f, NULL, NULL);
			break;
		}
		case 1:
		case 2:
		case 3:
		case 4:
			m_bigWidgets[partIdx]->Hide(0, new Timer(dur, 2), NULL, 0.0f);
			break;
		default:
			break;
		}
	}
}

/* 0x81030476 */
void Ps1McMenu::SetPocketControlsEnabled(SceBool enabled, SceBool animated)
{
	if (!CompatPocketStationIsAvailable() || m_pocketLoc == NULL)
		return;

	Timer *btnTimer = animated ? new Timer(400.0f, 0) : NULL;
	Timer *cardATimer = animated ? new Timer(400.0f, 0) : NULL;
	Timer *cardBTimer = animated ? new Timer(400.0f, 0) : NULL;

	if (enabled) {
		m_pocketBtn->Enable(!animated);
		m_pocketText->SetColor(s_colorEnabled, btnTimer, ui::Widget::ANIM_COLOR, 1, 0.0f,
			NULL, NULL);
		m_bigWidgetsCopy[3]->SetColor(s_colorEnabled, cardATimer, ui::Widget::ANIM_COLOR, 0,
			0.0f, NULL, NULL);
		m_bigWidgetsCopy[4]->SetColor(s_colorDisabled, cardBTimer, ui::Widget::ANIM_COLOR, 0,
			0.0f, NULL, NULL);
	} else {
		m_pocketBtn->Disable(!animated);
		m_pocketText->SetColor(s_colorDisabled, btnTimer, ui::Widget::ANIM_COLOR, 1, 0.0f,
			NULL, NULL);
		m_bigWidgetsCopy[4]->SetColor(s_colorEnabled, cardATimer, ui::Widget::ANIM_COLOR, 0,
			0.0f, NULL, NULL);
		m_bigWidgetsCopy[3]->SetColor(s_colorDisabled, cardBTimer, ui::Widget::ANIM_COLOR, 0,
			0.0f, NULL, NULL);
	}
}

/* 0x8102996C */
ui::ButtonBase *Ps1McMenu::GetNaviMenuButton(SceInt32 idx) const
{
	const char *name = (idx != 0)
		? "ps1mc_navi_menu_delete_button" : "ps1mc_navi_menu_copy_button";
	return static_cast<ui::ButtonBase *>(
		FindTypedChild(g_ps1McPageWidget, name, ui::Button::TypeName()));
}

/* 0x8102A7A8 */
ui::Text *Ps1McMenu::GetNaviMenuText(SceInt32 idx) const
{
	const char *name = (idx != 0)
		? "ps1mc_navi_menu_delete_text" : "ps1mc_navi_menu_copy_text";
	return static_cast<ui::Text *>(
		FindTypedChild(g_ps1McPageWidget, name, ui::Text::TypeName()));
}

/* 0x81029ADA */
void Ps1McMenu::UpdateMainMenuFocusMap(void)
{
	if (g_ps1McPageWidget == NULL)
		return;

	ui::ButtonBase *copyBtn = GetNaviMenuButton(0);
	ui::ButtonBase *delBtn = GetNaviMenuButton(1);
	(void)FindTypedChild(g_ps1McPageWidget, "ps1mc_slot_00_rollarrowright",
		ui::Button::TypeName());

	if (CompatPocketStationIsAvailable()) {
		ui::Widget *pocketBtn = FindTypedChild(g_ps1McPageWidget,
			"ps1mc_pocket_pocket_btn", ui::Button::TypeName());
		if (pocketBtn != NULL) {
			pocketBtn->SetFocusDirection(0, IDParam("ps1mc_pocket_pocket_btn"));
			pocketBtn->SetFocusDirection(2, IDParam("ps1mc_slot_00_rollarrowright"));
			pocketBtn->SetFocusDirection(1, IDParam("ps1mc_navi_menu_copy_button"));
		}
		if (copyBtn != NULL) {
			copyBtn->SetFocusDirection(0, IDParam("ps1mc_pocket_pocket_btn"));
			copyBtn->SetFocusDirection(2, IDParam("ps1mc_slot_00_rollarrowright"));
			copyBtn->SetFocusDirection(1, IDParam("ps1mc_navi_menu_delete_button"));
		}
		if (delBtn != NULL) {
			delBtn->SetFocusDirection(0, IDParam("ps1mc_navi_menu_copy_button"));
			delBtn->SetFocusDirection(2, IDParam("ps1mc_slot_00_rollarrowright"));
			delBtn->SetFocusDirection(1, IDParam("ps1mc_navi_menu_delete_button"));
		}
	} else {
		if (copyBtn != NULL) {
			copyBtn->SetFocusDirection(0, IDParam("ps1mc_navi_menu_copy_button"));
			copyBtn->SetFocusDirection(2, IDParam("ps1mc_slot_00_rollarrowright"));
			copyBtn->SetFocusDirection(1, IDParam("ps1mc_navi_menu_delete_button"));
		}
		if (delBtn != NULL) {
			delBtn->SetFocusDirection(0, IDParam("ps1mc_navi_menu_copy_button"));
			delBtn->SetFocusDirection(2, IDParam("ps1mc_slot_00_rollarrowright"));
			delBtn->SetFocusDirection(1, IDParam("ps1mc_navi_menu_delete_button"));
		}
	}
}

/* 0x8102A916 */
void Ps1McMenu::SetNaviMenuButtonEnabled(SceInt32 idx, SceBool enabled, SceBool animated)
{
	ui::Text *txt = GetNaviMenuText(idx);
	ui::ButtonBase *btn = GetNaviMenuButton(idx);
	Timer *t = animated ? new Timer(400.0f, 0) : NULL;

	if (btn != NULL)
		btn->EnableFocusEvent(true);
	if (enabled) {
		if (btn != NULL)
			btn->Enable(false);
		if (txt != NULL)
			txt->SetColor(s_colorEnabled, t, ui::Widget::ANIM_COLOR, 2, 0.0f,
				NULL, NULL);
	} else {
		if (btn != NULL)
			btn->Disable(false);
		if (txt != NULL)
			txt->SetColor(s_colorDisabled, t, ui::Widget::ANIM_COLOR, 2, 0.0f,
				NULL, NULL);
	}
	UpdateMainMenuFocusMap();
}

/* 0x8102AA34 */
void Ps1McMenu::SetBackButtonEnabled(SceBool enabled)
{
	ui::ButtonBase *backBtn = static_cast<ui::ButtonBase *>(
		FindTypedChild(g_ps1McPageWidget, "corner_button_back",
			ui::CornerButton::TypeName()));
	if (backBtn != NULL) {
		if (enabled)
			backBtn->Enable(false);
		else
			backBtn->Disable(false);
	}
}

/* 0x8102AC28 */
void Ps1McMenu::UpdateCopyModeFocusMap(void)
{
	if (g_ps1McPageWidget == NULL)
		return;

	ui::Widget *arrowLeft1 = FindTypedChild(g_ps1McPageWidget, "ps1mc_slot_01_rollarrowleft",
		ui::Button::TypeName());
	ui::Widget *backBtn = FindTypedChild(g_ps1McPageWidget, "corner_button_back",
		ui::CornerButton::TypeName());

	if (m_closeBtn != NULL) {
		m_closeBtn->SetFocusDirection(3, IDParam("ps1mc_navi_copyui_ok_btn"));
		m_closeBtn->SetFocusDirection(1, IDParam("ps1mc_navi_copyui_ok_btn"));
	}
	if (backBtn != NULL) {
		backBtn->SetFocusDirection(0, IDParam("ps1mc_navi_copyui_ok_btn"));
		backBtn->SetFocusDirection(3, IDParam("ps1mc_navi_copyui_ok_btn"));
	}
	if (arrowLeft1 != NULL) {
		arrowLeft1->SetFocusDirection(0, IDParam("button_close_psp_menu"));
		arrowLeft1->SetFocusDirection(2, IDParam("ps1mc_navi_copyui_ok_btn"));
		arrowLeft1->SetFocusDirection(1, IDParam("ps1mc_navi_copyui_ok_btn"));
	}
}

/* 0x8102B312 */
void Ps1McMenu::UpdateAllFocusMaps(void)
{
	if (g_ps1McPageWidget == NULL)
		return;

	ui::Widget *arrowLeft0 = FindTypedChild(g_ps1McPageWidget, "ps1mc_slot_00_rollarrowleft",
		ui::Button::TypeName());
	ui::Widget *arrowRight0 = FindTypedChild(g_ps1McPageWidget, "ps1mc_slot_00_rollarrowright",
		ui::Button::TypeName());
	(void)FindTypedChild(g_ps1McPageWidget, "ps1mc_slot_01_rollarrowleft",
		ui::Button::TypeName());
	ui::Widget *arrowRight1 = FindTypedChild(g_ps1McPageWidget, "ps1mc_slot_01_rollarrowright",
		ui::Button::TypeName());

	ui::ButtonBase *copyBtn = GetNaviMenuButton(0);
	(void)GetNaviMenuButton(1);
	ui::Widget *backBtn = FindTypedChild(g_ps1McPageWidget, "corner_button_back",
		ui::CornerButton::TypeName());

	if (m_state == 3) {
		UpdateCopyModeFocusMap();
		if (m_copyOkBtn != NULL) {
			m_copyOkBtn->SetFocusDirection(0, IDParam("ps1mc_slot_01_rollarrowleft"));
			m_copyOkBtn->SetFocusDirection(3, IDParam("ps1mc_slot_01_rollarrowleft"));
			m_copyOkBtn->SetFocusDirection(2, IDParam("corner_button_back"));
			m_copyOkBtn->SetFocusDirection(1, IDParam("corner_button_back"));
		}
		if (arrowRight1 != NULL) {
			arrowRight1->SetFocusDirection(0, IDParam("ps1mc_slot_01_rollarrowright"));
			arrowRight1->SetFocusDirection(3, IDParam("ps1mc_slot_01_rollarrowright"));
			arrowRight1->SetFocusDirection(1, IDParam("ps1mc_slot_01_rollarrowright"));
		}
	} else if (m_state == 2) {
		if (m_closeBtn != NULL) {
			m_closeBtn->SetFocusDirection(3, IDParam("ps1mc_slot_00_rollarrowleft"));
			m_closeBtn->SetFocusDirection(1, IDParam("ps1mc_slot_00_rollarrowleft"));
		}
		if (backBtn != NULL) {
			backBtn->SetFocusDirection(0, IDParam("ps1mc_slot_00_rollarrowleft"));
			backBtn->SetFocusDirection(3, IDParam("ps1mc_slot_00_rollarrowleft"));
		}
		if (arrowLeft0 != NULL) {
			arrowLeft0->SetFocusDirection(0, IDParam("button_close_psp_menu"));
			arrowLeft0->SetFocusDirection(2, IDParam("corner_button_back"));
			arrowLeft0->SetFocusDirection(1, IDParam("corner_button_back"));
		}
		if (arrowRight0 != NULL) {
			arrowRight0->SetFocusDirection(0, IDParam("ps1mc_slot_00_rollarrowright"));
			arrowRight0->SetFocusDirectionWidget(3, copyBtn);
			arrowRight0->SetFocusDirection(1, IDParam("ps1mc_slot_00_rollarrowright"));
		}
		UpdateMainMenuFocusMap();
	}
}

/* 0x8102C4A6 */
void Ps1McMenu::SetCopyOkButtonEnabled(SceBool enabled, SceBool animated)
{
	Timer *t = animated ? new Timer(400.0f, 0) : NULL;
	m_copyOkBtn->EnableFocusEvent(true);
	if (enabled) {
		m_copyOkBtn->Enable(false);
		if (m_copyOkText != NULL && t != NULL)
			m_copyOkText->SetColor(s_colorEnabled, t, ui::Widget::ANIM_COLOR, 2,
				0.0f, NULL, NULL);
	} else {
		m_copyOkBtn->Disable(false);
		if (m_copyOkText != NULL && t != NULL)
			m_copyOkText->SetColor(s_colorDisabled, t, ui::Widget::ANIM_COLOR, 2,
				0.0f, NULL, NULL);
	}
	UpdateCopyModeFocusMap();
}

/* 0x8102C59C */
void Ps1McMenu::SetInputHoldMask(SceBool hold, SceUInt8 mask)
{
	if (g_ps1McPageWidget == NULL)
		return;
	if ((mask & 0x01) != 0) {
		m_slots[0]->SetInputHold(hold);
		if (CompatPocketStationIsAvailable())
			SetWidgetInputHold(m_pocketLoc, hold);
	}
	if ((mask & 0x02) != 0)
		m_slots[1]->SetInputHold(hold);
	if ((mask & 0x04) != 0)
		SetWidgetInputHold(m_naviCopyUiLoc, hold);
	if ((mask & 0x08) != 0)
		SetWidgetInputHold(m_naviMenuLoc, hold);
	if ((mask & 0x10) != 0) {
		ui::Widget *backBtn = FindTypedChild(g_ps1McPageWidget, "corner_button_back",
			ui::CornerButton::TypeName());
		SetWidgetInputHold(backBtn, hold);
	}
	if ((mask & 0x20) != 0)
		SetWidgetInputHold(m_closeBtn, hold);
}

/* 0x8102C90A */
void Ps1McMenu::UpdateShadowClip(void)
{
	SceBool isPocket = (CompatPocketStationGetSlot() != 0);
	float yThresh = isPocket ? 31.0f : 12.0f;
	float width = isPocket ? 58.0f : 52.0f;

	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	math::v4 mc1Pos = m_bigWidgetsCopy[3]->GetPos(0, NULL, zero);
	float dy = m_bigOrigPos[3].extract_y() - mc1Pos.extract_y();
	float trim = (dy < yThresh) ? 0.0f : (dy - yThresh);

	float h = m_shadowClipRect.height() - trim;
	if (h < 0.0f)
		h = 0.0f;

	math::v4 curSize = *m_bigShadowBase->GetSize(0);
	curSize.set_x(width);
	curSize.set_y(h);
	m_bigShadowBase->SetSize(curSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

	math::v4 sp = m_bigShadowBase->GetPos(0, NULL, zero);
	math::v4 *ss = m_bigShadowBase->GetSize(0);
	math::rect r(sp.extract_x(), sp.extract_y() + ss->extract_y() * 0.5f,
		ss->extract_x(), ss->extract_y());
	SetWidgetClipRect(m_bigShadowBase, r);
}

/* =========================================================================
 * Mode Transitions & Data Loading
 * ========================================================================= */

/* 0x8102FF92 */
wstring Ps1McMenu::FormatHeaderTitle(SceInt32 mode) const
{
	string utf8Result;
	string slotNum("2");

	if (mode == 3) {
		wstring raw = GetResWString(kStrPocketHeader);
		common::Utf16ToUtf8(raw, &utf8Result);
	} else if (mode == 0 || mode == 1) {
		if (mode == 0)
			slotNum = "1";
		wstring raw = GetResWString(kStrMcHeader);
		common::Utf16ToUtf8(raw, &utf8Result);
		string slotToken("%1");
		size_t pos = utf8Result.find(slotToken.c_str(), 0, slotToken.length());
		if (pos != string::npos)
			utf8Result.replace(pos, slotToken.length(), slotNum);
	}

	wstring out;
	common::Utf8ToUtf16(utf8Result, &out, 0);
	return out;
}

/* 0x8103084E */
SceInt32 Ps1McMenu::LoadCardToSlot(SceInt32 slotIdx, SceInt32 cardIndex)
{
	Ps1McSlotData slotData;
	SceInt32 rc = Ps1McDataManager::Instance()->LoadSlotData(&slotData, cardIndex);
	if (rc != 0) {
		ShowReadErrorDialog();
		return (-2147483647);
	}
	if (m_slots[slotIdx] != NULL)
		m_slots[slotIdx]->LoadSlotData(slotData);
	return 0;
}

static SceInt32 ResolveImportCardIndex(SceInt32 activeSlotMode, SceInt32 importIdx)
{
	SceInt32 total = Ps1McDataManager::Instance()->GetGameCount();
	SceInt32 lastIdx = total - 2;
	SceInt32 cardIdx;
	if (importIdx != 0)
		cardIdx = importIdx + 1;
	else
		cardIdx = (activeSlotMode != 1) ? 1 : 0;

	if (CompatPocketStationIsAvailable()) {
		if (importIdx == lastIdx)
			cardIdx = 2;
		else if (importIdx > 0)
			cardIdx = importIdx + 2;
	}
	return cardIdx;
}

/* 0x8103099C */
void Ps1McMenu::EnterMainModeInitial(void)
{
	m_activeSlotMode = (CompatPocketStationGetSlot() != 0) ? 3 : 0;
	m_state = 2;
	if (s_ps1McMenu->m_state == 2) {
		ui::ButtonBase *copyBtn = GetNaviMenuButton(0);
		if (copyBtn != NULL)
			copyBtn->SetFocus(NULL);
	}

	wstring title = FormatHeaderTitle(m_activeSlotMode);
	if (m_naviText != NULL)
		m_naviText->SetString(title, 0);

	LoadCardToSlot(0, (m_activeSlotMode == 1) ? 1 : 0);
	SetNaviMenuVisible(SCE_TRUE);
	SetNaviMenuButtonEnabled(1, SCE_FALSE, SCE_FALSE);
	SetSlotVisible(0, SCE_TRUE);
	m_slots[0]->ClearSelection();
	m_slots[0]->SetRollUiVisible(SCE_TRUE);
	m_slots[0]->SetTitleAutoScroll(SCE_TRUE);
	SetBigPartVisible(0, SCE_TRUE, SCE_FALSE);
	SetPocketControlsEnabled(SCE_TRUE, SCE_FALSE);
	SetInputHoldMask(SCE_TRUE, 0x3F);

	if (g_ps1McRootWidget != NULL) {
		g_ps1McRootWidget->KillTimer(kTimerIdInputHold);
		g_ps1McRootWidget->SetTimerListener(kTimerIdInputHold, 300.0f,
			new ui::EventCBListener(OnInputHoldTimer,
				reinterpret_cast<void *>(-57)));
	}
	UpdateAllFocusMaps();
}

/* 0x810302E2 */
void Ps1McMenu::ReturnToMainMode(void)
{
	m_state = 2;
	wstring title = FormatHeaderTitle(m_activeSlotMode);
	if (m_naviText != NULL)
		m_naviText->SetString(title, 0);

	SetCopyUiVisible(SCE_FALSE);
	m_slots[0]->ClearSelection();
	SetSlotVisible(1, SCE_FALSE);
	SetCopyArrowVisible(SCE_FALSE);
	SetNaviMenuVisible(SCE_TRUE);
	SetNaviMenuButtonEnabled(1, SCE_FALSE, SCE_FALSE);
	SetBackButtonVisible(SCE_TRUE);
	m_slots[0]->SetRollUiVisible(SCE_TRUE);
	m_slots[1]->SetRollUiVisible(SCE_FALSE);
	m_slots[0]->SetTouchEnabled(SCE_TRUE);
	m_slots[0]->SetTitleAutoScroll(SCE_TRUE);
	SetPocketVisible(SCE_TRUE, SCE_TRUE);
	SetBigPartVisible(0, SCE_TRUE, SCE_TRUE);
	SetInputHoldMask(SCE_TRUE, 0x3F);

	if (g_ps1McRootWidget != NULL) {
		g_ps1McRootWidget->KillTimer(kTimerIdInputHold);
		g_ps1McRootWidget->SetTimerListener(kTimerIdInputHold, 300.0f,
			new ui::EventCBListener(OnInputHoldTimer,
				reinterpret_cast<void *>(-57)));
	}
	UpdateAllFocusMaps();
	if (s_ps1McMenu->m_state == 2) {
		ui::ButtonBase *copyBtn = GetNaviMenuButton(0);
		if (copyBtn != NULL)
			copyBtn->SetFocus(NULL);
	}
}

/* 0x81030B1C */
void Ps1McMenu::EnterCopyMode(void)
{
	m_state = 3;
	SetNaviMenuVisible(SCE_FALSE);
	SetNaviMenuButtonEnabled(1, SCE_FALSE, SCE_TRUE);
	m_slots[0]->ClearSelection();
	m_slots[1]->ClearSelection();
	m_importCardIndex = 0;

	SceInt32 cardIdx = ResolveImportCardIndex(m_activeSlotMode, m_importCardIndex);
	LoadCardToSlot(1, cardIdx);

	if (m_naviText != NULL) {
		wstring empty;
		m_naviText->SetString(empty, 0);
	}

	SetSlotVisible(1, SCE_TRUE);
	SetCopyUiVisible(SCE_TRUE);
	SetCopyOkButtonEnabled(SCE_FALSE, SCE_FALSE);
	SetBackButtonVisible(SCE_TRUE);
	SetCopyArrowVisible(SCE_TRUE);
	m_slots[0]->SetRollUiVisible(SCE_FALSE);
	m_slots[1]->SetRollUiVisible(SCE_TRUE);
	m_slots[0]->SetTitleAutoScroll(SCE_FALSE);
	m_slots[1]->SetTitleAutoScroll(SCE_TRUE);
	SetPocketVisible(SCE_FALSE, SCE_TRUE);
	SetBigPartVisible(0, SCE_FALSE, SCE_TRUE);
	SetInputHoldMask(SCE_TRUE, 0x3F);

	if (g_ps1McRootWidget != NULL) {
		g_ps1McRootWidget->KillTimer(kTimerIdInputHold);
		g_ps1McRootWidget->SetTimerListener(kTimerIdInputHold, 300.0f,
			new ui::EventCBListener(OnInputHoldTimer,
				reinterpret_cast<void *>(-54)));
	}
	UpdateAllFocusMaps();
}

/* 0x81030CE6 */
void Ps1McMenu::StopCopyArrowAnim(void)
{
	math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);
	for (SceInt32 i = 0; i < 3; ++i) {
		m_copyArrows[i]->KillAnim(kAnimIdCopyArrow);
		m_copyArrows[i]->SetColor(white, new Timer(400.0f, 0),
			ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	}
}

/* 0x81030DBE */
void Ps1McMenu::ResetCopyModeAfterTransfer(void)
{
	m_state = 3;
	if (m_naviText != NULL) {
		wstring empty;
		m_naviText->SetString(empty, 0);
	}
	SetCopyUiVisible(SCE_TRUE);
	SetCopyOkButtonEnabled(SCE_FALSE, SCE_FALSE);
	m_copyOkBtn->ReleaseFocus();

	if (g_ps1McRootWidget != NULL && g_ps1McRootWidget->m_env != NULL)
		ScePafWidget_B4A4660B(g_ps1McRootWidget->m_env, true, -1, true);
	if (s_ps1McMenu->m_state == 2) {
		ui::ButtonBase *copyBtn = GetNaviMenuButton(0);
		if (copyBtn != NULL)
			copyBtn->SetFocus(NULL);
	}

	StopCopyArrowAnim();
	m_slots[1]->SetRollUiVisible(SCE_TRUE);
	m_slots[0]->SetTitleAutoScroll(SCE_FALSE);
	m_slots[1]->SetTitleAutoScroll(SCE_TRUE);
	SetInputHoldMask(SCE_TRUE, 0x3F);

	if (g_ps1McRootWidget != NULL) {
		g_ps1McRootWidget->KillTimer(kTimerIdInputHold);
		g_ps1McRootWidget->SetTimerListener(kTimerIdInputHold, 300.0f,
			new ui::EventCBListener(OnInputHoldTimer,
				reinterpret_cast<void *>(-54)));
	}
	UpdateAllFocusMaps();
}

/* =========================================================================
 * Animations & Transfer Logic
 * ========================================================================= */

/* 0x81034280 */
static void OnCopyArrowAnimStep(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)listener;
	(void)opt;
	float progress = timer->m_mapped_x;
	SceInt32 idx = reinterpret_cast<SceInt32>(usrdata);
	ui::Widget *w = static_cast<ui::Widget *>(widget);

	math::v4 bright(1.0f, 1.0f, 1.0f, 1.0f);
	math::v4 mid(0.8f, 0.8f, 0.8f, 0.7f);
	math::v4 dim(0.6f, 0.6f, 0.6f, 0.5f);

	math::v4 phaseColorA, phaseColorB, phaseColorC;
	if (idx == 0) {
		phaseColorA = bright; phaseColorB = mid; phaseColorC = dim;
	} else if (idx == 1) {
		phaseColorA = dim; phaseColorB = bright; phaseColorC = mid;
	} else {
		phaseColorA = mid; phaseColorB = dim; phaseColorC = bright;
	}

	if (w != NULL) {
		if (progress < (1.0f / 3.0f))
			w->SetColor(phaseColorA, NULL, ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
		else if (progress < (2.0f / 3.0f))
			w->SetColor(phaseColorB, NULL, ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
		else
			w->SetColor(phaseColorC, NULL, ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	}
}

/* 0x810325D8 */
void Ps1McMenu::StartCopyArrowAnim(void)
{
	for (SceInt32 i = 0; i < 3; ++i) {
		m_copyArrows[i]->KillAnim(kAnimIdCopyArrow);
		m_copyArrows[i]->SetAnimListener(kAnimIdCopyArrowLoop,
			new ui::AnimListener(new Timer(1200.0f, 0), m_copyArrows[i],
				OnCopyArrowAnimStep, NULL, reinterpret_cast<void *>(i)), 0);
	}
}

/* 0x8103269E */
__attribute__((noinline)) void Ps1McMenu::BeginTransferLock(void)
{
	(void)Ps1McDataManager::Instance();
	m_slots[1]->ClearSelection();
	m_slots[1]->SetRollUiVisible(SCE_FALSE);
	SetCopyUiVisible(SCE_FALSE);
	SetCopyOkButtonEnabled(SCE_FALSE, SCE_TRUE);
	SetInputHoldMask(SCE_TRUE, 0x3F);

	if (g_ps1McRootWidget != NULL && g_ps1McRootWidget->m_env != NULL)
		ScePafWidget_B4A4660B(g_ps1McRootWidget->m_env, false, -1, true);
	SetBackButtonEnabled(SCE_FALSE);
	if (m_closeBtn != NULL)
		m_closeBtn->Disable(false);
	m_slots[1]->SetTitleAutoScroll(SCE_FALSE);
	StartCopyArrowAnim();
}

/* 0x810341FC */
static void OnDeleteStepShrink(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)listener; (void)widget; (void)usrdata; (void)opt;
	if (timer->m_mapped_x == 1.0f)
		s_ps1McMenu->m_slots[0]->StartDeleteEntryAnim(s_ps1McMenu->m_targetBlockIdx);
}

/* 0x81034226 */
static void OnDeleteStepWait1(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)timer; (void)listener; (void)widget; (void)usrdata; (void)opt;
}

/* 0x81034228 */
static void OnDeleteStepCompact(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)listener; (void)widget; (void)usrdata; (void)opt;
	if (timer->m_mapped_x == 1.0f)
		s_ps1McMenu->m_slots[0]->DeleteEntryAndCompact(s_ps1McMenu->m_targetBlockIdx);
}

/* 0x81034252 */
static void OnDeleteStepWait2(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)timer; (void)listener; (void)widget; (void)usrdata; (void)opt;
}

/* 0x81034254 */
static void OnShrinkStepWait1(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)timer; (void)listener; (void)widget; (void)usrdata; (void)opt;
}

/* 0x81034256 */
static void OnShrinkStepWait2(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)timer; (void)listener; (void)widget; (void)usrdata; (void)opt;
}

/* 0x81034258 */
static void OnShrinkStepCompact(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)listener; (void)widget; (void)usrdata; (void)opt;
	if (timer->m_mapped_x == 1.0f)
		s_ps1McMenu->m_slots[0]->CompactBlocksLeft();
}

/* 0x8103427E */
static void OnShrinkStepWait3(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)timer; (void)listener; (void)widget; (void)usrdata; (void)opt;
}

/* 0x81032710 */
float Ps1McMenu::StartOverwriteShrinkAnim(void)
{
	s_ps1McMenu->m_slots[0]->StartShrinkExcessBlocksAnim(
		s_ps1McMenu->m_targetBlockIdx, s_shrinkBlockCount);
	g_ps1McRootWidget->KillAnim(kAnimIdSequence);
	g_ps1McRootWidget->SetAnimListener(kAnimIdSequence,
		new ui::AnimListener(new Timer(500.0f, 0), g_ps1McRootWidget,
			OnShrinkStepWait1, NULL, NULL), 0);
	g_ps1McRootWidget->SetAnimListener(kAnimIdSequence,
		new ui::AnimListener(new Timer(1000.0f, 0), g_ps1McRootWidget,
			OnShrinkStepWait2, NULL, NULL), 0);
	g_ps1McRootWidget->SetAnimListener(kAnimIdSequence,
		new ui::AnimListener(new Timer(1.0f, 0), g_ps1McRootWidget,
			OnShrinkStepCompact, NULL, NULL), 0);
	g_ps1McRootWidget->SetAnimListener(kAnimIdSequence,
		new ui::AnimListener(new Timer(500.0f, 0), g_ps1McRootWidget,
			OnShrinkStepWait3, NULL, NULL), 0);
	return 2001.0f;
}

/* 0x81033DA6 */
float Ps1McMenu::StartDeleteAnimSequence(void)
{
	g_ps1McRootWidget->KillAnim(kAnimIdSequence);
	g_ps1McRootWidget->SetAnimListener(kAnimIdSequence,
		new ui::AnimListener(new Timer(1000.0f, 0), g_ps1McRootWidget,
			OnDeleteStepShrink, NULL, NULL), 0);
	g_ps1McRootWidget->SetAnimListener(kAnimIdSequence,
		new ui::AnimListener(new Timer(1000.0f, 0), g_ps1McRootWidget,
			OnDeleteStepWait1, NULL, NULL), 0);
	g_ps1McRootWidget->SetAnimListener(kAnimIdSequence,
		new ui::AnimListener(new Timer(1.0f, 0), g_ps1McRootWidget,
			OnDeleteStepCompact, NULL, NULL), 0);
	g_ps1McRootWidget->SetAnimListener(kAnimIdSequence,
		new ui::AnimListener(new Timer(500.0f, 0), g_ps1McRootWidget,
			OnDeleteStepWait2, NULL, NULL), 0);
	return 2501.0f;
}

/* 0x8102C3BC */
static void OnFocusRestoreTimer(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type; (void)self; (void)e; (void)userdata;
	if (g_ps1McRootWidget != NULL && g_ps1McRootWidget->m_env != NULL)
		ScePafWidget_B4A4660B(g_ps1McRootWidget->m_env, true, -1, true);
	if (s_ps1McMenu->m_state == 2) {
		ui::ButtonBase *copyBtn = s_ps1McMenu->GetNaviMenuButton(0);
		if (copyBtn != NULL)
			copyBtn->SetFocus(NULL);
	}
}

/* 0x8102C406 */
void Ps1McMenu::LockFocusForDuration(float durationMs)
{
	if (g_ps1McRootWidget == NULL)
		return;
	if (g_ps1McRootWidget->m_env != NULL)
		ScePafWidget_B4A4660B(g_ps1McRootWidget->m_env, false, -1, true);
	g_ps1McRootWidget->KillTimer(kTimerIdFocusRestore);
	g_ps1McRootWidget->SetTimerListener(kTimerIdFocusRestore, durationMs,
		new ui::EventCBListener(OnFocusRestoreTimer, NULL));
}

/* 0x81031932 */
SceInt32 Ps1McMenu::PerformCopyOverwrite(SceInt32 srcEntryIdx)
{
	Ps1McDataManager *mgr = Ps1McDataManager::Instance();
	Ps1McSlotData srcData;
	m_slots[1]->ExportSlotData(srcData);

	SceInt32 dstSlot = (m_activeSlotMode == 1) ? 1 : 0;
	SceInt32 rc = mgr->CopyBlock(dstSlot, srcData.blockNames[srcEntryIdx]);
	if (rc < 0)
		return rc;

	Ps1McBlockEntry *srcEntry = m_slots[1]->GetEntry(srcEntryIdx);
	m_copySourceBlockIdx = srcEntryIdx;
	m_copyOverwritePending = 1;
	m_slots[0]->OverwriteEntry(*srcEntry, SCE_FALSE);

	string blockName = srcEntry->GetName();
	SceInt16 count = srcEntry->GetBlockCount();
	SceInt32 entryIndices[2] = { -1, -1 };
	SceInt32 firstBlocks[2] = { 0, 0 };
	for (SceInt32 s = 0; s < 2; ++s) {
		m_slots[s]->FindEntryByName(&entryIndices[s], blockName);
		m_slots[s]->FindFirstBlockOfEntry(&firstBlocks[s],
			static_cast<SceInt16>(entryIndices[s]));
	}

	intrusive_ptr<graph::Surface> *icons = srcEntry->GetIcons();
	SceInt32 animType = srcEntry->GetAnimType();
	for (SceInt32 i = 0; i < count; ++i) {
		ui::Widget *srcW = m_slots[1]->GetBlockView(firstBlocks[1] + i)->GetWidget();
		math::v4 srcWorld = srcW->GetWorldMatrix().w();
		Ps1McBlockView *mv = Ps1McSlotAnim::GetMoveBlockView(firstBlocks[0] + i);
		mv->SetIcons(icons, animType);
		mv->StartSlideFrom(srcWorld);
		mv->GetWidget()->Show(0xff, NULL, NULL, 0.0f);
	}
	Ps1McSlotAnim::StartMoveAnimTimer();
	return 0;
}

/* 0x810329B0 */
void Ps1McMenu::ExecuteOverwriteTransfer(SceInt32 srcEntryIdx)
{
	Ps1McMenu *menu = s_ps1McMenu;
	Ps1McDataManager *mgr = Ps1McDataManager::Instance();
	if (menu == NULL || mgr == NULL)
		return;

	Ps1McBlockEntry *srcEntry = menu->m_slots[1]->GetEntry(srcEntryIdx);
	string name = srcEntry->GetName();
	SceInt32 dstIdx = -1;
	menu->m_slots[0]->FindEntryByName(&dstIdx, name);
	Ps1McBlockEntry *dstEntry = menu->m_slots[0]->GetEntry(dstIdx);

	SceInt32 delta = dstEntry->GetBlockCount() - srcEntry->GetBlockCount();
	if (delta > 0) {
		s_shrinkBlockCount = delta;
		StartOverwriteShrinkAnim();
	} else if (delta < 0) {
		menu->m_slots[0]->ShiftBlocksRightAfter(dstIdx, sce_paf_abs(delta));
	}

	if (menu->PerformCopyOverwrite(srcEntryIdx) != 0)
		menu->ShowCopyErrorDialog(menu->m_slots[1]->GetEntry(srcEntryIdx));
	else
		menu->BeginTransferLock();
}

/* 0x81032AD6 */
SceInt32 Ps1McMenu::ExecuteCopyNewTransfer(SceInt32 srcEntryIdx)
{
	Ps1McMenu *menu = s_ps1McMenu;
	Ps1McDataManager *mgr = Ps1McDataManager::Instance();
	Ps1McSlotData srcData;
	menu->m_slots[1]->ExportSlotData(srcData);

	SceInt32 dstSlot = (menu->m_activeSlotMode == 1) ? 1 : 0;
	SceInt32 rc = mgr->CopyBlock(dstSlot, srcData.blockNames[srcEntryIdx]);
	if (rc < 0) {
		menu->ShowCopyErrorDialog(menu->m_slots[1]->GetEntry(srcEntryIdx));
		return rc;
	}

	Ps1McBlockEntry *srcEntry = menu->m_slots[1]->GetEntry(srcEntryIdx);
	menu->m_copyOverwritePending = 0;
	menu->m_slots[0]->CopyOrOverwriteEntry(*srcEntry);

	string blockName = srcEntry->GetName();
	SceInt16 count = srcEntry->GetBlockCount();
	SceInt32 entryIndices[2] = { -1, -1 };
	SceInt32 firstBlocks[2] = { 0, 0 };
	for (SceInt32 s = 0; s < 2; ++s) {
		menu->m_slots[s]->FindEntryByName(&entryIndices[s], blockName);
		menu->m_slots[s]->FindFirstBlockOfEntry(&firstBlocks[s],
			static_cast<SceInt16>(entryIndices[s]));
	}

	intrusive_ptr<graph::Surface> *icons = srcEntry->GetIcons();
	SceInt32 animType = srcEntry->GetAnimType();
	for (SceInt32 i = 0; i < count; ++i) {
		ui::Widget *srcW = menu->m_slots[1]->GetBlockView(firstBlocks[1] + i)->GetWidget();
		math::v4 srcWorld = srcW->GetWorldMatrix().w();
		Ps1McBlockView *mv = Ps1McSlotAnim::GetMoveBlockView(firstBlocks[0] + i);
		mv->SetIcons(icons, animType);
		mv->StartSlideFrom(srcWorld);
		Ps1McSlotAnim::GetMoveBlockView(firstBlocks[1] + i)->GetWidget()->Show(
			0xff, NULL, NULL, 0.0f);
	}
	Ps1McSlotAnim::StartMoveAnimTimer();
	menu->BeginTransferLock();
	return 0;
}

/* 0x81034026 */
void Ps1McMenu::ConfirmDeleteEntry(SceInt32 entryIdx)
{
	Ps1McDataManager *mgr = Ps1McDataManager::Instance();
	Ps1McSlotData slotData;
	if (m_slots[0]->ExportSlotData(slotData) != 0) {
		ShowReadErrorDialog();
		return;
	}

	m_slots[0]->SetTitleAutoScroll(SCE_FALSE);
	m_targetBlockIdx = static_cast<SceInt16>(entryIdx);
	SceInt32 slotIdx = (m_activeSlotMode == 1) ? 1 : 0;
	SceInt32 rc = mgr->DeleteBlock(slotIdx, slotData.blockNames[entryIdx]);
	if (rc != 0) {
		ShowDeleteErrorDialog(m_slots[0]->GetEntry(entryIdx));
	} else {
		m_slots[0]->ClearSelection();
		float animDur = StartDeleteAnimSequence();
		LockFocusForDuration(animDur);
		SetInputHoldMask(SCE_TRUE, 0x3F);
	}
}

/* =========================================================================
 * PocketStation Card-Swap Animation
 * ========================================================================= */

/* 0x81031C36 */
static void OnShadowClipTimer(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type; (void)self; (void)e; (void)userdata;
	if (s_ps1McMenu != NULL)
		s_ps1McMenu->UpdateShadowClip();
}

/* 0x81031C4A */
static SceInt32 SwitchSlot1PocketStationMode(Ps1McMenu *menu, SceInt32 toPocket)
{
	menu->SetNaviMenuButtonEnabled(1, SCE_FALSE, SCE_TRUE);
	menu->m_slots[0]->ClearSelection();

	SceInt32 prevMode = menu->m_activeSlotMode;
	menu->m_activeSlotMode = (toPocket == 1) ? 3 : 0;
	(void)(CompatPocketStationGetSlot() != 0);
	CompatPocketStationLaunch();

	if (menu->m_slots[0]->StartCardSwapAnim(menu->m_activeSlotMode == 1 ? 1 : 0)) {
		wstring title = menu->FormatHeaderTitle(menu->m_activeSlotMode);
		if (menu->m_naviText != NULL)
			menu->m_naviText->SetString(title, 0);
		return 1;
	}
	menu->m_activeSlotMode = prevMode;
	CompatPocketStationLaunch();
	return 0;
}

/* 0x810343C8 */
static void OnPocketTextFadeOutDone(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)timer; (void)listener; (void)widget; (void)usrdata; (void)opt;
	Ps1McMenu *menu = s_ps1McMenu;
	SceUInt32 hash = CompatPocketStationIsSlot(0)
		? kStrCardToPocket : kStrPocketToCard;
	wstring label = GetResWString(hash);
	menu->m_pocketText->SetString(label, 0);

	float dur = ScePafCommon_6CF3A3C8(0.0f, menu->m_pocketText,
		static_cast<common::transition::Type>(0), false, false);
	menu->m_pocketText->SetMetaAlpha(1.0f, new Timer(dur, 1),
		ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
}

/* 0x81031CFA */
static __attribute__((noinline)) SceInt32 TriggerPocketModeSwap(void)
{
	Ps1McMenu *menu = s_ps1McMenu;
	SceInt32 ok = CompatPocketStationIsSlot(0)
		? SwitchSlot1PocketStationMode(menu, 1)
		: SwitchSlot1PocketStationMode(menu, 0);
	if (ok != 0) {
		float dur = ScePafCommon_B48C9BDC(0.0f, menu->m_pocketText,
			static_cast<common::transition::Type>(0), false, false);
		menu->m_pocketText->SetMetaAlpha(0.0f, new Timer(dur, 2),
			ui::Widget::ANIM_META_ALPHA, 0, 0.0f, OnPocketTextFadeOutDone, NULL);
	}
	return ok;
}

/* 0x81031DC8 */
static void OnPocketCardSwapMid(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)timer; (void)listener; (void)widget; (void)usrdata; (void)opt;
	TriggerPocketModeSwap();
	Ps1McMenu *menu = s_ps1McMenu;
	SceInt32 isPocket = (CompatPocketStationGetSlot() != 0) ? 1 : 0;
	menu->m_bigWidgetsCopy[3]->SetTexture(menu->m_card1Textures[isPocket]);
}

/* 0x81031DF2 */
static void OnPocketCardSwapDone(Timer *timer, ui::AnimListener *listener,
	void *widget, void *usrdata, void *opt)
{
	(void)timer; (void)listener; (void)widget; (void)usrdata; (void)opt;
	s_ps1McMenu->SetInputHoldMask(SCE_FALSE, 0x39);
	s_ps1McMenu->m_bigShadowBase->KillTimer(kTimerIdShadowClip);
}

/* 0x81031E1A */
void Ps1McMenu::StartPocketSwitchAnim(void)
{
	m_bigShadowBase->KillTimer(kTimerIdShadowClip);
	m_bigShadowBase->SetTimerListener(kTimerIdShadowClip, kFrameIntervalMs,
		new ui::EventCBListener(OnShadowClipTimer, NULL));

	math::v4 ejectPos = m_bigOrigPos[3] + math::v4(0.0f, -45.0f, 0.0f, 0.0f);

	/* Phase 1: eject card & fade out (500ms) */
	m_bigWidgetsCopy[3]->SetPos(ejectPos, new Timer(500.0f, 0),
		ui::Widget::ANIM_MOVE, 1, 0.0f, NULL, NULL);
	m_bigWidgetsCopy[3]->SetMetaAlpha(0.0f, new Timer(500.0f, 0),
		ui::Widget::ANIM_META_ALPHA, 1, 0.0f, OnPocketCardSwapMid, NULL);
	m_bigShadowBase->SetMetaAlpha(0.0f, new Timer(500.0f, 0),
		ui::Widget::ANIM_META_ALPHA, 1, 0.0f, NULL, NULL);

	/* Phase 2: re-insert card & fade in (1000ms) */
	m_bigWidgetsCopy[3]->SetPos(m_bigOrigPos[3], new Timer(1000.0f, 0),
		ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	m_bigWidgetsCopy[3]->SetMetaAlpha(1.0f, new Timer(1000.0f, 1),
		ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	m_bigShadowBase->SetMetaAlpha(1.0f, new Timer(1000.0f, 1),
		ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);

	/* Phase 3: settle (200ms) */
	m_bigWidgetsCopy[3]->SetPos(m_bigOrigPos[3], new Timer(200.0f, 0),
		ui::Widget::ANIM_MOVE, 0, 0.0f, OnPocketCardSwapDone, NULL);
	m_bigWidgetsCopy[3]->SetMetaAlpha(1.0f, new Timer(200.0f, 0),
		ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	m_bigShadowBase->SetMetaAlpha(1.0f, new Timer(200.0f, 0),
		ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
}

/* =========================================================================
 * Dialogs
 * ========================================================================= */

static inline void InitBlockDialogText(CommonGuiLayoutDialogParam &param,
	Ps1McBlockEntry *entry, SceUInt32 msgHash)
{
	param.resourcePlugin = g_compatPlugin;
	param.image = entry->GetIcons()[0];

	string titleLine = entry->GetTitle();
	titleLine += "\n";
	wstring wideTitle;
	common::Utf8ToUtf16(titleLine, &wideTitle, 0);
	param.text = wideTitle;

	wstring msg = GetResWString(msgHash);
	param.text.append(msg.c_str(), msg.length());
}

/* 0x810306CA */
void Ps1McMenu::ShowReadErrorDialog(void)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_compatPlugin;
	param.text = GetResWString(kStrReadError);
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new Ps1McReadErrorHandler();
	m_activeDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x8103230C */
void Ps1McMenu::ShowCopyErrorDialog(Ps1McBlockEntry *entry)
{
	CommonGuiLayoutDialogParam param;
	InitBlockDialogText(param, entry, kStrCopyError);
	param.layout = SceCommonGuiDialog_7D8FE85E;
	param.handler = new Ps1McCopyErrorHandler();
	m_activeDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x81032F02 */
void Ps1McMenu::ShowNoFreeBlocksDialog(Ps1McBlockEntry *entry)
{
	CommonGuiLayoutDialogParam param;
	InitBlockDialogText(param, entry, kStrNoFreeBlocks);
	param.layout = SceCommonGuiDialog_7D8FE85E;
	param.handler = new Ps1McNoFreeBlocksHandler();
	m_activeDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x810331C8 */
void Ps1McMenu::ShowOverwriteConfirmDialog(Ps1McBlockEntry *entry, SceInt32 srcEntryIdx)
{
	CommonGuiLayoutDialogParam param;
	InitBlockDialogText(param, entry, kStrOverwriteConfirm);
	param.layout = SceCommonGuiDialog_C4A714DE;
	param.openHandler = new Ps1McOverwriteConfirmOpenHandler();
	param.handler = new Ps1McOverwriteConfirmHandler(srcEntryIdx);
	m_activeDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x81033650 */
void Ps1McMenu::ShowDeleteConfirmDialog(Ps1McBlockEntry *entry, SceInt32 entryIdx)
{
	CommonGuiLayoutDialogParam param;
	InitBlockDialogText(param, entry, kStrDeleteConfirm);
	param.layout = SceCommonGuiDialog_C4A714DE;
	param.handler = new Ps1McDeleteConfirmHandler(entryIdx);
	m_activeDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x81033AE0 */
void Ps1McMenu::ShowDeleteErrorDialog(Ps1McBlockEntry *entry)
{
	CommonGuiLayoutDialogParam param;
	InitBlockDialogText(param, entry, kStrDeleteError);
	param.layout = SceCommonGuiDialog_7D8FE85E;
	param.handler = new Ps1McDeleteErrorHandler();
	m_activeDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* =========================================================================
 * Event Callbacks
 * ========================================================================= */

/* 0x81030F42 */
static void OnInputHoldTimer(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type; (void)self; (void)e;
	SceInt32 val = reinterpret_cast<SceInt32>(userdata);
	SceBool hold = SCE_TRUE;
	SceUInt8 mask = static_cast<SceUInt8>(val);
	if (val < 0) {
		hold = SCE_FALSE;
		mask = static_cast<SceUInt8>(-val);
	}
	s_ps1McMenu->SetInputHoldMask(hold, mask);
}

/* 0x81030F62 */
static void OnBlockTouchCb(SceInt32 slotIdx, SceInt32 blockIdx, SceBool cursorOn)
{
	Ps1McMenu *menu = s_ps1McMenu;
	(void)Ps1McDataManager::Instance();
	if (menu->m_state == 3 && slotIdx == 1) {
		SceInt16 entryIdx = menu->m_slots[1]->GetBlockEntryIndex(blockIdx);
		if (cursorOn) {
			menu->m_slots[1]->SelectEntry(entryIdx);
			menu->m_copyOkBtn->SetFocus(NULL);
		} else {
			Ps1McBlockEntry *entry = menu->m_slots[1]->GetEntry(entryIdx);
			string titleUtf8 = entry->GetTitle();
			wstring wide;
			common::Utf8ToUtf16(titleUtf8, &wide, 0);
			if (menu->m_naviText != NULL)
				menu->m_naviText->SetString(wide, 0);
			menu->m_slots[1]->SelectEntry(entryIdx);
			menu->SetCopyOkButtonEnabled(SCE_TRUE, SCE_TRUE);
		}
	} else if (menu->m_state == 2 && slotIdx == 0) {
		SceInt16 entryIdx = menu->m_slots[0]->GetBlockEntryIndex(blockIdx);
		if (cursorOn) {
			menu->m_slots[0]->SelectEntry(entryIdx);
			ui::ButtonBase *delBtn = menu->GetNaviMenuButton(1);
			if (delBtn != NULL)
				delBtn->SetFocus(NULL);
		} else {
			menu->m_slots[0]->SelectEntry(entryIdx);
			Ps1McBlockEntry *entry = menu->m_slots[0]->GetEntry(entryIdx);
			string titleUtf8 = entry->GetTitle();
			wstring wide;
			common::Utf8ToUtf16(titleUtf8, &wide, 0);
			if (menu->m_naviText != NULL)
				menu->m_naviText->SetString(wide, 0);
			menu->SetNaviMenuButtonEnabled(1, SCE_TRUE, SCE_TRUE);
		}
	}
}

/* 0x81031120 */
static void OnBlockFocusCb(SceInt32 slotIdx, SceInt32 blockIdx)
{
	Ps1McMenu *menu = s_ps1McMenu;
	(void)Ps1McDataManager::Instance();
	if (menu->m_state == 3 && slotIdx == 1) {
		SceInt16 entryIdx = menu->m_slots[1]->GetBlockEntryIndex(blockIdx);
		if (entryIdx == -1) {
			if (menu->m_naviText != NULL) {
				wstring empty;
				menu->m_naviText->SetString(empty, 0);
			}
		} else {
			Ps1McBlockEntry *entry = menu->m_slots[1]->GetEntry(entryIdx);
			string titleUtf8 = entry->GetTitle();
			wstring wide;
			common::Utf8ToUtf16(titleUtf8, &wide, 0);
			if (menu->m_naviText != NULL)
				menu->m_naviText->SetString(wide, 0);
		}
	} else if (menu->m_state == 2 && slotIdx == 0) {
		SceInt16 entryIdx = menu->m_slots[0]->GetBlockEntryIndex(blockIdx);
		if (entryIdx == -1) {
			wstring header = menu->FormatHeaderTitle(menu->m_activeSlotMode);
			if (menu->m_naviText != NULL)
				menu->m_naviText->SetString(header, 0);
		} else {
			Ps1McBlockEntry *entry = menu->m_slots[0]->GetEntry(entryIdx);
			string titleUtf8 = entry->GetTitle();
			wstring wide;
			common::Utf8ToUtf16(titleUtf8, &wide, 0);
			if (menu->m_naviText != NULL)
				menu->m_naviText->SetString(wide, 0);
		}
	}
}

/* 0x810312D4 */
static void OnMoveFinishCb(void)
{
	Ps1McMenu *menu = s_ps1McMenu;
	(void)Ps1McDataManager::Instance();
	if (menu->m_state == 3) {
		if (menu->m_copyOverwritePending != 0) {
			Ps1McBlockEntry *srcEntry =
				menu->m_slots[1]->GetEntry(menu->m_copySourceBlockIdx);
			menu->m_slots[0]->OverwriteEntry(*srcEntry, SCE_TRUE);
			menu->m_copyOverwritePending = 0;
		}
		menu->ResetCopyModeAfterTransfer();
		menu->SetBackButtonEnabled(SCE_TRUE);
		if (menu->m_closeBtn != NULL)
			menu->m_closeBtn->Enable(false);
	} else if (menu->m_state == 2) {
		menu->m_slots[0]->ClearSelection();
		menu->SetNaviMenuButtonEnabled(1, SCE_FALSE, SCE_TRUE);
		menu->SetInputHoldMask(SCE_FALSE, 0x39);
		wstring header = menu->FormatHeaderTitle(menu->m_activeSlotMode);
		if (menu->m_naviText != NULL)
			menu->m_naviText->SetString(header, 0);
		menu->SetBackButtonEnabled(SCE_TRUE);
		if (menu->m_closeBtn != NULL)
			menu->m_closeBtn->Enable(false);
		menu->m_slots[0]->SetTitleAutoScroll(SCE_TRUE);
	}
}

/* 0x810313BA */
void Ps1McMenu::UpdateNaviTextForSlot(SceInt32 slotIdx)
{
	Ps1McDataManager *mgr = Ps1McDataManager::Instance();
	if (m_state == 3 && slotIdx == 1) {
		SceInt16 sel = m_slots[1]->GetSelectedEntry();
		if (sel == -1) {
			SetCopyOkButtonEnabled(SCE_FALSE, SCE_TRUE);
			if (m_naviText != NULL) {
				wstring empty;
				m_naviText->SetString(empty, 0);
			}
		} else {
			Ps1McBlockEntry *entry = m_slots[1]->GetEntry(sel);
			if (entry != NULL) {
				string titleUtf8 = entry->GetTitle();
				wstring wide;
				common::Utf8ToUtf16(titleUtf8, &wide, 0);
				if (m_naviText != NULL)
					m_naviText->SetString(wide, 0);
			}
			SetCopyOkButtonEnabled(SCE_TRUE, SCE_TRUE);
		}
	} else if (m_state == 2 && slotIdx == 0) {
		SceInt16 sel = m_slots[0]->GetSelectedEntry();
		if (sel == -1) {
			wstring header = FormatHeaderTitle(m_activeSlotMode);
			if (m_naviText != NULL)
				m_naviText->SetString(header, 0);
			SetNaviMenuButtonEnabled(1, SCE_FALSE, SCE_TRUE);
		} else {
			Ps1McBlockEntry *entry = m_slots[0]->GetEntry(sel);
			if (entry != NULL) {
				string titleUtf8 = entry->GetTitle();
				wstring wide;
				common::Utf8ToUtf16(titleUtf8, &wide, 0);
				if (m_naviText != NULL)
					m_naviText->SetString(wide, 0);
			}
			SceInt32 slotNum = (m_activeSlotMode == 1) ? 1 : 0;
			string name = entry->GetName();
			SceBool isProtected = (mgr->IsBlockProtected(slotNum, name) == 1)
				? SCE_TRUE : SCE_FALSE;
			SetNaviMenuButtonEnabled(1, !isProtected, SCE_TRUE);
		}
	}
}

/* 0x8103160C */
static void OnArrowFocusCb(SceInt32 slotIdx, SceInt32 dir)
{
	(void)dir;
	s_ps1McMenu->UpdateNaviTextForSlot(slotIdx);
}

/* 0x81031622 */
static void OnArrowTouchCb(SceInt32 slotIdx, SceInt32 dir)
{
	Ps1McMenu *menu = s_ps1McMenu;
	if (menu->m_state == 3 && slotIdx == 1) {
		SceInt32 prevIdx = menu->m_importCardIndex;
		menu->SetCopyOkButtonEnabled(SCE_FALSE, SCE_TRUE);

		SceInt32 gameCount = Ps1McDataManager::Instance()->GetGameCount();
		if (dir != 0) {
			menu->m_importCardIndex++;
			if (menu->m_importCardIndex >= gameCount - 1)
				menu->m_importCardIndex = 0;
		} else {
			menu->m_importCardIndex--;
			if (menu->m_importCardIndex < 0)
				menu->m_importCardIndex = gameCount - 2;
		}

		SceInt32 cardIdx = ResolveImportCardIndex(menu->m_activeSlotMode,
			menu->m_importCardIndex);
		if (menu->m_slots[1]->StartRollAnim(dir, cardIdx)) {
			if (menu->m_naviText != NULL) {
				wstring empty;
				menu->m_naviText->SetString(empty, 0);
			}
		} else {
			menu->m_importCardIndex = prevIdx;
		}
	} else if (menu->m_state == 2 && slotIdx == 0) {
		menu->SetNaviMenuButtonEnabled(1, SCE_FALSE, SCE_TRUE);
		menu->m_slots[0]->ClearSelection();

		SceInt32 prevMode = menu->m_activeSlotMode;
		SceInt32 newMode;
		if (prevMode != 0 && prevMode != 3)
			newMode = (CompatPocketStationGetSlot() != 0) ? 3 : 0;
		else
			newMode = 1;
		menu->m_activeSlotMode = newMode;

		if (menu->m_slots[0]->StartRollAnim(dir, newMode)) {
			wstring title = menu->FormatHeaderTitle(menu->m_activeSlotMode);
			if (menu->m_naviText != NULL)
				menu->m_naviText->SetString(title, 0);
			if (CompatPocketStationIsAvailable()) {
				SceBool isPrimarySlot = (menu->m_activeSlotMode == 0 ||
					menu->m_activeSlotMode == 3) ? SCE_TRUE : SCE_FALSE;
				menu->SetPocketControlsEnabled(isPrimarySlot, SCE_TRUE);
			}
		} else {
			menu->m_activeSlotMode = prevMode;
		}
	}
}

/* 0x810317E8 */
static void OnCardSwapDataCb(SceInt32 slotIdx, SceInt32 param)
{
	Ps1McMenu *menu = s_ps1McMenu;
	if (menu->m_state == 3 && slotIdx == 1) {
		menu->LoadCardToSlot(1, param);
		wstring title = menu->FormatHeaderTitle(menu->m_activeSlotMode);
		if (menu->m_naviText != NULL)
			menu->m_naviText->SetString(title, 0);
	} else if (menu->m_state == 2 && slotIdx == 0) {
		menu->LoadCardToSlot(0, (menu->m_activeSlotMode == 1) ? 1 : 0);
	}
}

/* 0x81031874 */
static void OnCopyOkTextLayout(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type; (void)e; (void)userdata;
	Ps1McMenu *menu = s_ps1McMenu;
	math::v2 bounds;
	static_cast<ui::Text *>(self)->GetBounds(bounds);
	float newW = bounds.extract_x() + 56.0f;
	if (newW > menu->m_copyOkBtnInitSize.extract_x()) {
		math::v4 sz = menu->m_copyOkBtnInitSize;
		sz.set_x(newW);
		menu->m_copyOkBtn->SetSize(sz, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
}

/* 0x81031904 */
static void OnUiButtonFocus(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type; (void)self; (void)e; (void)userdata;
	if (s_ps1McMenu->m_state == 3)
		s_ps1McMenu->UpdateNaviTextForSlot(1);
	else if (s_ps1McMenu->m_state == 2)
		s_ps1McMenu->UpdateNaviTextForSlot(0);
}

/* 0x810334C0 */
static void OnCopyOkPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type; (void)self; (void)e; (void)userdata;
	Ps1McMenu *menu = s_ps1McMenu;
	(void)Ps1McDataManager::Instance();
	if (menu->m_state != 3)
		return;

	SceInt16 srcIdx = menu->m_slots[1]->GetSelectedEntry();
	if (srcIdx == -1)
		return;

	Ps1McBlockEntry *srcEntry = menu->m_slots[1]->GetEntry(srcIdx);
	SceInt16 srcBlocks = srcEntry->GetBlockCount();
	(void)menu->m_slots[0]->GetFreeBlockCount();

	string name = srcEntry->GetName();
	SceInt32 existingIdx = -1;
	if (menu->m_slots[0]->FindEntryByName(&existingIdx, name) != 0) {
		if (menu->m_slots[0]->GetFreeBlockCount() >= srcBlocks)
			Ps1McMenu::ExecuteCopyNewTransfer(srcIdx);
		else
			menu->ShowNoFreeBlocksDialog(srcEntry);
		return;
	}

	Ps1McBlockEntry *dstEntry = menu->m_slots[0]->GetEntry(existingIdx);
	SceInt16 dstBlocks = dstEntry->GetBlockCount();
	if (dstBlocks >= srcBlocks) {
		menu->ShowOverwriteConfirmDialog(srcEntry, srcIdx);
	} else if (dstBlocks + menu->m_slots[0]->GetFreeBlockCount() >= srcBlocks) {
		menu->ShowOverwriteConfirmDialog(srcEntry, srcIdx);
	} else {
		menu->ShowNoFreeBlocksDialog(srcEntry);
	}
}

/* 0x81033928 */
static void OnNaviMenuPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type; (void)self; (void)e;
	Ps1McMenu *menu = s_ps1McMenu;
	if (menu->m_state != 2)
		return;

	SceInt32 btnIdx = reinterpret_cast<SceInt32>(userdata);
	if (btnIdx == 0) {
		menu->EnterCopyMode();
	} else if (btnIdx == 1) {
		SceInt16 sel = menu->m_slots[0]->GetSelectedEntry();
		if (sel != -1) {
			Ps1McBlockEntry *entry = menu->m_slots[0]->GetEntry(sel);
			menu->ShowDeleteConfirmDialog(entry, sel);
		}
	}
}

/* 0x81033974 */
static void OnBackButtonPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type; (void)self; (void)e; (void)userdata;
	if (s_ps1McMenu->m_state == 3)
		s_ps1McMenu->ReturnToMainMode();
	else if (s_ps1McMenu->m_state == 2)
		s_ps1McMenu->Cleanup();
}

/* 0x810339A2 */
static void OnPageWidgetDeleted(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type; (void)self; (void)e; (void)userdata;
	g_ps1McPageWidget = NULL;
	Ps1McMenu::Destroy();
}

/* 0x81033A0C */
static void OnRootWidgetDeleted(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type; (void)self; (void)e; (void)userdata;
	g_ps1McRootWidget = NULL;
	Ps1McMenu::Destroy();
}

/* 0x810343A0 */
static void OnPocketBtnPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type; (void)self; (void)e; (void)userdata;
	if (s_ps1McMenu->m_slots[0]->IsIdle()) {
		s_ps1McMenu->StartPocketSwitchAnim();
		s_ps1McMenu->SetInputHoldMask(SCE_TRUE, 0x3F);
	}
}
