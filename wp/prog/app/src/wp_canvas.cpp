#include "wp_canvas.h"
#include "wp_gui_font_pool.h"
#include "wp_gui_panel.h"

#include <deque>
#include <new>
#include <string.h>
#include <utility>

extern void *g_canvasDefaultContext;
extern WpGuiFontEngine *g_guiFontEngine;

struct WpCanvasReleaseQueue {
	uint32_t m_frame;
	uint32_t m_delay;
	void (*m_releaseFn)(void *);
	std::deque<std::pair<uint32_t, void *>, WpGuiAllocator<std::pair<uint32_t, void *> > > m_items;

	void push(void *target)
	{
		m_items.push_back(std::pair<uint32_t, void *>(m_frame + m_delay, target));
	}
};

extern WpCanvasReleaseQueue *g_guiFontReleaseQueue;
class WpGuiPanel;
extern void *wpSceneFindNode(void *rootPtr, const char *name);
extern void wpCanvasNodeAttach(WpGuiPanel *src, const char *srcName, WpGuiPanel *dst, const char *dstName);

struct WpCanvasTextObj {
	virtual ~WpCanvasTextObj() {}
	virtual void release() = 0;
	virtual void setText(const wchar_t *text, int mode) = 0;
};

/* 0x8107abea */
void WpCanvas::renderTextThread(const wchar_t *text)
{
	typedef std::basic_string<wchar_t, std::char_traits<wchar_t>, WpGuiAllocator<wchar_t> > GuiWStr;
	GuiWStr out;
	WpGuiWideCursor cur;
	wpGuiWideCursorInit(&cur, text);
	while (*cur.m_ptr != 0 && static_cast<uint16_t>(*cur.m_ptr) <= 0x20u)
		++cur.m_ptr;
	while (*cur.m_ptr != 0) {
		WpGuiWideCursor lineStart;
		WpGuiWideCursor scan;
		wpGuiWideCursorInit(&lineStart, cur.m_ptr);
		wpGuiWideCursorInit(&scan, NULL);
		int w = 0;
		int h = 0;
		while (*cur.m_ptr != 0 && *cur.m_ptr != '\n') {
			scan.m_ptr = cur.m_ptr;
			wpGuiWideCursorAdvanceWord(&scan);
			g_guiFontEngine->measureString(
				reinterpret_cast<const uint16_t *>(lineStart.m_ptr),
				reinterpret_cast<const uint16_t *>(scan.m_ptr),
				&w, &h);
			if (w > m_width) {
				g_guiFontEngine->measureString(
					reinterpret_cast<const uint16_t *>(cur.m_ptr),
					reinterpret_cast<const uint16_t *>(scan.m_ptr),
					&w, &h);
				if (w > m_width) {
					for (;;) {
						scan.m_ptr = cur.m_ptr;
						wpGuiWideCursorAdvanceChar(&scan);
						g_guiFontEngine->measureString(
							reinterpret_cast<const uint16_t *>(lineStart.m_ptr),
							reinterpret_cast<const uint16_t *>(scan.m_ptr),
							&w, &h);
						if (w > m_width)
							break;
						cur.m_ptr = scan.m_ptr;
					}
					g_guiFontEngine->measureString(
						reinterpret_cast<const uint16_t *>(cur.m_ptr),
						reinterpret_cast<const uint16_t *>(scan.m_ptr),
						&w, &h);
					if (w > m_width) {
						for (;;) {
							scan.m_ptr = cur.m_ptr + 1;
							g_guiFontEngine->measureString(
								reinterpret_cast<const uint16_t *>(lineStart.m_ptr),
								reinterpret_cast<const uint16_t *>(scan.m_ptr),
								&w, &h);
							if (w > m_width)
								break;
							cur.m_ptr = scan.m_ptr;
						}
					}
				}
				break;
			}
			cur.m_ptr = scan.m_ptr;
		}
		scan.m_ptr = cur.m_ptr;
		while (static_cast<uint16_t>(scan.m_ptr[-1]) <= 0x20u) {
			--scan.m_ptr;
		}
		g_guiFontEngine->measureString(
			reinterpret_cast<const uint16_t *>(lineStart.m_ptr),
			reinterpret_cast<const uint16_t *>(scan.m_ptr),
			&w, &h);
		if (m_rect.m_x < w)
			m_rect.m_x = static_cast<int16_t>(w);
		m_rect.m_y = static_cast<int16_t>(m_rect.m_y + h);
		if (!out.empty())
			out.append(L"\n");
		GuiWStr line(lineStart.m_ptr, static_cast<size_t>(scan.m_ptr - lineStart.m_ptr));
		out.append(line);
		while (*cur.m_ptr != 0 && static_cast<uint16_t>(*cur.m_ptr) <= 0x20u)
			++cur.m_ptr;
	}
	size_t len = out.size();
	m_font = g_guiAllocator->allocate((len + 1) * sizeof(wchar_t));
	wcsncpy(static_cast<wchar_t *>(m_font), out.c_str(), len);
	static_cast<wchar_t *>(m_font)[len] = 0;
	WpCanvasTextObj *textObj = static_cast<WpCanvasTextObj *>(g_guiFontEngine->createText());
	m_surface = reinterpret_cast<WpCanvasSurface *>(textObj);
	textObj->setText(static_cast<const wchar_t *>(m_font), 0);
}

