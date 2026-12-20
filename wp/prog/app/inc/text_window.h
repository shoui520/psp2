#pragma once

#include <stdint.h>
#include <vectormath/cpp/vectormath_aos.h>

#include "wp_canvas.h"
#include "wp_gui_panel.h"

struct WpTextWindowNode {
	uint8_t m_header[0x114];
	uint8_t m_visible;
	uint8_t m_visibilityFlags[7];
	int m_dirty;
	uint8_t m_matrixState[0x40];
	sce::Vectormath::Simd::Aos::Vector4 m_position;
};

class WpTextWindow {
public:
	explicit WpTextWindow(void *parent);
	~WpTextWindow();

	void setPosition(const sce::Vectormath::Simd::Aos::Vector4 *pos);
	int updateText();
	void setTailSize(float ratio, unsigned char showTail);
	int open(const wchar_t *text);
	void update();
	int isTextFinished() const;
	void setFlagA();
	void setFlagB();
	int isClosed() const;

private:
	int m_state;
	uint8_t m_flagA;
	uint8_t m_flagB;
	uint8_t m_flagsReserved[2];
	WpGuiPanel m_panel;
	WpGuiAnim m_animInOut;
	WpGuiAnim m_animSize2;
	WpGuiAnim m_animSize1;
	WpGuiAnim m_animTail;
	WpGuiAnim m_animTailSize;
	WpCanvas *m_canvas;
};
