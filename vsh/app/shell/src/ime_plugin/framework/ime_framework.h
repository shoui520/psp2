#ifndef IME_PLUGIN_FRAMEWORK_IME_FRAMEWORK_H
#define IME_PLUGIN_FRAMEWORK_IME_FRAMEWORK_H

#include <stdint.h>
#include <std/list>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <plugin.h>
#include <inputdevice/inputlistener.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <ime/ime.h>
#include "ime_unit.h"
#include "ime_candidate_list.h"
#include "ime_symbols.h"

namespace paf {
namespace memory {
class HeapAllocator;
}
}

class ImeUnitPool;
class ImeUiController;
class ImeHid;
class ImeCandidateView;

class ImeFuzzyCharFilter {
public:
	explicit ImeFuzzyCharFilter(int layoutMode) : m_layoutMode(layoutMode)
	{
	}

	virtual ~ImeFuzzyCharFilter()
	{
	}

	virtual void BuildForPreedit(const ImeString &preedit) = 0;
	virtual void *GetTable() = 0;

	int m_layoutMode;
};

class ImeDictionaryBase {
public:
	virtual ~ImeDictionaryBase() {}
	virtual void BeginLookup(const ImeString &reading) = 0;
	virtual int NextCandidate(void *outResult, ImeString *outStr, bool checkDup) = 0;
	virtual int LearnWord(const ImeString &reading, const ImeString &surface, bool flag) = 0;
	virtual int ConfirmCandidate(void *wordResult, bool learned) = 0;
	virtual int BeginGetWords() = 0;
	virtual int GetNextWord(void *outWord) = 0;
	virtual int AddWord(void *word) = 0;
	virtual int DeleteWord(void *word) = 0;
	virtual int ReplaceWord(void *oldWord, void *newWord) = 0;
	virtual int FlushSync() = 0;
	virtual uint32_t GetActiveMode() = 0;
	virtual int SetMode(int mode) = 0;
	virtual void *SetStatusCallback(void *cb) = 0;
	virtual void SetSearchType(uint16_t type) = 0;
	virtual void SetLimits(uint16_t maxCand, uint16_t maxLen) = 0;
	virtual void ClearLearningFilter(uint16_t type) = 0;
	virtual void OnUpdate() = 0;
	virtual void Close() = 0;

	uint32_t m_dicId;
	uint32_t m_flags;
};

class ImeKeyListener {
public:
	ImeKeyListener();
	virtual ~ImeKeyListener();

	void SendEvent(int id, const uint16_t *str, uint32_t caret);
	void SendStructEvent(int id, const uint32_t *rect);
	void SendSimpleEvent(int id);
	void SendKeycodeEvent(int id, uint8_t keycode);
	void ClearEvents();

	ImePluginEventListener *m_listener;
};

/* Base abstract host interface (0x8106da4c, 37 slots) */
class ImeFrameworkInterface {
public:
	virtual void OnBackspace() = 0;
	virtual void OnSpace() = 0;
	virtual void OnClear() = 0;
	virtual void OnDelete() = 0;
	virtual void OnDeleteToStart() = 0;
	virtual void OnCaretMove(int dir) = 0;
	virtual void OnInsertChar(uint16_t ch) = 0;
	virtual void CommitAndInsertString(const uint16_t *str) = 0;
	virtual int SetPreedit(const uint16_t *str) = 0;
	virtual int SetPreeditStr(const ImeString &str) = 0;
	virtual int UpdatePreedit(const ImeString &str, unsigned int caret) = 0;
	virtual int SetPreeditCaret(const uint16_t *str, unsigned int caret) = 0;
	virtual ImeString *GetPreedit() = 0;
	virtual uint32_t GetPreeditCaret() = 0;
	virtual int InsertPreeditChar(uint16_t ch, uint8_t flags) = 0;
	virtual int InsertPreeditString(const uint16_t *str, uint8_t moveCaret) = 0;
	virtual void OnEnterKey() = 0;
	virtual void OnSubmit() = 0;
	virtual int CommitCurrent() = 0;
	virtual bool IsAssistanceEnabled() = 0;
	virtual ImeCandidateList *SetActiveCandidateList(int index) = 0;
	virtual int LoadUnitDictionary(ImeDictionaryBase **outDic, int dicId, int reqFlags,
				       int mode) = 0;
	virtual ImeSymbols *GetSymbols() = 0;
	virtual bool IsKeyInputActive() = 0;
	virtual bool CheckSdkVersion() = 0;
	virtual bool IsHidNativeLayout() = 0;
	virtual void SetEnableKeyInput(bool en) = 0;
	virtual bool GetVisible() = 0;
	virtual bool QueryState(int what) = 0;
	virtual int GetEnterLabel() = 0;
	virtual int GetFocusShown() = 0;
	virtual SceUInt32 GetInputType() = 0;
	virtual void Abort() = 0;
	virtual bool DisableHidKeyboard() = 0;
	virtual void ShowDummyFocus() = 0;
	virtual ~ImeFrameworkInterface()
	{
	}
};

