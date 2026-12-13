#ifndef IME_PLUGIN_UNIT_OSK_COMMON_H
#define IME_PLUGIN_UNIT_OSK_COMMON_H

#include <stdint.h>
#include <std/string>
#include <job/job.h>
#include "ime_unit.h"
#include "ime_ui.h"
#include "ime_framework.h"
#include <widget/core/animlistener.h>

namespace paf {
namespace ui {
class Text;
}
}
#include "ime_candidate_list.h"
#include "ime_candidate_widget.h"

struct ImeBackendCreateParam {
	int backendId;
	ImeFrameworkInterface *framework;
	int mode;
};

ImeUnitKeyHandler *ImeCreateUnitKeyHandler(const ImeBackendCreateParam *param);
void ImeDestroyUnitKeyHandler(ImeUnitKeyHandler *handler);

class ImeNumberOverlayPanel : public ImePanelKeyHandler,
			      public ImeKeyFilter,
			      public ImeCandidateListener {
public:
	ImeNumberOverlayPanel(ImeUnitUi *ownerUi, ImePanelKeyHandler *keyHandler,
			      uint32_t languageId);
	virtual ~ImeNumberOverlayPanel();

	virtual void OnKeyPress(const ImeUnitEvent *ev);
	virtual void OnKeyRelease(const ImeUnitEvent *ev);
	virtual void OnKeyRepeat(const ImeUnitEvent *ev);
	/* an empty virtual Sony's vtable carries here, after the key handlers; nothing in the
	 * plugin calls it */
	virtual void OnPanelHook() {}

	virtual void OnCandidateDecided(int index, const ImeCandidateEntry *entry);
	virtual void OnCandidateModeChanged(bool expanded);

	virtual bool FilterKey(ImeKeyDesc *outDesc, const ImeKeyDesc *srcDesc);

	bool SetMode(int mode);
	void BuildPanels(int mode);
	__attribute__((noinline)) void RefreshCandidates();
	ImeUnitPanel *OpenOverlay();
	void CloseOverlay();
	int Toggle(uint32_t buttonTexId);

	int m_mode;
	uint32_t m_buttonTexId;
	bool m_fullWidthMode;
	bool m_page2;
	bool m_active;
	ImeUnitUi *m_ownerUi;
	ImePanelKeyHandler *m_keyHandler;
	ImeUnitPanel *m_panels[2];
	ImeUnitPanel *m_savedPanel;
	ImeCandidateListener *m_prevListener;
};

class SceImePredictionJobItem : public paf::job::JobItem {
public:
	SceImePredictionJobItem(ImeUnitUi *ownerUi, ImeUnitKeyHandler *keyHandler);
	virtual ~SceImePredictionJobItem();

	virtual void Cancel();
	virtual int Run();
	virtual void Finish(int result);

	ImeUnitUi *m_ownerUi;
	ImeUnitKeyHandler *m_keyHandler;
};

class OskSymbolUi : public ImeUnitUi, public ImePanelKeyHandler {
public:
	OskSymbolUi();
	virtual ~OskSymbolUi();

	virtual void OnFocusEnable() {}
	virtual void OnFocusDisable() {}
	virtual void OnActivate() {}
	virtual void OnDeactivate() {}
	virtual int Prepare();
	virtual void Release();
	virtual void OnOpen() {}
	virtual bool HasActiveSelection() { return false; }
	virtual int GetRequiredMemory() { return 0x400; }
	virtual int GetLanguageName(uint16_t *buf, int maxLen)
	{
		(void)buf;
		(void)maxLen;
		return 0;
	}

	virtual void OnKeyPress(const ImeUnitEvent *ev);
	virtual void OnKeyRelease(const ImeUnitEvent *ev);
	virtual void OnKeyRepeat(const ImeUnitEvent *ev) {}

private:
	ImeUnitPanel *m_panelRef;
};

