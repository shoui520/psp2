#include "wp_gui_font_pool.h"
#include "wp_gui_material.h"
#include "wp_bpm_loader.h"

#include <arm_neon.h>
#include <font/libpvf.h>
#include <map>
#include <set>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ult.h>
#include <vector>
#include <vectormath.h>
#include <wchar.h>

/* 0x81225ad8 */
struct WpFontLibcAllocator : public WpGuiFontProxyBase {
	virtual ~WpFontLibcAllocator() {}
	virtual void *alloc(size_t size) { return malloc(size); }
	virtual void *allocAligned(size_t align, size_t size) { return memalign(align, size); }
	virtual void *realloc(void *ptr, size_t size) { return ::realloc(ptr, size); }
	virtual void free(void *ptr) { ::free(ptr); }
	virtual void *allocArray(size_t size, int tag, int info)
	{
		(void)tag;
		(void)info;
		return malloc(size);
	}
	virtual void *allocAlignedArray(size_t align, size_t size, int tag, int info)
	{
		(void)tag;
		(void)info;
		return memalign(align, size);
	}
	virtual void *reallocArray(void *ptr, size_t size, int tag, int info)
	{
		(void)tag;
		(void)info;
		return ::realloc(ptr, size);
	}
	virtual void freeArray(void *ptr, int tag, int info)
	{
		(void)tag;
		(void)info;
		::free(ptr);
	}
};

static WpFontLibcAllocator s_defaultFontAlloc;

class BxVFont;
static BxVFont *bxVFontNewEngine(void *mem, const void *params);
WpGuiFontProxyBase *g_ultAlloc = &s_defaultFontAlloc;
static void *g_ultPoolWorkArea;
static SceUltWaitingQueueResourcePool g_ultPool;

int wpUltPoolInit(WpGuiFontProxyBase *alloc)
{
	WpGuiFontProxyBase *cur = g_ultAlloc;
	if (alloc != NULL) {
		g_ultAlloc = alloc;
		cur = alloc;
	}
	uint32_t workAreaSize = sceUltWaitingQueueResourcePoolGetWorkAreaSize(8, 3);
	void *workArea = cur->alloc(workAreaSize);
	g_ultPoolWorkArea = workArea;
	memset(&g_ultPool, 0, sizeof(g_ultPool));
	return sceUltWaitingQueueResourcePoolCreate(&g_ultPool, "resource pool", 8, 3,
						    workArea, NULL);
}

void wpUltPoolTerm()
{
	sceUltWaitingQueueResourcePoolDestroy(&g_ultPool);
	g_ultAlloc->free(g_ultPoolWorkArea);
}

void *wpUltCreateFontEngine(const void *params)
{
	void *mem = wpUltAllocA(0x340);
	if (mem != NULL)
		return bxVFontNewEngine(mem, params);
	return NULL;
}

__attribute__((noinline)) void wpUltFreeA(void *ptr)
{
	g_ultAlloc->free(ptr);
}

__attribute__((noinline)) void *wpUltAllocA(size_t size)
{
	return g_ultAlloc->alloc(size);
}

__attribute__((noinline)) void *wpUltAllocB(size_t size)
{
	return g_ultAlloc->alloc(size);
}

__attribute__((noinline)) void wpUltFreeB(void *ptr)
{
	g_ultAlloc->free(ptr);
}

struct BxVFontStringBlock {
	BxVFontStringBlock *m_next;
	char *m_cursor;
};

struct BxVFontStringPool {
	BxVFontStringBlock *m_head;

	BxVFontStringPool();
	~BxVFontStringPool();
	char *format(const char *fmt, ...);
};

__attribute__((noinline)) BxVFontStringPool::BxVFontStringPool()
	: m_head(NULL)
{
}

__attribute__((noinline)) BxVFontStringPool::~BxVFontStringPool()
{
	BxVFontStringBlock *block = m_head;
	while (block != NULL) {
		BxVFontStringBlock *next = block->m_next;
		g_ultAlloc->free(block);
		block = next;
	}
}

char *BxVFontStringPool::format(const char *fmt, ...)
{
	char buf[64];
	va_list args;
	va_start(args, fmt);
	int len = vsprintf(buf, fmt, args);
	va_end(args);
	BxVFontStringBlock *block = m_head;
	if (block == NULL ||
	    reinterpret_cast<char *>(block) + 512 - block->m_cursor <= len) {
		BxVFontStringBlock *prev = block;
		block = static_cast<BxVFontStringBlock *>(g_ultAlloc->allocAligned(16, 512));
		block->m_next = prev;
		block->m_cursor = reinterpret_cast<char *>(block) + 8;
		m_head = block;
	}
	strcpy(block->m_cursor, buf);
	char *out = block->m_cursor;
	block->m_cursor += len + 1;
	return out;
}

struct BxVFontObjectBase {
	virtual ~BxVFontObjectBase() {}
	static void operator delete(void *ptr) { wpUltFreeA(ptr); }
};

struct BxVFontRwLock {
	SceUltReaderWriterLock m_lock;

	BxVFontRwLock(SceUltWaitingQueueResourcePool *pool);
	~BxVFontRwLock();
	void lockWrite();
	void unlockWrite();
};

__attribute__((noinline)) BxVFontRwLock::BxVFontRwLock(SceUltWaitingQueueResourcePool *pool)
{
	memset(&m_lock, 0, sizeof(m_lock));
	sceUltReaderWriterLockCreate(&m_lock, "ReadWriteLock", pool, NULL);
}

__attribute__((noinline)) BxVFontRwLock::~BxVFontRwLock()
{
	sceUltReaderWriterLockLockWrite(&m_lock);
	sceUltReaderWriterLockUnlockWrite(&m_lock);
	sceUltReaderWriterLockDestroy(&m_lock);
}

__attribute__((noinline)) void BxVFontRwLock::lockWrite()
{
	sceUltReaderWriterLockLockWrite(&m_lock);
}

__attribute__((noinline)) void BxVFontRwLock::unlockWrite()
{
	sceUltReaderWriterLockUnlockWrite(&m_lock);
}

struct BxVFontEvent {
	int m_type;
	void *m_text;
	int m_flags;
};

struct BxVFontEventQueue : public BxVFontObjectBase {
	SceUltQueueDataResourcePool m_pool;
	void *m_workArea;
	SceUltQueue m_queue;

	BxVFontEventQueue(SceUltWaitingQueueResourcePool *pool);
	virtual ~BxVFontEventQueue();
	int push(int type, void *text, int flags);
	int pop(BxVFontEvent *event);
	static void operator delete(void *ptr) { g_ultAlloc->free(ptr); }
};

