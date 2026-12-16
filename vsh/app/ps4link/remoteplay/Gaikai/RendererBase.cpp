#include "RendererBase.h"
#include "RendererFontData.h"
#include "GaikaiProfiler.h"

#include <string.h>

CreateRenderableFn RendererBase::s_createRenderableFn = 0;
RendererBase *RendererBase::s_instance = 0;

static float scaleGlyphCoord(float coord, float scale)
{
	return (coord * 0.015625f) * scale;
}

Renderable *gk_createRenderable(int type, void *param)
{
	if (RendererBase::s_createRenderableFn != 0)
		return RendererBase::s_createRenderableFn(type, param);
	return 0;
}

void gk_destroyRenderable(Renderable *renderable)
{
	if (renderable != 0) {
		if (RendererBase::getInstance() != 0)
			RendererBase::getInstance()->m_deleteQueue.push(renderable);
	}
}

void gk_unpackFont(FontGlyphInfo *glyphs, uint8_t *texBuf, int width, int height)
{
	if (texBuf != 0) {
		const uint32_t *src = &s_fontBitmapData[1];
		uint32_t bits = s_fontBitmapData[0];
		uint32_t bitsLeft = 32;
		memset(texBuf, 0, (size_t)(height * width));

		for (int y = 1; y < 287; ++y) {
			for (int x = 1; x < 255; ++x) {
				int idx = y * width + x;
				if (bitsLeft == 0) {
					bits = *src++;
					bitsLeft = 32;
				}
				int flag = bits & 1;
				bits >>= 1;
				bitsLeft--;
				if (flag != 0) {
					if (bitsLeft < 3) {
						bits = *src++;
						bitsLeft = 32;
					}
					texBuf[idx] = (uint8_t)(32 * (bits & 7) + 31);
					bits >>= 3;
					bitsLeft -= 3;
				} else {
					texBuf[idx] = 0;
				}
			}
		}
	}

	if (glyphs != 0) {
		float invHeight = 1.0f / (float)height;
		for (int i = 0; i < 95; ++i) {
			glyphs[i].texLeft = (float)s_fontTexX[i] * 0.00390625f;
			glyphs[i].texTop = (float)s_fontTexY[i] * invHeight;
			glyphs[i].texRight = (float)(s_fontTexX[i] + s_fontWidth[i]) * 0.00390625f;
			glyphs[i].texBottom = (float)(s_fontTexY[i] + s_fontHeight[i]) * invHeight;
			glyphs[i].left = s_fontOffsetX[i];
			glyphs[i].top = s_fontOffsetY[i];
			glyphs[i].right = (int16_t)(s_fontOffsetX[i] + s_fontWidth[i]);
			glyphs[i].bottom = (int16_t)(s_fontOffsetY[i] + s_fontHeight[i]);
			glyphs[i].advance = (s_fontAdvance[i] + 8) >> 4;
			glyphs[i].padTexLeft = ((float)s_fontTexX[i] - 0.5f) * 0.00390625f;
			glyphs[i].padTexTop = ((float)s_fontTexY[i] - 0.5f) * invHeight;
			glyphs[i].padTexRight = ((float)(s_fontTexX[i] + s_fontWidth[i]) + 0.5f) * 0.00390625f;
			glyphs[i].padTexBottom = ((float)(s_fontTexY[i] + s_fontHeight[i]) + 0.5f) * invHeight;
			glyphs[i].padLeft = (float)s_fontOffsetX[i] - 0.5f;
			glyphs[i].padTop = (float)s_fontOffsetY[i] - 0.5f;
			glyphs[i].padRight = (float)(s_fontOffsetX[i] + s_fontWidth[i]) + 0.5f;
			glyphs[i].padBottom = (float)(s_fontOffsetY[i] + s_fontHeight[i]) + 0.5f;
			glyphs[i].advanceF = (float)s_fontAdvance[i] * 0.0625f;
		}
	}
}

RendererBase::RendererBase()
	: m_stopping(false)
	, m_renderThread(0)
	, m_userData(0)
	, m_initEvent(false, 0)
	, m_renderablesLock()
	, m_renderables()
	, m_deleteQueue(0)
{
	m_glyphs = new FontGlyphInfo[95];
	m_fontTexture = new uint8_t[256 * 288];
	m_fontWidth = 256;
	m_fontHeight = 288;
	gk_unpackFont(m_glyphs, m_fontTexture, 256, 288);
}

RendererBase::~RendererBase()
{
	stopRenderThread();
	processDeleteQueue();
	if (m_glyphs != 0) {
		delete[] m_glyphs;
		m_glyphs = 0;
	}
	if (m_fontTexture != 0) {
		delete[] m_fontTexture;
		m_fontTexture = 0;
	}
}

