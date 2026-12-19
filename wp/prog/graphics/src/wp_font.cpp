#include "wp_font.h"

#include <string.h>

#include "sh_heap.h"

unsigned int g_wpTextVertexProgram;
unsigned int g_wpTextFragmentProgram;
unsigned int g_wpSolidVertexProgram;
unsigned int g_wpSolidFragmentProgram;
void *g_wpQuadIndexBuffer;

namespace {

struct WpDrawVertex {
	float x;
	float y;
	float z;
	uint32_t color;
};

struct WpTexCoord {
	uint16_t u;
	uint16_t v;
};

static inline uint8_t *align4(uint8_t *ptr)
{
	return (uint8_t *)(((uintptr_t)ptr + 3) & ~(uintptr_t)3);
}

static inline uint8_t *readCur(GxmCmdBufferPart *part)
{
	return *(uint8_t *volatile *)&part->m_cur;
}

static inline void writeCur(GxmCmdBufferPart *part, uint8_t *value)
{
	*(uint8_t *volatile *)&part->m_cur = value;
}

static inline void emitPair(GxmCmdBufferPart *part, unsigned int opcode, unsigned int arg)
{
	uint8_t *dst = readCur(part);
	if ((unsigned int)(dst - part->m_base) + 8 > part->m_size) {
		if (part->m_grow(part, 8) != 0)
			return;
		dst = readCur(part);
	}
	uint32_t *words = (uint32_t *)dst;
	words[1] = arg;
	words[0] = opcode;
	writeCur(part, readCur(part) + 8);
}

static inline uint8_t *allocPart(GxmCmdBufferPart *part, unsigned int size)
{
	uint8_t *dst = align4(part->m_cur);
	part->m_cur = dst;
	if ((unsigned int)(dst - part->m_base) + size > part->m_size) {
		if (part->m_grow(part, size) != 0)
			return NULL;
		dst = align4(part->m_cur);
		part->m_cur = dst;
	}
	return dst;
}

static int32_t round64(int32_t value)
{
	int32_t scaled;
	if (value >= 0)
		scaled = value + (int32_t)((unsigned int)((value + 63) >> 6) >> 26) + 63;
	else
		scaled = value + (int32_t)((unsigned int)((value - 63) >> 6) >> 26) - 63;
	return scaled >> 6;
}

} // namespace

extern "C" {
void *malloc(size_t size);
void *realloc(void *ptr, size_t size);
void free(void *ptr);
}

// Pvf allocator callbacks (0x8104ea0a / 0x8104ea14 / 0x8104ea20).
void *wpPvfAlloc(void *userData, ScePvfU32 size)
{
	(void)userData;
	return malloc(size);
}

void *wpPvfRealloc(void *userData, void *oldPtr, ScePvfU32 size)
{
	(void)userData;
	return realloc(oldPtr, size);
}

void wpPvfFree(void *userData, void *ptr)
{
	(void)userData;
	free(ptr);
}

/* ------------------------------------------------------------------------- */
/* Small graphics helpers (0x8104d4d0 .. 0x8104d6f8)                         */
/* ------------------------------------------------------------------------- */

WpVprogVattrInfo *WpDynamicMesh::getVprogVattrInfo()
{
	return &m_vprogVattrInfo;
}

