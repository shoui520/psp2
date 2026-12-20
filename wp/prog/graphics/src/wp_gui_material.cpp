#include "wp_gui_material.h"
#include "wp_bpm_loader.h"

#include <arm_neon.h>
#include <stddef.h>
#include <string.h>

extern const uint32_t g_guiMaterialDefaultTag;
WpMemAllocator *g_guiLibAllocator;
WpMemAllocator *g_guiLibVramAllocator;
WpGuiTexCacheEntry *g_guiTexCacheBuckets[32];

extern "C" {
SceGxmTextureAddrMode sceGxmTextureGetUAddrModeSafe(const SceGxmTexture *texture);
SceGxmTextureAddrMode sceGxmTextureGetVAddrModeSafe(const SceGxmTexture *texture);
int sceGxmTextureSetUAddrModeSafe(SceGxmTexture *texture, SceGxmTextureAddrMode mode);
int sceGxmTextureSetVAddrModeSafe(SceGxmTexture *texture, SceGxmTextureAddrMode mode);
}

/* 0x8112f6fe */
void *bxVFontPoolAlloc(size_t size, void *pool)
{
	return static_cast<WpMemAllocator *>(pool)->allocate(size);
}

/* 0x8112f710 */
void *wpGuiAllocGfxObj(size_t size)
{
	return g_guiLibAllocator->allocate(size);
}

/* 0x8112f72a */
void *bxVFontMaterialArrayNew(size_t size)
{
	return g_guiLibAllocator->allocate(size);
}

/* 0x8112f75e */
void bxVFontArrayFree(void *ptr)
{
	g_guiLibAllocator->deallocate(ptr);
}

__attribute__((noinline)) void wpGuiMaterialFree(void *ptr)
{
	g_guiLibAllocator->deallocate(ptr);
}

/* 0x81122d80 */
unsigned int wpGuiAdler32(unsigned int adler, const unsigned char *buf, int len)
{
	unsigned int sumLow = adler & 0xFFFFu;
	unsigned int sumHigh = (adler >> 16) & 0xFFFFu;
	if (buf == NULL)
		return 1u;
	while (len > 0) {
		int tlen = (len < 5552) ? len : 5552;
		len -= tlen;
		while (tlen >= 16) {
			sumLow += buf[0];  sumHigh += sumLow;
			sumLow += buf[1];  sumHigh += sumLow;
			sumLow += buf[2];  sumHigh += sumLow;
			sumLow += buf[3];  sumHigh += sumLow;
			sumLow += buf[4];  sumHigh += sumLow;
			sumLow += buf[5];  sumHigh += sumLow;
			sumLow += buf[6];  sumHigh += sumLow;
			sumLow += buf[7];  sumHigh += sumLow;
			sumLow += buf[8];  sumHigh += sumLow;
			sumLow += buf[9];  sumHigh += sumLow;
			sumLow += buf[10]; sumHigh += sumLow;
			sumLow += buf[11]; sumHigh += sumLow;
			sumLow += buf[12]; sumHigh += sumLow;
			sumLow += buf[13]; sumHigh += sumLow;
			sumLow += buf[14]; sumHigh += sumLow;
			sumLow += buf[15]; sumHigh += sumLow;
			buf += 16;
			tlen -= 16;
		}
		while (tlen > 0) {
			sumLow += *buf++;
			sumHigh += sumLow;
			tlen -= 1;
		}
		sumLow %= 65521u;
		sumHigh %= 65521u;
	}
	return (sumHigh << 16) | sumLow;
}

/* 0x81122e70 */
__attribute__((noinline)) unsigned int wpGuiHashString(const char *str)
{
	return wpGuiAdler32(0u, reinterpret_cast<const unsigned char *>(str),
			    static_cast<int>(strlen(str)));
}

/* 0x811374ba */
void bxVFontMaterialSetName(void *mat, const char *name)
{
	WpGuiMaterial *m = static_cast<WpGuiMaterial *>(mat);
	m->m_defaultTag = name;
	m->m_flags = wpGuiHashString(name);
}