__attribute__((noinline)) BxVFontEventQueue::BxVFontEventQueue(SceUltWaitingQueueResourcePool *pool)
{
	uint32_t workAreaSize = sceUltQueueDataResourcePoolGetWorkAreaSize(16, 12, 1);
	m_workArea = g_ultAlloc->alloc(workAreaSize);
	sceUltQueueDataResourcePoolCreate(&m_pool, "bxVFont::EventQueueData", 16, 12, 1,
					  pool, m_workArea, NULL);
	sceUltQueueCreate(&m_queue, "bxVFont::EventQueue", 12, &m_pool, pool, NULL);
}

BxVFontEventQueue::~BxVFontEventQueue()
{
	sceUltQueueDestroy(&m_queue);
	sceUltQueueDataResourcePoolDestroy(&m_pool);
	g_ultAlloc->free(m_workArea);
}

__attribute__((noinline)) int BxVFontEventQueue::push(int type, void *text, int flags)
{
	BxVFontEvent ev;
	ev.m_type = type;
	ev.m_text = text;
	ev.m_flags = flags;
	return sceUltQueuePush(&m_queue, &ev);
}

__attribute__((noinline)) int BxVFontEventQueue::pop(BxVFontEvent *event)
{
	return sceUltQueuePop(&m_queue, event);
}

__attribute__((noinline)) const uint16_t *bxVFontUtf16End(const uint16_t *str, const uint16_t *end)
{
	if (end != NULL) {
		while (*str != 0 && str < end)
			++str;
		return str;
	}
	while (*str != 0)
		++str;
	return str;
}

template <typename T>
struct BxVFontUltAllocator {
	typedef T value_type;
	typedef T *pointer;
	typedef const T *const_pointer;
	typedef T &reference;
	typedef const T &const_reference;
	typedef size_t size_type;
	typedef ptrdiff_t difference_type;

	template <typename U>
	struct rebind {
		typedef BxVFontUltAllocator<U> other;
	};

	BxVFontUltAllocator() {}
	template <typename U>
	BxVFontUltAllocator(const BxVFontUltAllocator<U> &) {}

	pointer allocate(size_type n, const void * = 0)
	{
		return static_cast<pointer>(g_ultAlloc->alloc(n * sizeof(T)));
	}
	void deallocate(pointer p, size_type)
	{
		g_ultAlloc->free(p);
	}
	void construct(pointer p, const T &val)
	{
		new (p) T(val);
	}
	void destroy(pointer p)
	{
		p->~T();
	}
	size_type max_size() const
	{
		return static_cast<size_type>(-1) / sizeof(T);
	}
	pointer address(reference x) const { return &x; }
	const_pointer address(const_reference x) const { return &x; }
};

struct BxVFontGlyphInfo {
	uint8_t m_faceIndex;
	int8_t m_offsetX;
	int8_t m_offsetY;
	int8_t m_width;
	int8_t m_height;
	int8_t m_advanceX;
	int16_t m_u;
	int16_t m_v;
	uint16_t m_reserved;
};

struct BxVFontBmpGlyphEntry {
	uint16_t m_code;
	uint8_t m_reserved;
	int8_t m_offsetX;
	int8_t m_offsetY;
	int8_t m_width;
	int8_t m_height;
	int8_t m_advanceX;
	int16_t m_u;
	int16_t m_v;
};

struct BxVFontPvfGlyphEntry {
	uint16_t m_code;
	int8_t m_faceIndex;
	uint8_t m_width;
	uint8_t m_height;
	int8_t m_bearingX;
	int8_t m_bearingY;
	int8_t m_advanceX;
	int16_t m_u;
	int16_t m_v;
};

struct BxVFontFace : public BxVFontObjectBase {
	virtual ~BxVFontFace() {}
	virtual void drawGlyph(int code, int outGlyph) = 0;
	virtual bool hasGlyph(uint16_t code) = 0;
	virtual int getGlyphMetrics(uint16_t code, BxVFontPvfGlyphEntry *out) = 0;
	virtual const BxVFontPvfGlyphEntry *findGlyph(uint16_t code) = 0;
	virtual void touchGlyph(const BxVFontPvfGlyphEntry *entry) = 0;

	int m_index;
	ScePvf_t_fontId m_fontId;
	float m_invTexW;
	float m_invTexH;
	int m_fontSize;
	int m_lineHeight;
	int m_charAdvance;
};

extern unsigned int bxVFontTexWidth(void *texture);
extern unsigned int bxVFontTexHeight(void *texture);
extern unsigned int *bxVFontTexPalette(void *texture);

class BxVFontBmpFace : public BxVFontObjectBase {
public:
	BxVFontBmpFace(int index, void *texture, const BxVFontBmpGlyphEntry *entries);
	virtual ~BxVFontBmpFace();
	virtual void drawGlyph(int code, int outGlyph);
	virtual bool hasGlyph(uint16_t code);
	virtual int getGlyphMetrics(uint16_t code, BxVFontGlyphInfo *out);
	virtual const BxVFontGlyphInfo *findGlyph(uint16_t code);
	virtual void flush();

	int m_index;
	void *m_texture;
	float m_invTexW;
	float m_invTexH;
	int m_fontSize;
	int m_lineHeight;
	int m_charAdvance;
	std::map<uint16_t, BxVFontGlyphInfo, std::less<uint16_t>,
		 BxVFontUltAllocator<std::pair<const uint16_t, BxVFontGlyphInfo> > > m_glyphs;
};

BxVFontBmpFace::BxVFontBmpFace(int index, void *texture, const BxVFontBmpGlyphEntry *entries)
	: m_index(index)
	, m_texture(NULL)
	, m_invTexW(0.0f)
	, m_invTexH(0.0f)
	, m_glyphs()
{
	m_texture = texture;
	m_invTexW = 1.0f / static_cast<float>(bxVFontTexWidth(texture));
	m_invTexH = 1.0f / static_cast<float>(bxVFontTexHeight(texture));
	while (entries->m_code != 0) {
		BxVFontGlyphInfo info;
		info.m_faceIndex = static_cast<uint8_t>(m_index);
		info.m_offsetX = entries->m_offsetX;
		info.m_offsetY = entries->m_offsetY;
		info.m_width = entries->m_width;
		info.m_height = entries->m_height;
		info.m_advanceX = entries->m_advanceX;
		info.m_u = entries->m_u;
		info.m_v = entries->m_v;
		m_glyphs.insert(std::make_pair(entries->m_code, info));
		++entries;
	}
}