unsigned int wpDecodeUtf8(unsigned char **cursor)
{
	unsigned char *p = *cursor;
	unsigned int result = 0;
	unsigned int c;
	while ((c = *p) >> 6 == 2) {
		*cursor = ++p;
	}
	if (c > 0x7F) {
		if (c > 0xDF) {
			if (c > 0xEF) {
				if (c > 0xF7) {
					if (c > 0xFB) {
						if (c > 0xFD) {
							*cursor = p + 1;
						} else {
							unsigned int codeValue = ((p[2] & 0x3F) << 18) |
										 ((p[4] & 0x3F) << 6) |
										 ((p[3] & 0x3F) << 12) |
										 ((p[1] & 0x3F) << 24) |
										 ((c & 1) << 30);
							unsigned int finalBits = p[5] & 0x3F;
							*cursor = p + 6;
							result = codeValue | finalBits;
						}
					} else {
						unsigned int codeValue = ((p[3] & 0x3F) << 6) |
									 ((p[2] & 0x3F) << 12) |
									 ((c & 3) << 24) |
									 ((p[1] & 0x3F) << 18);
						unsigned int finalBits = p[4] & 0x3F;
						*cursor = p + 5;
						result = codeValue | finalBits;
					}
				} else {
					unsigned int codeValue = ((p[1] & 0x3F) << 12) |
								 ((c & 7) << 18) |
								 ((p[2] & 0x3F) << 6);
					unsigned int finalBits = p[3] & 0x3F;
					*cursor = p + 4;
					result = codeValue | finalBits;
				}
			} else {
				unsigned int codeValue = ((p[1] & 0x3F) << 6) |
							 ((c & 0xF) << 12);
				unsigned int finalBits = p[2] & 0x3F;
				*cursor = p + 3;
				result = codeValue | finalBits;
			}
		} else {
			unsigned int followingByte = p[1];
			*cursor = p + 2;
			result = (followingByte & 0x3F) | ((c & 0x1F) << 6);
		}
	} else {
		*cursor = p + 1;
		result = c;
	}
	return result;
}

__attribute__((noinline)) float wpPixelXToNdc(float x)
{
	return x * 2.0f / 960.0f - 1.0f;
}

__attribute__((noinline)) float wpPixelYToNdc(float y)
{
	return 1.0f - y * 2.0f / 544.0f;
}

__attribute__((noinline)) float wpSizeXToNdc(float width)
{
	return width * 2.0f / 960.0f;
}

__attribute__((noinline)) float wpSizeYToNdc(float height)
{
	return height * 2.0f / 544.0f;
}

int wpNdcXToPixel(float x)
{
	return (int)((x * 0.5f + 0.5f) * 960.0f);
}

int wpNdcYToPixel(float y)
{
	return (int)((y * -0.5f + 0.5f) * 544.0f);
}

/* ------------------------------------------------------------------------- */
/* Textured and solid quad command emission (0x8104d6f8..0x8104e34a)         */
/* ------------------------------------------------------------------------- */

uint8_t *wpCmdDrawSolidQuad(GxmCmdBuffer *buffer, unsigned int color)
{
	GxmCmdBufferPart *first = &buffer->m_first;
	emitPair(first, 64, g_wpSolidVertexProgram);
	emitPair(first, 66, g_wpSolidFragmentProgram);

	WpDrawVertex *verts;
	uint8_t *aligned = align4(buffer->m_second.m_cur);
	if ((unsigned int)(aligned - buffer->m_second.m_base) + 64 > buffer->m_second.m_size) {
		buffer->m_second.m_cur = aligned;
		if (buffer->m_second.m_grow(&buffer->m_second, 64) != 0)
			return first->m_cur;
		verts = (WpDrawVertex *)align4(buffer->m_second.m_cur);
	} else {
		verts = (WpDrawVertex *)aligned;
	}
	buffer->m_second.m_cur = (uint8_t *)(verts + 4);

	verts[0].x = -1.0f;
	verts[0].y = 1.0f;
	verts[0].z = 0.0f;
	verts[0].color = color;
	verts[1].x = 1.0f;
	verts[1].y = 1.0f;
	verts[1].z = 0.0f;
	verts[1].color = color;
	verts[2].x = -1.0f;
	verts[2].y = -1.0f;
	verts[2].z = 0.0f;
	verts[2].color = color;
	verts[3].x = 1.0f;
	verts[3].y = -1.0f;
	verts[3].z = 0.0f;
	verts[3].color = color;

	buffer->m_second.m_cur = (uint8_t *)align4(buffer->m_second.m_cur);
	bool emitStream = true;
	if ((unsigned int)(buffer->m_second.m_cur - buffer->m_second.m_base) + 8 >
	    buffer->m_second.m_size) {
		if (buffer->m_second.m_grow(&buffer->m_second, 8) != 0) {
			emitStream = false;
		} else {
			buffer->m_second.m_cur = (uint8_t *)align4(buffer->m_second.m_cur);
		}
	}
	if (emitStream) {
		uint32_t *stream = (uint32_t *)buffer->m_second.m_cur;
		stream[0] = (uint32_t)(uintptr_t)verts;
		stream[1] = 0;
		buffer->m_second.m_cur += 8;
		emitPair(first, 81, (uint32_t)(uintptr_t)stream);
	}

	emitPair(first, 20, 0x100000);
	emitPair(first, 16, 0x01C00000);

	buffer->m_second.m_cur = (uint8_t *)align4(buffer->m_second.m_cur);
	bool emitIndex = true;
	if ((unsigned int)(buffer->m_second.m_cur - buffer->m_second.m_base) + 16 >
	    buffer->m_second.m_size) {
		if (buffer->m_second.m_grow(&buffer->m_second, 16) != 0) {
			emitIndex = false;
		} else {
			buffer->m_second.m_cur = (uint8_t *)align4(buffer->m_second.m_cur);
		}
	}
	if (emitIndex) {
		uint32_t *index = (uint32_t *)buffer->m_second.m_cur;
		index[0] = (uint32_t)(uintptr_t)g_wpQuadIndexBuffer;
		index[1] = 0x0C000000;
		index[2] = 0;
		index[3] = 4;
		buffer->m_second.m_cur += 16;
		emitPair(first, 82, (uint32_t)(uintptr_t)index);
	}

	emitPair(first, 16, 0x400000);
	emitPair(first, 20, 0);
	return first->m_cur;
}