void WpGuiMaterial::init()
{
	float32x4_t zero = vdupq_n_f32(0.0f);
	m_defaultTag = &g_guiMaterialDefaultTag;
	m_flags = 0;
	m_dirtyFlags = 0;
	vst1q_f32(m_color0, zero);
	vst1q_f32(m_color1, zero);
	m_textures[0] = 0;
	vst1q_f32(m_color2, zero);
	m_textures[1] = 0;
	vst1q_f32(m_color3, zero);
	m_textures[2] = 0;
	m_textures[3] = 0;
	m_textures[4] = 0;
	m_params[1] = 0.0f;
	m_params[2] = 1.0f;
	m_params[3] = 0.0f;
	m_params[4] = 0.0f;
	m_params[0] = 1.0f;
}

WpGuiMaterial::~WpGuiMaterial()
{
	if (m_textures[4] != 0)
		delete m_textures[4];
	if (m_textures[3] != 0)
		delete m_textures[3];
	if (m_textures[2] != 0)
		delete m_textures[2];
	if (m_textures[1] != 0)
		delete m_textures[1];
	if (m_textures[0] != 0)
		delete m_textures[0];
}

void wpGuiTextureInit(WpGuiTexture *tex)
{
	SceGxmTexture *gxmTex = &tex->m_gxmTexture;
	const WpGxtHeader *gxt = tex->m_data->m_gxt;
	const uint8_t *base = reinterpret_cast<const uint8_t *>(gxt);
	uintptr_t dataAddr = reinterpret_cast<uintptr_t>(base + gxt->m_dataOffset);
	if (gxmTex == 0 || gxt == 0 || dataAddr == 0 || gxt->m_numTextures == 0)
		return;

	uintptr_t align = (gxt->m_paletteIndex != 0xFFFFFFFFu) ? 64u : 16u;
	if ((dataAddr & (align - 1u)) != 0)
		return;

	if (gxt->m_version != 0x10000003u)
		return;

	const void *pixels = base + gxt->m_texDataOffset;
	switch (gxt->m_type) {
	case SCE_GXM_TEXTURE_LINEAR:
		sceGxmTextureInitLinear(gxmTex, pixels, gxt->m_format,
					gxt->m_width, gxt->m_height, gxt->m_mipCount);
		break;
	case SCE_GXM_TEXTURE_SWIZZLED:
		sceGxmTextureInitSwizzled(gxmTex, pixels, gxt->m_format,
					  gxt->m_width, gxt->m_height, gxt->m_mipCount);
		break;
	case SCE_GXM_TEXTURE_CUBE: {
		uint32_t mips = (gxt->m_mipCount != 1) ? gxt->m_mipCount : 0;
		sceGxmTextureInitCube(gxmTex, pixels, gxt->m_format,
				      gxt->m_width, gxt->m_height, mips);
		break;
	}
	case SCE_GXM_TEXTURE_SWIZZLED_ARBITRARY:
		sceGxmTextureInitSwizzledArbitrary(gxmTex, pixels, gxt->m_format,
						   gxt->m_width, gxt->m_height, gxt->m_mipCount);
		break;
	case SCE_GXM_TEXTURE_CUBE_ARBITRARY: {
		uint32_t mips = (gxt->m_mipCount != 1) ? gxt->m_mipCount : 0;
		sceGxmTextureInitCubeArbitrary(gxmTex, pixels, gxt->m_format,
					       gxt->m_width, gxt->m_height, mips);
		break;
	}
	default:
		break;
	}

	if ((gxt->m_flags & 1u) != 0) {
		sceGxmTextureSetUAddrModeSafe(gxmTex, SCE_GXM_TEXTURE_ADDR_CLAMP_FULL_BORDER);
		sceGxmTextureSetVAddrModeSafe(gxmTex, SCE_GXM_TEXTURE_ADDR_CLAMP_FULL_BORDER);
	}

	uint32_t palIdx = gxt->m_paletteIndex;
	if (palIdx != 0xFFFFFFFFu && (dataAddr & 0x3Fu) == 0) {
		uint32_t fmt = static_cast<uint32_t>(sceGxmTextureGetFormat(gxmTex)) & 0xFFFF8FFFu;
		if (fmt == 0x94000000u || fmt == 0x95000000u) {
			uintptr_t palBase;
			if (fmt == 0x94000000u) {
				if (palIdx >= gxt->m_numP4Palettes)
					return;
				palBase = dataAddr + gxt->m_dataSize - (gxt->m_numP8Palettes << 10)
					- ((gxt->m_numP4Palettes - palIdx) << 6);
			} else {
				if (palIdx >= gxt->m_numP8Palettes)
					return;
				palBase = dataAddr + gxt->m_dataSize
					- ((gxt->m_numP8Palettes - palIdx) << 10);
			}
			sceGxmTextureSetPalette(gxmTex, reinterpret_cast<const void *>(palBase));
		}
	}
}