class OskLatinUi : public ImeUnitUi,
		   public ImePanelKeyHandler,
		   public ImeKeyFilter,
		   public ImeCandidateListener {
public:
	OskLatinUi();
	virtual ~OskLatinUi();

	virtual void OnFocusEnable();
	virtual void OnFocusDisable();
	virtual void OnActivate();
	virtual void OnDeactivate();
	virtual int Prepare();
	virtual void Release();
	virtual void OnOpen();
	virtual void OnPreeditSubmitted();
	virtual void OnVisibleChanged(bool visible);
	virtual bool HasActiveSelection() { return false; }
	virtual int GetRequiredMemory() { return 0x3000; }
	virtual int GetLanguageName(uint16_t *buf, int maxLen);
	virtual void UpdateCandidateLayout(int mode);
	virtual int GetInputMethodMode() { return (m_subMode == 2) ? 1 : 0; }

	inline bool DispatchKeyRelease(const ImeUnitEvent *ev);
	virtual void OnKeyPress(const ImeUnitEvent *ev);
	virtual void OnKeyRelease(const ImeUnitEvent *ev);
	virtual void OnKeyRepeat(const ImeUnitEvent *ev);
	virtual void OnKeyLongPress(const ImeUnitEvent *ev)
	{
		if (ev->type == 65538)
			m_shift.UpdateOnLock();
	}

	virtual void OnCandidateDecided(int index, const ImeCandidateEntry *entry);
	virtual void OnCandidateModeChanged(bool expanded) { (void)expanded; }

	virtual bool FilterKey(ImeKeyDesc *outDesc, const ImeKeyDesc *srcDesc);

private:
	void UpdatePanelAndShiftVisuals();
	void StartPrediction();

	ImeShiftState m_shift;
	int m_subMode;
	ImeUnitKeyHandler *m_keyHandler;
	ImeNumberOverlayPanel *m_numberOverlay;
	ImeUnitPanel *m_lowerPanel;
	ImeUnitPanel *m_upperPanel;
	ImeUnitPanel *m_cyrillicLowerPanel;
	ImeUnitPanel *m_cyrillicUpperPanel;
	ImeUnitPanel *m_russianLowerPanel;
	ImeUnitPanel *m_russianUpperPanel;
};

class OskJapaneseMobileUi : public ImeUnitUi,
			    public ImePanelKeyHandler,
			    public ImeKeyFilter {
public:
	OskJapaneseMobileUi();
	virtual ~OskJapaneseMobileUi();

	virtual void OnFocusEnable();
	virtual void OnFocusDisable();
	virtual void OnActivate();
	virtual void OnDeactivate() {}
	virtual int Prepare();
	virtual void Release();
	virtual void OnOpen() {}
	virtual void OnPreeditSubmitted() {}
	virtual void OnVisibleChanged(bool visible);
	virtual bool HasActiveSelection() { return false; }
	virtual int GetRequiredMemory() { return 0x3000; }
	virtual int GetLanguageName(uint16_t *buf, int maxLen);
	virtual void UpdateCandidateLayout(int mode);

	virtual void OnKeyPress(const ImeUnitEvent *ev);
	virtual void OnKeyRelease(const ImeUnitEvent *ev);
	virtual void OnKeyRepeat(const ImeUnitEvent *ev) { (void)ev; }
	virtual void OnKeyLongPress(const ImeUnitEvent *ev)
	{
		if (ev->type == 65538)
			m_shift.UpdateOnLock();
	}
	/* an empty virtual Sony's vtable carries here, after the key handlers; nothing in the
	 * plugin calls it */
	virtual void OnPanelHook() {}

	virtual bool FilterKey(ImeKeyDesc *outDesc, const ImeKeyDesc *srcDesc);

private:
	__attribute__((noinline)) void UpdateShiftVisuals();

	ImeShiftState m_shift;
	ImeUnitKeyHandler *m_keyHandler;
	ImeNumberOverlayPanel *m_numberOverlay;
	ImeUnitPanel *m_primaryPanel;
	ImeUnitPanel *m_secondaryPanel;
};