uint8_t *wpCmdDrawGlyphQuad(WpGlyph *glyph, GxmCmdBuffer *buffer, unsigned int color,
			    float x, float y, float scale)
{
	float width = wpSizeXToNdc(scale * (float)glyph->m_width);
	float height = wpSizeYToNdc(scale * (float)glyph->m_height);
	if (glyph->m_alignX == 2)
		x = x - width;
	else if (glyph->m_alignX == 1)
		x = x - width * 0.5f;
	if (glyph->m_alignY == 2)
		y = height + y;
	else if (glyph->m_alignY == 1)
		y = y + height * 0.5f;

	GxmCmdBufferPart *first = &buffer->m_first;
	GxmCmdBufferPart *second = &buffer->m_second;

	emitPair(first, 64, g_wpTextVertexProgram);
	emitPair(first, 66, g_wpTextFragmentProgram);

	uint32_t *textureState = (uint32_t *)allocPart(&buffer->m_third, 20);
	if (textureState != NULL) {
		textureState[0] = glyph->m_texture.controlWords[0];
		textureState[1] = glyph->m_texture.controlWords[1];
		textureState[2] = glyph->m_texture.controlWords[2];
		textureState[3] = glyph->m_texture.controlWords[3];
		textureState[4] = 0;
		buffer->m_third.m_cur += 20;
		emitPair(first, 67, (uint32_t)(uintptr_t)textureState);
	}

	WpDrawVertex *verts;
	uint8_t *aligned = align4(second->m_cur);
	if ((unsigned int)(aligned - second->m_base) + 64 > second->m_size) {
		second->m_cur = aligned;
		if (second->m_grow(second, 64) == 0) {
			verts = (WpDrawVertex *)align4(second->m_cur);
			second->m_cur = (uint8_t *)(verts + 4);
		}
	} else {
		verts = (WpDrawVertex *)aligned;
		second->m_cur = (uint8_t *)(verts + 4);
	}
	verts[0].x = x;
	verts[0].y = y;
	verts[0].z = 0.0f;
	verts[0].color = color;
	verts[1].x = width + x;
	verts[1].y = y;
	verts[1].z = 0.0f;
	verts[1].color = color;
	verts[2].x = x;
	verts[2].y = y - height;
	verts[2].z = 0.0f;
	verts[2].color = color;
	verts[3].x = width + x;
	verts[3].y = y - height;
	verts[3].z = 0.0f;
	verts[3].color = color;

	uint32_t *stream = (uint32_t *)allocPart(second, 8);
	if (stream != NULL) {
		stream[0] = (uint32_t)(uintptr_t)verts;
		stream[1] = 0;
		second->m_cur += 8;
		emitPair(first, 81, (uint32_t)(uintptr_t)stream);
	}

	WpTexCoord *coords = (WpTexCoord *)allocPart(second, 16);
	if (coords != NULL) {
		coords[0].u = 0;
		coords[0].v = 0;
		coords[1].u = 0xFFFF;
		coords[1].v = 0;
		coords[2].u = 0;
		coords[2].v = 0xFFFF;
		coords[3].u = 0xFFFF;
		coords[3].v = 0xFFFF;
		second->m_cur += 16;
		uint32_t *stream1 = (uint32_t *)allocPart(second, 8);
		if (stream1 != NULL) {
			stream1[0] = (uint32_t)(uintptr_t)coords;
			stream1[1] = 1;
			second->m_cur += 8;
			emitPair(first, 81, (uint32_t)(uintptr_t)stream1);
		}
	}
	emitPair(first, 20, 0);
	emitPair(first, 16, 0x01C00000);

	uint32_t *index = (uint32_t *)allocPart(second, 16);
	if (index != NULL) {
		index[0] = (uint32_t)(uintptr_t)g_wpQuadIndexBuffer;
		index[1] = 0x0C000000;
		index[2] = 0;
		index[3] = 4;
		second->m_cur += 16;
		emitPair(first, 82, (uint32_t)(uintptr_t)index);
	}
	emitPair(first, 16, 0x400000);
	return first->m_cur;
}

