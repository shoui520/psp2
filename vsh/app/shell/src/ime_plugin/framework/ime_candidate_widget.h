#ifndef IME_PLUGIN_FRAMEWORK_IME_CANDIDATE_WIDGET_H
#define IME_PLUGIN_FRAMEWORK_IME_CANDIDATE_WIDGET_H

#include <stdint.h>
#include <std/string>
#include <widget/w_plane.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_scroll_bar.h>
#include "ime_unit.h"
#include "ime_ui.h"
#include "ime_symbols.h"

class ImeButton;
class ImeCandidateList;
struct ImeCandidateEntry;
class ImeLangIndicatorPlane;
class ImeKeyPreviewPlane;
class ImeKeyboardToggleButton;
class ImeCandidatePanel;

/* the candidate view's interface: every method pure, its destructor inline (vtable 0x8106EB3C in
   3.65 CEX; name ours) */
class ImeCandidateViewInterface {
public:
	virtual void ApplyLayout(int mode) = 0;
	virtual int GetLayoutMode() = 0;
	virtual paf::job::JobQueue *GetPredictionJobQueue() = 0;
	virtual void SetPredictionPriority(int mode) = 0;
	virtual paf::ui::Widget *GetCandidatePanelWidget() = 0;
	virtual void SetMode(int mode) = 0;
	virtual int GetOpenCloseState() = 0;
	virtual int GetAnimState() = 0;
	virtual ImeCandidateListener *SetCandidateListener(ImeCandidateListener *listener) = 0;
	virtual void ShowCandidates() = 0;
	virtual void ClearEntries() = 0;
	virtual void SelectNext() = 0;
	virtual void SelectPrev() = 0;
	virtual void JumpToPrefix(const paf::wstring *prefix) = 0;
	virtual void DecideCurrent() = 0;
	virtual void ClearCandidateSelection() = 0;
	virtual bool HasCandidateSelection() = 0;
	virtual void SetSourceList(ImeCandidateList *list) = 0;
	virtual void OpenSymbolList(const uint16_t *symbols, int count) = 0;
	virtual void CloseSymbolList() = 0;
	virtual void AddEntry(const ImeCandidateEntry &entry) = 0;
	virtual void SyncExpandedFocus() = 0;
	virtual void ResetPage() = 0;
	virtual void ShowKeyPreview(int previewAnchor,
				    const paf::intrusive_ptr<paf::graph::Surface> &surf,
				    float x, float y) = 0;
	virtual void HideKeyPreview() = 0;
	virtual void SetActive(bool active) = 0;
	virtual void ShowLanguageIndicator(uint32_t count) = 0;
	virtual void HideLanguageIndicator() = 0;
	virtual void SetHeaderTitle(const uint16_t *title, int highlightIdx) = 0;
	virtual bool CanClosePanel() = 0;
	virtual void ShowKeyboardToggleButton(const uint16_t *label) = 0;
	virtual void HideKeyboardToggleButton(float duration = 0.0f, float delay = 0.0f) = 0;
	virtual ~ImeCandidateViewInterface()
	{
	}
};

class ImeCandidateView : public ImeCandidateViewInterface {
public:
	static ImeCandidateView *Create(paf::ui::Widget *scene, paf::ui::EventListener *listener);
	static void Destroy();
	static ImeCandidateView *GetInstance();

	virtual void ApplyLayout(int mode);
	virtual int GetLayoutMode();
	virtual paf::job::JobQueue *GetPredictionJobQueue();
	virtual void SetPredictionPriority(int mode);
	virtual paf::ui::Widget *GetCandidatePanelWidget();
	virtual void SetMode(int mode);
	virtual int GetOpenCloseState();
	virtual int GetAnimState();
	virtual ImeCandidateListener *SetCandidateListener(ImeCandidateListener *listener);
	virtual void ShowCandidates();
	virtual void ClearEntries();
	virtual void SelectNext();
	virtual void SelectPrev();
	virtual void JumpToPrefix(const paf::wstring *prefix);
	virtual void DecideCurrent();
	virtual void ClearCandidateSelection();
	virtual bool HasCandidateSelection();
	virtual void SetSourceList(ImeCandidateList *list);
	virtual void OpenSymbolList(const uint16_t *symbols, int count);
	virtual void CloseSymbolList();
	virtual void AddEntry(const ImeCandidateEntry &entry);
	virtual void SyncExpandedFocus();
	virtual void ResetPage();
	virtual void ShowKeyPreview(int previewAnchor,
				    const paf::intrusive_ptr<paf::graph::Surface> &surf,
				    float x, float y);
	virtual void HideKeyPreview();
	virtual void SetActive(bool active);
	virtual void ShowLanguageIndicator(uint32_t count);
	virtual void HideLanguageIndicator();
	virtual void SetHeaderTitle(const uint16_t *title, int highlightIdx);
	virtual bool CanClosePanel();
	virtual void ShowKeyboardToggleButton(const uint16_t *label);
	virtual void HideKeyboardToggleButton(float duration = 0.0f, float delay = 0.0f);
	virtual ~ImeCandidateView();

