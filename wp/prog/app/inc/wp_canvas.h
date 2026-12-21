#pragma once

#include <new>
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <wchar.h>
#include <kernel.h>
#include <vectormath/cpp/vectormath_aos.h>

#include "wp_bpm_loader.h"

struct WpCanvasSurface {
	virtual ~WpCanvasSurface() {}
	virtual void release() = 0;
	virtual int isReady() = 0;
	virtual void *getResource() = 0;
};

struct WpCanvasNodeData {
	uint8_t m_header[0x88];
	sce::Vectormath::Simd::Aos::Matrix4 m_transform;
	uint8_t m_state[0x4C];
	uint8_t m_visible;
};

struct WpCanvasNode {
	void *m_owner;
	void *m_texture;
	WpCanvasNodeData *m_data;
	int m_flags;
};

struct WpCanvasRect {
	int16_t m_x;
	int16_t m_y;
};

class WpCanvasBase {
public:
	virtual ~WpCanvasBase() {}
	virtual void setSize(int16_t width, int16_t height) = 0;
	virtual WpCanvasRect *getRect() = 0;
	virtual void setText(const wchar_t *text) = 0;
	virtual int isReady() = 0;
	virtual void setVisible(unsigned char visible) = 0;
	virtual void attach(void *panel, const char *name) = 0;
	virtual void update() = 0;
	virtual void onReset() = 0;
};

class WpCanvas : public WpCanvasBase {
public:
	WpCanvas();
	virtual ~WpCanvas();
	virtual void setSize(int16_t width, int16_t height);
	virtual WpCanvasRect *getRect();
	virtual void setText(const wchar_t *text);
	virtual int isReady();
	virtual void setVisible(unsigned char visible);
	virtual void attach(void *panel, const char *name);
	virtual void update();
	virtual void onReset();

	void renderTextThread(const wchar_t *text);

	int m_state;
	int16_t m_width;
	int16_t m_height;
	WpCanvasRect m_rect;
	SceUID m_threadId;
	wchar_t *m_textBuf;
	void *m_font;
	WpCanvasSurface *m_surface;
	WpCanvasNode *m_node;
	void *m_context;
	void *m_panel;
	std::basic_string<char, std::char_traits<char>, WpGuiAllocator<char> > m_nodeName;
	unsigned char m_visible;
};

WpCanvas *wpCanvasCreate();
void wpCanvasDestroy(WpCanvas *canvas);