BxVFontBmpFace::~BxVFontBmpFace()
{
}

void BxVFontBmpFace::drawGlyph(int code, int outGlyph)
{
	(void)code;
	(void)outGlyph;
}

bool BxVFontBmpFace::hasGlyph(uint16_t code)
{
	return m_glyphs.find(code) != m_glyphs.end();
}

int BxVFontBmpFace::getGlyphMetrics(uint16_t code, BxVFontGlyphInfo *out)
{
	std::map<uint16_t, BxVFontGlyphInfo, std::less<uint16_t>,
		 BxVFontUltAllocator<std::pair<const uint16_t, BxVFontGlyphInfo> > >::const_iterator it =
		m_glyphs.find(code);
	if (it == m_glyphs.end())
		return -1;
	*out = it->second;
	return 0;
}

const BxVFontGlyphInfo *BxVFontBmpFace::findGlyph(uint16_t code)
{
	std::map<uint16_t, BxVFontGlyphInfo, std::less<uint16_t>,
		 BxVFontUltAllocator<std::pair<const uint16_t, BxVFontGlyphInfo> > >::const_iterator it =
		m_glyphs.find(code);
	if (it != m_glyphs.end())
		return &it->second;
	return NULL;
}

void BxVFontBmpFace::flush()
{
}

struct __attribute__((aligned(8))) BxVFontTextSize {
	float m_width;
	float m_height;
};

struct WpGuiMaterial;
struct WpGuiMaterialBase;
extern void wpGuiMaterialSetTexture(WpGuiMaterial *mat, WpGuiMaterialBase *tex);
extern void bxVFontMaterialSetName(void *mat, const char *name);
extern void *bxVFontMaterialArrayNew(size_t totalBytes);
extern void bxVFontArrayFree(void *ptr);
static inline void bxVFontMaterialInit(void *mat) { static_cast<WpGuiMaterial *>(mat)->init(); }
static inline void bxVFontMaterialDtor(void *mat) { static_cast<WpGuiMaterial *>(mat)->~WpGuiMaterial(); }

class BxVFont;

class BxVFontText : public BxVFontObjectBase {
public:
	explicit BxVFontText(BxVFont *font);
	virtual ~BxVFontText();
	virtual int setString(const uint16_t *str, const uint16_t *end);
	virtual int isReady();
	virtual void *getPanel();
	virtual BxVFontTextSize *getSize();
	virtual void refresh(const uint16_t *str, const uint16_t *end, int *outW, int *outH);

	void rasterize();
	void upload();
	void finalize();

	BxVFont *m_font;
	uint16_t *m_str;
	int16_t m_len;
	int16_t m_lineCount;
	const BxVFontPvfGlyphEntry **m_glyphs;
	int16_t *m_lineHeights;
	BxVFontStringPool m_strings;
	int m_faceCount;
	uint8_t *m_materials;
	void **m_nodes;
	void *m_panel;
	BxVFontTextSize m_size;
	volatile unsigned int m_state;
};

static BxVFontFace *bxVFontNewPvfFace(void *mem, int index, ScePvf_t_fontId fontId, float scale);
static BxVFontFace *bxVFontNewBmpFace(void *mem, int index, void *texture, const void *glyphs);
static BxVFontText *bxVFontNewText(void *mem, BxVFont *font);

int bxVFontThreadEntry(SceSize args, void *argp);

class BxVFont : public BxVFontObjectBase {
public:
	explicit BxVFont(ScePvf_t_initRec *initParam);
	virtual ~BxVFont();
	virtual int openFont(uint16_t lang, uint16_t family, uint16_t style, float size);
	virtual int openUserFile(void *filename);
	virtual int openUserMemory(void *addr, uint32_t size);
	virtual int addBitmapFont(void *texture, const void *glyphs);
	virtual int drawGlyph(unsigned int faceIdx, int code, int outGlyph);
	virtual void measureString(const uint16_t *str, const uint16_t *end, int *outW, int *outH);
	virtual BxVFontText *createText();
	virtual int markPending(BxVFontText *text);
	virtual int markRelease(BxVFontText *text);
	virtual void update();
	virtual ScePvf_t_fontId getFontId(unsigned int faceIdx);

	int registerPvfFace(ScePvf_t_fontId fontId, float scale);
	int workerLoop();

	ScePvf_t_libId m_libId;
	std::vector<BxVFontFace *, BxVFontUltAllocator<BxVFontFace *> > m_faces;
	SceUID m_threadId;
	BxVFontRwLock m_rwLock;
	BxVFontEventQueue m_eventQueue;
	std::set<BxVFontText *, std::less<BxVFontText *>, BxVFontUltAllocator<BxVFontText *> > m_texts;
	volatile unsigned char m_stopFlag;
};

int bxVFontThreadEntry(SceSize args, void *argp)
{
	(void)args;
	BxVFont *self = *static_cast<BxVFont **>(argp);
	int ret = self->workerLoop();
	return sceKernelExitThread(ret);
}

BxVFont::BxVFont(ScePvf_t_initRec *initParam)
	: m_faces()
	, m_rwLock(&g_ultPool)
	, m_eventQueue(&g_ultPool)
	, m_texts()
	, m_stopFlag(0)
{
	ScePvf_t_error errorCode;
	m_libId = scePvfNewLib(initParam, &errorCode);
	errorCode = scePvfSetEM(m_libId, 1.0f / 18.0f);
	errorCode = scePvfSetResolution(m_libId, 128.0f, 128.0f);
	scePvfGetNumFontList(m_libId, &errorCode);
	m_threadId = sceKernelCreateThread("bxVFont:thread", bxVFontThreadEntry,
					   0x1000010A, 0x1000u, 0, 0x70000, NULL);
	BxVFont *self = this;
	sceKernelStartThread(m_threadId, sizeof(self), &self);
}

BxVFont::~BxVFont()
{
	unsigned char prev;
	do {
		prev = __ldrex(&m_stopFlag);
	} while (__strex(1u, &m_stopFlag) != 0);
	(void)prev;
	m_eventQueue.push(0, NULL, 0);
	sceKernelWaitThreadEndCB(m_threadId, NULL, NULL);
	sceKernelDeleteThread(m_threadId);
	for (std::set<BxVFontText *, std::less<BxVFontText *>,
		      BxVFontUltAllocator<BxVFontText *> >::iterator it = m_texts.begin();
	     it != m_texts.end(); ++it) {
		delete *it;
	}
	for (size_t i = 0; i < m_faces.size(); ++i) {
		delete m_faces[i];
	}
	scePvfDoneLib(m_libId);
	m_texts.clear();
}