uint8_t *wpCmdDrawTexturedQuad(WpGlyph *glyph, GxmCmdBuffer *buffer, unsigned int color,
			       float x, float y, float srcLeft, float srcRight, float srcTop,
			       float srcBottom, float scale)
{
	float width = wpSizeXToNdc(scale * (float)glyph->m_width);
	float height = wpSizeYToNdc(scale * (float)glyph->m_height);
	if (glyph->m_alignX == 2)
		x = x - width;
	else if (glyph->m_alignX == 1)
		x = x - width * 0.5f;
	if (glyph->m_alignY == 2)
		y = height + y;
	else if (glyph->m_alignY == 1)
		y = y + height * 0.5f;

	uint16_t texULeft = (uint16_t)(float)((srcLeft * 65535.0f) / width);
	uint16_t texURight = (uint16_t)(float)((srcRight * 65535.0f) / width);
	uint16_t texVTop = (uint16_t)(float)((srcTop * 65535.0f) / height);
	uint16_t texVBottom = (uint16_t)(float)((srcBottom * 65535.0f) / height);

	GxmCmdBufferPart *first = &buffer->m_first;
	GxmCmdBufferPart *second = &buffer->m_second;

	emitPair(first, 64, g_wpTextVertexProgram);
	emitPair(first, 66, g_wpTextFragmentProgram);

	uint32_t *textureState = (uint32_t *)allocPart(&buffer->m_third, 20);
	if (textureState != NULL) {
		textureState[0] = glyph->m_texture.controlWords[0];
		textureState[1] = glyph->m_texture.controlWords[1];
		textureState[2] = glyph->m_texture.controlWords[2];
		textureState[3] = glyph->m_texture.controlWords[3];
		textureState[4] = 0;
		buffer->m_third.m_cur += 20;
		emitPair(first, 67, (uint32_t)(uintptr_t)textureState);
	}

	WpDrawVertex *verts;
	uint8_t *aligned = align4(second->m_cur);
	if ((unsigned int)(aligned - second->m_base) + 64 > second->m_size) {
		second->m_cur = aligned;
		if (second->m_grow(second, 64) == 0) {
			verts = (WpDrawVertex *)align4(second->m_cur);
			second->m_cur = (uint8_t *)(verts + 4);
		}
	} else {
		verts = (WpDrawVertex *)aligned;
		second->m_cur = (uint8_t *)(verts + 4);
	}
	verts[0].x = srcLeft + x;
	verts[0].y = y - srcTop;
	verts[0].z = 0.0f;
	verts[0].color = color;
	verts[1].x = srcRight + x;
	verts[1].y = y - srcTop;
	verts[1].z = 0.0f;
	verts[1].color = color;
	verts[2].x = srcLeft + x;
	verts[2].y = y - srcBottom;
	verts[2].z = 0.0f;
	verts[2].color = color;
	verts[3].x = srcRight + x;
	verts[3].y = y - srcBottom;
	verts[3].z = 0.0f;
	verts[3].color = color;

	uint32_t *stream = (uint32_t *)allocPart(second, 8);
	if (stream != NULL) {
		stream[0] = (uint32_t)(uintptr_t)verts;
		stream[1] = 0;
		second->m_cur += 8;
		emitPair(first, 81, (uint32_t)(uintptr_t)stream);
	}

	WpTexCoord *coords = (WpTexCoord *)allocPart(second, 16);
	if (coords != NULL) {
		coords[0].u = texULeft;
		coords[0].v = texVTop;
		coords[1].u = texURight;
		coords[1].v = texVTop;
		coords[2].u = texULeft;
		coords[2].v = texVBottom;
		coords[3].u = texURight;
		coords[3].v = texVBottom;
		second->m_cur += 16;
		uint32_t *stream1 = (uint32_t *)allocPart(second, 8);
		if (stream1 != NULL) {
			stream1[0] = (uint32_t)(uintptr_t)coords;
			stream1[1] = 1;
			second->m_cur += 8;
			emitPair(first, 81, (uint32_t)(uintptr_t)stream1);
		}
	}
	emitPair(first, 20, 0);
	emitPair(first, 16, 0x01C00000);

	uint32_t *index = (uint32_t *)allocPart(second, 16);
	if (index != NULL) {
		index[0] = (uint32_t)(uintptr_t)g_wpQuadIndexBuffer;
		index[1] = 0x0C000000;
		index[2] = 0;
		index[3] = 4;
		second->m_cur += 16;
		emitPair(first, 82, (uint32_t)(uintptr_t)index);
	}
	emitPair(first, 16, 0x400000);
	return first->m_cur;
}

