/*
 * ScePocsDialogPlugin (vs0:sys/external/libcdlg_pocketstation.suprx):
 * Furl page stack wrapper, manual analog stick listener, and page history stack
 * (0x8101002E..0x81010544). Shared architecture with libcdlg_compat.
 */
#ifndef POCKETSTATION_FURL_PAGE_STACK_H
#define POCKETSTATION_FURL_PAGE_STACK_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <math/math.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/core/uiinputlistener.h>
#include "../companion_dialog/src/furl_stack.h"

class FurlPageController {
public:
	static void Create(paf::Plugin *plugin, paf::ui::Widget *rootWidget);
	static void Destroy(void);
	static inline FurlPageController *Instance(void)
	{
		return s_instance;
	}

	static FurlPageController *s_instance;

	paf::ui::Widget *Pop(void);
	void PushWithFade(paf::ui::Widget *widget);

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_rootWidget;
	FurlStack m_furlStack;
	SceUInt32 m_extra[3];
};

class ManualAnalogListener : public paf::ui::UIInputGestureListener {
public:
	explicit ManualAnalogListener(paf::ui::Environment *env);
	virtual ~ManualAnalogListener();

	virtual void OnUpdate(const paf::inputdevice::Data *data);

private:
	paf::math::v2 m_prevStick;
	paf::math::v2 m_curStick;
	SceInt32 m_repeatCount;
	SceInt32 m_reserved;
};

struct PageHistoryEntry {
	PageHistoryEntry(paf::ui::Widget *w, const char *id)
		: widget(w)
		, pageId(id != NULL ? id : "")
		, listView(NULL)
		, prevListView(NULL)
		, headerPlane(NULL)
		, closeButton(NULL)
		, backButton(NULL)
		, extraSlotA(0)
		, extraSlotB(0)
	{
	}

	paf::ui::Widget *widget;
	paf::string pageId;
	paf::ui::Widget *listView;
	paf::ui::Widget *prevListView;
	paf::ui::Widget *headerPlane;
	paf::ui::Widget *closeButton;
	paf::ui::Widget *backButton;
	SceUInt32 extraSlotA;
	SceUInt32 extraSlotB;
};

typedef char PageHistoryEntrySizeCheck[sizeof(PageHistoryEntry) == 44 ? 1 : -1];

class PageHistoryStack {
public:
	PageHistoryStack() : m_entries(NULL) {}
	~PageHistoryStack();

	PageHistoryEntry *GetFromTop(SceInt32 depth);

	paf::vector<PageHistoryEntry *> *m_entries;
};

#endif /* POCKETSTATION_FURL_PAGE_STACK_H */
