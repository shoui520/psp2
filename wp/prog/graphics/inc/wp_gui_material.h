#pragma once

#include <gxm.h>
#include <stddef.h>
#include <stdint.h>

struct WpGxtHeader {
	uint32_t m_magic;
	uint32_t m_version;
	uint32_t m_numTextures;
	uint32_t m_dataOffset;
	uint32_t m_dataSize;
	uint32_t m_numP4Palettes;
	uint32_t m_numP8Palettes;
	uint32_t m_padding;
	uint32_t m_texDataOffset;
	uint32_t m_texDataSize;
	uint32_t m_paletteIndex;
	uint32_t m_flags;
	uint32_t m_type;
	SceGxmTextureFormat m_format;
	uint16_t m_width;
	uint16_t m_height;
	uint8_t m_mipCount;
	uint8_t m_pad[3];
};

struct WpGuiTextureData {
	const WpGxtHeader *m_gxt;
};

struct WpGuiTexture {
	uint32_t m_reserved;
	const WpGuiTextureData *m_data;
	SceGxmTexture m_gxmTexture;
	uint8_t m_valid;
};

struct WpMemAllocator;
extern WpMemAllocator *g_guiLibAllocator;
extern void wpGuiMaterialFree(void *ptr);
void *bxVFontPoolAlloc(size_t size, void *pool);
void *wpGuiAllocGfxObj(size_t size);
void *bxVFontMaterialArrayNew(size_t size);
void bxVFontArrayFree(void *ptr);
unsigned int wpGuiAdler32(unsigned int adler, const unsigned char *buf, int len);
unsigned int wpGuiHashString(const char *str);
void bxVFontMaterialSetName(void *mat, const char *name);

struct WpGuiMaterialBase {
	virtual ~WpGuiMaterialBase() {}
};

struct WpGuiMaterial : public WpGuiMaterialBase {
	void init();
	virtual ~WpGuiMaterial();
	static inline void operator delete(void *ptr) { wpGuiMaterialFree(ptr); }

	const void *m_defaultTag;
	uint32_t m_flags;
	uint32_t m_dirtyFlags;
	float m_color0[4];
	float m_color1[4];
	float m_color2[4];
	float m_color3[4];
	WpGuiMaterialBase *m_textures[5];
	float m_params[6];
};

void wpGuiTextureInit(WpGuiTexture *tex);
SceGxmTextureAddrMode wpGuiTextureGetUAddrMode(const WpGuiTexture *tex);
SceGxmTextureAddrMode wpGuiTextureGetVAddrMode(const WpGuiTexture *tex);
SceGxmTextureFilter wpGuiTextureGetMinFilter(const WpGuiTexture *tex);
SceGxmTextureFilter wpGuiTextureGetMagFilter(const WpGuiTexture *tex);
void wpGuiTextureSetFilter(WpGuiTexture *tex, SceGxmTextureFilter minFilter, SceGxmTextureFilter magFilter);
void wpGuiTextureSetAddrMode(WpGuiTexture *tex, SceGxmTextureAddrMode uMode, SceGxmTextureAddrMode vMode);
void wpGuiMaterialSetTexture(WpGuiMaterial *material, WpGuiMaterialBase *tex);
int wpGuiTexFormatBpp(SceGxmTextureFormat fmt);
unsigned int wpGuiTexCalcStride(const SceGxmTexture *tex);
void *bxVFontTexData(void *tex);
unsigned int *bxVFontTexPalette(void *tex);