/* ------------------------------------------------------------------------- */
/* WpGlyph / WpTexture cleanup (0x8104d9e8 / 0x8104e34a)                     */
/* ------------------------------------------------------------------------- */

WpGlyph::~WpGlyph()
{
	if (m_bitmap != NULL) {
		void *ptr = m_bitmap;
		ShHeap::getMyHeap(ptr)->free(ptr);
	}
	m_bitmap = NULL;
}

WpTexture::~WpTexture()
{
	if (m_data != NULL) {
		void *ptr = m_data;
		ShHeap::getMyHeap(ptr)->free(ptr);
		m_data = NULL;
	}
}

/* ------------------------------------------------------------------------- */
/* WpFont (0x8104e370 .. 0x8104ea0a)                                         */
/* ------------------------------------------------------------------------- */

WpFont::WpFont()
{
	m_lib = NULL;
	m_fontMain = NULL;
	m_fontSecond = NULL;
	m_fontAscii = NULL;
	m_fontSymbol = NULL;
	memset(&m_fontInfo, 0, sizeof(m_fontInfo));
	memset(&m_fontSecondInfo, 0, sizeof(m_fontSecondInfo));
	m_palette = NULL;
}

WpFont::~WpFont()
{
	if (m_fontMain != NULL) {
		scePvfClose(m_fontMain);
		m_fontMain = NULL;
	}
	if (m_fontSecond != NULL) {
		scePvfClose(m_fontSecond);
		m_fontSecond = NULL;
	}
	if (m_lib != NULL) {
		scePvfDoneLib(m_lib);
		m_lib = NULL;
	}
	if (m_palette != NULL) {
		void *ptr = m_palette;
		ShHeap::getMyHeap(ptr)->free(ptr);
		m_palette = NULL;
	}
}