SceGxmTextureAddrMode wpGuiTextureGetUAddrMode(const WpGuiTexture *tex)
{
	return sceGxmTextureGetUAddrModeSafe(&tex->m_gxmTexture);
}

SceGxmTextureAddrMode wpGuiTextureGetVAddrMode(const WpGuiTexture *tex)
{
	return sceGxmTextureGetVAddrModeSafe(&tex->m_gxmTexture);
}

SceGxmTextureFilter wpGuiTextureGetMinFilter(const WpGuiTexture *tex)
{
	return sceGxmTextureGetMinFilter(&tex->m_gxmTexture);
}

SceGxmTextureFilter wpGuiTextureGetMagFilter(const WpGuiTexture *tex)
{
	return sceGxmTextureGetMagFilter(&tex->m_gxmTexture);
}

void wpGuiTextureSetFilter(WpGuiTexture *tex, SceGxmTextureFilter minFilter, SceGxmTextureFilter magFilter)
{
	if (tex->m_valid != 0) {
		sceGxmTextureSetMinFilter(&tex->m_gxmTexture, minFilter);
		sceGxmTextureSetMagFilter(&tex->m_gxmTexture, magFilter);
	}
}

void wpGuiTextureSetAddrMode(WpGuiTexture *tex, SceGxmTextureAddrMode uMode, SceGxmTextureAddrMode vMode)
{
	if (tex->m_valid != 0) {
		sceGxmTextureSetUAddrModeSafe(&tex->m_gxmTexture, uMode);
		sceGxmTextureSetVAddrModeSafe(&tex->m_gxmTexture, vMode);
	}
}

void wpGuiMaterialSetTexture(WpGuiMaterial *material, WpGuiMaterialBase *tex)
{
	float32x4_t one = vdupq_n_f32(1.0f);
	material->m_textures[0] = tex;
	material->m_dirtyFlags |= 1u;
	vst1q_f32(material->m_color1, one);
}

/* 0x81137c6e */
int wpGuiTexFormatBpp(SceGxmTextureFormat fmt)
{
	unsigned int base = static_cast<unsigned int>(fmt) & 0xFF000000u;
	switch (base) {
	case 0x80000000u:
	case 0x82000000u:
		return 2;
	case 0x81000000u:
	case 0x83000000u:
	case 0x94000000u:
		return 4;
	case 0x00000000u:
	case 0x95000000u:
		return 8;
	case 0x90000000u:
	case 0x91000000u:
		return 12;
	case 0x02000000u:
	case 0x04000000u:
	case 0x05000000u:
	case 0x07000000u:
	case 0x09000000u:
	case 0x0B000000u:
		return 16;
	case 0x98000000u:
		return 24;
	case 0x0C000000u:
	case 0x11000000u:
	case 0x13000000u:
		return 32;
	default:
		return 0;
	}
}

/* 0x81137ed6 */
unsigned int wpGuiTexCalcStride(const SceGxmTexture *tex)
{
	if (sceGxmTextureGetType(tex) == SCE_GXM_TEXTURE_LINEAR_STRIDED)
		return sceGxmTextureGetStride(tex);
	int bpp = wpGuiTexFormatBpp(sceGxmTextureGetFormat(tex));
	return (((static_cast<unsigned int>(bpp) * sceGxmTextureGetWidth(tex)) >> 3) + 7u) &
	       ~7u;
}

/* 0x81137f18 */
void *bxVFontTexData(void *tex)
{
	return sceGxmTextureGetData(&static_cast<WpGuiTexture *>(tex)->m_gxmTexture);
}

/* 0x81137f24 */
unsigned int *bxVFontTexPalette(void *tex)
{
	return static_cast<unsigned int *>(
		sceGxmTextureGetPalette(&static_cast<WpGuiTexture *>(tex)->m_gxmTexture));
}

/* 0x81137ec2 */
unsigned int bxVFontTexWidth(void *tex)
{
	return sceGxmTextureGetWidth(&static_cast<WpGuiTexture *>(tex)->m_gxmTexture);
}

/* 0x81137ecc */
unsigned int bxVFontTexHeight(void *tex)
{
	return sceGxmTextureGetHeight(&static_cast<WpGuiTexture *>(tex)->m_gxmTexture);
}

