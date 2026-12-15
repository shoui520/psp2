#ifndef IME_PLUGIN_INCLUDE_IME_UNIT_H
#define IME_PLUGIN_INCLUDE_IME_UNIT_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <std/list>
#include <std/string>
#include <allocator/heap_allocator.h>
#include <job/job.h>
#include <inputdevice/inputlistener.h>
#include <widget/core/animlistener.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_plane.h>
#include <libime/libime_api.h>

extern "C" {
void *_ZnajPN3paf6memory13HeapAllocatorE(size_t size, paf::memory::HeapAllocator *heap);
}

template <typename T>
static inline T *ImeAllocPodArray(size_t count, paf::memory::HeapAllocator *heap)
{
	return static_cast<T *>(_ZnajPN3paf6memory13HeapAllocatorE(sizeof(T) * count, heap));
}

static inline void ImeFailAbort(void)
{
	sce_paf_printf_dummy();
	sceKernelDelayThread(100000);
	__breakpoint(0);
}

paf::memory::HeapAllocator *ImeGetHeap(void);
paf::memory::HeapAllocator *ImeGetStringHeap(void);

class ImeFramework;
ImeFramework *ImeGetFramework(void);

/* Same layout as vsh/app/shell/src/ime_server/ime_service.h */
class ImeConfigInterface {
public:
	virtual int SetValue(SceUInt64 language, SceUInt32 key, int value) = 0;
	virtual int GetValue(SceUInt64 language, SceUInt32 key, int *value) = 0;
	virtual int GetLastUnit() = 0;
	virtual int SetLastUnit(int unit) = 0;
	virtual ~ImeConfigInterface()
	{
	}
};

struct ImeServiceEvent {
	SceUInt32 id;
	SceUInt8 param[184];
};

class ImePluginEventListener {
public:
	virtual ~ImePluginEventListener()
	{
	}
	virtual void PushEvent(const ImeServiceEvent *event) = 0;
	virtual void ClearEvents() = 0;
};

struct ImeServiceOpenParam {
	SceUInt64 supportedLanguages;	/* +0x00 */
	SceUInt32 languagesForced;	/* +0x08 */
	SceUInt32 type;			/* +0x0C */
	SceUInt32 option;		/* +0x10 */
	SceUID pid;			/* +0x14 */
	SceUInt8 enterLabel;		/* +0x18 */
	SceUInt8 focusShown;		/* +0x19 */
	SceUInt32 sdkVersion;		/* +0x1C */
	SceUInt32 flags;		/* +0x20 */
};

typedef char ImeServiceOpenParamSizeCheck[sizeof(ImeServiceOpenParam) == 0x28 ? 1 : -1];

struct ImePluginInterface {
	int (*IsReady)(void);
	void (*Open)(ImeServiceOpenParam *param);
	void (*Close)(void);
	void (*Update)(ImeServiceOpenParam *param);
	void (*SetCaret)(int value);
	void (*SetText)(int value);
	void (*SetEventListener)(ImePluginEventListener *listener);
	void (*SetVisible)(bool visible);
	int (*IsOpen)(void);
	void (*SetConfig)(ImeConfigInterface *config);
	void (*Abort)(void);
	int (*GetDicWords)(SceUInt32 languageLow, SceUInt32 languageHigh, void *outWords);
	int (*AddDicWord)(SceUInt32 languageLow, SceUInt32 languageHigh, void *word);
	int (*DeleteDicWord)(SceUInt32 languageLow, SceUInt32 languageHigh, void *word);
	int (*ReplaceDicWord)(SceUInt32 languageLow, SceUInt32 languageHigh, void *oldWord,
			      void *newWord);
	int (*ClearLearningDic)(void);
	int (*ClearUserDic)(void);
};

struct ImeLanguageDescriptor {
	uint32_t value;

	ImeLanguageDescriptor()
	{
	}

	ImeLanguageDescriptor(uint32_t v) : value(v)
	{
	}

	ImeLanguageDescriptor(const ImeLanguageDescriptor &other) : value(other.value)
	{
	}

	ImeLanguageDescriptor &Build(SceUInt64 languages, SceUInt32 inputMethod,
				     SceUInt32 subMode);

	uint32_t GetLanguageId() const;
	uint32_t GetInputMethod() const;
	uint32_t GetSubMode() const;
};

struct ImeShiftState {
	int state;
	bool autoCapsEnabled;

