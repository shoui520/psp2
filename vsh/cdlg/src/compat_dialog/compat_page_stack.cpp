/*
 * SceCompatDialogPlugin: PageHistoryStack (0x8103B7F8..0x8103B8C8).
 */
#include <stddef.h>
#include <scetypes.h>
#include "compat_page_stack.h"

using namespace paf;

/* 0x8103B7F8 */
PageHistoryStack::~PageHistoryStack()
{
	if (m_entries != NULL) {
		if (!m_entries->empty()) {
			for (vector<PageHistoryEntry *>::iterator it = m_entries->begin();
			     it != m_entries->end(); ++it) {
				PageHistoryEntry *entry = *it;
				if (entry != NULL) {
					if (entry->widget != NULL)
						entry->widget = NULL;
					if (!entry->pageId.empty())
						entry->pageId.erase(0, static_cast<size_t>(-1));
					delete entry;
					*it = NULL;
				}
			}
		}
		delete m_entries;
		m_entries = NULL;
	}
}

/* 0x8103B890 */
PageHistoryEntry *PageHistoryStack::GetFromTop(SceInt32 depth)
{
	if (m_entries == NULL)
		return NULL;
	SceInt32 count = static_cast<SceInt32>(m_entries->size());
	if (count <= 0)
		return NULL;
	if (depth <= 0)
		return (*m_entries)[count - 1];
	if (count <= depth)
		return NULL;
	return (*m_entries)[count - depth - 1];
}