/* 0x81137758 */
WpGuiTexture *bxVFontTexInit(WpGuiTexture *tex)
{
	tex->m_valid = 0;
	tex->m_initialized = 0;
	tex->m_data = NULL;
	tex->m_scale = 1.0f;
	tex->m_flag = 0;
	return tex;
}

/* 0x81137d1e */
int bxVFontTexSetup(WpGuiTexture *tex, unsigned int width, unsigned int height,
		    SceGxmTextureFormat format, int mipCount, int texType)
{
	(void)mipCount;
	unsigned int bpp = static_cast<unsigned int>(wpGuiTexFormatBpp(format));
	unsigned int dataSize = ((width * bpp) >> 3) * height;
	unsigned int baseFmt = static_cast<unsigned int>(format) & 0xFF000000u;
	unsigned int palSize = 0;
	if (baseFmt == 0x94000000u)
		palSize = 64u;
	else if (baseFmt == 0x95000000u)
		palSize = 1024u;

	void *raw = g_guiLibVramAllocator->allocateAligned(64u, dataSize + palSize);
	WpMemAllocator *vramAlloc = g_guiLibVramAllocator;
	const void *pixels = static_cast<const unsigned char *>(raw) + palSize;
	WpGuiTexCacheEntry *entry =
		static_cast<WpGuiTexCacheEntry *>(bxVFontPoolAlloc(sizeof(WpGuiTexCacheEntry),
								   g_guiLibAllocator));
	if (entry != NULL) {
		size_t nameLen = strlen("blank");
		char *nameCopy = static_cast<char *>(g_guiLibAllocator->allocate(nameLen + 1));
		strcpy(nameCopy, "blank");
		entry->m_name = nameCopy;
		unsigned int bucket = wpGuiHashString(nameCopy) & 0x1Fu;
		entry->m_next = g_guiTexCacheBuckets[bucket];
		g_guiTexCacheBuckets[bucket] = entry;
		if (entry->m_next != NULL)
			entry->m_next->m_prev = entry;
		entry->m_data = raw;
		entry->m_prev = NULL;
		entry->m_refCount = 0;
		entry->m_reserved = 0;
		entry->m_allocator = vramAlloc;
	}
	tex->m_data = reinterpret_cast<const WpGuiTextureData *>(entry);

	SceGxmTexture *gxmTex = &tex->m_gxmTexture;
	switch (static_cast<unsigned int>(texType)) {
	case SCE_GXM_TEXTURE_SWIZZLED:
		sceGxmTextureInitSwizzled(gxmTex, pixels, format, width, height, 0);
		break;
	case SCE_GXM_TEXTURE_TILED:
		sceGxmTextureInitTiled(gxmTex, pixels, format, width, height, 0);
		break;
	case SCE_GXM_TEXTURE_LINEAR:
		sceGxmTextureInitLinear(gxmTex, pixels, format, width, height, 0);
		break;
	default:
		break;
	}
	if (palSize != 0)
		sceGxmTextureSetPalette(gxmTex, raw);
	tex->m_valid = 1;
	sceGxmTextureSetUAddrModeSafe(gxmTex, SCE_GXM_TEXTURE_ADDR_CLAMP);
	sceGxmTextureSetVAddrModeSafe(gxmTex, SCE_GXM_TEXTURE_ADDR_CLAMP);
	if (tex->m_valid != 0) {
		sceGxmTextureSetMinFilter(gxmTex, SCE_GXM_TEXTURE_FILTER_LINEAR);
		sceGxmTextureSetMagFilter(gxmTex, SCE_GXM_TEXTURE_FILTER_LINEAR);
	}
	tex->m_initialized = 1;
	return 0;
}

/* 0x811331c2 */
void bxVFontNodeSetName(WpGuiNodeBase *node, const char *name)
{
	node->m_name = name;
	node->m_nameHash = wpGuiHashString(name);
}

/* 0x811278ee */
void bxVFontNodeSetScale(WpGuiNodeBase *node, float scale)
{
	node->m_scaleX = scale;
	node->m_scaleY = scale;
}

void *g_guiTextFilterPtr = NULL;
unsigned int *g_guiTextPresetPtr = NULL;

/* 0x81137f58 */
void wpGuiSetTextFilter(void *filter)
{
	g_guiTextFilterPtr = filter;
}

/* 0x81137f64 */
void wpGuiSetTextPreset(unsigned int *preset)
{
	g_guiTextPresetPtr = preset;
}
