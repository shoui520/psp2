#include "text_window.h"

#include <stddef.h>

extern int wpGuiAnimFindFrame(WpGuiNode *animData, const char *name);
extern void wpGuiAnimSetFrame(WpGuiAnimPlayer *player, int frame);
extern void wpGuiAnimPlay(WpGuiAnimPlayer *player);

WpTextWindow::WpTextWindow(void *parent)
	: m_panel()
	, m_animInOut()
	, m_animSize2()
	, m_animSize1()
	, m_animTail()
	, m_animTailSize()
{
	m_state = 0;
	m_flagB = 0;
	m_flagA = 0;
	m_panel.load("GUI/TextWindow/TEXTWINDOW", parent, 0);
	m_animInOut.load("GUI/TextWindow/WINDOW_INOUT", &m_panel);
	m_animSize2.load("GUI/TextWindow/WINDOW_SIZE2", &m_panel);
	m_animSize1.load("GUI/TextWindow/WINDOW_SIZE1", &m_panel);
	m_animTail.load("GUI/TextWindow/WINDOW_TAIL", &m_panel);
	m_animTailSize.load("GUI/TextWindow/WINDOW_TAIL_SIZE", &m_panel);
	if (m_animTailSize.m_player != NULL) {
		WpGuiAnimPlayer *player = m_animTailSize.m_player;
		int frame = wpGuiAnimFindFrame(m_animTailSize.m_resource->m_data, "Item1_2");
		wpGuiAnimSetFrame(player, frame);
		if (m_animTailSize.m_player != NULL)
			m_animTailSize.m_player->m_mode = 2;
	}
	m_canvas = NULL;
}

WpTextWindow::~WpTextWindow()
{
	if (m_canvas != NULL)
		wpCanvasDestroy(m_canvas);
}

void WpTextWindow::setPosition(const sce::Vectormath::Simd::Aos::Vector4 *pos)
{
	WpTextWindowNode *node = reinterpret_cast<WpTextWindowNode *>(m_panel.m_node);
	node->m_position.setXYZ(pos->getXYZ());
	node->m_dirty = 2;
}

int WpTextWindow::updateText()
{
	return reinterpret_cast<int>(m_canvas->getRect());
}

void WpTextWindow::setTailSize(float ratio, unsigned char showTail)
{
	int span = 0;
	if (m_animTail.m_player != NULL) {
		WpGuiResource *res = m_animTail.m_resource;
		int yMax = wpGuiAnimFindFrame(res->m_data, "Frame_R_YMax_4");
		int yMin = wpGuiAnimFindFrame(res->m_data, "Frame_R_YMin_3");
		span = yMax - yMin;
	}
	int offset = static_cast<int>(static_cast<float>(span) * ratio);
	if (m_animTail.m_player != NULL) {
		WpGuiAnimPlayer *player = m_animTail.m_player;
		int yMin = wpGuiAnimFindFrame(m_animTail.m_resource->m_data, "Frame_R_YMin_3");
		wpGuiAnimSetFrame(player, yMin + offset);
		if (m_animTail.m_player != NULL)
			m_animTail.m_player->m_mode = 2;
	}
	if (showTail != 0) {
		if (m_animTailSize.m_player != NULL) {
			WpGuiAnimPlayer *player = m_animTailSize.m_player;
			int frame = wpGuiAnimFindFrame(m_animTailSize.m_resource->m_data, "Item1_1");
			wpGuiAnimSetFrame(player, frame);
			if (m_animTailSize.m_player != NULL)
				m_animTailSize.m_player->m_mode = 2;
		}
	} else {
		int curFrame = 0;
		if (m_animTailSize.m_player != NULL)
			curFrame = m_animTailSize.m_player->m_frame;
		int targetFrame = 0;
		if (m_animTailSize.m_player != NULL)
			targetFrame = wpGuiAnimFindFrame(m_animTailSize.m_resource->m_data, "Item1_1");
		if (curFrame == targetFrame && m_animTailSize.m_player != NULL) {
			WpGuiAnimPlayer *player = m_animTailSize.m_player;
			int frame = wpGuiAnimFindFrame(m_animTailSize.m_resource->m_data, "Item1_1");
			wpGuiAnimSetFrame(player, frame);
			if (m_animTailSize.m_player != NULL)
				wpGuiAnimPlay(m_animTailSize.m_player);
		}
	}
}

int WpTextWindow::open(const wchar_t *text)
{
	m_state = 1;
	m_canvas = wpCanvasCreate();
	m_canvas->setSize(378, 348);
	m_canvas->attach(&m_panel, "Text");
	m_canvas->setText(text);
	m_flagB = 0;
	m_flagA = 0;
	return 0;
}

int WpTextWindow::isTextFinished() const
{
	if (m_canvas != NULL)
		return m_canvas->isReady() != 0;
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
