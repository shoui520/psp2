/*
 * SceCompatDialogPlugin (vs0:sys/external/libcdlg_compat.suprx):
 * PageHistoryEntry and PageHistoryStack (0x8103B7F8..0x8103B8C8).
 */
#ifndef COMPAT_PAGE_STACK_H
#define COMPAT_PAGE_STACK_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <widget/core/widget.h>

struct PageHistoryEntry {
	PageHistoryEntry(paf::ui::Widget *w, const char *id)
		: widget(w)
		, pageId(id)
		, listView(NULL)
		, prevListView(NULL)
		, headerPlane(NULL)
		, closeButton(NULL)
		, backButton(NULL)
		, extraWidgetA(NULL)
		, extraWidgetB(NULL)
	{
	}

	paf::ui::Widget *widget;	/* +0x00 */
	paf::string pageId;		/* +0x04 (12B) */
	paf::ui::Widget *listView;	/* +0x10 */
	paf::ui::Widget *prevListView;	/* +0x14 */
	paf::ui::Widget *headerPlane;	/* +0x18 */
	paf::ui::Widget *closeButton;	/* +0x1C */
	paf::ui::Widget *backButton;	/* +0x20 */
	paf::ui::Widget *extraWidgetA;	/* +0x24 */
	paf::ui::Widget *extraWidgetB;	/* +0x28 */
};

typedef char PageHistoryEntrySizeCheck[sizeof(PageHistoryEntry) == 44 ? 1 : -1];

class PageHistoryStack {
public:
	PageHistoryStack() : m_entries(NULL) {}
	~PageHistoryStack();

	PageHistoryEntry *GetFromTop(SceInt32 depth);
	void Push(PageHistoryEntry *entry)
	{
		m_entries->push_back(entry);
	}

	paf::vector<PageHistoryEntry *> *m_entries;
};

#endif /* COMPAT_PAGE_STACK_H */
