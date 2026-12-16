#ifndef GAIKAI_RENDERER_BASE_H
#define GAIKAI_RENDERER_BASE_H

#include "CriticalSection.h"
#include "GaikaiEvent.h"
#include "GaikaiQueue.h"
#include "WorkerThread.h"

#include <stdint.h>
#include <list>

struct FontGlyphInfo {
	float texLeft;
	float texTop;
	float texRight;
	float texBottom;
	int16_t left;
	int16_t top;
	int16_t right;
	int16_t bottom;
	int advance;
	float padTexLeft;
	float padTexTop;
	float padTexRight;
	float padTexBottom;
	float padLeft;
	float padTop;
	float padRight;
	float padBottom;
	float advanceF;
};

class RenderTexture {
public:
	virtual void bind() = 0;
	virtual uint32_t getWidth() const = 0;
	virtual uint32_t getHeight() const = 0;
	virtual void upload() = 0;
	virtual void unbind() = 0;
	virtual void destroy() = 0;
	virtual void release() = 0;
};

class Renderable {
public:
	virtual ~Renderable() {}
	virtual void update() = 0;
	virtual void render() = 0;
};

typedef Renderable *(*CreateRenderableFn)(int type, void *param);

Renderable *gk_createRenderable(int type, void *param);
void gk_destroyRenderable(Renderable *renderable);
void gk_unpackFont(FontGlyphInfo *glyphs, uint8_t *texBuf, int width, int height);

class RendererBase {
public:
	RendererBase();
	virtual ~RendererBase();

	virtual void startRenderThread();
	virtual void stopRenderThread();
	virtual void createTexture() = 0;
	virtual void destroyTexture() = 0;
	virtual void updateTexture() = 0;
	virtual void drawTexture() = 0;
	virtual void createVertexBuffer() = 0;
	virtual void destroyVertexBuffer() = 0;
	virtual void drawVertexBuffer() = 0;
	virtual void drawRect(const float *pos, const float *size, const float *color) {}
	virtual void drawImage(const float *pos, const float *size, const float *color, RenderTexture *tex) {}
	virtual void drawText(const char *text, const float *pos, const float *size, const float *color) {}
	virtual void onInitContext() = 0;
	virtual void onCreateResources() = 0;
	virtual void onDestroyContext() = 0;
	virtual void onResetContext() {}
	virtual void onBeginFrame() = 0;
	virtual void onClear() = 0;
	virtual void onPreRender() = 0;
	virtual void onEndFrame() = 0;
	virtual void onPresent() = 0;
	virtual void onBeforeDeleteRenderables() {}

	static void setInstance(RendererBase *instance);
	static RendererBase *getInstance();

	void addRenderable(Renderable *renderable);
	void removeRenderable(Renderable *renderable);
	void renderFrame();
	bool layoutGlyph(char c, const float *origin, const float *scale,
		float charWidth, float lineHeight,
		float *cursorX, float *cursorY,
		float *outLeft, float *outTop, float *outTexLeft, float *outTexTop,
		float *outRight, float *outBottom, float *outTexRight, float *outTexBottom);

	static void onThreadStart(void *arg);
	static void onThreadEnd(void *arg);
	static void onThreadTick(void *arg);

	void processDeleteQueue();

	FontGlyphInfo *m_glyphs;
	uint8_t *m_fontTexture;
	int m_fontWidth;
	int m_fontHeight;
	bool m_stopping;
	WorkerThread *m_renderThread;
	void *m_userData;
	GaikaiEvent m_initEvent;
	CriticalSection m_renderablesLock;
	std::list<Renderable *> m_renderables;
	GaikaiQueue<Renderable *> m_deleteQueue;

	static CreateRenderableFn s_createRenderableFn;
	static RendererBase *s_instance;
};

#endif