class OskKoreanUi : public ImeUnitUi,
		    public ImePanelKeyHandler,
		    public ImeKeyFilter,
		    public ImeCandidateListener {
public:
	OskKoreanUi();
	virtual ~OskKoreanUi();

	virtual void OnFocusEnable();
	virtual void OnFocusDisable();
	virtual void OnActivate();
	virtual void OnDeactivate();
	virtual int Prepare();
	virtual void Release();
	virtual void OnOpen();
	virtual void OnPreeditSubmitted();
	virtual bool HasActiveSelection() { return false; }
	virtual int GetRequiredMemory() { return 0x3000; }
	virtual int GetLanguageName(uint16_t *buf, int maxLen);
	virtual void UpdateCandidateLayout(int mode);
	virtual int GetInputMethodMode() { return (m_subMode == 0) ? 1 : 0; }

	enum ReleaseAction { Done, InsertCharacter, UpdatePrediction };
	inline ReleaseAction DispatchKeyRelease(const ImeUnitEvent *ev, ImeCandidateView *cand);
	virtual void OnKeyPress(const ImeUnitEvent *ev);
	virtual void OnKeyRelease(const ImeUnitEvent *ev);
	virtual void OnKeyRepeat(const ImeUnitEvent *ev) {}
	virtual void OnKeyLongPress(const ImeUnitEvent *ev)
	{
		if (ev->type == 65538)
			m_shift.UpdateOnLock();
	}

	virtual void OnCandidateDecided(int index, const ImeCandidateEntry *entry);
	virtual void OnCandidateModeChanged(bool expanded) { (void)expanded; }

	virtual void StartPrediction();

	virtual bool FilterKey(ImeKeyDesc *outDesc, const ImeKeyDesc *srcDesc);

private:
	void UpdatePanelAndShiftVisuals();

	int m_subMode;
	ImeShiftState m_shift;
	ImeUnitPanel *m_hangulLowerPanel;
	ImeUnitPanel *m_hangulUpperPanel;
	ImeUnitPanel *m_latinLowerPanel;
	ImeUnitPanel *m_latinUpperPanel;
	ImeNumberOverlayPanel *m_numberOverlay;
	ImeUnitKeyHandler *m_keyHandler;
};

class OskChineseUi : public ImeUnitUi,
		     public ImePanelKeyHandler,
		     public ImeKeyFilter,
		     public ImeCandidateListener {
public:
	OskChineseUi();
	virtual ~OskChineseUi();

	virtual void OnFocusEnable();
	virtual void OnFocusDisable();
	virtual void OnActivate();
	virtual void OnDeactivate();
	virtual int Prepare();
	virtual void Release();
	virtual void OnOpen();
	virtual void OnPreeditSubmitted();
	virtual bool HasActiveSelection() { return true; }
	virtual int GetRequiredMemory() { return 0x3000; }
	virtual int GetLanguageName(uint16_t *buf, int maxLen);
	virtual void UpdateCandidateLayout(int mode);
	virtual int GetInputMethodMode() { return (m_mode != 4) ? 1 : 0; }

	inline bool DispatchKeyPress(const ImeUnitEvent *ev);
	inline bool DispatchChineseKeyRelease(const ImeUnitEvent *ev);
	virtual void OnKeyPress(const ImeUnitEvent *ev);
	virtual void OnKeyRelease(const ImeUnitEvent *ev);
	virtual void OnKeyRepeat(const ImeUnitEvent *ev);
	virtual void OnKeyLongPress(const ImeUnitEvent *ev)
	{
		if (ev->type == 65538)
			m_shift.UpdateOnLock();
	}

	virtual void OnCandidateDecided(int index, const ImeCandidateEntry *entry);
	virtual void OnCandidateModeChanged(bool expanded);

	virtual bool FilterKey(ImeKeyDesc *outDesc, const ImeKeyDesc *srcDesc);

private:
	__attribute__((noinline)) int ResolveInputMode() const;
	void UpdatePanelAndShiftVisuals();
	void StartPrediction();
	void UpdateSpaceButtonTexture();
	void PrepareCangjiePanels();
	void PreparePinyinPanels();
	void PrepareZhuyinPanels();
	void PrepareOtherTwPanels();
	void HandleChineseKeyRelease(const ImeUnitEvent *ev);
	void HandleLatinKeyRelease(const ImeUnitEvent *ev);
	__attribute__((noinline)) void HandleUrlKeyRelease(const ImeUnitEvent *ev);
	void SwitchLatinInputMode();
	bool SwitchUrlInputMode();
	void ToggleNumberOverlay();
	bool InsertUrlKeyChar(int code);
	bool HandleUrlSpace(uint16_t ch);

	int m_mode;
	ImeShiftState m_shift;
	SceUInt32 m_savedInputType;
	ImeUnitPanel *m_panels[4];
	ImeNumberOverlayPanel *m_numberOverlay;
	ImeUnitKeyHandler *m_keyHandler;
	bool m_predictionActive;
};