int BxVFont::registerPvfFace(ScePvf_t_fontId fontId, float scale)
{
	void *mem = wpUltAllocA(0x184u);
	BxVFontFace *face = NULL;
	if (mem != NULL)
		face = bxVFontNewPvfFace(mem, static_cast<int>(m_faces.size()), fontId, scale);
	m_faces.push_back(face);
	return static_cast<int>(m_faces.size()) - 1;
}

int BxVFont::openFont(uint16_t lang, uint16_t family, uint16_t style, float size)
{
	ScePvf_t_error errorCode;
	ScePvf_t_fontStyleInfo styleInfo;
	memset(&styleInfo, 0, sizeof(styleInfo));
	styleInfo.languageCode = lang;
	styleInfo.familyCode = family;
	styleInfo.style = style;
	ScePvf_t_fontIndex fontIndex = scePvfFindOptimumFont(m_libId, &styleInfo, &errorCode);
	ScePvf_t_fontId fontId = scePvfOpen(m_libId, fontIndex, 1u, &errorCode);
	errorCode = scePvfSetCharSize(fontId, size, size);
	float scale = (size * 0.098765433f) * 1296.0f * (1.0f / 72.0f);
	return registerPvfFace(fontId, scale);
}

int BxVFont::openUserFile(void *filename)
{
	ScePvf_t_error errorCode;
	ScePvf_t_fontId fontId = scePvfOpenUserFile(m_libId, filename, 0, &errorCode);
	return registerPvfFace(fontId, 10.125f);
}

int BxVFont::openUserMemory(void *addr, uint32_t size)
{
	ScePvf_t_error errorCode;
	ScePvf_t_fontId fontId = scePvfOpenUserMemory(m_libId, addr, size, &errorCode);
	return registerPvfFace(fontId, 10.125f);
}

int BxVFont::addBitmapFont(void *texture, const void *glyphs)
{
	void *mem = wpUltAllocA(0x2Cu);
	BxVFontFace *face = NULL;
	if (mem != NULL)
		face = bxVFontNewBmpFace(mem, static_cast<int>(m_faces.size()), texture, static_cast<const BxVFontBmpGlyphEntry *>(glyphs));
	m_faces.push_back(face);
	return static_cast<int>(m_faces.size()) - 1;
}

int BxVFont::drawGlyph(unsigned int faceIdx, int code, int outGlyph)
{
	BxVFontFace *face = NULL;
	if (faceIdx < m_faces.size())
		face = m_faces[faceIdx];
	face->drawGlyph(code, outGlyph);
	return 0;
}

void BxVFont::measureString(const uint16_t *str, const uint16_t *end, int *outW, int *outH)
{
	m_rwLock.lockWrite();
	const uint16_t *limit = bxVFontUtf16End(str, end);
	int curW = 0;
	int maxW = 0;
	int lineH = 0;
	int totalH = 0;
	while (*str != 0 && str < limit) {
		uint32_t ch = *str++;
		if (ch >= 0x20u) {
			BxVFontFace *found = NULL;
			for (size_t i = 0; i < m_faces.size(); ++i) {
				BxVFontFace *face = m_faces[i];
				if (face->hasGlyph(ch)) {
					found = face;
					break;
				}
			}
			if (found != NULL) {
				if (lineH < found->m_lineHeight)
					lineH = found->m_lineHeight;
				BxVFontPvfGlyphEntry metrics;
				found->getGlyphMetrics(static_cast<uint16_t>(ch), &metrics);
				curW += metrics.m_advanceX;
			}
		} else if (ch == '\n') {
			if (maxW < curW)
				maxW = curW;
			curW = 0;
			totalH += lineH + 4;
			lineH = 0;
		}
	}
	if (maxW < curW)
		maxW = curW;
	if (outW != NULL)
		*outW = maxW;
	if (lineH != 0)
		totalH += lineH + 4;
	if (outH != NULL)
		*outH = totalH;
	m_rwLock.unlockWrite();
}

BxVFontText *BxVFont::createText()
{
	void *mem = wpUltAllocA(0x40u);
	if (mem != NULL)
		return bxVFontNewText(mem, this);
	return NULL;
}

int BxVFont::markPending(BxVFontText *text)
{
	text->m_state = 3;
	return 3;
}

int BxVFont::markRelease(BxVFontText *text)
{
	text->m_state = 4;
	return 4;
}

void BxVFont::update()
{
	m_rwLock.lockWrite();
	for (std::set<BxVFontText *, std::less<BxVFontText *>,
		      BxVFontUltAllocator<BxVFontText *> >::iterator it = m_texts.begin();
	     it != m_texts.end(); ) {
		BxVFontText *text = *it;
		switch (text->m_state) {
		case 0:
			++it;
			break;
		case 1:
			text->upload();
			++it;
			break;
		case 2:
			text->finalize();
			++it;
			break;
		case 3:
			++it;
			break;
		case 4:
			m_texts.erase(it++);
			delete text;
			break;
		default:
			break;
		}
	}
	m_rwLock.unlockWrite();
}

ScePvf_t_fontId BxVFont::getFontId(unsigned int faceIdx)
{
	BxVFontFace *face = NULL;
	if (faceIdx < m_faces.size())
		face = m_faces[faceIdx];
	return face->m_fontId;
}

int BxVFont::workerLoop()
{
	for (;;) {
		BxVFontEvent ev;
		m_eventQueue.pop(&ev);
		if (ev.m_type == 0)
			return 0;
		if (ev.m_type == 1) {
			BxVFontText *text = static_cast<BxVFontText *>(ev.m_text);
			unsigned char stopping;
			do {
				stopping = __ldrex(&m_stopFlag);
			} while (__strex(stopping, &m_stopFlag) != 0);
			if (stopping == 0)
				text->rasterize();
			m_rwLock.lockWrite();
			m_texts.insert(text);
			m_rwLock.unlockWrite();
		}
	}
}

__attribute__((noinline)) int bxVFontNextPow2(int value)
{
	int mask = 0;
	while (value != 0) {
		int prev = value - 1;
		value &= prev;
		mask |= prev;
	}
	return mask + 1;
}

#define bxVFontAllocTex wpGuiAllocGfxObj
extern void *bxVFontTexData(void *tex);

struct BxVFontPvfGlyphNode : public BxVFontObjectBase {
	BxVFontPvfGlyphEntry m_entry;
	BxVFontPvfGlyphNode *m_prev;
	BxVFontPvfGlyphNode *m_next;

