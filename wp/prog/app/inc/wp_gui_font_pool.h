#pragma once

#include <stddef.h>
#include <stdint.h>

struct WpGuiFontProxyBase {
	virtual ~WpGuiFontProxyBase() {}
	virtual void *alloc(size_t size) = 0;
	virtual void *allocAligned(size_t align, size_t size) = 0;
	virtual void *realloc(void *ptr, size_t size) = 0;
	virtual void free(void *ptr) = 0;
	virtual void *allocArray(size_t size, int tag, int info) = 0;
	virtual void *allocAlignedArray(size_t align, size_t size, int tag, int info) = 0;
	virtual void *reallocArray(void *ptr, size_t size, int tag, int info) = 0;
	virtual void freeArray(void *ptr, int tag, int info) = 0;
};

struct WpGuiFontEngineParams {
	uint32_t m_flags;
	uint32_t m_maxOpenFiles;
	uint32_t m_cacheSize;
	void *m_userData;
	void *(*m_alloc)(void *userData, size_t size);
	void *(*m_realloc)(void *userData, void *ptr, size_t size);
	void (*m_free)(void *userData, void *ptr);
};

struct WpGuiFontEngine {
	virtual ~WpGuiFontEngine() {}
	virtual int openFont(uint16_t lang, uint16_t family, uint16_t style, float size) = 0;
	virtual int openUserFile(void *filename) = 0;
	virtual int openUserMemory(void *addr, uint32_t size) = 0;
	virtual int addBitmapFont(void *texture, const void *glyphs) = 0;
	virtual int setPalette(unsigned int faceIdx, int code, int color) = 0;
	virtual void measureString(const uint16_t *str, const uint16_t *end, int *outW, int *outH) = 0;
	virtual void *createText() = 0;
	virtual int markPending(void *text) = 0;
	virtual int markRelease(void *text) = 0;
	virtual void update() = 0;
};

struct WpGuiWideCursor {
	const wchar_t *m_ptr;
};

void wpGuiWideCursorInit(WpGuiWideCursor *cur, const wchar_t *str);
int wpGuiWideCursorAdvanceChar(WpGuiWideCursor *cur);
int wpGuiWideCursorAdvanceWord(WpGuiWideCursor *cur);
int wpGuiKinsokuClassify(uint16_t ch, uint8_t isStart);
const wchar_t *wpGuiKinsokuInit();

int wpUltPoolInit(WpGuiFontProxyBase *alloc);
void wpUltPoolTerm();
void *wpUltAllocA(size_t size);
void wpUltFreeA(void *ptr);
void *wpUltAllocB(size_t size);
void wpUltFreeB(void *ptr);
void *wpUltCreateFontEngine(const void *params);