ScePvfError WpFont::create(int language, ScePvfU16 style)
{
	ShHeap *heap = &g_wpHeaps[3].mHeap;
	m_palette = (ScePvfU32 *)heap->allocateAligned(0x40, 0x40);
	unsigned int base = 0;
	for (unsigned int i = 0; i < 0x10; i++) {
		unsigned int alpha = (i != 0) ? 0xFF : 0;
		m_palette[i] = base + (alpha << 16) + (alpha << 8) + alpha;
		base += 0x11000000;
	}

	ScePvfError errorCode = 0;
	ScePvfInitRec initParam;
	initParam.userData = NULL;
	initParam.maxNumFonts = 4;
	initParam.cache = NULL;
	initParam.reserved = NULL;
	initParam.allocFunc = wpPvfAlloc;
	initParam.reallocFunc = wpPvfRealloc;
	initParam.freeFunc = wpPvfFree;

	m_lib = scePvfNewLib(&initParam, &errorCode);
	errorCode = scePvfSetEM(m_lib, 0.055555556f);
	errorCode = scePvfSetResolution(m_lib, 128.0f, 128.0f);

	ScePvfFontStyleInfo fontStyleInfo;
	memset(&fontStyleInfo, 0, sizeof(fontStyleInfo));
	fontStyleInfo.style = style;
	fontStyleInfo.familyCode = 1;
	if (language == 11)
		fontStyleInfo.languageCode = 4;
	else if (language == 10)
		fontStyleInfo.languageCode = 4;
	else if (language == 9)
		fontStyleInfo.languageCode = 3;
	else if (language == 0)
		fontStyleInfo.languageCode = 1;
	else
		fontStyleInfo.languageCode = 2;

	ScePvfFontIndex fontIndex = scePvfFindOptimumFont(m_lib, &fontStyleInfo, &errorCode);
	ScePvfFontId fontId = scePvfOpen(m_lib, fontIndex, 1, &errorCode);
	m_fontMain = fontId;
	ScePvfFontId secondFontId = NULL;
	if (language == 9 || language == 11 || language == 10) {
		fontStyleInfo.languageCode = 2;
		ScePvfFontIndex secondIndex = scePvfFindOptimumFont(m_lib, &fontStyleInfo, &errorCode);
		secondFontId = scePvfOpen(m_lib, secondIndex, 1, &errorCode);
		fontId = m_fontMain;
	}
	m_fontSecond = secondFontId;

	if (language <= 8) {
		if (language == 0) {
			m_fontAscii = fontId;
			m_fontSymbol = fontId;
		} else {
			m_fontAscii = fontId;
			m_fontSymbol = fontId;
		}
	} else if (language <= 9) {
		m_fontAscii = secondFontId;
		m_fontSymbol = secondFontId;
	} else if (language <= 11) {
		m_fontAscii = fontId;
		m_fontSymbol = secondFontId;
	} else {
		m_fontAscii = fontId;
		m_fontSymbol = fontId;
	}

	scePvfSetCharSize(fontId, 10.125f, 10.125f);
	scePvfSetSkewValue(m_fontMain, 0.0f, 0.0f);
	scePvfSetEmboldenRate(m_fontMain, 0.0f);
	ScePvfError result = scePvfGetFontInfo(m_fontMain, &m_fontInfo);
	if (m_fontSecond != NULL) {
		scePvfSetCharSize(m_fontSecond, 10.125f, 10.125f);
		scePvfSetSkewValue(m_fontSecond, 0.0f, 0.0f);
		scePvfSetEmboldenRate(m_fontSecond, 0.0f);
		result = scePvfGetFontInfo(m_fontSecond, &m_fontSecondInfo);
	}
	return result;
}

void WpFont::setSize(float hSize, float vSize)
{
	scePvfSetCharSize(m_fontMain, hSize, vSize);
	scePvfSetSkewValue(m_fontMain, 0.0f, 0.0f);
	scePvfSetEmboldenRate(m_fontMain, 0.0f);
	scePvfGetFontInfo(m_fontMain, &m_fontInfo);
	if (m_fontSecond != NULL) {
		scePvfSetCharSize(m_fontSecond, hSize, vSize);
		scePvfSetSkewValue(m_fontSecond, 0.0f, 0.0f);
		scePvfSetEmboldenRate(m_fontSecond, 0.0f);
		scePvfGetFontInfo(m_fontSecond, &m_fontSecondInfo);
	}
}