	BxVFontPvfGlyphNode() {}
	virtual ~BxVFontPvfGlyphNode() {}
	static void *operator new[](size_t size) { return wpUltAllocB(size); }
	static void operator delete[](void *ptr) { wpUltFreeB(ptr); }
};

class BxVFontPvfFace : public BxVFontObjectBase {
public:
	BxVFontPvfFace(int index, ScePvf_t_fontId fontId, float size);
	virtual ~BxVFontPvfFace();
	virtual void setPalette(uint32_t colorA, uint32_t colorB);
	virtual bool hasGlyph(uint16_t code);
	virtual ScePvf_t_error getGlyphMetrics(uint16_t code, BxVFontPvfGlyphEntry *out);
	virtual BxVFontPvfGlyphEntry *findGlyph(uint16_t code);
	virtual void touchGlyph(BxVFontPvfGlyphEntry *entry);

	int m_index;
	void *m_texture;
	float m_invTexW;
	float m_invTexH;
	int m_fontSize;
	int m_lineHeight;
	int m_charAdvance;
	ScePvf_t_fontId m_fontId;
	ScePvf_t_fontInfo m_fontInfo;
	ScePvf_t_userImageBufferRec m_imageBuf;
	BxVFontPvfGlyphNode *m_cacheNodes;
	BxVFontPvfGlyphNode *m_lruHead;
	BxVFontPvfGlyphNode *m_lruTail;
	std::map<uint16_t, BxVFontPvfGlyphNode *> m_glyphMap;
};

BxVFontPvfFace::BxVFontPvfFace(int index, ScePvf_t_fontId fontId, float size)
	: m_index(index)
	, m_texture(NULL)
	, m_invTexW(0.0f)
	, m_invTexH(0.0f)
	, m_glyphMap()
{
	m_fontId = fontId;
	scePvfGetFontInfo(fontId, &m_fontInfo);
	int intSize = static_cast<int>(size);
	m_fontSize = intSize;
	m_lineHeight = intSize;
	m_charAdvance = intSize;
	int cellW = (intSize + 2) & ~1;
	int cellH = intSize + 1;
	int texW = bxVFontNextPow2(16 * cellW + 1);
	int texH = bxVFontNextPow2(16 * cellH + 1);
	void *texMem = bxVFontAllocTex(0x24u);
	m_texture = (texMem != NULL) ? bxVFontTexInit(static_cast<WpGuiTexture *>(texMem)) : NULL;
	bxVFontTexSetup(static_cast<WpGuiTexture *>(m_texture), texW, texH,
			static_cast<SceGxmTextureFormat>(0x94000000u), 0, 0);
	memset(bxVFontTexData(m_texture), 0, static_cast<size_t>(texH * texW / 2));
	unsigned int *pal = bxVFontTexPalette(m_texture);
	int grad = 0;
	for (int i = 0; i < 16; ++i) {
		uint32_t c = static_cast<uint8_t>(grad / 15);
		*pal++ = c | (c << 8) | (c << 16) | (c << 24);
		grad += 255;
	}
	m_imageBuf.pixelFormat = SCE_PVF_USERIMAGE_DIRECT4_L;
	m_imageBuf.xPos64 = 0;
	m_imageBuf.yPos64 = 0;
	m_imageBuf.rect.width = static_cast<uint16_t>(texW);
	m_imageBuf.rect.height = static_cast<uint16_t>(texH);
	m_imageBuf.bytesPerLine = static_cast<uint16_t>(texW / 2);
	m_imageBuf.reserved = 0;
	m_imageBuf.buffer = static_cast<uint8_t *>(bxVFontTexData(m_texture));
	m_invTexW = 1.0f / static_cast<float>(texW);
	m_invTexH = 1.0f / static_cast<float>(texH);
	m_cacheNodes = new BxVFontPvfGlyphNode[256];
	BxVFontPvfGlyphNode *prev = NULL;
	for (int row = 15; row >= 0; --row) {
		for (int col = 15; col >= 0; --col) {
			BxVFontPvfGlyphNode *node = &m_cacheNodes[row * 16 + col];
			node->m_entry.m_u = static_cast<int16_t>(col * cellW);
			node->m_entry.m_v = static_cast<int16_t>(row * cellH);
			node->m_entry.m_code = 0;
			if (prev != NULL)
				prev->m_next = node;
			node->m_prev = prev;
			node->m_next = NULL;
			prev = node;
		}
	}
	m_lruTail = m_cacheNodes;
	m_lruHead = m_cacheNodes + 255;
}

extern BxVFont *g_guiFontEngine;

int wpGuiFontReleaseCb(BxVFontText *text)
{
	return g_guiFontEngine->markRelease(text);
}

BxVFontText::BxVFontText(BxVFont *font)
	: m_font(font)
	, m_str(NULL)
	, m_len(0)
	, m_lineCount(0)
	, m_glyphs(NULL)
	, m_lineHeights(NULL)
	, m_strings()
	, m_faceCount(0)
	, m_materials(NULL)
	, m_nodes(NULL)
	, m_panel(NULL)
	, m_state(0)
{
	m_size.m_width = 0.0f;
	m_size.m_height = 0.0f;
	int count = static_cast<int>(font->m_faces.size());
	m_faceCount = count;
	uint8_t *raw = static_cast<uint8_t *>(
		bxVFontMaterialArrayNew(static_cast<size_t>(136 * count + 8)));
	if (raw != NULL) {
		*reinterpret_cast<int *>(raw + 4) = count;
		raw += 8;
		for (int i = 0; i < count; ++i)
			bxVFontMaterialInit(raw + i * 136);
	}
	m_materials = raw;
	for (int i = 0; i < m_faceCount; ++i) {
		BxVFontFace *face = NULL;
		if (static_cast<unsigned int>(i) < font->m_faces.size())
			face = font->m_faces[static_cast<unsigned int>(i)];
		char *name = m_strings.format("Tx2Mat%02x", i);
		uint8_t *mat = m_materials + i * 136;
		bxVFontMaterialSetName(mat, name);
		wpGuiMaterialSetTexture(reinterpret_cast<WpGuiMaterial *>(mat),
					static_cast<WpGuiMaterialBase *>(face->m_fontId));
		*reinterpret_cast<float *>(mat + 116) = 1.0f;
	}
}