	void CycleShift();
	void UpdateOnLock();
	void UpdateAutoCaps(bool atSentenceBoundary);
	void ConsumeAfterChar(uint16_t ch);
};

struct ImeUnitEvent {
	SceUInt32 type;
	SceUInt32 code;
	union {
		uint32_t attrWord;
		struct {
			uint8_t mode;
			uint8_t option;
			uint8_t state;
			uint8_t flags;
		};
	};
};

class ImeUnit;
class ImeUnitUi;
class ImeUiController;
class ImeCandidateView;

class ImeAnimFinishCallback {
public:
	virtual ~ImeAnimFinishCallback()
	{
	}
	virtual void OnFinish(int status) = 0;
};

class ImeUnitEventListener {
public:
	virtual ~ImeUnitEventListener()
	{
	}
	virtual void PushUnitEvent(const ImeUnitEvent *ev) = 0;
};

struct ImeCandidateEntry;
class ImeString;

class ImePanelKeyHandler {
public:
	virtual ~ImePanelKeyHandler()
	{
	}
	virtual void OnKeyPress(const ImeUnitEvent *ev) = 0;
	virtual void OnKeyRelease(const ImeUnitEvent *ev) = 0;
	virtual void OnKeyRepeat(const ImeUnitEvent *ev) = 0;
	virtual void OnKeyLongPress(const ImeUnitEvent *ev)
	{
	}
	virtual void OnKeyCancel(const ImeUnitEvent *ev)
	{
	}
	virtual void OnKeyDoubleTap(const ImeUnitEvent *ev)
	{
	}
};

class ImeCandidateListener {
public:
	virtual ~ImeCandidateListener()
	{
	}
	virtual void OnCandidateDecided(int index, const ImeCandidateEntry *entry) = 0;
	virtual void OnCandidateModeChanged(bool expanded) = 0;
};

class ImeUnitKeyHandler {
public:
	virtual void OpenBackend() = 0;
	virtual void CloseBackend() = 0;
	virtual void OnKeyChar(uint16_t ch) = 0;
	virtual void OnEnterKey() = 0;
	virtual void SetDirectMode(int mode) = 0;
	virtual void OnSubmit() = 0;
	virtual void OnAbort() = 0;
	virtual void OnCaretMove(int dir) = 0;
	virtual void OnBackspace() = 0;
	virtual void OnDelete()
	{
	}
	virtual void OnDeleteToStart() = 0;
	virtual void OnCaretChanged(uint32_t caret) = 0;
	virtual void OnCaretMoved() = 0;
	virtual void OnClear() = 0;
	virtual bool IsPredictionReady() = 0;
	virtual int SetDictionaryLanguage(int langCode) = 0;
	virtual int SelectCandidate(const ImeCandidateEntry *entry) = 0;
	virtual int StartPrediction() = 0;
	virtual int GetNextCandidate(ImeCandidateEntry *outEntry) = 0;
	virtual void OnDeadKeyCompose(const uint16_t *str) = 0;
	virtual ~ImeUnitKeyHandler()
	{
	}
};

struct ImeKeyDesc {
	union {
		uint32_t flags;
		struct {
			uint16_t keyFlags;
			uint8_t attrFlags;
			int8_t seId;
		} bits;
		struct {
			uint8_t keyIndex;
			uint8_t keyStyle;
			uint8_t attrFlags;
			int8_t seId;
		} bytes;
	};
	uint32_t keyCode;
	uint32_t labelTexId;
	int16_t x;
	int16_t y;
	int16_t width;
	int16_t height;
	uint32_t bgTexId;
};

struct ImeKeyTable {
	uint32_t count;
	const ImeKeyDesc *keys;
};

class ImeKeyFilter {
public:
	virtual ~ImeKeyFilter()
	{
	}
	virtual bool FilterKey(ImeKeyDesc *outDesc, const ImeKeyDesc *srcDesc) = 0;
};

class ImeTextureLoadJob;

struct ImeUnitPanel {
	paf::ui::Widget *m_rootWidget;
	paf::ui::Widget *m_parentWidget;
	ImeUnitUi *m_ownerUi;
	uint32_t m_layoutId : 8;
	uint32_t m_keyCount : 16;
	ImePanelKeyHandler *m_keyHandler;
	const ImeKeyDesc *m_keys;
	ImeKeyFilter *m_filter;
	ImeUnitPanel *m_nextPanel;
	paf::common::SharedPtr<paf::job::JobItem> m_loadJob;