unsigned int WpFont::calcCharInfo(int spacing, const unsigned char *text,
				  ScePvfCharInfo *charInfo)
{
	const unsigned char *cursor = text;
	unsigned int code = wpDecodeUtf8((unsigned char **)&cursor);
	if (code != 0) {
		ScePvfFontId font;
		if ((uint16_t)code == 0x2122) {
			font = m_fontSymbol;
		} else if ((uint16_t)code >= 0x100) {
			font = m_fontMain;
		} else {
			font = m_fontAscii;
		}
		scePvfGetCharInfo(font, code, charInfo);

		const WpFont *fontOwner = this;
		while (true) {
			unsigned int nextCode = wpDecodeUtf8((unsigned char **)&cursor);
			if (nextCode == 0)
				break;
			ScePvfFontId nextFont;
			if ((uint16_t)nextCode == 0x2122) {
				nextFont = fontOwner->m_fontSymbol;
			} else if ((uint16_t)nextCode >= 0x100) {
				nextFont = fontOwner->m_fontMain;
			} else {
				nextFont = fontOwner->m_fontAscii;
			}

			ScePvfCharInfo nextInfo;
			scePvfGetCharInfo(nextFont, nextCode, &nextInfo);

			ScePvfS32 advance = charInfo->glyphMetrics.horizontalAdvance64 + spacing;
			ScePvfS32 ascender = charInfo->glyphMetrics.ascender64;
			ScePvfU32 height = charInfo->glyphMetrics.height64;
			ScePvfS32 bearingX = charInfo->glyphMetrics.horizontalBearingX64;
			ScePvfS32 descender = charInfo->glyphMetrics.descender64;
			ScePvfS32 bearingY = charInfo->glyphMetrics.horizontalBearingY64;
			ScePvfS32 verticalBearingX = charInfo->glyphMetrics.verticalBearingX64;
			ScePvfS32 verticalAdvance = charInfo->glyphMetrics.verticalAdvance64;
			ScePvfS32 nextHAdvance = nextInfo.glyphMetrics.horizontalAdvance64;

			charInfo->glyphMetrics.width64 = advance +
				nextInfo.glyphMetrics.horizontalBearingX64 +
				nextInfo.glyphMetrics.width64 - bearingX;
			charInfo->glyphMetrics.horizontalAdvance64 = advance + nextHAdvance;

			ScePvfS32 nextAscender = nextInfo.glyphMetrics.ascender64;
			if (ascender <= nextAscender)
				ascender = nextAscender;
			charInfo->glyphMetrics.ascender64 = ascender;

			ScePvfS32 nextDescender = nextInfo.glyphMetrics.descender64;
			if (descender >= nextDescender)
				descender = nextDescender;
			charInfo->glyphMetrics.descender64 = descender;

			ScePvfS32 nextBearingY = nextInfo.glyphMetrics.horizontalBearingY64;
			ScePvfS32 mergedBearingY = bearingY;
			if (mergedBearingY <= nextBearingY)
				mergedBearingY = nextBearingY;
			charInfo->glyphMetrics.horizontalBearingY64 = mergedBearingY;
			ScePvfS32 maxBearingY = bearingY;
			if (maxBearingY <= nextBearingY)
				maxBearingY = nextBearingY;

			ScePvfS32 oldBottom = bearingY - (ScePvfS32)height;
			ScePvfS32 nextBottom = nextBearingY -
				(ScePvfS32)nextInfo.glyphMetrics.height64;
			ScePvfS32 minBottom = nextBottom <= oldBottom ? nextBottom : oldBottom;
			ScePvfS32 newHeight = maxBearingY;
			if (minBottom <= 0) {
				ScePvfS32 clampedBottom = nextBottom <= oldBottom ?
					nextBottom : oldBottom;
				newHeight = maxBearingY - clampedBottom;
			}
			charInfo->glyphMetrics.height64 = (ScePvfU32)newHeight;

			ScePvfS32 nextVBearingX = nextInfo.glyphMetrics.verticalBearingX64;
			if (verticalBearingX <= nextVBearingX)
				verticalBearingX = nextVBearingX;
			charInfo->glyphMetrics.verticalBearingX64 = verticalBearingX;
			charInfo->glyphMetrics.verticalAdvance64 =
				verticalAdvance + nextInfo.glyphMetrics.verticalAdvance64;
		}

		ScePvfS32 bearingX = charInfo->glyphMetrics.horizontalBearingX64;
		ScePvfU32 width64 = charInfo->glyphMetrics.width64;
		ScePvfS32 bearingY = charInfo->glyphMetrics.horizontalBearingY64;
		ScePvfU32 height64 = charInfo->glyphMetrics.height64;

		ScePvfS32 left = round64(bearingX) - 2;
		charInfo->bitmapLeft = left;
		ScePvfS32 right = round64(bearingX + (ScePvfS32)width64);
		ScePvfS32 widthMinusOne = right - left;
		charInfo->bitmapWidth = (ScePvfU32)(widthMinusOne + 1);
		ScePvfS32 top = round64(bearingY) + 1;
		charInfo->bitmapTop = top;
		ScePvfS32 bottom = round64(bearingY - (ScePvfS32)height64) - 1;
		charInfo->bitmapHeight = (ScePvfU32)(top - bottom + 1);
		unsigned int pitch = (((unsigned int)(widthMinusOne + 2) >> 1) + 7) & 0xFFFFFFF8u;
		charInfo->bitmapPitch = pitch;
		code = pitch;
	}
	return code;
}

