/*
 * The furl stack the settings pages slide on (0x8101d1e0..): a push can hold the page below
 * where the background pages go, until the matching pop.
 */
#include <stddef.h>
#include "page_stack.h"

PageFrame::PageFrame()
	: FurlStack(false)
{
	m_savedLayer.offsetX = 0.0f;
	m_savedLayer.offsetZ = 0.0f;
	m_savedLayer.rotY = 0.0f;
	m_savedLayer.alpha = 0.0f;
	m_holdCount = 0;
}

PageFrame::~PageFrame()
{
	m_entries.clear();
}

void PageFrame::push(paf::ui::Widget *widget, SceInt32 mode)
{
	if (m_holdCount > 0 || mode == 1) {
		if (m_holdCount == 0) {
			m_savedLayer = m_layers[1];
			m_layers[1].rotY = m_layers[2].rotY;
			m_layers[1].alpha = m_layers[2].alpha;
		}
		m_holdCount++;
	}
	Push(widget);
}

paf::ui::Widget *PageFrame::pop()
{
	SceInt32 holdCount = m_holdCount;

	if (holdCount == 1)
		m_layers[1] = m_savedLayer;
	if (holdCount > 0)
		m_holdCount = holdCount - 1;
	return Pop();
}
