#pragma once

#include <stddef.h>
#include <stdint.h>

#include "clear_obj.h"

// ScePvf SDK 0.996 types used by the Welcome Park font/PVF subsystem.

typedef uint32_t ScePvfU32;
typedef int32_t ScePvfS32;
typedef uint16_t ScePvfU16;
typedef uint8_t ScePvfU8;
typedef float ScePvfFloat32;
typedef ScePvfU32 ScePvfBool;
typedef void *ScePvfLibId;
typedef void *ScePvfFontId;
typedef void *ScePvfPointer;
typedef void *ScePvfHandle;
typedef ScePvfS32 ScePvfError;
typedef ScePvfS32 ScePvfInt;
typedef ScePvfU16 ScePvfCharCode;
typedef ScePvfS32 ScePvfFontIndex;

extern "C" {
typedef ScePvfPointer (*ScePvfAllocFunc)(ScePvfPointer userData, ScePvfU32 size);
typedef ScePvfPointer (*ScePvfReallocFunc)(ScePvfPointer userData, ScePvfPointer oldPtr, ScePvfU32 size);
typedef void (*ScePvfFreeFunc)(ScePvfPointer userData, ScePvfPointer ptr);
}

typedef struct ScePvfIrect {
	ScePvfU16 width;
	ScePvfU16 height;
} ScePvfIrect;

typedef struct ScePvfCacheSystemInterface ScePvfCacheSystemInterface;

typedef struct ScePvfInitRec {
	ScePvfPointer userData;
	ScePvfU32 maxNumFonts;
	ScePvfCacheSystemInterface *cache;
	ScePvfPointer reserved;
	ScePvfAllocFunc allocFunc;
	ScePvfReallocFunc reallocFunc;
	ScePvfFreeFunc freeFunc;
} ScePvfInitRec;

typedef struct ScePvfFontStyleInfo {
	ScePvfFloat32 weight;
	ScePvfU16 familyCode;
	ScePvfU16 style;
	ScePvfU16 subStyle;
	ScePvfU16 languageCode;
	ScePvfU16 regionCode;
	ScePvfU16 countryCode;
	ScePvfU8 fontName[64];
	ScePvfU8 styleName[64];
	ScePvfU8 fileName[64];
	ScePvfU32 extraAttributes;
	ScePvfU32 expireDate;
} ScePvfFontStyleInfo;

typedef struct ScePvfUserImageBufferRec {
	ScePvfU32 pixelFormat;
	ScePvfS32 xPos64;
	ScePvfS32 yPos64;
	ScePvfIrect rect;
	ScePvfU16 bytesPerLine;
	ScePvfU16 reserved;
	ScePvfU8 *buffer;
} ScePvfUserImageBufferRec;

typedef struct ScePvfIGlyphMetricsInfo {
	ScePvfU32 width64;
	ScePvfU32 height64;
	ScePvfS32 ascender64;
	ScePvfS32 descender64;
	ScePvfS32 horizontalBearingX64;
	ScePvfS32 horizontalBearingY64;
	ScePvfS32 verticalBearingX64;
	ScePvfS32 verticalBearingY64;
	ScePvfS32 horizontalAdvance64;
	ScePvfS32 verticalAdvance64;
} ScePvfIGlyphMetricsInfo;

typedef struct ScePvfFGlyphMetricsInfo {
	ScePvfFloat32 width;
	ScePvfFloat32 height;
	ScePvfFloat32 ascender;
	ScePvfFloat32 descender;
	ScePvfFloat32 horizontalBearingX;
	ScePvfFloat32 horizontalBearingY;
	ScePvfFloat32 verticalBearingX;
	ScePvfFloat32 verticalBearingY;
	ScePvfFloat32 horizontalAdvance;
	ScePvfFloat32 verticalAdvance;
} ScePvfFGlyphMetricsInfo;

typedef struct ScePvfCharInfo {
	ScePvfU32 bitmapWidth;
	ScePvfU32 bitmapHeight;
	ScePvfU32 bitmapPitch;
	ScePvfS32 bitmapLeft;
	ScePvfS32 bitmapTop;
	ScePvfIGlyphMetricsInfo glyphMetrics;
	ScePvfU32 m_tailData;
} ScePvfCharInfo;

typedef struct ScePvfFontInfo {
	ScePvfIGlyphMetricsInfo maxIGlyphMetrics;
	ScePvfFGlyphMetricsInfo maxFGlyphMetrics;
	ScePvfU32 numChars;
	ScePvfFontStyleInfo fontStyleInfo;
	ScePvfU8 reserved[4];
} ScePvfFontInfo;

extern "C" {
ScePvfLibId scePvfNewLib(ScePvfInitRec *initParam, ScePvfError *errorCode);
ScePvfError scePvfDoneLib(ScePvfLibId libID);
ScePvfError scePvfSetEM(ScePvfLibId libID, ScePvfFloat32 emValue);
ScePvfError scePvfSetResolution(ScePvfLibId libID, ScePvfFloat32 hResolution, ScePvfFloat32 vResolution);
ScePvfFontIndex scePvfFindOptimumFont(ScePvfLibId libID, ScePvfFontStyleInfo *fontStyleInfo,
				      ScePvfError *errorCode);
ScePvfFontId scePvfOpen(ScePvfLibId libID, ScePvfFontIndex fontIndex, ScePvfU32 mode,
			ScePvfError *errorCode);
ScePvfError scePvfClose(ScePvfFontId fontID);
ScePvfError scePvfSetCharSize(ScePvfFontId fontID, ScePvfFloat32 hSize, ScePvfFloat32 vSize);
ScePvfError scePvfSetEmboldenRate(ScePvfFontId fontID, ScePvfFloat32 emboldenRate);
ScePvfError scePvfSetSkewValue(ScePvfFontId fontID, ScePvfFloat32 angleX, ScePvfFloat32 angleY);
ScePvfError scePvfGetFontInfo(ScePvfFontId fontID, ScePvfFontInfo *fontInfo);
ScePvfError scePvfGetCharInfo(ScePvfFontId fontID, ScePvfCharCode charCode, ScePvfCharInfo *charInfo);
ScePvfError scePvfGetCharGlyphImage(ScePvfFontId fontID, ScePvfCharCode charCode,
				    ScePvfUserImageBufferRec *imageBuffer);
}