static int wpCanvasThreadEntry(SceSize argSize, void *argBlock)
{
	(void)argSize;
	WpCanvas *canvas = *static_cast<WpCanvas **>(argBlock);
	canvas->renderTextThread(canvas->m_textBuf);
	g_guiAllocator->deallocate(canvas->m_textBuf);
	canvas->m_textBuf = NULL;
	canvas->m_state = 2;
	sceKernelExitDeleteThread(0);
	return 0;
}

WpCanvas::WpCanvas()
	: m_state(0)
	, m_width(0)
	, m_height(0)
	, m_threadId(0)
	, m_textBuf(NULL)
	, m_font(NULL)
	, m_surface(NULL)
	, m_node(NULL)
	, m_panel(NULL)
	, m_nodeName()
	, m_visible(0)
{
	m_rect.m_x = 0;
	m_rect.m_y = 0;
}

/* 0x8107a2fc, 0x8107a7ca */
WpCanvas::~WpCanvas()
{
	if (m_threadId != 0)
		sceKernelWaitThreadEndCB(m_threadId, NULL, NULL);
	if (m_node != NULL) {
		WpGuiPanel *panel = reinterpret_cast<WpGuiPanel *>(m_node);
		panel->~WpGuiPanel();
		g_guiAllocator->deallocate(panel);
	}
	if (m_surface != NULL) {
		g_guiFontEngine->markPending(m_surface);
		g_guiFontReleaseQueue->push(m_surface);
	}
	if (m_textBuf != NULL)
		g_guiAllocator->deallocate(m_textBuf);
	if (m_font != NULL)
		g_guiAllocator->deallocate(m_font);
}

void WpCanvas::setSize(int16_t width, int16_t height)
{
	m_width = width;
	m_height = height;
}

WpCanvasRect *WpCanvas::getRect()
{
	return &m_rect;
}

void WpCanvas::setText(const wchar_t *text)
{
	size_t len = wcslen(text);
	m_textBuf = static_cast<wchar_t *>(g_guiAllocator->allocate((len + 1) * sizeof(wchar_t)));
	wcsncpy(m_textBuf, text, len);
	m_textBuf[len] = 0;
	m_state = 1;
	SceUID thid = sceKernelCreateThread(
		"Canvas:thread",
		wpCanvasThreadEntry,
		0x1000010a,
		0x1000,
		0,
		0x70000,
		NULL);
	WpCanvas *self = this;
	sceKernelStartThread(thid, sizeof(self), &self);
}

int WpCanvas::isReady()
{
	return m_state == 3;
}

void WpCanvas::setVisible(unsigned char visible)
{
	m_visible = visible;
	if (m_state == 3)
		m_node->m_data->m_visible = visible;
}

void WpCanvas::attach(void *panel, const char *name)
{
	if (panel != NULL && name != NULL) {
		m_panel = panel;
		m_nodeName = name;
		if (m_state == 3) {
			WpCanvasNodeData *root = static_cast<WpCanvasNodeData *>(wpSceneFindNode(m_node->m_data, "FontRoot"));
			root->m_transform = sce::Vectormath::Simd::Aos::Matrix4(
				sce::Vectormath::Simd::Aos::Vector4(1.0f, 0.0f, 0.0f, 0.0f),
				sce::Vectormath::Simd::Aos::Vector4(0.0f, 1.0f, 0.0f, 0.0f),
				sce::Vectormath::Simd::Aos::Vector4(0.0f, 0.0f, 1.0f, 0.0f),
				sce::Vectormath::Simd::Aos::Vector4(0.0f, 3.0f, 0.0f, 1.0f));
			wpCanvasNodeAttach(reinterpret_cast<WpGuiPanel *>(m_node), "FontRoot",
					   reinterpret_cast<WpGuiPanel *>(panel), name);
		}
	}
}

void WpCanvas::update()
{
	if (m_state > 1 && m_state <= 2) {
		if (m_surface->isReady()) {
			m_state = 3;
			WpCanvasNode *node = static_cast<WpCanvasNode *>(wpGuiAlloc(sizeof(WpCanvasNode), g_guiAllocator));
			if (node != NULL)
				new (node) WpGuiPanel(static_cast<WpGuiNode *>(m_surface->getResource()), g_canvasDefaultContext);
			m_node = node;
			attach(m_panel, m_nodeName.c_str());
			setVisible(m_visible);
		}
	}
}

void WpCanvas::onReset()
{
}

WpCanvas *wpCanvasCreate()
{
	WpCanvas *canvas = static_cast<WpCanvas *>(wpGuiAlloc(sizeof(WpCanvas), g_guiAllocator));
	if (canvas != NULL)
		return new (canvas) WpCanvas();
	return NULL;
}

void wpCanvasDestroy(WpCanvas *canvas)
{
	WpMemAllocator *alloc = g_guiAllocator;
	if (canvas != NULL) {
		canvas->~WpCanvas();
		alloc->deallocate(canvas);
	}
}
