/*
 * SceCompatDialogPlugin: PS1 memory card manager menu (TU 7,
 * 0x810290A2..0x8103467C).
 */
#ifndef COMPAT_DIALOG_PS1MC_MENU_H
#define COMPAT_DIALOG_PS1MC_MENU_H

#include <scetypes.h>
#include <std/string>
#include <std/memory>
#include <graphics/surface/surface.h>
#include <math/math.h>
#include <math/rect.h>
#include <widget/core/widget.h>
#include <widget/w_button_base.h>
#include <widget/w_text.h>
#include "compat_page_stack.h"
#include "ps1mc_slot_anim.h"

extern paf::ui::Widget *g_ps1McPageWidget;	/* dword_8105DE5C */
extern paf::ui::Widget *g_ps1McRootWidget;	/* off_8105DE60 */

class Ps1McMenu {
public:
	Ps1McMenu();
	~Ps1McMenu();

	static void Create(void);
	static void Destroy(void);
	static Ps1McMenu *Instance(void);
	static SceInt32 CloseForPocketStation(void);

	void Start(PageHistoryEntry *entry, paf::ui::HandlerCB backCb);
	void Cleanup(void);

	Ps1McSlotAnim *GetSlot(SceInt32 index) const;

	void RestoreBackButton(void);
	void SetupBackButton(void);
	void InitPage(PageHistoryEntry *entry, const paf::string &gameId, paf::ui::HandlerCB backCb);
	void InitNaviWidgets(void);
	void InitPocketStationSection(void);
	void InitPocketWidgets(void);
	void InitBigCardWidgets(void);

	void SetCopyArrowVisible(SceBool visible);
	void SetBackButtonVisible(SceBool visible);
	void SetSlotVisible(SceInt32 slotIdx, SceBool visible);
	void SetNaviMenuVisible(SceBool visible);
	void SetCopyUiVisible(SceBool visible);
	void SetPocketVisible(SceBool visible, SceBool animated);
	void SetBigPartVisible(SceInt32 partIdx, SceBool visible, SceBool animated);
	void SetPocketControlsEnabled(SceBool enabled, SceBool animated);

	paf::ui::ButtonBase *GetNaviMenuButton(SceInt32 idx) const;
	paf::ui::Text *GetNaviMenuText(SceInt32 idx) const;
	void SetNaviMenuButtonEnabled(SceInt32 idx, SceBool enabled, SceBool animated);
	void SetCopyOkButtonEnabled(SceBool enabled, SceBool animated);
	void SetBackButtonEnabled(SceBool enabled);

	void UpdateMainMenuFocusMap(void);
	void UpdateCopyModeFocusMap(void);
	void UpdateAllFocusMaps(void);

	void SetInputHoldMask(SceBool hold, SceUInt8 mask);
	void UpdateShadowClip(void);
	void StartPocketSwitchAnim(void);

	paf::wstring FormatHeaderTitle(SceInt32 mode) const;
	SceInt32 LoadCardToSlot(SceInt32 slotIdx, SceInt32 cardIndex);

	void EnterMainModeInitial(void);
	void ReturnToMainMode(void);
	void EnterCopyMode(void);
	void ResetCopyModeAfterTransfer(void);

	void StopCopyArrowAnim(void);
	void StartCopyArrowAnim(void);
	void BeginTransferLock(void);

	void UpdateNaviTextForSlot(SceInt32 slotIdx);
	SceInt32 PerformCopyOverwrite(SceInt32 srcEntryIdx);
	void ConfirmDeleteEntry(SceInt32 entryIdx);

	void ShowReadErrorDialog(void);
	void ShowCopyErrorDialog(Ps1McBlockEntry *entry);
	void ShowNoFreeBlocksDialog(Ps1McBlockEntry *entry);
	void ShowOverwriteConfirmDialog(Ps1McBlockEntry *entry, SceInt32 srcEntryIdx);
	void ShowDeleteConfirmDialog(Ps1McBlockEntry *entry, SceInt32 entryIdx);
	void ShowDeleteErrorDialog(Ps1McBlockEntry *entry);

	static void ExecuteOverwriteTransfer(SceInt32 srcEntryIdx);
	static SceInt32 ExecuteCopyNewTransfer(SceInt32 srcEntryIdx);
	static float StartOverwriteShrinkAnim(void);
	static float StartDeleteAnimSequence(void);
	static void LockFocusForDuration(float durationMs);

	Ps1McSlotAnim *m_slots[2];					/* +0x00 */
	paf::string m_currentGameId;					/* +0x08 */
	SceInt32 m_activeSlotMode;					/* +0x14 */
	paf::ui::HandlerCB m_origBackCb;				/* +0x18 */
	void *m_origBackArg;						/* +0x1C */
	paf::ui::Widget *m_copyArrowLoc;				/* +0x20 */
	paf::ui::Widget *m_copyArrows[3];				/* +0x24 */
	paf::ui::Text *m_naviText;					/* +0x30 */
	paf::ui::Widget *m_naviMenuLoc;					/* +0x34 */
	paf::ui::Widget *m_naviCopyUiLoc;				/* +0x38 */
	paf::ui::Text *m_copyOkText;					/* +0x3C */
	paf::ui::ButtonBase *m_copyOkBtn;				/* +0x40 */
	paf::math::v4 m_copyOkBtnInitSize;				/* +0x48 */
	paf::ui::ButtonBase *m_closeBtn;				/* +0x58 */
	SceInt32 m_state;						/* +0x5C */
	SceInt16 m_targetBlockIdx;					/* +0x60 */
	SceInt32 m_importCardIndex;					/* +0x64 */
	SceInt32 m_activeDialogId;					/* +0x68 */
	SceUInt8 m_copyOverwritePending;				/* +0x6C */
	SceInt32 m_copySourceBlockIdx;					/* +0x70 */
	paf::ui::Widget *m_pocketLoc;					/* +0x74 */
	paf::ui::ButtonBase *m_pocketBtn;				/* +0x78 */
	paf::ui::Text *m_pocketText;					/* +0x7C */
	paf::ui::Widget *m_bigLoc;					/* +0x80 */
	paf::ui::Widget *m_bigWidgets[5];				/* +0x84 */
	paf::ui::Widget *m_bigWidgetsCopy[5];				/* +0x98 */
	paf::intrusive_ptr<paf::graph::Surface> m_card1Textures[2];	/* +0xAC */
	paf::ui::Widget *m_bigShadowBase;				/* +0xB4 */
	paf::math::rect m_shadowClipRect;				/* +0xB8 */
	paf::math::v4 m_bigOrigPos[5];					/* +0xC8 */
};

typedef char Ps1McMenuSizeCheck[sizeof(Ps1McMenu) == 280 ? 1 : -1];

/* Convenience wrappers used by other compat_dialog TUs */
inline void Ps1McMenuDestroy(void)
{
	Ps1McMenu::Destroy();
}

inline void Ps1McMenuOnResume(void)
{
	Ps1McMenu::CloseForPocketStation();
}

#endif /* COMPAT_DIALOG_PS1MC_MENU_H */