	ImeUnitPanel(ImeUnitUi *ownerUi, ImePanelKeyHandler *keyHandler, uint32_t keyCount,
		     const ImeKeyDesc *keys, uint32_t layoutId, ImeUnitPanel *nextPanel);
	~ImeUnitPanel();

	void ShowPanel();
	void HidePanel();
};

class ImeUnitUiBase {
public:
	virtual ~ImeUnitUiBase()
	{
	}
	virtual paf::ui::Widget *GetRoot() = 0;
	virtual void AddPanel(ImeUnitPanel *panel) = 0;
	virtual void RemovePanel(ImeUnitPanel *panel) = 0;
};

class ImeUnitUi : public ImeUnitUiBase {
public:
	ImeUnitUi();
	virtual ~ImeUnitUi();

	virtual paf::ui::Widget *GetRoot();
	virtual void AddPanel(ImeUnitPanel *panel);
	virtual void RemovePanel(ImeUnitPanel *panel);
	virtual void Prepare() = 0;
	virtual void Release() = 0;
	virtual void OnFocusEnable() = 0;
	virtual void OnFocusDisable() = 0;
	virtual int GetUnitClass();
	virtual void OnActivate() = 0;
	virtual void OnDeactivate() = 0;
	virtual void OnOpen() = 0;
	virtual void OnPreeditSubmitted();
	virtual void OnVisibleChanged(bool visible);
	virtual bool HasActiveSelection() = 0;
	virtual int GetRequiredMemory() = 0;
	virtual void GetLanguageName(uint16_t *buf, int maxLen) = 0;
	virtual void BeginOpenAnimation(paf::ui::Widget *widget);
	virtual void BeginCloseAnimation(paf::ui::Widget *widget, ImeAnimFinishCallback *next);
	virtual void UpdateCandidateLayout(int mode);
	virtual int GetInputMethodMode();

	paf::ui::Widget *m_root;
	ImeLanguageDescriptor m_lang;
	ImeUnitPanel *m_panel;
	ImeFramework *m_framework;
	paf::list<ImeUnitPanel *> m_panels;
	int m_candidateLayoutMode;

	ImeUnitPanel *SwitchPanel(ImeUnitPanel *panel);
	void PrefetchPanelTextures();
};

class ImeUnit : public paf::ui::EventListener, public ImeUnitEventListener {
public:
	ImeUnit(ImeUnitUi *ui);
	virtual ~ImeUnit();

	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void PushUnitEvent(const ImeUnitEvent *ev);

	void SetRoot(paf::ui::Widget *root);
	void Start();
	void Activate();
	void Deactivate();
	void ProcessEventQueue();
	void BindCandidateEvents(bool enable);
	void SwitchCandidatePanel(bool show, paf::Timer *timer,
				  paf::ui::AnimCB finCb, void *finData);
	void NotifyUnitButtons(bool active);
	void SetVisibleFlag(bool visible);
	int RefreshFocus();
	void BeginOpenAnim(paf::ui::Widget *root);
	void BeginCloseAnim(paf::ui::Widget *root, ImeAnimFinishCallback *next);
	void ActivateAndBindCandidateEvents();

	ImeUnitPanel *m_backend;
	ImeUnitUi *m_ui;
	paf::list<ImeUnitEvent> m_eventQueue;
	paf::ui::Plane *m_candidateOverlay;
	bool m_started;
	bool m_visible;
	bool m_boundEvents;
};

extern "C" SceUInt32 vshSblAimgrIsDolce(void);

class ImeGestureListener : public paf::inputdevice::InputGestureListener {
public:
	ImeGestureListener(ImeFramework *framework)
		: paf::inputdevice::InputGestureListener(),
		  m_framework(framework), m_lastKeyTime(0), m_repeatCount(0),
		  m_pendingKeys(0), m_touching(false)
	{
		m_isDolce = (vshSblAimgrIsDolce() != 0);
	}

	virtual void OnUpdate(const paf::inputdevice::Data *data);

	ImeFramework *m_framework;
	SceUInt64 m_lastKeyTime;
	uint32_t m_repeatCount;
	uint32_t m_pendingKeys;
	bool m_touching;
	bool m_isDolce;
};

void ImeSetEventHandledFlag(bool handled);
bool ImeIsTouchEventDispatchable(ImeUnit *unit, const ImeUnitEvent *ev);
ImeCandidateView *ImeGetCandidateView();
void ImeSetAbortEventLoop(bool abort);

#endif
