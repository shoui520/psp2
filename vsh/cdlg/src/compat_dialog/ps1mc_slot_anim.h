/*
 * SceCompatDialogPlugin: PS1 memory card block grid & card-roll animations
 * (0x8103467C..0x8103B7F8).
 */
#ifndef COMPAT_DIALOG_PS1MC_SLOT_ANIM_H
#define COMPAT_DIALOG_PS1MC_SLOT_ANIM_H

#include <scetypes.h>
#include <std/string>
#include <std/memory>
#include <graphics/surface/surface.h>
#include <math/math.h>
#include <widget/core/widget.h>
#include <widget/w_button_base.h>
#include <widget/w_text.h>
#include "ps1mc_data_manager.h"

class Ps1McBlockView {
public:
	explicit Ps1McBlockView(paf::ui::Widget *widget);
	~Ps1McBlockView();

	void Reset(void);
	void UpdateIconFrame(void);
	void StepMove(void);
	void SetIcons(paf::intrusive_ptr<paf::graph::Surface> *icons, SceInt32 animType);
	void CopyFrom(const Ps1McBlockView &other);
	void StartSlideFrom(const paf::math::v4 &fromWorldPos);

	paf::ui::Widget *GetWidget(void) const;

	paf::ui::Widget *m_widget;						/* +0x00 */
	paf::intrusive_ptr<paf::graph::Surface> m_icons[kPs1McIconFrames];	/* +0x04 */
	SceUInt8 m_moving;							/* +0x10 */
	paf::math::v4 m_basePos;						/* +0x18 */
	paf::math::v4 m_offset;							/* +0x28 */
	SceUInt8 m_hiddenPending;						/* +0x38 */
	SceInt32 m_animType;							/* +0x3C */
};

typedef char Ps1McBlockViewSizeCheck[sizeof(Ps1McBlockView) == 64 ? 1 : -1];

class Ps1McBlockEntry {
public:
	Ps1McBlockEntry(const paf::string &name, const paf::string &title,
		SceInt16 blockCount,
		paf::intrusive_ptr<paf::graph::Surface> icon0,
		paf::intrusive_ptr<paf::graph::Surface> icon1,
		paf::intrusive_ptr<paf::graph::Surface> icon2,
		SceInt32 animType, SceUInt8 isPocketStation);

	paf::string GetName(void) const;
	paf::string GetTitle(void) const;
	SceInt16 GetBlockCount(void) const;
	paf::intrusive_ptr<paf::graph::Surface> *GetIcons(void);
	SceInt32 GetAnimType(void) const;

	paf::string m_name;							/* +0x00 */
	paf::string m_title;							/* +0x0C */
	SceInt16 m_blockCount;							/* +0x18 */
	paf::intrusive_ptr<paf::graph::Surface> m_icons[kPs1McIconFrames];	/* +0x1C */
	SceInt32 m_animType;							/* +0x28 */
	SceUInt8 m_isPocketStation;						/* +0x2C */
};

typedef char Ps1McBlockEntrySizeCheck[sizeof(Ps1McBlockEntry) == 48 ? 1 : -1];

class Ps1McSlotAnim {
public:
	typedef void (*MoveFinishCallback)(void);
	typedef void (*BlockTouchCallback)(SceInt32 slotIdx, SceInt32 blockIdx, SceBool cursorOn);
	typedef void (*BlockFocusCallback)(SceInt32 slotIdx, SceInt32 blockIdx);
	typedef void (*ArrowTouchCallback)(SceInt32 slotIdx, SceInt32 dir);
	typedef void (*ArrowFocusCallback)(SceInt32 slotIdx, SceInt32 dir);
	typedef void (*RollSwapCallback)(SceInt32 slotIdx, SceInt32 param);
	typedef void (*CardSwapCallback)(SceInt32 slotIdx, SceInt32 param);

	Ps1McSlotAnim(SceInt32 slotIndex, const paf::string &cardName,
		const paf::string &gameId, SceInt32 cardType);
	~Ps1McSlotAnim();

	static void ResetBlockViewArrays(void);
	static void InitStaticState(void);
	static void InitBlockViews(void);
	static void TermBlockViews(void);
	static void SetMoveFinishCallback(MoveFinishCallback cb);
	static void StartIconAnimTimer(void);
	static void StopIconAnimTimer(void);
	static void StartMoveAnimTimer(void);
	static void SetMoveContainerVisible(SceBool visible);
	static void AttachMoveContainer(SceInt32 target);
	static Ps1McBlockView *GetMoveBlockView(SceInt32 idx);

	static void SetBlockTouchCallback(BlockTouchCallback cb);
	static void SetBlockFocusCallback(BlockFocusCallback cb);
	static void SetArrowTouchCallback(ArrowTouchCallback cb);
	static void SetArrowFocusCallback(ArrowFocusCallback cb);
	static void SetRollSwapCallback(RollSwapCallback cb);
	static void SetCardSwapCallback(CardSwapCallback cb);

	void ResetCard(const paf::string &cardName, const paf::string &gameId, SceInt32 cardType);
	void LoadSlotData(const Ps1McSlotData &data);
	SceInt32 ExportSlotData(Ps1McSlotData &outData);

	void SetTouchEnabled(SceBool enabled);
	SceInt32 ClearSelection(void);
	void SetTitleAutoScroll(SceBool enable);
	void SetRollUiVisible(SceBool visible);
	void SetBlocksVisible(SceBool visible);
	void SetInputHold(SceBool hold);

