#include "text_window.h"
#include "wp_gui_audio.h"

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

void WpTextWindow::update()
{
	if (m_canvas != NULL)
		m_canvas->update();

	switch (m_state) {
	case 0:
		break;
	case 1:
		if (m_canvas->isReady() != 0 && m_flagA != 0) {
			WpTextWindowNode *node = reinterpret_cast<WpTextWindowNode *>(m_panel.m_node);
			node->m_visible = 1;
			WpGuiAnimPlayer *inOut = m_animInOut.m_player;
			if (inOut != NULL) {
				int frame = wpGuiAnimFindFrame(m_animInOut.m_resource->m_data, "IN_1");
				wpGuiAnimSetFrame(inOut, frame);
				if (m_animInOut.m_player != NULL)
					wpGuiAnimPlay(m_animInOut.m_player);
			}
			const int16_t *rect = reinterpret_cast<const int16_t *>(m_canvas->getRect());
			int w = rect[0];
			int h = rect[1];
			WpGuiAnimPlayer *size2 = m_animSize2.m_player;
			int xOffset = 0;
			if (size2 != NULL) {
				WpGuiResource *res = m_animSize2.m_resource;
				int xMax = wpGuiAnimFindFrame(res->m_data, "Frame_XMax_1");
				int xMin = wpGuiAnimFindFrame(res->m_data, "Frame_XMin_1");
				size2 = m_animSize2.m_player;
				xOffset = (w * (xMax - xMin) + 377) / 378;
			}
			if (size2 != NULL) {
				int xMin = wpGuiAnimFindFrame(m_animSize2.m_resource->m_data, "Frame_XMin_1");
				wpGuiAnimSetFrame(size2, xMin + xOffset);
				if (m_animSize2.m_player != NULL)
					m_animSize2.m_player->m_mode = 2;
			}
			WpGuiAnimPlayer *size1 = m_animSize1.m_player;
			int yOffset = 0;
			if (size1 != NULL) {
				WpGuiResource *res = m_animSize1.m_resource;
				int yMax = wpGuiAnimFindFrame(res->m_data, "Frame_YMax_1");
				int yMin = wpGuiAnimFindFrame(res->m_data, "Frame_YMin_1");
				size1 = m_animSize1.m_player;
				yOffset = (h * (yMax - yMin) + 347) / 348;
			}
			if (size1 != NULL) {
				int yMin = wpGuiAnimFindFrame(m_animSize1.m_resource->m_data, "Frame_YMin_1");
				wpGuiAnimSetFrame(size1, yMin + yOffset);
				if (m_animSize1.m_player != NULL)
					m_animSize1.m_player->m_mode = 2;
			}
			g_guiAudioEngine->play("S_tickle", g_sndTickle, 1.0f);
			m_canvas->setVisible(1);
			m_state = 2;
		}
		break;
	case 2:
		if (m_animInOut.m_player != NULL && m_animInOut.m_player->m_mode == 3)
			break;
		m_state = 3;
		/* fall through */
	case 3:
		if (m_flagB != 0) {
			WpGuiAnimPlayer *inOut = m_animInOut.m_player;
			if (inOut != NULL) {
				int frame = wpGuiAnimFindFrame(m_animInOut.m_resource->m_data, "OUT_1");
				wpGuiAnimSetFrame(inOut, frame);
				if (m_animInOut.m_player != NULL)
					wpGuiAnimPlay(m_animInOut.m_player);
			}
			m_state = 4;
		}
		break;
	case 4:
		if (m_animInOut.m_player != NULL && m_animInOut.m_player->m_mode == 3)
			break;
		reinterpret_cast<WpTextWindowNode *>(m_panel.m_node)->m_visible = 0;
		wpCanvasDestroy(m_canvas);
		m_canvas = NULL;
		m_state = 0;
		break;
	default:
		break;
	}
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
