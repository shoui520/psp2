/*
 * The settings UI's open pages (0x81018c50..): the stack of pages the UI opened on the
 * application's plugin (or on the plugins of other settings), and the furl stack the pages
 * slide on.
 *
 * Sony's names for these classes are not in any binary: Page, PageStack and PageFrame are ours.
 */
#ifndef APP_SETTINGS_PAGE_STACK_H
#define APP_SETTINGS_PAGE_STACK_H

#include <fw.h>
#include <stddef.h>
#include <scetypes.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <plugin.h>
#include <std/memory>
#include <std/string>
#include <std/vector>
#include <widget/w_list_view.h>
#include "furl_stack.h"
#include "element_types.h"

struct UIManagerCallbacks;
class SettingsXmlParser;

/* what the page's bottom bar shows (Page::m_footerState) */
enum {
	PAGE_FOOTER_NONE = 0,
	PAGE_FOOTER_HIDDEN = 1,
	PAGE_FOOTER_SHOWN = 2,
	PAGE_FOOTER_BACK_BUTTON = 3
};

/* one open page: the plugin it is open on, the elements it shows (68 bytes) */
class Page {
public:
	Page(ElementList elements, paf::common::SharedPtr<paf::File> xmlFile, const char *listId)
		: m_plugin(NULL), m_elements(elements), m_callbacks(NULL), m_xmlFile(xmlFile),
		  m_pageId((const char *)NULL, 0), m_parentId(listId), m_unused(0),
		  m_hasValueElement(false), m_isEditPage(false), m_footerState(0)
	{
	}
	/* a page of the elements alone: no XML file or list */
	explicit Page(ElementList elements)
		: m_plugin(NULL), m_elements(elements), m_callbacks(NULL),
		  m_pageId((const char *)NULL, 0), m_parentId((const char *)NULL, 0), m_unused(0),
		  m_hasValueElement(false), m_isEditPage(false), m_footerState(0)
	{
	}
	~Page()
	{
		if (m_plugin != NULL)
			m_plugin = NULL;
		for (paf::vector<Element *>::iterator it = m_elements.begin(); it != m_elements.end();
		     ++it) {
			if (*it != NULL) {
				delete *it;
				*it = NULL;
			}
		}
		m_elements.clear();
		if (m_callbacks != NULL)
			m_callbacks = NULL;
		if (!m_pageId.empty())
			m_pageId.erase(0, paf::string::npos);
		if (!m_parentId.empty())
			m_parentId.erase(0, paf::string::npos);
	}

	paf::Plugin *m_plugin;			/* the plugin the page is open on */
	ElementList m_elements;			/* the page's elements, owned */
	UIManagerCallbacks *m_callbacks;
	paf::common::SharedPtr<paf::File> m_xmlFile;
	paf::string m_pageId;			/* the page's id in the settings XML */
	paf::string m_parentId;
	SceInt32 m_unused;			/* zeroed by both constructors, read nowhere */
	bool m_hasValueElement;			/* a shown element with a value: not a button,
						   setting list or spacer */
	bool m_isEditPage;			/* style "edit", with a shown text field or list */
	SceInt32 m_footerState;			/* PAGE_FOOTER_* */
};

PAF_VECTOR_INLINE_DTOR(Page *)
/* Sony calls the page list's reserve out of line */
PAF_VECTOR_NOINLINE_RESERVE_TYPE(Page *, paf::allocator<Page *>)

class PageStack;
class PageFrame;

/* the pad, touch and motion input locked while the UI moves pages; count is how many locks are
   held (names ours) */
void lockInput(SceInt32 *count);
void unlockInput(SceInt32 *count);
/* the input locked for a time, the count left as it is */
void lockInputFor(SceInt32 *count, float time);

/* the pages' view of the UI, set by UIManager::initialize (names ours) */
extern PageStack *g_pageStack;
extern UIManagerCallbacks *g_pageCallbacks;
extern SettingsXmlParser *g_pageParser;
extern paf::Plugin *g_pagePlugin;

/* the text colours of the settings XML: which colour, on a text or a button's label */
#define PAGE_TEXT_HEADER_FOOTER		0
#define PAGE_TEXT_HEADER_FOOTER_BUTTON	1
#define PAGE_TEXT_TITLE			2
#define PAGE_TEXT_TITLE_BUTTON		3
#define PAGE_TEXT_VALUE			4
#define PAGE_TEXT_VALUE_BUTTON		5

