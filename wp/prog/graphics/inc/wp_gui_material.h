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

struct WpMemAllocator;
extern void wpGuiMaterialFree(void *ptr);

struct WpGuiMaterialBase {
	virtual ~WpGuiMaterialBase() {}
	static inline void operator delete(void *ptr) { wpGuiMaterialFree(ptr); }
};

struct WpGuiTexture : public WpGuiMaterialBase {
	WpGuiTexture() {}
	WpGuiTexture(const WpGuiTexture &other);
	virtual ~WpGuiTexture();
	static inline void operator delete(void *ptr) { wpGuiMaterialFree(ptr); }

	const WpGuiTextureData *m_data;
	SceGxmTexture m_gxmTexture;
	uint8_t m_valid;
	uint8_t m_initialized;
	uint8_t m_pad[2];
	float m_scale;
	uint8_t m_flag;
	uint8_t m_tailPad[3];
};

struct WpGuiTexLoader {
	virtual ~WpGuiTexLoader() {}
	virtual const void *load(const char *path, int flags) = 0;
	virtual void release(const void *data) = 0;
};

struct WpGuiTexCacheEntry {
	const void *m_data;
	WpGuiTexLoader *m_loader;
	WpMemAllocator *m_allocator;
	char *m_name;
	WpGuiTexCacheEntry *m_prev;
	WpGuiTexCacheEntry *m_next;
	uint32_t m_refCount;
};

extern WpMemAllocator *g_guiLibAllocator;
extern WpMemAllocator *g_guiLibVramAllocator;
extern WpGuiTexLoader *g_guiDefaultTexLoader;
extern WpGuiTexCacheEntry *g_guiTexCacheBuckets[32];
void *bxVFontPoolAlloc(size_t size, void *pool);
void *wpGuiAllocGfxObj(size_t size);
void *bxVFontMaterialArrayNew(size_t size);
void bxVFontArrayFree(void *ptr);
unsigned int wpGuiAdler32(unsigned int adler, const unsigned char *buf, int len);
unsigned int wpGuiHashString(const char *str);
void bxVFontMaterialSetName(void *mat, const char *name);

WpGuiTexCacheEntry *wpGuiTexCacheEntryDestroy(WpGuiTexCacheEntry *entry);
WpGuiTexCacheEntry *wpGuiTexCacheLoad(const char *path, WpGuiTexLoader *loader);
int wpGuiTexLoadFile(WpGuiTexture *tex, const char *name, WpGuiTexLoader *loader, const char *dir);
WpGuiTexture *wpGuiTexCreateFromName(WpGuiTexture *tex, const char *name,
				     WpGuiTexLoader *loader, const char *dir);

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
unsigned int bxVFontTexWidth(void *tex);
unsigned int bxVFontTexHeight(void *tex);
WpGuiTexture *bxVFontTexInit(WpGuiTexture *tex);
int bxVFontTexSetup(WpGuiTexture *tex, unsigned int width, unsigned int height,
		    SceGxmTextureFormat format, int mipCount, int texType);
struct WpGuiNodeBase {
	uint8_t m_nodeHead[0x270];
	unsigned int m_nameHash;
	const char *m_name;
	uint8_t m_nodeMid[0xA0];
	float m_scaleX;
	float m_scaleY;
};

void bxVFontNodeSetName(WpGuiNodeBase *node, const char *name);
void bxVFontNodeSetScale(WpGuiNodeBase *node, float scale);
