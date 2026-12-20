#include "text_window.h"

#include <stddef.h>

void WpTextWindow::setPosition(const sce::Vectormath::Simd::Aos::Vector4 *pos)
{
	m_node->m_position.setXYZ(pos->getXYZ());
	m_node->m_dirty = 2;
}

int WpTextWindow::updateText()
{
	return m_text->update();
}

int WpTextWindow::isTextFinished() const
{
	if (m_text != NULL)
		return m_text->isReady() != 0;
	return 0;
}

void WpTextWindow::setFlagA()
{
	m_flagA = 1;
}

void WpTextWindow::setFlagB()
{
	m_flagB = 1;
}

int WpTextWindow::isClosed() const
{
	return m_state == 0;
}
