/*
 * The settings UI's open pages (0x81018c50..): the input lock held while pages move, and the
 * stack of open pages.
 */
#include <stddef.h>
#include <sce_atomic.h>
#include <inputdevice/inputdevice.h>
#include "element.h"
#include "page_stack.h"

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