	void InitScene(paf::ui::Widget *scene);
	void CreateKeyPreview(paf::ui::Widget *scene);
	void UpdateRect(uint32_t *outRect, int mode);
	void ShowButtonGroup(int mode);
	void SetKeyboardActive(bool active);

	ImeCandidateList *m_sourceList;
	paf::ui::EventListener *m_eventListener;
	ImeLangIndicatorPlane *m_langIndicator;
	ImeCandidatePanel *m_panel;
	ImeCandidatePanel *m_symbolPanel;
	ImeKeyboardToggleButton *m_kbdToggleBtn;
	paf::ui::Widget *m_scene;
	paf::ui::Text *m_headerText;
	ImeKeyPreviewPlane *m_keyPreview;
	paf::ui::Text *m_titleText;
	uint32_t m_modeTexId;
	paf::ui::Text *m_subHeaderText;
	int m_layoutMode;
	int m_openCloseState;
	ImeUnitEventListener *m_unitListener;

private:
	static ImeCandidateView *s_instance;
};

class ImeCandidateButton;
class ImeScrollView;

class ImeCandidatePanel : public paf::ui::Plane, public ImePanelButtonVisitorBase {
public:
	ImeCandidatePanel(paf::ui::Widget *parent, paf::ui::Widget *titleWidget,
			  uint16_t candCap, uint16_t symCap);
	virtual ~ImeCandidatePanel();

	virtual void EnableFocusEvent(bool on_off);
	virtual bool IsInherit(const char *type) const;
	virtual char *GetTypeName() const;
	virtual void Update();

	virtual void Visit(ImeButton *button, void *userData);

	paf::graph::TextObj *GetSlotTextObj(uint32_t idx) const;
	uint32_t GetSlotExtra(uint32_t idx) const;
	void ShowBarOnly();
	void HideWithSlide();
	void ShowWithSlide();
	void AddCandidate(const ImeCandidateEntry &entry);
	int32_t LayoutRows(bool wrap, bool applyPos);
	void UpdateRowSeparators(float totalH);
	void SyncScrollBarMetrics(float totalH);
	void RebuildLayout();
	int32_t LayoutExpanded();
	void ApplyEntryStyle(int styleKind, int32_t index);
	void HideExpandPanel();
	bool HasEntries() const;
	bool HasSelection() const;
	void ResetSelection();
	void ReleaseAllFocus(int mode);
	void ClearAll();
	void TrimDuplicateSymbols();
	void DuplicateHalfCandidates();
	void SetDisplayMode(int mode);
	int Collapse();
	void HideAndClear();
	void ResetEntriesImmediate();
	int32_t ScrollToCandidate(int32_t index, int dir);
	void MoveSelection(int dir, const paf::wstring *prefix);
	void DecideSelected();
	void ApplyModeAndExpand(int mode);
	void SetOverlayMode(int mode);
	int32_t FindVisibleCandidateIndex(int mode);
	void HandleFocusEnter();
	void SyncExpandedFocus();
	void FocusFirstOrReturn();
	int32_t CountRowsBefore(int index) const;
	void HandleMoreFocusMove();
	void MoveRowUp();
	void MoveRowDown();
	void MoveCandidateFocus(bool prev);
	void MoveCandidateFocusLinear(bool prev);
	void UpdateSeparatorCenter();
	int WrapHorizontalScroll();
	void HandleHorizontalDrag();
	int32_t MeasureCandidateSlots(uint32_t targetCount);
	void PrepareHiddenSlots();
	void FinalizeReveal(bool scrollable);

	ImeCandidateListener *m_listener;
	ImeCandidateButton *m_buttonsContainer;
	ImeScrollView *m_scrollView;
	paf::ui::Button *m_expandButton;
	paf::ui::Button *m_collapseButton;
	paf::ui::Plane *m_symLeftSep;
	paf::ui::Plane *m_pressHighlight;
	paf::ui::Plane *m_expandPanel;
	paf::ui::ScrollBarTouch *m_scrollBar;
	paf::intrusive_ptr<paf::graph::Surface> m_lineSepSurface;
	paf::ui::Widget *m_titleWidget;
	paf::math::v2 m_lastPressPos;
	uint8_t m_pageDirLock;
	uint8_t m_displayMode;
	int32_t m_fadeTimerTicks;
	bool m_needsResetOnShow;
	bool m_isSymbolMode;
	bool m_hasEntries;
	bool m_draggingScrollBar;
	uint32_t m_entryCount;
	uint32_t m_measuredCount;
	int32_t m_selectedIndex;
	uint16_t m_candCap;
	uint16_t m_symCap;
	paf::ui::Button *m_focusHighlightBtn;
	int32_t m_focusIndex;
	paf::ui::Button *m_moreScrollBtn;
};

#endif