	paf::ui::Widget *GetRootLoc(void) const;
	Ps1McBlockEntry *GetEntry(SceInt32 idx) const;
	Ps1McBlockView *GetBlockView(SceInt32 idx) const;
	SceInt16 GetBlockEntryIndex(SceInt32 blockIdx) const;
	SceInt32 GetFreeBlockCount(void) const;
	void SelectEntry(SceInt32 entryIdx);
	SceInt16 GetSelectedEntry(void) const;

	SceInt32 FindEntryByName(SceInt32 *outIdx, const paf::string &name) const;
	SceInt32 FindFirstBlockOfEntry(SceInt32 *outBlockIdx, SceInt16 entryIdx) const;

	SceInt32 AddEntry(const paf::string &name, const paf::string &title, SceInt16 blockCount,
		paf::intrusive_ptr<paf::graph::Surface> *icon0,
		paf::intrusive_ptr<paf::graph::Surface> *icon1,
		paf::intrusive_ptr<paf::graph::Surface> *icon2,
		SceInt32 animType, SceUInt8 isPocketStation);
	SceInt32 AddEntryCopy(const Ps1McBlockEntry &src, SceUInt8 hideNewBlocks);
	SceInt32 OverwriteEntry(const Ps1McBlockEntry &src, SceBool useNewIcons);
	SceInt32 CopyOrOverwriteEntry(const Ps1McBlockEntry &src);

	void CompactBlocksLeft(void);
	SceInt32 DeleteEntryAndCompact(SceInt32 entryIdx);
	SceInt32 ShiftBlocksRightAfter(SceInt32 entryIdx, SceInt32 shiftCount);
	SceInt32 StartShrinkExcessBlocksAnim(SceInt32 entryIdx, SceInt32 count);
	SceInt32 StartDeleteEntryAnim(SceInt32 entryIdx);

	SceBool StartRollAnim(SceInt32 dir, SceInt32 param);
	SceBool StartCardSwapAnim(SceInt32 param);
	SceBool IsIdle(void) const;

	void RemoveEntryAt(SceInt32 entryIdx);
	void AllocateBlocksForEntry(SceInt16 entryIdx, SceInt16 count,
		paf::intrusive_ptr<paf::graph::Surface> *icons,
		SceInt32 animType, SceUInt8 hideBlocks);
	void AllocateBlocksForOverwrite(SceInt16 entryIdx, SceInt16 oldCount, SceInt16 newCount,
		paf::intrusive_ptr<paf::graph::Surface> *icons, SceInt32 animType);

	paf::intrusive_ptr<paf::graph::Surface> LoadCardIconTexture(SceInt32 cardType);

	paf::string BuildTouchWidgetName(SceInt16 idx) const;
	paf::string BuildSelectionWidgetName(SceInt16 idx) const;
	paf::string BuildRootLocName(void) const;
	paf::string BuildTrayLocName(void) const;
	paf::string BuildRollUiLocName(void) const;
	paf::string BuildRollArrowName(SceInt32 dir) const;
	paf::string BuildRollArrowShadowName(SceInt32 dir) const;
	paf::string BuildBlocksLocName(void) const;
	paf::string BuildTitleLocName(void) const;
	paf::string BuildTitleAnimLocName(void) const;
	paf::string BuildTitleNameWidgetName(void) const;
	paf::string BuildTitleIconWidgetName(void) const;
	paf::string BuildTitleAnimNameWidgetName(void) const;
	paf::string BuildTitleAnimIconWidgetName(void) const;

	Ps1McBlockView *m_blockViews[kPs1McMaxBlocks];		/* +0x000 */
	Ps1McBlockEntry *m_entries[kPs1McMaxBlocks];		/* +0x03C */
	SceInt32 m_slotIndex;					/* +0x078 */
	paf::string m_slotPrefix;				/* +0x07C */
	paf::string m_cardName;					/* +0x088 */
	paf::string m_gameId;					/* +0x094 */
	SceInt32 m_cardType;					/* +0x0A0 */
	SceInt16 m_blockToEntry[kPs1McMaxBlocks];		/* +0x0A4 */
	paf::ui::Widget *m_rootLoc;				/* +0x0C4 */
	paf::ui::Widget *m_selectionWidgets[kPs1McMaxBlocks];	/* +0x0C8 */
	paf::ui::ButtonBase *m_touchButtons[kPs1McMaxBlocks];	/* +0x104 */
	paf::ui::Widget *m_trayLoc;				/* +0x140 */
	paf::ui::Widget *m_rollUiLoc;				/* +0x144 */
	paf::ui::ButtonBase *m_rollArrowBtn[2];			/* +0x148 */
	paf::ui::Widget *m_rollArrowShadow[2];			/* +0x150 */
	paf::ui::Widget *m_blocksLoc;				/* +0x158 */
	paf::ui::Widget *m_titleLoc;				/* +0x15C */
	paf::ui::Text *m_titleName;				/* +0x160 */
	paf::ui::Widget *m_titleIcon;				/* +0x164 */
	paf::ui::Widget *m_titleAnimLoc;			/* +0x168 */
	paf::ui::Text *m_titleAnimName;				/* +0x16C */
	paf::ui::Widget *m_titleAnimIcon;			/* +0x170 */
	SceInt16 m_selectedEntry;				/* +0x174 */
	SceInt32 m_animState;					/* +0x178 */
	paf::math::v4 m_savedTrayPos;				/* +0x180 */
	SceInt32 m_rollDir;					/* +0x190 */
	SceInt32 m_rollParam;					/* +0x194 */
	SceInt32 m_cardSwapParam;				/* +0x198 */
};

typedef char Ps1McSlotAnimSizeCheck[sizeof(Ps1McSlotAnim) == 416 ? 1 : -1];

#endif /* COMPAT_DIALOG_PS1MC_SLOT_ANIM_H */