BxVFontText::~BxVFontText()
{
	for (int i = 0; i < m_faceCount; ++i) {
		wpGuiMaterialSetTexture(reinterpret_cast<WpGuiMaterial *>(m_materials + i * 0x88),
					NULL);
	}
	if (m_panel != NULL) {
		BxVFontObjectBase *panelObj = static_cast<BxVFontObjectBase *>(m_panel);
		delete panelObj;
	} else if (m_materials != NULL) {
		uint8_t *mats = m_materials;
		int count = *reinterpret_cast<int *>(mats - 4);
		for (int i = count - 1; i >= 0; --i)
			bxVFontMaterialDtor(mats + i * 0x88);
		bxVFontArrayFree(mats - 8);
	}
	g_ultAlloc->free(m_lineHeights);
	g_ultAlloc->free(m_glyphs);
	g_ultAlloc->free(m_str);
}

int BxVFontText::setString(const uint16_t *str, const uint16_t *end)
{
	int len = static_cast<int>(bxVFontUtf16End(str, end) - str);
	m_len = static_cast<int16_t>(len);
	m_str = static_cast<uint16_t *>(g_ultAlloc->alloc(static_cast<size_t>(2 * (m_len + 1))));
	wcsncpy(reinterpret_cast<wchar_t *>(m_str),
		reinterpret_cast<const wchar_t *>(str), static_cast<size_t>(m_len));
	m_str[m_len] = 0;
	m_glyphs = static_cast<const BxVFontPvfGlyphEntry **>(
		g_ultAlloc->alloc(static_cast<size_t>(4 * m_len)));
	int16_t lines = 1;
	for (const uint16_t *p = m_str; *p != 0; ++p) {
		if (*p == '\n')
			++lines;
	}
	m_lineCount = lines;
	m_lineHeights = static_cast<int16_t *>(g_ultAlloc->alloc(static_cast<size_t>(2 * lines)));
	return m_font->m_eventQueue.push(1, this, 0);
}

int BxVFontText::isReady()
{
	unsigned int state;
	do {
		state = __ldrex(&m_state);
	} while (__strex(state, &m_state) != 0);
	return (state == 2) ? 1 : 0;
}

void *BxVFontText::getPanel()
{
	return m_panel;
}

BxVFontTextSize *BxVFontText::getSize()
{
	return &m_size;
}

void BxVFontText::refresh(const uint16_t *str, const uint16_t *end, int *outW, int *outH)
{
	m_font->measureString(str, end, outW, outH);
}

void BxVFontText::rasterize()
{
	const uint16_t *p = m_str;
	const BxVFontPvfGlyphEntry **glyphOut = m_glyphs;
	int16_t *lineHeightOut = m_lineHeights;
	int curW = 0;
	int maxW = 0;
	int lineH = 0;
	int totalH = 0;
	int maxAdvance = 0;
	while (*p != 0) {
		uint16_t ch = *p++;
		if (ch >= 0x20u) {
			BxVFontFace *found = NULL;
			for (size_t i = 0; i < m_font->m_faces.size(); ++i) {
				BxVFontFace *face = m_font->m_faces[i];
				if (face->hasGlyph(ch)) {
					found = face;
					break;
				}
			}
			const BxVFontPvfGlyphEntry *glyph = NULL;
			if (found != NULL) {
				if (maxAdvance < found->m_charAdvance)
					maxAdvance = found->m_charAdvance;
				glyph = found->findGlyph(ch);
				if (lineH < found->m_lineHeight)
					lineH = found->m_lineHeight;
				curW += glyph->m_advanceX;
			}
			*glyphOut++ = glyph;
		} else if (ch == '\n') {
			*lineHeightOut++ = static_cast<int16_t>(maxAdvance);
			maxAdvance = 0;
			if (maxW < curW)
				maxW = curW;
			curW = 0;
			totalH += lineH;
			lineH = 0;
		}
	}
	*lineHeightOut = static_cast<int16_t>(maxAdvance);
	if (maxW < curW)
		maxW = curW;
	m_size.m_width = static_cast<float>(maxW);
	m_size.m_height = static_cast<float>(totalH + lineH);
	m_state = 1;
}

void BxVFontText::finalize()
{
	const uint16_t *p = m_str;
	const BxVFontPvfGlyphEntry **glyphPtr = m_glyphs;
	while (*p != 0) {
		if (*p >= 0x20u) {
			const BxVFontPvfGlyphEntry *glyph = *glyphPtr++;
			if (glyph != NULL) {
				BxVFontFace *face = NULL;
				if (static_cast<unsigned int>(glyph->m_faceIndex) <
				    m_font->m_faces.size())
					face = m_font->m_faces[glyph->m_faceIndex];
				face->touchGlyph(glyph);
			}
		}
		++p;
	}
}

struct BxVFontCharNode {
	uint8_t m_data[0x230];
	sce::Vectormath::Simd::Aos::Vector4 m_pos;
	uint8_t m_mid[0x58];
	uint16_t m_order;
	uint16_t m_pad;
	uint16_t m_flags;
};

int g_bxVFontTextCounter = 0;
extern void *bxVFontPoolAlloc(size_t size, void *pool);
extern void *bxVFontRootNodeInit(void *mem);
extern BxVFontCharNode *bxVFontCharNodeInit(
	void *mem, void *mat, void *allMats, int offset,
	sce::Vectormath::Simd::Aos::Vector4 topLeft,
	sce::Vectormath::Simd::Aos::Vector4 bottomRight,
	sce::Vectormath::Simd::Aos::Vector4 uvTopLeft,
	sce::Vectormath::Simd::Aos::Vector4 uvBottomRight);
extern void *bxVFontPanelInit(void *mem, const char *name, int faceCount,
			      void *mats, int nodeCount, void **nodes,
			      int flags, int extra);

static inline int32x2_t bxVFontLoadS16Dup(const int16_t *p)
{
	return vshr_n_s32(vreinterpret_s32_s16(vld1_dup_s16(p)), 16);
}

static inline int32x2_t bxVFontLoadS8Dup(const int8_t *p)
{
	return vshr_n_s32(vreinterpret_s32_s8(vld1_dup_s8(p)), 24);
}

