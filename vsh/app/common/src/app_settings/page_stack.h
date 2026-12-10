/*
 * The settings UI's open pages (0x81018c50..): the stack of pages the UI opened on the
 * application's plugin (or on the plugins of other settings), and the furl stack the pages
 * slide on.
 *
 * Sony's names for these classes are not in any binary: Page, PageStack and PageFrame are ours.
 */
#ifndef APP_SETTINGS_PAGE_STACK_H
#define APP_SETTINGS_PAGE_STACK_H

#include <stddef.h>
#include <scetypes.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <plugin.h>
#include <std/string>
#include <std/vector>
#include "furl_stack.h"
#include "element_types.h"

struct UIManagerCallbacks;
class SettingsXmlParser;

/* one open page: the plugin it is open on, the elements it shows (68 bytes) */
class Page {
public:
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
	SceInt32 m_footerState;			/* 0 none, 1 hidden, 2 shown */
};

PAF_VECTOR_INLINE_DTOR(Page *)

class PageStack;

/* the pad, touch and motion input locked while the UI moves pages; count is how many locks are
   held (names ours) */
void lockInput(SceInt32 *count);
void unlockInput(SceInt32 *count);

/* the pages' view of the UI, set by UIManager::initialize (names ours) */
extern PageStack *g_pageStack;
extern UIManagerCallbacks *g_pageCallbacks;
extern SettingsXmlParser *g_pageParser;
extern paf::Plugin *g_pagePlugin;

void pageSetContext(PageStack *stack, UIManagerCallbacks *callbacks, SettingsXmlParser *parser,
		    paf::Plugin *plugin);

/* the open pages, the last one on top (8 bytes) */
class PageStack {
public:
	~PageStack();

	/* the page depth pages below the top (0: the top), NULL past the bottom */
	Page *getPage(SceInt32 depth);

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

#endif