WpGlyph *WpFont::createGlyph(const unsigned char *text, int spacing)
{
	const unsigned char *cursor = text;
	ScePvfCharInfo info;
	calcCharInfo(spacing, text, &info);

	unsigned int size = info.bitmapPitch * info.bitmapHeight;
	ShHeap *heap = &g_wpHeaps[3].mHeap;
	void *bitmap = heap->allocateAligned(0x10, size);
	memset(bitmap, 0, size);

	ScePvfUserImageBufferRec imageBuffer;
	imageBuffer.pixelFormat = 0;
	imageBuffer.xPos64 = 0;
	imageBuffer.yPos64 = info.bitmapTop << 6;
	imageBuffer.rect.width = (ScePvfU16)info.bitmapWidth;
	imageBuffer.rect.height = (ScePvfU16)info.bitmapHeight;
	imageBuffer.bytesPerLine = (ScePvfU16)info.bitmapPitch;
	imageBuffer.reserved = 0;
	imageBuffer.buffer = (ScePvfU8 *)bitmap;

	int xPos = -64 * info.bitmapLeft;
	while (true) {
		imageBuffer.xPos64 = xPos;
		unsigned int code = wpDecodeUtf8((unsigned char **)&cursor);
		if (code == 0)
			break;
		ScePvfFontId font;
		if ((uint16_t)code == 0x2122)
			font = m_fontSymbol;
		else if ((uint16_t)code >= 0x100)
			font = m_fontMain;
		else
			font = m_fontAscii;
		ScePvfCharInfo charInfo;
		scePvfGetCharInfo(font, code, &charInfo);
		scePvfGetCharGlyphImage(font, code, &imageBuffer);
		xPos = charInfo.glyphMetrics.horizontalAdvance64 + spacing + imageBuffer.xPos64;
	}

	WpGlyph *glyph = new WpGlyph;
	if (glyph != NULL) {
		glyph->m_width = info.bitmapWidth;
		glyph->m_height = info.bitmapHeight;
		glyph->m_pitch = info.bitmapPitch;
		glyph->m_bitmapLeft = info.bitmapLeft;
		glyph->m_bitmapTop = info.bitmapTop;
		glyph->m_metrics = info.glyphMetrics;
		glyph->m_tailData = info.m_tailData;
		glyph->m_bitmap = bitmap;
		memset(&glyph->m_texture, 0, sizeof(glyph->m_texture));
		glyph->m_alignX = 0;
		glyph->m_alignY = 0;
		sceGxmTextureInitLinearStrided(&glyph->m_texture, bitmap,
					       SCE_GXM_TEXTURE_FORMAT_P4_ABGR,
					       info.bitmapWidth, info.bitmapHeight,
					       info.bitmapPitch);
		sceGxmTextureSetPalette(&glyph->m_texture, m_palette);
		sceGxmTextureSetMinFilter(&glyph->m_texture, SCE_GXM_TEXTURE_FILTER_LINEAR);
		sceGxmTextureSetMagFilter(&glyph->m_texture, SCE_GXM_TEXTURE_FILTER_LINEAR);
		return glyph;
	}
	return NULL;
}