class OskJapaneseQwertyUi : public ImeUnitUi,
			    public ImePanelKeyHandler,
			    public ImeKeyFilter,
			    public ImeCandidateListener {
public:
	OskJapaneseQwertyUi();
	virtual ~OskJapaneseQwertyUi();

	virtual void OnFocusEnable();
	virtual void OnFocusDisable();
	virtual void OnActivate();
	virtual void OnDeactivate();
	virtual int Prepare();
	virtual void Release();
	virtual void OnOpen();
	virtual void OnPreeditSubmitted();
	virtual bool HasActiveSelection() { return true; }
	virtual int GetRequiredMemory() { return 0x3000; }
	virtual int GetLanguageName(uint16_t *buf, int maxLen);
	virtual void UpdateCandidateLayout(int mode);
	virtual int GetInputMethodMode() { return (m_mode == 0 || m_mode == 2) ? 1 : 0; }

	inline bool DispatchKeyPress(const ImeUnitEvent *ev);
	inline bool DispatchQwertyKanaRelease(const ImeUnitEvent *ev);
	inline bool DispatchFlickKanaRelease(const ImeUnitEvent *ev);
	virtual void OnKeyPress(const ImeUnitEvent *ev);
	virtual void OnKeyRelease(const ImeUnitEvent *ev);
	virtual void OnKeyRepeat(const ImeUnitEvent *ev);
	virtual void OnKeyLongPress(const ImeUnitEvent *ev)
	{
		if (ev->type == 65538)
			m_shift.UpdateOnLock();
	}

	virtual void OnCandidateDecided(int index, const ImeCandidateEntry *entry);
	virtual void OnCandidateModeChanged(bool expanded);

	virtual bool FilterKey(ImeKeyDesc *outDesc, const ImeKeyDesc *srcDesc);

private:
	void UpdatePanelAndShiftVisuals();
	void StartPrediction();
	void DispatchConversionText(int keycode);
	void HandleQwertyKanaRelease(const ImeUnitEvent *ev);
	void HandleRomajiOrLatinRelease(const ImeUnitEvent *ev);
	__attribute__((noinline)) void DispatchKanaRelease(const ImeUnitEvent *ev);
	void HandleFlickKanaRelease(const ImeUnitEvent *ev);
	void HandleKeyboardRelease(const ImeUnitEvent *ev);

	int m_mode;
	ImeShiftState m_shift;
	SceUInt32 m_savedInputType;
	ImeUnitPanel *m_panels[4];
	ImeNumberOverlayPanel *m_numberOverlay;
	ImeUnitKeyHandler *m_keyHandler;
	bool m_predictionActive;
	uint16_t m_lastCycleChar;
	uint32_t m_lastReleasedKey;
};

