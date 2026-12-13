#ifndef IME_PLUGIN_FRAMEWORK_IME_UI_H
#define IME_PLUGIN_FRAMEWORK_IME_UI_H

#include <stdint.h>
#include <graphics/surface/surface.h>
#include <job/job.h>
#include <math/ngp/v2.h>
#include <std/list>
#include <thread/thread.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include "ime_unit.h"

class ImeFramework;
class ImeUnitPool;

class ImeButton : public paf::ui::Button {
public:
	typedef float (*GlowCurve)(float t);

	ImeButton(paf::ui::Widget *parent, paf::ui::Widget::CreateParam *param)
		: paf::ui::Button(parent, param)
	{
	}
	virtual ~ImeButton();

	virtual bool IsInherit(const char *type) const;
	virtual char *GetTypeName() const;

	static const char *TypeName();

	void ApplySubImageScale();
	int InitFromKeyDesc(const ImeKeyDesc *desc, ImeTextureLoadJob *loadJob);
	void EnsurePlaneObjs(bool hasAltGlow, bool hasShadow, bool hasIcon);
	uint32_t GetKeyIconTexture() const;
	int ScoreInitialFocusButton() const;
	void SetPressedVisual(bool pressed);
	void HandleKeyEvent(const ImeUnitEvent *ev);
	void ApplyDeferredTexture(bool animate);
	void PlayPressGlowAnim(const paf::intrusive_ptr<paf::graph::Surface> &surf,
			       GlowCurve curve, float duration);

	paf::intrusive_ptr<paf::graph::Surface> m_deferredSurface;
	ImeKeyDesc m_desc;
};

class ImeUiController : public paf::ui::EventListener {
public:
	ImeUiController(ImeUnitPool *pool, ImeFramework *framework);
	virtual ~ImeUiController();

	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);

	void Close();
	void Open(ImeUnit *unit);
	void SwitchTo(ImeLanguageDescriptor *lang);
	void SlideSwitch(int fromIdx, int toIdx, float offset);
	void EnsurePullHandleButton();
	bool IsBusy() const
	{
		return m_open;
	}

	paf::math::v2 m_touchStart;
	paf::math::v2 m_touchLast;
	SceUInt64 m_touchMoveTime;
	ImeUnit *m_units[3];
	ImeUnit *m_currentUnit;
	bool m_open;
	paf::ui::Button *m_pullHandleBtn;
	ImeUnitPool *m_unitPool;
	ImeFramework *m_framework;
};

typedef void (*ImePanelButtonVisitor)(ImeButton *button, void *userData);

class ImePanelButtonVisitorBase {
public:
	virtual ~ImePanelButtonVisitorBase()
	{
	}
	virtual void Visit(ImeButton *button, void *userData) = 0;
};

ImeUnitPanel *ImeAddSubPanel(ImeUnitUi *ownerUi, ImePanelKeyHandler *keyHandler,
			     const ImeKeyTable *keyTable, uint8_t layoutId);
ImeUnitPanel *ImeAddLayeredPanel(ImeUnitUi *ownerUi, ImePanelKeyHandler *keyHandler,
				 const ImeKeyTable *baseTable, const ImeKeyTable *overlayTable,
				 uint8_t layoutId);
paf::ui::Widget *ImeCreateKeyWidget(paf::ui::Widget *parent, const ImeKeyDesc *desc,
				    ImePanelKeyHandler *keyHandler, ImeTextureLoadJob *loadJob);
void ImeBuildPanelTree(ImeUnitPanel *panel, bool focusAssigned);
void ImeDestroyPanelWidgets(ImeUnitPanel *panel);
void ImeShowPanelWithFocus(ImeUnitPanel *panel);
void ImeHidePanelWidgets(ImeUnitPanel *panel);
void ImeSetPanelKeyFilter(ImeUnitPanel *panel, ImeKeyFilter *filter);
void ImeSetPanelButtonTex(ImeUnitPanel *panel, int keyCode,
			  const paf::intrusive_ptr<paf::graph::Surface> &surf);
void ImeSetPanelButtonTexId(ImeUnitPanel *panel, int keyCode, uint32_t texId);
uint32_t ImeGetPanelButtonTexId(ImeUnitPanel *panel, int keyCode);
void ImeUpdatePanelButtonGlow(ImeUnitPanel *panel, int keyCode,
			      const paf::intrusive_ptr<paf::graph::Surface> &surf,
			      ImeButton::GlowCurve curve, float duration);
void ImeForEachPanelButton(ImeUnitPanel *panel, ImePanelButtonVisitorBase *visitor, void *userData);
bool ImeHasPanelButtonCode(const ImeUnitPanel *panel, int keyCode);
class ImeTextureLoadJob : public paf::job::JobItem {
public:
	ImeTextureLoadJob()
		: paf::job::JobItem("SceImeTextureLoadJobItem", NULL),
		  m_pending(),
		  m_ready(),
		  m_cancelMutex("SceImeTextureLoadJobCancel", false),
		  m_readyMutex("SceImeTextureReadyQueue", false),
		  m_pendingCount(0)
	{
	}

	virtual void Cancel();
	virtual int Run();
	virtual void Finish(int result);

	paf::list<ImeButton *> m_pending;
	paf::list<ImeButton *> m_ready;
	paf::thread::Mutex m_cancelMutex;
	paf::thread::Mutex m_readyMutex;
	int m_pendingCount;
};

SceUInt32 ImeFindButtonAtPoint(ImeUnitPanel *panel, float x, float y);
ImeButton *ImeFindPanelButton(ImeUnitPanel *panel, int keyCode);
void ImeFlushPanelQueue(ImeUnitPanel *panel);
bool ImeDispatchPanelKeyEvent(ImeUnitPanel *panel, const ImeUnitEvent *ev);
void ImeUiInitialize();
void ImeUiFinalize();
void ImePrefetchPanelTextures(ImeUnitPanel *panel, paf::job::JobQueue *queue);
void ImeResetTouchHitTracking();
struct ImeTouchInputEvent {
	SceUInt32 type;
	SceUInt32 port;
	int32_t x;
	int32_t y;
};

struct ImeButtonLinkEntry {
	SceUInt32 code;
	SceUInt32 altCode;
	SceUInt32 linkSpec;
};

struct ImePodVec4 {
	float x;
	float y;
	float z;
	float w;

	operator paf::math::v4() const
	{
		return paf::math::v4(x, y, z, w);
	}

	ImePodVec4 &operator=(const paf::math::v4 &v)
	{
		x = v.extract_x();
		y = v.extract_y();
		z = v.extract_z();
		w = v.extract_w();
		return *this;
	}
};

extern ImeUnitPanel *g_activePanel;
extern ImePodVec4 g_lastFocusBoxCenter;
extern ImePodVec4 g_lastFocusBoxSize;
extern int g_bestFocusScore;
extern int g_focusTargetChar;
extern SceUInt32 g_focusTargetKeyCode;

void ImeFlushActiveTouchTrackers();
void ImeButtonEventHandler(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			   void *userdata);
void ImeDispatchTouchEvent(ImeUnitEventListener *listener, const ImeTouchInputEvent *ev);
bool ImeHandleTouchGestureEvent(ImeUnit *unit, const paf::inputdevice::Data *data);

#endif
