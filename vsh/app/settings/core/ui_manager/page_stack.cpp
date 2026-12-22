/*
 * The settings UI's open pages (0x81018c50..): the input lock held while pages move, and the
 * stack of open pages.
 */
#include <fw.h>
#include <stddef.h>
#include <sce_atomic.h>
#include <inputdevice/inputdevice.h>
#include <std/string.h>
#include <widget/w_scene.h>
#include "element.h"
#include "page_stack.h"
#include "ui_manager.h"

/* the settings application's title, the root of the pages' path, and what separates them */
#define PAGE_PATH_ROOT		"/NPXS10015"
#define PAGE_PATH_SEPARATOR	"/"

/* every device but none: pad, both touch panels, motion, remote, HID remote and keyboard */
#define PAGE_INPUT_DEVICES	((1 << paf::inputdevice::DEVICE_NUM) - 1)

void lockInput(SceInt32 *count)
{
	sceAtomicIncrement32AcqRel(count);
	paf::inputdevice::Lock(PAGE_INPUT_DEVICES);
}

/* an unlock with no lock held leaves the count as it was */
void unlockInput(SceInt32 *count)
{
	if (sceAtomicDecrement32AcqRel(count) > 0)
		paf::inputdevice::Unlock(PAGE_INPUT_DEVICES);
	else
		sceAtomicIncrement32AcqRel(count);
}

void lockInputFor(SceInt32 *count, float time)
{
	ScePafMisc_CAABF0B0(PAGE_INPUT_DEVICES, time);
}

PageStack::~PageStack()
{
	if (!m_pages->empty()) {
		for (paf::vector<Page *>::iterator it = m_pages->begin(); it != m_pages->end(); ++it) {
			if (*it != NULL) {
				delete *it;
				*it = NULL;
			}
		}
	}
	delete m_pages;
	m_pages = NULL;
	if (m_plugin != NULL)
		m_plugin = NULL;
}

/* the empty id with the list view's hash */
#define PAGE_ID_LIST_VIEW	0x90531F74

SceInt32 PageStack::closePagesAbove(const char *pageId, PageFrame *frame, bool notify)
{
	paf::vector<Page *>::iterator it;
	SceInt32 count;

	it = m_pages->end();
	--it;
	if (it == m_pages->begin())
		return 0;
	--it;
	count = 0;
#ifdef SYSTEM_SETTINGS_CORE
	while (UIManager::isSubMode() || it != m_pages->begin()) {
#else
	while (UIManager::isClosing() || it != m_pages->begin()) {
#endif
		if (*it != NULL) {
			paf::string id((*it)->m_pageId);
			if (sce_paf_strcmp(id.c_str(), paf::string(pageId).c_str()) == 0)
				break;

			Page *page = *it;
			paf::Plugin *plugin = page->m_plugin;
			paf::ui::Scene *root = plugin->PageRoot(paf::IDParam(id));
			if (root != NULL) {
				if (notify && page->m_callbacks->onPageDeactivate != NULL)
					page->m_callbacks->onPageDeactivate(id.c_str(), 1, root);
				paf::ui::Widget *listView =
					root->FindChild(paf::IDParam("", PAGE_ID_LIST_VIEW), 0);
				if (listView != NULL)
					frame->Remove(listView);
			}
			plugin->PageClose(paf::IDParam(id.c_str()), paf::Plugin::PageCloseParam());
			delete page;
			m_pages->erase(it);
			it = m_pages->end();
			--it;
			if (plugin != m_plugin) {
				paf::vector<paf::string> opened;

				plugin->GetOpenedPages(&opened);
				if (opened.size() == 0)
					paf::Plugin::UnloadAsync(plugin, NULL, 0);
			}
		}
#ifdef SYSTEM_SETTINGS_CORE
		if (UIManager::isSubMode() && it == m_pages->begin())
			break;
#else
		if (UIManager::isClosing() && it == m_pages->begin())
			break;
#endif
		--it;
		count++;
	}
	return count;
}

Page *PageStack::getPage(SceInt32 depth)
{
	SceInt32 count = m_pages->size();

	if (count <= 0)
		return NULL;
	if (depth <= 0)
		return (*m_pages)[count - 1];
	if (depth >= count)
		return NULL;
	return m_pages->at(count - depth - 1);
}

bool PageStack::addElement(const char *afterId, Element *element)
{
	if (element == NULL)
		return false;

	ElementList elements(top()->m_elements);
	ElementList::iterator it;
	{
		paf::string id(afterId);
		for (it = elements.begin(); it != elements.end(); ++it) {
			if (sce_paf_strcmp(id.c_str(), SceAppSettings_EECA5057(*it, "id")->c_str()) == 0)
				break;
		}
	}
	if (it == elements.end()) {
		if (afterId != NULL)
			return false;
		elements.push_back(element);
	} else {
		for (++it; it != elements.end(); ++it) {
			if (!(*it)->isDynamic())
				break;
		}
		if (it == elements.end())
			elements.push_back(element);
		else
			elements.insert(it, element);
	}
	top()->m_elements = elements;
	return true;
}

bool PageStack::removeElement(const char *elementId)
{
	if (elementId == NULL)
		return false;

	ElementList elements(top()->m_elements);
	ElementList::iterator it;
	{
		paf::string id(elementId);
		for (it = elements.begin(); it != elements.end(); ++it) {
			if (sce_paf_strcmp(id.c_str(), SceAppSettings_EECA5057(*it, "id")->c_str()) == 0)
				break;
		}
	}
	if (it == elements.end())
		return false;
	Element *element = *it;
	if (element == NULL || !element->isDynamic())
		return false;
	delete element;
	elements.erase(it);
	top()->m_elements = elements;
	return true;
}

void PageStack::closePage(Page *page)
{
	if (page == NULL)
		return;
	paf::Plugin *plugin = page->m_plugin;
	if (plugin != NULL) {
		if (m_plugin == plugin) {
			paf::string id(page->m_pageId);
			plugin->PageClose(paf::IDParam(id.c_str()), paf::Plugin::PageCloseParam());
		} else {
			plugin->PageCloseAll();
			paf::Plugin::UnloadAsync(plugin->GetName(), NULL, 1);
		}
	}
	delete page;
}

void PageStack::onPagePopped(void *unused, Page *page, SceInt32 mode)
{
	if (mode == 0) {
		m_plugin = m_pages->back()->m_plugin;
	} else if (mode == 1) {
		SceInt32 count = m_pages->size();
		m_plugin = count != 0 ? (*m_pages)[count - 1]->m_plugin : NULL;
		closePage(page);
	}
}

#if FW_TYPE_TOOL
paf::string PageStack::getPath()
{
	paf::string path(PAGE_PATH_ROOT);

	for (paf::vector<Page *>::iterator it = m_pages->begin(); it != m_pages->end(); ++it) {
		if (*it != NULL) {
			path += PAGE_PATH_SEPARATOR;
			path.append((*it)->m_pageId);
		}
	}
	return path;
}
#endif