class ImeFramework : public ImeFrameworkInterface {
public:
	class DummyFocusPlane : public paf::ui::Plane {
	public:
		DummyFocusPlane(paf::ui::Widget *parent, paf::ui::Widget::CreateParam *param)
			: paf::ui::Plane(parent, param)
		{
			paf::math::v4 sz(10.0f, 10.0f, 0.0f, 0.0f);
			SetSize(sz, NULL, 0x10004);
			paf::math::v4 col(0.0f, 0.0f, 0.0f, 0.0f);
			SetColor(col);
			if (!m_drag_begun)
				m_focus_target = false;
		}
		virtual ~DummyFocusPlane();
		virtual bool IsInherit(const char *type) const;
		virtual char *GetTypeName() const;
		/* focusable from every direction, whatever listeners it has */
		virtual int32_t GetFocusDirectionMask()
		{
			return 7;
		}
	};

	ImeFramework(paf::Plugin *plugin);
	virtual ~ImeFramework();

	static void Initialize(paf::Plugin *plugin);
	static void Terminate();

	virtual void OnBackspace();
	virtual void OnSpace();
	virtual void OnClear();
	virtual void OnDelete();
	virtual void OnDeleteToStart();
	virtual void OnCaretMove(int dir);
	virtual void OnInsertChar(uint16_t ch);
	virtual void CommitAndInsertString(const uint16_t *str);
	virtual int SetPreedit(const uint16_t *str);
	virtual int SetPreeditStr(const ImeString &str);
	virtual int UpdatePreedit(const ImeString &str, unsigned int caret);
	virtual int SetPreeditCaret(const uint16_t *str, unsigned int caret);
	virtual ImeString *GetPreedit();
	virtual uint32_t GetPreeditCaret();
	virtual int InsertPreeditChar(uint16_t ch, uint8_t flags);
	virtual int InsertPreeditString(const uint16_t *str, uint8_t moveCaret);
	virtual void OnEnterKey();
	virtual void OnSubmit();
	virtual int CommitCurrent();
	virtual bool IsAssistanceEnabled();
	virtual ImeCandidateList *SetActiveCandidateList(int index);
	virtual int LoadUnitDictionary(ImeDictionaryBase **outDic, int dicId, int reqFlags,
				       int mode);
	virtual ImeSymbols *GetSymbols();
	virtual bool IsKeyInputActive();
	virtual bool CheckSdkVersion();
	virtual bool IsHidNativeLayout();
	virtual void SetEnableKeyInput(bool en);
	virtual bool GetVisible();
	virtual bool QueryState(int what);
	virtual int GetEnterLabel();
	virtual int GetFocusShown();
	virtual SceUInt32 GetInputType();
	virtual void Abort();
	virtual bool DisableHidKeyboard();
	virtual void ShowDummyFocus();
	virtual void OnDicReload1();
	virtual void OnDicReload2();
	virtual paf::job::JobQueue *GetPredictionJobQueue();