class OskHidUi : public ImeUnitUi,
		 public ImePanelKeyHandler,
		 public ImePanelButtonVisitorBase {
public:
	struct AnimTick {
		float t;
		int phase;
	};

	class SpringAnimListener : public paf::ui::AnimListener {
	public:
		SpringAnimListener(OskHidUi *owner, paf::Timer *t, paf::ui::Widget *w,
				   int phase, ImeAnimFinishCallback *next)
			: paf::ui::AnimListener(t, w, NULL, NULL, NULL),
			  m_owner(owner), m_phase(phase), m_next(next)
		{
		}

		virtual ~SpringAnimListener() {}

		virtual void OnTick(void *tick_context, void *user_context)
		{
			(void)tick_context;
			(void)user_context;
			AnimTick tick;
			tick.t = TimerProgress(m_timer);
			tick.phase = m_phase;
			if (tick.phase == 0) {
				ImeForEachPanelButton(m_owner->m_panel, m_owner, &tick);
				paf::math::v4 pos(0.0f, 0.0f, 0.0f, 1.0f);
				m_widget->SetPos(pos);
			} else {
				float progress = TimerProgress(m_timer);
				float depth = m_timer->m_mapped_x;
				ImeForEachPanelButton(m_owner->m_panel, m_owner, &tick);
				float alpha = 1.0f - progress * 3.2f;
				if (alpha < 0.0f)
					alpha = 0.0f;
				m_widget->SetMetaAlpha(alpha);
				paf::math::v4 pos(0.0f, 0.0f, depth, 1.0f);
				m_widget->SetPos(pos);
			}
		}

		virtual void OnFinish(void *tick_context, void *user_context)
		{
			(void)tick_context;
			(void)user_context;
			if (m_phase == 0) {
				m_widget->SetMetaAlpha(1.0f);
				paf::math::v4 pos(0.0f, 0.0f, 0.0f, 1.0f);
				m_widget->SetPos(pos);
			} else {
				m_widget->SetMetaAlpha(0.0f);
				paf::math::v4 pos(0.0f, 0.0f, 0.0f, 1.0f);
				m_widget->SetPos(pos);
				m_next->OnFinish(0);
			}
		}

		static float TimerProgress(const paf::Timer *timer)
		{
			float progress = 0.0f;
			if (timer->m_state != paf::Timer::State_Standby)
				progress = timer->m_curr * timer->m_total_inv;
			return progress;
		}

		OskHidUi *m_owner;
		int m_phase;
		ImeAnimFinishCallback *m_next;
	};

	OskHidUi();
	virtual ~OskHidUi();

	virtual void OnFocusEnable()
	{
		m_digitCount = 0;
	}
	virtual void OnFocusDisable() {}
	virtual void OnActivate()
	{
		m_framework->SetEnableKeyInput(false);
		m_confirmed = false;
		m_digitCount = 0;
	}
	virtual void OnDeactivate() {}
	virtual int Prepare();
	virtual void Release();
	virtual void OnOpen() {}
	virtual bool HasActiveSelection() { return false; }
	virtual int GetRequiredMemory() { return 0x400; }
	virtual int GetLanguageName(uint16_t *buf, int maxLen)
	{
		(void)buf;
		(void)maxLen;
		return 0;
	}
	virtual void BeginOpenAnimation(paf::ui::Widget *widget);
	virtual void BeginCloseAnimation(paf::ui::Widget *widget, ImeAnimFinishCallback *next);

	virtual void OnKeyPress(const ImeUnitEvent *ev);
	virtual void OnKeyLongPress(const ImeUnitEvent *ev);
	virtual void OnKeyRelease(const ImeUnitEvent *ev);
	virtual void OnKeyRepeat(const ImeUnitEvent *ev) { (void)ev; }

	virtual void Visit(ImeButton *button, void *userData);

private:
	__attribute__((noinline)) void IncrementPinDot();
	__attribute__((noinline)) void DecrementPinDot();
	__attribute__((noinline)) void UpdateButtonAnim(ImeButton *btn, float t);
	__attribute__((noinline)) void UpdateButtonScatterAnim(ImeButton *btn, float t);
	__attribute__((noinline)) void UpdateButtonSlideAnim(ImeButton *btn, float t);

	ImeUnitPanel *m_pinPanel;
	int m_digitCount;
	bool m_confirmed;
	paf::ui::Text *m_promptText;
};

static inline void ImeEnqueuePredictionJob(ImeUnitUi *ownerUi, ImeUnitKeyHandler *keyHandler)
{
	ImeCandidateView *cand = ImeGetCandidateView();
	paf::job::JobQueue *jq = cand->GetPredictionJobQueue();
	jq->CancelAllItems();
	paf::common::SharedPtr<paf::job::JobItem> job(
		new (ImeGetHeap()) SceImePredictionJobItem(ownerUi, keyHandler));
	jq->Enqueue(job);
}

static inline void ImeCancelAndClearCandidates()
{
	ImeCandidateView *cand = ImeGetCandidateView();
	if (cand != NULL) {
		cand->ClearEntries();
		cand->ClearCandidateSelection();
	}
	ImeGetCandidateView()->GetPredictionJobQueue()->CancelAllItems();
}

#endif