__attribute__((noinline)) void BxVFontText::upload()
{
	using sce::Vectormath::Simd::Aos::Vector4;

	m_nodes = static_cast<void **>(
		bxVFontPoolAlloc(static_cast<size_t>((m_len + 2) * 4), g_guiAllocator));
	memset(m_nodes, 0, static_cast<size_t>((m_len + 2) * 4));

	void *rootMem = bxVFontAllocTex(0x328u);
	void *root = (rootMem != NULL) ? bxVFontRootNodeInit(rootMem) : NULL;
	bxVFontNodeSetName(static_cast<WpGuiNodeBase *>(root), "FontRoot");
	bxVFontNodeSetScale(static_cast<WpGuiNodeBase *>(root), 1.0f);
	m_nodes[0] = root;

	const uint16_t *p = m_str;
	const BxVFontPvfGlyphEntry **glyphPtr = m_glyphs;
	const int16_t *lineHeightPtr = m_lineHeights;
	int32x2_t negFirstH = vsub_s32(vdup_n_s32(0), bxVFontLoadS16Dup(lineHeightPtr));
	++lineHeightPtr;
	float32x2_t zeroF = vdup_n_f32(0.0f);
	float32x2_t firstY = vreinterpret_f32_s64(
		vsri_n_s64(vreinterpret_s64_f32(vcvt_f32_s32(negFirstH)),
			   vreinterpret_s64_f32(zeroF), 32));
	Vector4 lineOrigin(vcombine_f32(firstY, zeroF));
	Vector4 cursor = lineOrigin;
	int nodeIndex = 1;

	while (*p != 0) {
		uint16_t ch = *p++;
		if (ch >= 0x20u) {
			const BxVFontPvfGlyphEntry *glyph = *glyphPtr++;
			if (glyph != NULL) {
				unsigned int faceIdx = static_cast<unsigned int>(glyph->m_faceIndex);
				BxVFontFace *face = NULL;
				if (faceIdx < m_font->m_faces.size())
					face = m_font->m_faces[faceIdx];

				int32x2_t gw = vadd_s32(
					bxVFontLoadS8Dup(reinterpret_cast<const int8_t *>(&glyph->m_width)),
					vdup_n_s32(2));
				int32x2_t gh = vadd_s32(
					bxVFontLoadS8Dup(reinterpret_cast<const int8_t *>(&glyph->m_height)),
					vdup_n_s32(2));
				int32x2_t gbx = vsub_s32(bxVFontLoadS8Dup(&glyph->m_bearingX), vdup_n_s32(1));
				int32x2_t gby = vadd_s32(bxVFontLoadS8Dup(&glyph->m_bearingY), vdup_n_s32(1));
				int32x2_t gu = bxVFontLoadS16Dup(&glyph->m_u);
				int32x2_t gv = bxVFontLoadS16Dup(&glyph->m_v);
				float32x2_t invW = vld1_dup_f32(&face->m_invTexW);
				float32x2_t invH = vld1_dup_f32(&face->m_invTexH);
				float32x2_t oneF = vdup_n_f32(1.0f);

				float32x2_t p0xy = vreinterpret_f32_s64(
					vsli_n_s64(vreinterpret_s64_f32(vcvt_f32_s32(gbx)),
						   vreinterpret_s64_f32(vcvt_f32_s32(gby)), 32));
				float32x2_t p0zw = vreinterpret_f32_s64(
					vsri_n_s64(vreinterpret_s64_f32(vcvt_f32_s32(gby)),
						   vreinterpret_s64_f32(zeroF), 32));
				Vector4 topLeft(vcombine_f32(p0xy, p0zw));

				float32x2_t szxy = vreinterpret_f32_s64(
					vsli_n_s64(vreinterpret_s64_f32(vcvt_f32_s32(gw)),
						   vreinterpret_s64_f32(vcvt_f32_s32(vsub_s32(vdup_n_s32(0), gh))), 32));
				float32x2_t szzw = vreinterpret_f32_s64(
					vsri_n_s64(vreinterpret_s64_f32(vcvt_f32_s32(vsub_s32(vdup_n_s32(0), gh))),
						   vreinterpret_s64_f32(zeroF), 32));
				Vector4 bottomRight = topLeft + Vector4(vcombine_f32(szxy, szzw));

				float32x2_t u0f = vmul_f32(vcvt_f32_s32(gu), invW);
				float32x2_t v0f = vmul_f32(vcvt_f32_s32(gv), invH);
				Vector4 uvTopLeft(vcombine_f32(
					vreinterpret_f32_s64(vsli_n_s64(vreinterpret_s64_f32(u0f), vreinterpret_s64_f32(v0f), 32)),
					oneF));

				float32x2_t u1f = vmul_f32(vcvt_f32_s32(vadd_s32(gw, gu)), invW);
				float32x2_t v1f = vmul_f32(vcvt_f32_s32(vadd_s32(gh, gv)), invH);
				Vector4 uvBottomRight(vcombine_f32(
					vreinterpret_f32_s64(vsli_n_s64(vreinterpret_s64_f32(u1f), vreinterpret_s64_f32(v1f), 32)),
					oneF));

				void *nodeMem = bxVFontAllocTex(0x498u);
				BxVFontCharNode *node = NULL;
				if (nodeMem != NULL)
					node = bxVFontCharNodeInit(
						nodeMem,
						m_materials + faceIdx * 136,
						m_materials,
						static_cast<int>(faceIdx * 8),
						topLeft, bottomRight, uvTopLeft, uvBottomRight);

				char *name = m_strings.format("C%03x", nodeIndex);
				bxVFontNodeSetName(reinterpret_cast<WpGuiNodeBase *>(node), name);
				uint64x2_t maskW = vcombine_u64(vdup_n_u64(0xFFFFFFFFULL), vdup_n_u64(0ULL));
				node->m_pos = Vector4(vbslq_f32(vreinterpretq_u32_u64(maskW), cursor.get128(), node->m_pos.get128()));
				node->m_flags |= 1u;
				node->m_order = 0;
				m_nodes[nodeIndex++] = node;

				float32x2_t advF = vcvt_f32_s32(bxVFontLoadS8Dup(&glyph->m_advanceX));
				float32x2_t advX = vreinterpret_f32_s64(
					vsri_n_s64(vreinterpret_s64_f32(zeroF), vreinterpret_s64_f32(advF), 32));
				cursor = Vector4(vaddq_f32(cursor.get128(), vcombine_f32(advX, zeroF)));
			}
		} else if (ch == '\n') {
			int32x2_t nextH = vsub_s32(
				vdup_n_s32(0),
				vadd_s32(bxVFontLoadS16Dup(lineHeightPtr), vdup_n_s32(4)));
			++lineHeightPtr;
			float32x2_t stepY = vreinterpret_f32_s64(
				vsri_n_s64(vreinterpret_s64_f32(vcvt_f32_s32(nextH)),
					   vreinterpret_s64_f32(zeroF), 32));
			lineOrigin = Vector4(vaddq_f32(lineOrigin.get128(), vcombine_f32(stepY, zeroF)));
			cursor = lineOrigin;
		}
	}

	int serial = g_bxVFontTextCounter++;
	char *panelName = m_strings.format("Tx%08x", serial);
	void *panelMem = bxVFontAllocTex(0x230u);
	void *panel = NULL;
	if (panelMem != NULL)
		panel = bxVFontPanelInit(panelMem, panelName, m_faceCount, m_materials,
					 nodeIndex, m_nodes, 0, 0);
	m_panel = panel;
	m_state = 2;
}

