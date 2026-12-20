#include "wp_gui_font_pool.h"

#include <font/libpvf.h>
#include <set>
#include <string.h>
#include <ult.h>
#include <vector>

extern void *wpFontEngineInit(void *mem, const void *params);

WpGuiFontProxyBase *g_ultAlloc;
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
		return wpFontEngineInit(mem, params);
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

void *wpUltAllocB(size_t size)
{
	return g_ultAlloc->alloc(size);
}

void wpUltFreeB(void *ptr)
{
	g_ultAlloc->free(ptr);
}

int *wpUltResetHandle(int *handle)
{
	*handle = 0;
	return handle;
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

struct BxVFontGlyphMetrics {
	int8_t m_pad[7];
	int8_t m_advanceX;
	uint8_t m_tail[4];
};

struct BxVFontFace : public BxVFontObjectBase {
	virtual ~BxVFontFace() {}
	virtual int drawGlyph(int code, int outGlyph) = 0;
	virtual int hasGlyph(uint32_t code) = 0;
	virtual void getGlyphMetrics(uint32_t code, BxVFontGlyphMetrics *out) = 0;

	int m_index;
	ScePvf_t_fontId m_fontId;
	uint8_t m_faceState[0x0C];
	int m_lineHeight;
};

struct BxVFontText : public BxVFontObjectBase {
	uint8_t m_data[0x34];
	int m_state;
};

extern BxVFontFace *bxVFontPvfFaceInit(void *mem, int index, ScePvf_t_fontId fontId, float scale);
extern BxVFontFace *bxVFontBmpFaceInit(void *mem, int index, void *texture, const void *glyphs);
extern BxVFontText *bxVFontTextInit(void *mem, void *font);
extern void bxVFontTextRasterize(BxVFontText *text);
extern void bxVFontTextUpload(BxVFontText *text);
extern void bxVFontTextFinalize(BxVFontText *text);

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
		face = bxVFontPvfFaceInit(mem, static_cast<int>(m_faces.size()), fontId, scale);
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
		face = bxVFontBmpFaceInit(mem, static_cast<int>(m_faces.size()), texture, glyphs);
	m_faces.push_back(face);
	return static_cast<int>(m_faces.size()) - 1;
}

int BxVFont::drawGlyph(unsigned int faceIdx, int code, int outGlyph)
{
	BxVFontFace *face = NULL;
	if (faceIdx < m_faces.size())
		face = m_faces[faceIdx];
	return face->drawGlyph(code, outGlyph);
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
				BxVFontGlyphMetrics metrics;
				found->getGlyphMetrics(ch, &metrics);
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
		return bxVFontTextInit(mem, this);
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
			bxVFontTextUpload(text);
			++it;
			break;
		case 2:
			bxVFontTextFinalize(text);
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
				bxVFontTextRasterize(text);
			m_rwLock.lockWrite();
			m_texts.insert(text);
			m_rwLock.unlockWrite();
		}
	}
}