void RendererBase::setInstance(RendererBase *instance)
{
	s_instance = instance;
}

RendererBase *RendererBase::getInstance()
{
	return s_instance;
}

void RendererBase::startRenderThread()
{
	if (m_renderThread == 0) {
		m_stopping = false;
		m_renderThread = new WorkerThread("Render Thread", 5, 0, &RendererBase::onThreadTick, this, false, 0x8000);
		m_renderThread->setStartCallback(&RendererBase::onThreadStart, this);
		m_renderThread->setEndCallback(&RendererBase::onThreadEnd, this);
		m_initEvent.reset();
		m_renderThread->start();
		m_initEvent.wait();
	}
}

void RendererBase::stopRenderThread()
{
	if (m_renderThread != 0) {
		m_stopping = true;
		m_renderThread->stop();
		delete m_renderThread;
		m_renderThread = 0;
	}
}

void RendererBase::addRenderable(Renderable *renderable)
{
	AutoLock lock(&m_renderablesLock);
	m_renderables.push_back(renderable);
}

void RendererBase::removeRenderable(Renderable *renderable)
{
	AutoLock lock(&m_renderablesLock);
	for (std::list<Renderable *>::iterator it = m_renderables.begin(); it != m_renderables.end(); ++it) {
		if (*it == renderable) {
			m_renderables.erase(it);
			break;
		}
	}
}

void RendererBase::renderFrame()
{
	processDeleteQueue();
	{
		GaikaiProfilerScope preRenderScope(GaikaiProfiler::getInstance(), GaikaiProfiler::Category_GraphicsPreRender, 0);
		{
			AutoLock lock(&m_renderablesLock);
			for (std::list<Renderable *>::iterator it = m_renderables.begin(); it != m_renderables.end(); ++it)
				(*it)->update();
		}
		onPreRender();
		onClear();
	}
	onBeginFrame();
	{
		AutoLock lock(&m_renderablesLock);
		for (std::list<Renderable *>::iterator it = m_renderables.begin(); it != m_renderables.end(); ++it)
			(*it)->render();
	}
	{
		GaikaiProfilerScope presentScope(GaikaiProfiler::getInstance(), GaikaiProfiler::Category_GraphicsPresent, 0);
		onEndFrame();
		onPresent();
	}
}

bool RendererBase::layoutGlyph(char c, const float *origin, const float *scale,
	float charWidth, float lineHeight,
	float *cursorX, float *cursorY,
	float *outLeft, float *outTop, float *outTexLeft, float *outTexTop,
	float *outRight, float *outBottom, float *outTexRight, float *outTexBottom)
{
	int ch = c;
	int idx = ch - 32;
	float stepX = charWidth * scale[0];

	if (c == ' ') {
		*cursorX += stepX;
		return false;
	}
	if (c == '\t') {
		*cursorX += stepX * 3.0f;
		return false;
	}
	if (c == '\n') {
		*cursorX = 0.0f;
		*cursorY -= lineHeight * scale[1];
		return false;
	}
	if (idx < 0 || idx >= 95)
		return false;

	FontGlyphInfo *glyph = &m_glyphs[idx];
	*outLeft = (origin[0] + *cursorX) + scaleGlyphCoord(glyph->padLeft, scale[0]);
	*outTop = (origin[1] + *cursorY) - scaleGlyphCoord(glyph->padTop, scale[1]);
	*outRight = (origin[0] + *cursorX) + scaleGlyphCoord(glyph->padRight, scale[0]);
	*outBottom = (origin[1] + *cursorY) - scaleGlyphCoord(glyph->padBottom, scale[1]);
	*outTexLeft = glyph->padTexLeft;
	*outTexRight = glyph->padTexRight;
	*outTexTop = glyph->padTexTop;
	*outTexBottom = glyph->padTexBottom;
	*cursorX += stepX;
	return true;
}

void RendererBase::onThreadStart(void *arg)
{
	RendererBase *self = static_cast<RendererBase *>(arg);
	if (self != 0) {
		self->onCreateResources();
		self->onInitContext();
		self->m_initEvent.set();
	}
}

void RendererBase::onThreadEnd(void *arg)
{
	RendererBase *self = static_cast<RendererBase *>(arg);
	if (self != 0)
		self->onDestroyContext();
}

void RendererBase::onThreadTick(void *arg)
{
	RendererBase *self = static_cast<RendererBase *>(arg);
	if (self != 0)
		self->renderFrame();
}

void RendererBase::processDeleteQueue()
{
	bool notified = false;
	Renderable *item = 0;
	while (m_deleteQueue.pop(&item, 0)) {
		if (!notified) {
			onBeforeDeleteRenderables();
			notified = true;
		}
		if (item != 0)
			reinterpret_cast<RenderTexture *>(item)->release();
	}
}