BxVFontPvfFace::~BxVFontPvfFace()
{
	delete[] m_cacheNodes;
	if (m_texture != NULL) {
		BxVFontObjectBase *texObj = static_cast<BxVFontObjectBase *>(m_texture);
		delete texObj;
	}
	scePvfFlush(m_fontId);
	scePvfClose(m_fontId);
	m_glyphMap.clear();
}

void BxVFontPvfFace::setPalette(uint32_t colorA, uint32_t colorB)
{
	unsigned int *pal = bxVFontTexPalette(m_texture);
	int baseR = static_cast<int>(colorB & 0xFFu);
	int baseG = static_cast<int>((colorB >> 8) & 0xFFu);
	int baseB = static_cast<int>((colorB >> 16) & 0xFFu);
	int baseA = static_cast<int>((colorB >> 24) & 0xFFu);
	int dr = static_cast<int>(colorA & 0xFFu) - baseR;
	int dg = static_cast<int>((colorA >> 8) & 0xFFu) - baseG;
	int db = static_cast<int>((colorA >> 16) & 0xFFu) - baseB;
	int da = static_cast<int>((colorA >> 24) & 0xFFu) - baseA;
	int sr = 0, sg = 0, sb = 0, sa = 0;
	for (int i = 0; i < 16; ++i) {
		uint32_t r = static_cast<uint8_t>(sr / 15 + baseR);
		uint32_t g = static_cast<uint8_t>(sg / 15 + baseG);
		uint32_t b = static_cast<uint8_t>(sb / 15 + baseB);
		uint32_t a = static_cast<uint8_t>(sa / 15 + baseA);
		*pal++ = r | (g << 8) | (b << 16) | (a << 24);
		sr += dr;
		sg += dg;
		sb += db;
		sa += da;
	}
}

bool BxVFontPvfFace::hasGlyph(uint16_t code)
{
	return scePvfIsElement(m_fontId, code) != 0;
}

ScePvf_t_error BxVFontPvfFace::getGlyphMetrics(uint16_t code, BxVFontPvfGlyphEntry *out)
{
	ScePvf_t_charInfo charInfo;
	ScePvf_t_error err = scePvfGetCharInfo(m_fontId, code, &charInfo);
	out->m_code = code;
	out->m_faceIndex = static_cast<uint8_t>(m_index);
	out->m_width = static_cast<uint8_t>((charInfo.glyphMetrics.width64 + 63u) >> 6);
	out->m_height = static_cast<uint8_t>((charInfo.glyphMetrics.height64 + 63u) >> 6);
	out->m_bearingX = static_cast<int8_t>((charInfo.glyphMetrics.horizontalBearingX64 + 63) >> 6);
	out->m_bearingY = static_cast<int8_t>((charInfo.glyphMetrics.horizontalBearingY64 + 63) >> 6);
	out->m_advanceX = static_cast<int8_t>((charInfo.glyphMetrics.horizontalAdvance64 + 63) >> 6);
	return err;
}

BxVFontPvfGlyphEntry *BxVFontPvfFace::findGlyph(uint16_t code)
{
	std::map<uint16_t, BxVFontPvfGlyphNode *>::iterator it = m_glyphMap.find(code);
	BxVFontPvfGlyphNode *node;
	if (it == m_glyphMap.end()) {
		node = m_lruTail;
		std::map<uint16_t, BxVFontPvfGlyphNode *>::iterator oldIt =
			m_glyphMap.find(node->m_entry.m_code);
		if (oldIt != m_glyphMap.end())
			m_glyphMap.erase(oldIt);
		node->m_entry.m_code = code;
		getGlyphMetrics(code, &node->m_entry);
		for (int y = 0; y < m_lineHeight; ++y) {
			uint8_t *row = static_cast<uint8_t *>(bxVFontTexData(m_texture)) +
				       node->m_entry.m_u / 2 +
				       m_imageBuf.bytesPerLine * (node->m_entry.m_v + y + 1);
			for (int x = 0; x < (m_fontSize + 2) / 2; ++x)
				row[x] = 0;
		}
		m_imageBuf.xPos64 = (node->m_entry.m_u - node->m_entry.m_bearingX + 1) << 6;
		m_imageBuf.yPos64 = (node->m_entry.m_v + node->m_entry.m_bearingY + 1) << 6;
		scePvfGetCharGlyphImage(m_fontId, code, &m_imageBuf);
		m_glyphMap.insert(std::make_pair(code, node));
	} else {
		node = it->second;
	}
	touchGlyph(&node->m_entry);
	return &node->m_entry;
}

void BxVFontPvfFace::touchGlyph(BxVFontPvfGlyphEntry *entry)
{
	if (entry == NULL)
		return;
	BxVFontPvfGlyphNode *node = reinterpret_cast<BxVFontPvfGlyphNode *>(
		reinterpret_cast<uint8_t *>(entry) - 4);
	if (node == NULL || node == m_lruHead)
		return;
	if (node->m_prev != NULL)
		node->m_prev->m_next = node->m_next;
	if (node->m_next != NULL)
		node->m_next->m_prev = node->m_prev;
	if (m_lruTail == node)
		m_lruTail = node->m_prev;
	m_lruHead->m_prev = node;
	node->m_prev = NULL;
	node->m_next = m_lruHead;
	m_lruHead = node;
}

static BxVFontFace *bxVFontNewPvfFace(void *mem, int index, ScePvf_t_fontId fontId, float scale)
{
	return reinterpret_cast<BxVFontFace *>(new (mem) BxVFontPvfFace(index, fontId, scale));
}

static BxVFontFace *bxVFontNewBmpFace(void *mem, int index, void *texture, const void *glyphs)
{
	return reinterpret_cast<BxVFontFace *>(
		new (mem) BxVFontBmpFace(index, texture, static_cast<const BxVFontBmpGlyphEntry *>(glyphs)));
}

static BxVFontText *bxVFontNewText(void *mem, BxVFont *font)
{
	return new (mem) BxVFontText(font);
}

static BxVFont *bxVFontNewEngine(void *mem, const void *params)
{
	return new (mem) BxVFont(
		static_cast<ScePvf_t_initRec *>(const_cast<void *>(params)));
}
