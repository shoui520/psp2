#pragma once

#include <stdint.h>
#include <vectormath/cpp/vectormath_aos.h>

struct WpTextRenderer {
	virtual ~WpTextRenderer() {}
	virtual void setSize(int width, int height) = 0;
	virtual int update() = 0;
	virtual void setText(const void *text) = 0;
	virtual int isReady() = 0;
	virtual void setVisible(unsigned char visible) = 0;
	virtual void attach(void *panel, const char *name) = 0;
};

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
	void setPosition(const sce::Vectormath::Simd::Aos::Vector4 *pos);
	int updateText();
	int isTextFinished() const;
	void setFlagA();
	void setFlagB();
	int isClosed() const;

private:
	int m_state;
	uint8_t m_flagA;
	uint8_t m_flagB;
	uint8_t m_flagsReserved[2];
	uint8_t m_panel[8];
	WpTextWindowNode *m_node;
	uint8_t m_animData[0x40];
	WpTextRenderer *m_text;
};