	void Start();
	void Stop();
	void Destroy();
	void OpenScene();
	bool IsOpen() const;
	void SetCaret(unsigned int caret);
	void SetVisible(bool visible);
	void SetText(int action);
	void Open(ImeServiceOpenParam *param);
	void Update(ImeServiceOpenParam *param);
	void Close();
	void BeginOpen(ImeUnit *unit);
	void FinishClose();
	void SwitchUnit(ImeUnit *unit);
	void SendUnitInitEvents(int eventId);
	void SwitchUnitAndOpen(ImeServiceOpenParam *param, bool isOpen);
	void UpdateCursorPos(const uint32_t *pos);
	int RequestUnitChange(const ImeLanguageDescriptor &lang);
	void OnHidKeyEvent(const void *event);

	void EnqueueCloseCleanup();
	void CloseSceneImmediate();

	int GetDicWords(SceUInt64 language, void *outWords);
	int AddDicWord(SceUInt64 language, void *word);
	int DeleteDicWord(SceUInt64 language, void *word);
	int ReplaceDicWord(SceUInt64 language, void *oldWord, void *newWord);
	int ClearLearningDic();
	int ClearUserDic();

	paf::job::JobQueue *GetSetupJobQueue() const
	{
		return m_setupJobQueue;
	}
	paf::job::JobQueue *GetFinalizeJobQueue() const
	{
		return m_finalizeJobQueue;
	}
	void ClearFinalizeJobQueue()
	{
		m_finalizeJobQueue = NULL;
	}
	ImeCandidateList *GetCandidateList(int idx) const
	{
		return m_candidateLists[idx];
	}
	void SetEventListener(ImePluginEventListener *listener);
	void SetConfig(ImeConfigInterface *config)
	{
		m_config = config;
	}
	void SetAborted()
	{
		m_aborted = true;
	}
	int GetState() const
	{
		return m_state;
	}
	void SetState(int state)
	{
		m_state = state;
	}
	bool IsFirstSubmit();
	bool IsHidInputAllowed();
	bool HasJapaneseUnit() const;
	ImeUnitPool *GetUnitPool() const
	{
		return m_unitPool;
	}
	ImeUiController *GetUiController() const
	{
		return m_uiController;
	}

	paf::ui::Widget *m_scene;
	ImeUnit *m_currentUnit;
	ImeUnitPool *m_unitPool;
	paf::memory::HeapAllocator *m_dicHeap;
	void *m_dicHeapMem;
	paf::list<ImeDictionaryBase *> m_dicCacheList;
	ImeSymbols *m_symbols;
	ImeString m_preedit;
	ImeCandidateList *m_candidateLists[2];
	uint32_t m_caret;
	ImeServiceOpenParam m_openParam;
	paf::Plugin *m_plugin;
	ImeKeyListener m_keyListener;
	paf::common::SharedPtr<paf::inputdevice::InputListener> m_gestureListener;
	ImeConfigInterface *m_config;
	int m_state;
	bool m_allowFocus;
	bool m_visible;
	bool m_aborted;
	bool m_enableKeyInput;
	bool m_enterButtonSwap;
	bool m_focusShown;
	bool m_started;
	bool m_smallMemory;
	bool m_keyboardActive;
	paf::job::JobQueue *m_predictionJobQueue;
	paf::job::JobQueue *m_setupJobQueue;
	paf::job::JobQueue *m_finalizeJobQueue;
	ImeUiController *m_uiController;
	ImeCandidateView *m_candidateView;
	ImeHid *m_hidKeyboard;
	uint32_t m_cursorPos[4];
	DummyFocusPlane *m_dummyFocusPlane;
	uint32_t m_lastKeyMask;
};

extern ImeFramework *g_imeFramework;
extern paf::memory::HeapAllocator *g_imeHeap;
extern paf::memory::HeapAllocator *g_imeStringHeap;
extern uint8_t g_imeStringHeapBuffer[0x10000];

#endif
