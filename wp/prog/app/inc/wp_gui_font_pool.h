#pragma once

#include <stddef.h>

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

int wpUltPoolInit(WpGuiFontProxyBase *alloc);
void wpUltPoolTerm();
void *wpUltAllocA(size_t size);
void wpUltFreeA(void *ptr);
void *wpUltAllocB(size_t size);
void wpUltFreeB(void *ptr);
void *wpUltCreateFontEngine(const void *params);