#ifndef _SCE_GXM_STRUCTS_H
struct SceGxmTexture {
	uint32_t controlWords[4];
};

enum SceGxmTextureFormat {
	SCE_GXM_TEXTURE_FORMAT_P4_ABGR = 0x94000000u
};

enum SceGxmTextureFilter {
	SCE_GXM_TEXTURE_FILTER_LINEAR = 1
};

extern "C" {
int sceGxmTextureInitLinearStrided(SceGxmTexture *texture, const void *data, unsigned int texFormat,
				   unsigned int width, unsigned int height, unsigned int byteStride);
int sceGxmTextureSetPalette(SceGxmTexture *texture, const void *paletteData);
int sceGxmTextureSetMinFilter(SceGxmTexture *texture, int minFilter);
int sceGxmTextureSetMagFilter(SceGxmTexture *texture, int magFilter);
}
#endif

void *operator new(unsigned int size);
void *operator new[](unsigned int size);

// Command streams shared with the graphics shader setup TU.
extern unsigned int g_wpTextVertexProgram;
extern unsigned int g_wpTextFragmentProgram;
extern unsigned int g_wpSolidVertexProgram;
extern unsigned int g_wpSolidFragmentProgram;
extern void *g_wpQuadIndexBuffer;

// One glyph bitmap with its P4 texture.
class WpGlyph {
public:
	~WpGlyph();

	ScePvfU32 m_width;
	ScePvfU32 m_height;
	ScePvfU32 m_pitch;
	ScePvfS32 m_bitmapLeft;
	ScePvfS32 m_bitmapTop;
	ScePvfIGlyphMetricsInfo m_metrics;
	ScePvfU32 m_tailData;
	void *m_bitmap;
	SceGxmTexture m_texture;
	int m_alignX;
	int m_alignY;
};

// Texture control words followed by the ShHeap-owned bitmap.
class WpTexture {
public:
	~WpTexture();

private:
	SceGxmTexture m_texture;
	void *m_data;
};

// Pvf font library wrapper with the two opened fonts and their glyph palettes.
class WpFont {
public:
	WpFont();
	~WpFont();

	ScePvfError create(int language, ScePvfU16 style);
	void setSize(float hSize, float vSize);
	unsigned int calcCharInfo(int spacing, const unsigned char *text, ScePvfCharInfo *charInfo);
	WpGlyph *createGlyph(const unsigned char *text, int spacing);

private:
	ScePvfLibId m_lib;
	ScePvfFontId m_fontMain;
	ScePvfFontId m_fontSecond;
	ScePvfFontId m_fontAscii;
	ScePvfFontId m_fontSymbol;
	ScePvfFontInfo m_fontInfo;
	ScePvfFontInfo m_fontSecondInfo;
	ScePvfU32 *m_palette;
};

struct WpVertexAttributeDesc {
	uint32_t m_semantic;
	uint8_t m_semanticIndex;
	uint8_t m_componentCount;
	uint8_t m_format;
	uint8_t m_offsetPadding;
	uint16_t m_offset;
	uint16_t m_tailPadding;
};

struct WpVprogVattrInfo {
	uint32_t m_attr_num;
	uint32_t m_stride;
	WpVertexAttributeDesc m_attrs[4];
};

// Dynamic vertex buffer with its embedded vertex-program attribute description.
class WpDynamicMesh {
public:
	WpVprogVattrInfo *getVprogVattrInfo();

private:
	uint8_t m_enabled;
	uint32_t m_vertexFormat;
	uint32_t m_vertexCount;
	uint32_t m_indexCount;
	void *m_vertexData;
	void *m_indexData;
	uint8_t m_allocated;
	WpVprogVattrInfo m_vprogVattrInfo;
};

unsigned int wpDecodeUtf8(unsigned char **cursor);
float wpPixelXToNdc(float x) __attribute__((noinline));
float wpPixelYToNdc(float y) __attribute__((noinline));
float wpSizeXToNdc(float width) __attribute__((noinline));
float wpSizeYToNdc(float height) __attribute__((noinline));
int wpNdcXToPixel(float x);
int wpNdcYToPixel(float y);
uint8_t *wpCmdDrawSolidQuad(GxmCmdBuffer *buffer, unsigned int color);
uint8_t *wpCmdDrawGlyphQuad(WpGlyph *glyph, GxmCmdBuffer *buffer, unsigned int color,
			    float x, float y, float scale);
uint8_t *wpCmdDrawTexturedQuad(WpGlyph *glyph, GxmCmdBuffer *buffer, unsigned int color,
			       float x, float y, float srcLeft, float srcRight, float srcTop,
			       float srcBottom, float scale);
