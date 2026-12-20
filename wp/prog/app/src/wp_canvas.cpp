#include "wp_canvas.h"
#include "wp_gui_panel.h"

#include <new>
#include <string.h>

extern void *g_canvasDefaultContext;
class WpGuiPanel;
extern void *wpSceneFindNode(void *rootPtr, const char *name);
extern void wpCanvasNodeAttach(WpGuiPanel *src, const char *srcName, WpGuiPanel *dst, const char *dstName);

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