/* an error the shell is told of (the settings XML's, its parser's or its file's): -1 once told,
   0 for any other */
SceInt32 pageHandleSystemError(SceInt32 error);
paf::Plugin *pageGetPlugin();
#ifdef SYSTEM_SETTINGS_CORE
wchar_t *pageGetString(const char *id, Page *page = NULL);
#else
/* the application's string of the ID */
wchar_t *pageGetString(const char *id);
#endif
/* the widget's text: the application's string of the element's attribute, else the attribute
   itself; the title of a page whose style is not "edit" in 28-point text */
void pageSetElementText(paf::ui::Widget *widget, Element *element, const char *attr, Page *page);
/* a dialog of the text of the ID (the plugin's string, or the application's), with OK: 0, or a
   negative error */
SceInt32 pageShowMessage(const char *id, bool fromPlugin);
/* the error's dialog, titled by the text of the ID: 0, or a negative error */
SceInt32 pageShowError(const char *id, SceInt32 error, bool fromPlugin);
/* the page's elements take their icons in the large form (never, in this build) */
bool pageUseLargeIcon(Page *page);
#ifndef SYSTEM_SETTINGS_CORE
/* the colour of the settings XML's kind on the widget's text */
void pageApplyTextColor(SceInt32 kind, paf::ui::Widget *widget);
#endif
paf::math::v4 pageParseColor(const paf::string &str);
/* the application's texture of the name, else the plugin's (the page is not read) */
paf::intrusive_ptr<paf::graph::Surface> pageGetTexture(const char *name, Page *page);

void pageSetContext(PageStack *stack, UIManagerCallbacks *callbacks, SettingsXmlParser *parser,
		    paf::Plugin *plugin);

/* the open pages, the last one on top (8 bytes) */
class PageStack {
public:
	PageStack() : m_pages(new paf::vector<Page *>), m_plugin(NULL)
	{
	}
	~PageStack();

	/* the page depth pages below the top (0: the top), NULL past the bottom */
	Page *getPage(SceInt32 depth);
	/* the pages above pageId's closed, their lists taken off the frame; how many */
	SceInt32 closePagesAbove(const char *pageId, PageFrame *frame, bool notify);
	/* the element put on the top page after the one with the id afterId (and the dynamic
	   elements after it), or last when afterId is NULL; false when afterId is not there */
	bool addElement(const char *afterId, Element *element);
	/* the top page's dynamic element with the id deleted; false when there is none */
	bool removeElement(const char *elementId);
	/* the page closed, its plugin unloaded when it is not the application's, and deleted */
	void closePage(Page *page);
#if FW_TYPE_TOOL
	/* the open pages' ids as a path under the settings application's title, bottom first
	   (devkit builds log it for their automatic tester) */
	paf::string getPath();
#endif
	/* a page popped (mode 1: and closed); the plugin the top page is on kept */
	void onPagePopped(void *unused, Page *page, SceInt32 mode);

	/* the top page taken off and closed */
	void pop()
	{
		Page *page = m_pages->back();

		m_pages->pop_back();
		closePage(page);
	}

	/* the top page, NULL when there is none */
	Page *top()
	{
		SceInt32 count = m_pages->size();
		return count > 0 ? (*m_pages)[count - 1] : NULL;
	}

	paf::vector<Page *> *m_pages;
	paf::Plugin *m_plugin;			/* the application's plugin */
};

/* the furl stack the pages slide on, with the second layer's place kept while a page is held
   (104 bytes) */
class PageFrame : public FurlStack {
public:
	PageFrame();
	virtual ~PageFrame();

	/* a page's widget pushed; mode 1 (or a push while held) holds the page below in place of
	   the second layer until the matching pop */
	void push(paf::ui::Widget *widget, SceInt32 mode);
	paf::ui::Widget *pop();

	FurlLayerParam m_savedLayer;		/* the second layer before the first hold */
	SceInt32 m_holdCount;
};

/* the items of a settings page's list view: each shown element's widget (names ours) */
class PageItemFactory : public paf::ui::listview::ItemFactory {
public:
#if defined(SYSTEM_SETTINGS_CORE) && !FW_TYPE_TOOL
	__attribute__((noinline)) PageItemFactory()
	{
	}
#else
	/* built in line by UIManager::buildPage; the original has no out-of-line copy */
	__attribute__((always_inline)) PageItemFactory()
	{
	}
#endif

	virtual ~PageItemFactory()
	{
	}

	virtual paf::ui::ListItem *Create(CreateParam &param);
};

#endif
