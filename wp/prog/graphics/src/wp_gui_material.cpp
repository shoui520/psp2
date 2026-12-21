#include "wp_gui_material.h"
#include "wp_bpm_loader.h"

#include <alloca.h>
#include <arm_neon.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <map>
#include <math.h>
#include <vector>
#include <vectormath.h>

const uint32_t g_guiMaterialDefaultTag = 0u;
WpMemAllocator *g_guiLibAllocator;
WpMemAllocator *g_guiLibVramAllocator;
WpGuiTexLoader *g_guiDefaultTexLoader;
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
		entry->m_loader = NULL;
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

/* 0x811300da */
__attribute__((noinline)) void wpGuiVertexDataInit(uint32_t *data)
{
	*reinterpret_cast<uint16_t *>(data + 1) = 0;
	data[0] = 0;
	data[15] = 0;
	data[16] = 0;
	data[17] = 0;
	data[18] = 0;
	data[19] = 0;
	data[2] = 0;
	data[4] = 0;
	data[6] = 0;
	data[7] = 0;
	data[8] = 0;
	data[9] = 0;
	data[10] = 0;
	data[11] = 0;
	data[12] = 0;
	data[13] = 0;
	data[14] = 0;
	data[20] = 0;
	data[21] = 0;
	data[22] = 0;
	data[25] = 0;
	data[26] = 0;
	data[27] = 0;
}

/* 0x8112bc3c */
__attribute__((noinline)) void wpGuiNodeBoundsInit(
	float32x4_t *outCorners, const float32x4_t *minPt, const float32x4_t *maxPt)
{
	float32x4_t mn = *minPt;
	float32x4_t mx = *maxPt;
	float32x2_t mnXY = vget_low_f32(mn);
	float32x2_t mnZW = vget_high_f32(mn);
	float32x2_t mxXY = vget_low_f32(mx);
	float32x2_t mxZW = vget_high_f32(mx);
	const uint32x2_t loMask = { 0xFFFFFFFFu, 0u };

	outCorners[0] = mn;
	outCorners[1] = vcombine_f32(vbsl_f32(loMask, mxXY, mnXY), mnZW);
	outCorners[2] = vcombine_f32(vbsl_f32(loMask, mnXY, mxXY), mnZW);
	outCorners[3] = vcombine_f32(mxXY, mnZW);
	outCorners[4] = vcombine_f32(mnXY, vbsl_f32(loMask, mxZW, mnZW));
	outCorners[5] = vcombine_f32(vbsl_f32(loMask, mxXY, mnXY), vbsl_f32(loMask, mxZW, mnZW));
	outCorners[6] = vcombine_f32(vbsl_f32(loMask, mnXY, mxXY), vbsl_f32(loMask, mxZW, mnZW));
	outCorners[7] = vcombine_f32(mxXY, vbsl_f32(loMask, mxZW, mnZW));
}

struct WpGuiVertexColorStream {
	int m_count;
	uint32_t m_streamMeta[5];
	uint8_t *m_rgbData;
};

/* 0x811302ba */
__attribute__((noinline)) void wpGuiVertexColorUpload(
	WpGuiVertexColorStream *stream, const float32x4_t *colors)
{
	uint8_t *dst = stream->m_rgbData;
	float32x4_t scale = vdupq_n_f32(127.0f);
	for (int i = 0; i < stream->m_count; ++i) {
		float32x4_t c = vmulq_f32(*colors++, scale);
		int32x4_t iv = vcvtq_s32_f32(c);
		dst[0] = static_cast<uint8_t>(vgetq_lane_s32(iv, 0));
		dst[1] = static_cast<uint8_t>(vgetq_lane_s32(iv, 1));
		dst[2] = static_cast<uint8_t>(vgetq_lane_s32(iv, 2));
		dst += 3;
	}
}

struct WpGuiMaterialFlags {
	uint32_t m_meta[3];
	uint32_t m_flags;
};

struct WpGuiVertexStreamInfo {
	uint32_t m_count;
	uint16_t m_flags;
	uint16_t m_typeAlign;
	uint32_t m_meta[4];
	void *m_colors;
};

struct WpGuiNodeState {
	uint8_t m_header[0x297];
	uint8_t m_alphaFlag;          /* 0x297 */
	uint8_t m_stateMid[0x84];     /* 0x298..0x31C */
	float m_opacity;              /* 0x31C */
	uint8_t m_stateA[0x14];       /* 0x320..0x334 */
	uint32_t m_renderMask;        /* 0x334 */
	uint32_t m_blendMask;         /* 0x338 */
	uint8_t m_stateB[0x0C];       /* 0x33C..0x348 */
	uint16_t m_nodeFlags;         /* 0x348 */
	uint16_t m_nodeFlagsAlign;    /* 0x34A */
	uint32_t m_stateC[2];         /* 0x34C..0x354 */
	WpGuiMaterialFlags *m_mat;    /* 0x354 */
	void *m_colorOverride;        /* 0x358 */
	uint8_t m_stateD[0xB8];       /* 0x35C..0x414 */
	WpGuiVertexStreamInfo *m_vtx; /* 0x414 */
	uint8_t m_stateE[0x0C];       /* 0x418..0x424 */
	uint8_t *m_parentNode;        /* 0x424 */
	uint8_t m_stateF[0x58];       /* 0x428..0x480 */
	uint8_t m_doubleSided;        /* 0x480 */
};

/* 0x81128c86 */
__attribute__((noinline)) int wpGuiNodeCalcAlphaFlag(const WpGuiNodeState *node)
{
	if (node->m_opacity < 1.0f ||
	    (node->m_nodeFlags & 0x800u) != 0 ||
	    (node->m_mat->m_flags & 0x900u) != 0)
		return 1;
	return 0;
}

/* 0x811289a8 */
__attribute__((noinline)) void wpGuiNodeUpdateFlags(WpGuiNodeState *node)
{
	WpGuiVertexStreamInfo *vtx = node->m_vtx;
	uint32_t renderMask = 0x201u;
	uint32_t blendMask = 0u;
	uint16_t nodeFlags = node->m_nodeFlags;
	float opacity = node->m_opacity;
	WpGuiMaterialFlags *mat = node->m_mat;
	uint16_t vtxFlags = vtx->m_flags;
	void *colorOverride = node->m_colorOverride;
	void *vtxColors = vtx->m_colors;
	uint8_t alphaFlag = node->m_alphaFlag;

	node->m_renderMask = renderMask;
	node->m_blendMask = blendMask;
	if ((nodeFlags & 4u) != 0) {
		renderMask = 0x221u;
		node->m_renderMask = renderMask;
	}
	if ((vtxFlags & 2u) != 0) {
		blendMask = 2u;
		node->m_blendMask = blendMask;
		renderMask |= 0x100u;
		node->m_renderMask = renderMask;
	}
	if ((mat->m_flags & 1u) != 0) {
		renderMask |= 0x40u;
		node->m_renderMask = renderMask;
		blendMask |= 4u;
		node->m_blendMask = blendMask;
		if (node->m_doubleSided != 0) {
			renderMask |= 0x80u;
			node->m_renderMask = renderMask;
		}
		if ((nodeFlags & 0x200u) != 0) {
			blendMask |= 8u;
			node->m_blendMask = blendMask;
		}
	}
	if (colorOverride != NULL || opacity < 1.0f) {
		blendMask |= 0x10u;
		node->m_blendMask = blendMask;
	}
	if (vtxColors != NULL) {
		renderMask |= 2u;
		node->m_renderMask = renderMask;
		blendMask |= 0x20u;
		node->m_blendMask = blendMask;
		if ((mat->m_flags & 4u) != 0) {
			renderMask |= 0x48u;
			node->m_renderMask = renderMask;
			blendMask |= 0x100u;
			node->m_blendMask = blendMask;
		}
		if ((mat->m_flags & 0x2000000u) != 0) {
			renderMask |= 0x10u;
			node->m_renderMask = renderMask;
			blendMask |= 0x200u;
			node->m_blendMask = blendMask;
		}
		if ((mat->m_flags & 2u) != 0) {
			renderMask |= 0x10u;
			node->m_renderMask = renderMask;
			blendMask |= 0x80u;
			node->m_blendMask = blendMask;
		}
		if ((nodeFlags & 2u) != 0 && node->m_parentNode != NULL &&
		    (*reinterpret_cast<const uint16_t *>(node->m_parentNode + 0x328) & 1u) != 0) {
			renderMask |= 4u;
			node->m_renderMask = renderMask;
			blendMask |= 0x40u;
			node->m_blendMask = blendMask;
		}
	}
	if (alphaFlag != 0) {
		if ((mat->m_flags & 0x20u) != 0)
			node->m_blendMask = blendMask | 0x800u;
		else
			node->m_blendMask = blendMask | 1u;
	}
}

struct WpGuiPanelStateInitObj {
	uint8_t m_header[8];
	uint16_t m_capacity;          /* 0x08 */
	uint16_t m_capacityAlign;     /* 0x0A */
	void *m_bucketsA[32];         /* 0x0C..0x8C */
	void *m_bucketsB[32];         /* 0x8C..0x10C */
	const char *m_name;           /* 0x10C */
	uint32_t m_nameAlign;         /* 0x110 */
	uint8_t m_dirty;              /* 0x114 */
	uint8_t m_visible;            /* 0x115 */
	uint16_t m_panelFlags;        /* 0x116 */
	float m_scale;                /* 0x118 */
	uint32_t m_refCount;          /* 0x11C */
	uint16_t m_nodeCount;         /* 0x120 */
	uint16_t m_rootIndex;         /* 0x122 */
	uint16_t m_materialCount;     /* 0x124 */
	uint16_t m_extraFlags;        /* 0x126 */
	uint32_t m_userAlign;         /* 0x128 */
	void *m_parent;               /* 0x12C */
	float m_worldMatrix[16];      /* 0x130..0x170 */
	void *m_nodes;                /* 0x170 */
	void *m_nodeStates;           /* 0x174 */
	void *m_nodeVisA;             /* 0x178 */
	void *m_nodeVisB;             /* 0x17C */
	void *m_materials;            /* 0x180 */
	uint32_t m_metaA[3];          /* 0x184..0x190 */
	void *m_eventA;               /* 0x18C -> note overlap checked below */
};

/* 0x81131b50 */
__attribute__((noinline)) void wpGuiPanelStateInit(void *objPtr)
{
	uint8_t *base = static_cast<uint8_t *>(objPtr);
	WpGuiPanelStateInitObj *p = static_cast<WpGuiPanelStateInitObj *>(objPtr);
	p->m_name = "unknown";
	p->m_capacity = 16;
	p->m_dirty = 0;
	p->m_visible = 1;
	p->m_parent = NULL;
	p->m_panelFlags = 0x4000;
	p->m_extraFlags = 0;
	p->m_scale = 1.0f;
	p->m_nodeCount = 0;
	p->m_nodes = NULL;
	p->m_rootIndex = static_cast<uint16_t>(-1);
	memset(p->m_bucketsA, 0, sizeof(p->m_bucketsA));
	memset(p->m_bucketsB, 0, sizeof(p->m_bucketsB));
	p->m_materials = NULL;
	p->m_materialCount = 0;
	p->m_worldMatrix[0] = 1.0f; p->m_worldMatrix[1] = 0.0f;
	p->m_worldMatrix[2] = 0.0f; p->m_worldMatrix[3] = 0.0f;
	p->m_worldMatrix[4] = 0.0f; p->m_worldMatrix[5] = 1.0f;
	p->m_worldMatrix[6] = 0.0f; p->m_worldMatrix[7] = 0.0f;
	p->m_worldMatrix[8] = 0.0f; p->m_worldMatrix[9] = 0.0f;
	p->m_worldMatrix[10] = 1.0f; p->m_worldMatrix[11] = 0.0f;
	p->m_worldMatrix[12] = 0.0f; p->m_worldMatrix[13] = 0.0f;
	p->m_worldMatrix[14] = 0.0f; p->m_worldMatrix[15] = 1.0f;
	p->m_refCount = 1;
	*reinterpret_cast<uint32_t *>(base + 0x18C) = 0;
	*reinterpret_cast<uint32_t *>(base + 0x190) = 0;
	*reinterpret_cast<uint32_t *>(base + 0x1FC) = 0x80000000u;
	memset(base + 0x200, 0, 0x20);
	*reinterpret_cast<uint32_t *>(base + 0x224) = 0;
	*reinterpret_cast<uint32_t *>(base + 0x228) = 0;
	p->m_nodeVisA = NULL;
	p->m_nodeVisB = NULL;
	memset(base + 0x1B4, 0, 0x3C);
	*reinterpret_cast<uint16_t *>(base + 0x1C4) = 0;
	*reinterpret_cast<uint16_t *>(base + 0x220) = 0;
}

/* 0x8112f6ec */
__attribute__((noinline)) void *bxVFontPoolAllocRaw(unsigned int size, void *pool)
{
	return static_cast<WpMemAllocator *>(pool)->allocate(size);
}

/* 0x8113835c */
__attribute__((noinline)) unsigned int wpGuiVertexStride(unsigned int flags)
{
	unsigned int stride = 8u;
	if ((flags & 2u) != 0)
		stride = 12u;
	if ((flags & 4u) != 0)
		stride += 4u;
	if ((flags & 8u) != 0)
		stride += 4u;
	if ((flags & 0x10u) != 0)
		stride += 4u;
	if ((flags & 0x80u) != 0)
		stride += 4u;
	if ((flags & 0x20u) != 0)
		stride += 4u;
	if ((flags & 0x40u) != 0)
		stride += 4u;
	if ((flags & 0x10000u) != 0)
		stride += 4u;
	if ((flags & 0x20000u) != 0)
		stride += 4u;
	if ((flags & 0x100u) != 0)
		stride += 4u;
	if ((flags & 0x200u) != 0)
		stride += 4u;
	return stride;
}

struct WpGuiPackedVtxBuf {
	uint8_t *m_data;
	uint32_t m_handle;
	unsigned int m_flags;
	unsigned int m_count;
	unsigned int m_stride;
	int m_usage;
	unsigned int m_posOffset;
	unsigned int m_normOffset;
	unsigned int m_uvOffset;
};

struct WpGuiVtxBuildDesc {
	int m_count;
	uint16_t m_flags;
	uint16_t m_type;
	const uint16_t *m_positions;
	uint32_t m_posMeta[3];
	const uint8_t *m_normals;
	uint32_t m_normMeta;
	const uint8_t *m_tangents;
	const uint8_t *m_binormals;
	const uint16_t *m_uvs;
	const uint8_t *m_weights;
	const uint8_t *m_indices;
	const uint8_t *m_extraUv;
	const uint32_t *m_colors;
	uint32_t m_mid[7];
	const uint8_t *m_blendData;
	uint32_t m_tail[2];
	const uint16_t *m_indexData;
	WpGuiPackedVtxBuf *m_primaryBuf;
	WpGuiPackedVtxBuf *m_shadowBuf;
};

/* 0x811383bc */
__attribute__((noinline)) int wpGuiVertexBufferPack(
	WpGuiPackedVtxBuf *buf, unsigned int count, unsigned int flags, int usage,
	const uint16_t *positions, const uint8_t *normals,
	const uint8_t *tangents, const uint8_t *binormals,
	const uint16_t *uvs, const uint8_t *weights, const uint8_t *indices,
	const uint8_t *extraUv, const uint32_t *colors, const uint8_t *blendData)
{
	(void)weights;
	(void)indices;
	(void)extraUv;
	buf->m_flags = flags;
	buf->m_count = count;
	buf->m_usage = usage;
	unsigned int stride = wpGuiVertexStride(flags);
	buf->m_stride = stride;

	uint8_t *dst = static_cast<uint8_t *>(
		g_guiLibVramAllocator->allocateAligned(16u, stride * count));
	buf->m_data = dst;
	buf->m_posOffset = 0u;

	unsigned int wordIdx = 2u;
	unsigned int normWord = 0u;
	if ((flags & 2u) != 0) {
		normWord = 2u;
		wordIdx = 3u;
	}
	buf->m_normOffset = normWord;

	unsigned int tanWord = 0u;
	unsigned int binormWord = 0u;
	if ((flags & 4u) != 0) {
		tanWord = wordIdx;
		binormWord = wordIdx + 1u;
		wordIdx += 2u;
	}

	unsigned int uvWord = 0u;
	if ((flags & 0x10u) != 0)
		uvWord = wordIdx++;
	buf->m_uvOffset = uvWord;

	unsigned int colorWord = 0u;
	if ((flags & 0x100u) != 0)
		colorWord = wordIdx++;

	unsigned int blendWordA = 0u;
	unsigned int blendWordB = 0u;
	if ((flags & 0x30000u) != 0) {
		blendWordA = wordIdx;
		blendWordB = wordIdx + 1u;
	}

	const uint8_t *blendPtr = blendData;
	const uint8_t *blendPtrHi = blendData + 4;
	const uint16_t *posPtr = positions;
	const uint8_t *normPtr = normals;
	const uint8_t *tanPtr = tangents;
	const uint8_t *binormPtr = binormals;
	const uint16_t *uvPtr = uvs;
	const uint32_t *colPtr = colors;
	unsigned int step = buf->m_stride & ~3u;

	for (unsigned int i = 0; i < count; ++i) {
		uint16_t *pOut = reinterpret_cast<uint16_t *>(dst + buf->m_posOffset * 4u);
		pOut[0] = posPtr[0];
		pOut[1] = posPtr[1];
		pOut[2] = posPtr[2];
		pOut[3] = static_cast<uint16_t>(i);

		if ((buf->m_flags & 2u) != 0) {
			uint8_t *nOut = dst + buf->m_normOffset * 4u;
			nOut[0] = static_cast<uint8_t>(normPtr[0] + 0x80u);
			nOut[1] = static_cast<uint8_t>(normPtr[1] + 0x80u);
			nOut[2] = static_cast<uint8_t>(normPtr[2] + 0x80u);
		}
		if ((buf->m_flags & 4u) != 0) {
			uint8_t *tOut = dst + tanWord * 4u;
			tOut[0] = static_cast<uint8_t>(tanPtr[0] + 0x80u);
			tOut[1] = static_cast<uint8_t>(tanPtr[1] + 0x80u);
			tOut[2] = static_cast<uint8_t>(tanPtr[2] + 0x80u);
		}
		if ((buf->m_flags & 8u) != 0) {
			uint8_t *bOut = dst + binormWord * 4u;
			bOut[0] = static_cast<uint8_t>(binormPtr[0] + 0x80u);
			bOut[1] = static_cast<uint8_t>(binormPtr[1] + 0x80u);
			bOut[2] = static_cast<uint8_t>(binormPtr[2] + 0x80u);
		}
		if ((buf->m_flags & 0x10u) != 0) {
			uint16_t *uOut = reinterpret_cast<uint16_t *>(dst + buf->m_uvOffset * 4u);
			if (uvs != NULL) {
				uOut[0] = uvPtr[0];
				uOut[1] = uvPtr[1];
			} else {
				uOut[0] = 0u;
				uOut[1] = 0u;
			}
		}
		if ((buf->m_flags & 0x100u) != 0) {
			uint32_t *cOut = reinterpret_cast<uint32_t *>(dst + colorWord * 4u);
			*cOut = (colors != NULL) ? *colPtr : 0xFFFFFFFFu;
		}
		if ((buf->m_flags & 0x10000u) != 0) {
			uint8_t *ba = dst + blendWordA * 4u;
			ba[0] = blendPtr[0];
			ba[1] = blendPtr[1];
			ba[2] = blendPtr[2];
			ba[3] = blendPtr[3];
			uint8_t *bb = dst + blendWordB * 4u;
			bb[0] = blendPtrHi[0];
			bb[1] = blendPtrHi[1];
			bb[2] = blendPtrHi[2];
			bb[3] = blendPtrHi[3];
		}

		dst += step;
		posPtr += 3;
		normPtr += 3;
		tanPtr += 3;
		binormPtr += 3;
		uvPtr += 2;
		++colPtr;
		blendPtr += 8;
		blendPtrHi += 8;
	}
	return 0;
}

/* 0x81138678 */
__attribute__((noinline)) void wpGuiVertexBufferBuild(
	WpGuiVtxBuildDesc *desc, char withShadow, int usage)
{
	if (desc->m_count <= 0)
		return;

	unsigned int flags = 1u;
	if (desc->m_normals != NULL)
		flags = 3u;
	if (desc->m_tangents != NULL)
		flags |= 0xCu;
	if (desc->m_uvs != NULL)
		flags |= 0x10u;
	if (desc->m_weights != NULL)
		flags |= 0x80u;
	if (desc->m_indices != NULL)
		flags |= 0x20u;
	if (desc->m_extraUv != NULL)
		flags |= 0x40u;
	if (desc->m_blendData != NULL)
		flags |= 0x30000u;
	if ((desc->m_flags & 2u) != 0)
		flags |= 0x100u;

	WpGuiPackedVtxBuf *primary = static_cast<WpGuiPackedVtxBuf *>(
		bxVFontPoolAllocRaw(sizeof(WpGuiPackedVtxBuf), g_guiLibAllocator));
	if (primary != NULL) {
		primary->m_data = NULL;
		primary->m_handle = 0;
		primary->m_stride = 0;
	}
	desc->m_primaryBuf = primary;
	const uint32_t *colPtr = ((desc->m_flags & 2u) != 0) ? desc->m_colors : NULL;
	wpGuiVertexBufferPack(
		primary, static_cast<unsigned int>(desc->m_count), flags, usage,
		desc->m_positions, desc->m_normals, desc->m_tangents, desc->m_binormals,
		desc->m_uvs, desc->m_weights, desc->m_indices, desc->m_extraUv,
		colPtr, desc->m_blendData);

	if ((withShadow & 1) != 0) {
		WpGuiPackedVtxBuf *shadow = static_cast<WpGuiPackedVtxBuf *>(
			bxVFontPoolAllocRaw(sizeof(WpGuiPackedVtxBuf), g_guiLibAllocator));
		if (shadow != NULL) {
			shadow->m_data = NULL;
			shadow->m_handle = 0;
			shadow->m_stride = 0;
		}
		desc->m_shadowBuf = shadow;
		wpGuiVertexBufferPack(
			shadow, static_cast<unsigned int>(desc->m_count), 1u, 0,
			desc->m_positions, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
	} else {
		desc->m_shadowBuf = NULL;
	}
}

struct WpGuiVertexPosStream {
	int m_count;
	uint32_t m_meta;
	int16_t *m_posData;
	float m_scale;
};

/* 0x811301f4 */
__attribute__((noinline)) void wpGuiVertexPosQuantize(
	WpGuiVertexPosStream *stream, const float32x4_t *verts, float scale)
{
	stream->m_scale = scale;
	float32x2_t s = vdup_n_f32(scale);
	float32x2_t est = vrecpe_f32(s);
	est = vmul_f32(est, vrecps_f32(est, s));
	float inv = vget_lane_f32(vmul_f32(est, vrecps_f32(est, s)), 0);

	int count = stream->m_count;
	int16_t *dst = stream->m_posData;
	for (int i = 0; i < count; ++i) {
		float32x4_t v = vmulq_n_f32(*verts++, inv);
		dst[0] = static_cast<int16_t>(vget_lane_s32(vcvt_s32_f32(vget_low_f32(v)), 0));
		dst[1] = static_cast<int16_t>(vget_lane_s32(vcvt_s32_f32(vget_low_f32(v)), 1));
		dst[2] = static_cast<int16_t>(vget_lane_s32(vcvt_s32_f32(vget_high_f32(v)), 0));
		dst += 3;
	}
}

/* 0x81130260 */
__attribute__((noinline)) void wpGuiVertexPosUpload(
	WpGuiVertexPosStream *stream, const float32x4_t *verts)
{
	float32x2_t maxAbs = vdup_n_f32(0.0f);
	int count = stream->m_count;
	const float32x4_t *p = verts;
	for (int i = 0; i < count; ++i) {
		float32x4_t a = vabsq_f32(*p++);
		float32x2_t m = vpmax_f32(vget_low_f32(a), vdup_lane_f32(vget_high_f32(a), 0));
		maxAbs = vmax_f32(maxAbs, vdup_lane_f32(vpmax_f32(m, m), 0));
	}
	float scale = vget_lane_f32(maxAbs, 0) * (1.0f / 32767.0f);
	wpGuiVertexPosQuantize(stream, verts, scale);
}

struct BxVFontPanelBucketNode : public WpGuiMaterialBase {
	BxVFontPanelBucketNode *m_prev;
	BxVFontPanelBucketNode *m_next;
	uint16_t m_index;
	uint16_t m_indexAlign;

	static inline void operator delete(void *ptr) { wpGuiMaterialFree(ptr); }
	virtual ~BxVFontPanelBucketNode() {}
};

struct BxVFontPanelBucketList : public WpGuiMaterialBase {
	BxVFontPanelBucketNode m_sentinel;

	BxVFontPanelBucketList()
	{
		m_sentinel.m_prev = NULL;
		m_sentinel.m_next = NULL;
	}

	static inline void operator delete(void *ptr) { wpGuiMaterialFree(ptr); }
	virtual ~BxVFontPanelBucketList()
	{
		BxVFontPanelBucketNode *n = m_sentinel.m_next;
		while (n != NULL) {
			BxVFontPanelBucketNode *next = n->m_next;
			delete n;
			n = next;
		}
		m_sentinel.m_prev = NULL;
		m_sentinel.m_next = NULL;
	}
};

struct BxVFontPanelBucketState {
	uint32_t m_vtable;
	uint32_t m_stateA[2];
	BxVFontPanelBucketList *m_nodeBuckets[32]; /* 0x00C */
	BxVFontPanelBucketList *m_matBuckets[32];  /* 0x08C */
	uint32_t m_stateB[5];                      /* 0x10C..0x120 */
	int16_t m_nodeCount;                       /* 0x120 */
	int16_t m_nodeCountAlign;                  /* 0x122 */
	int16_t m_matCount;                        /* 0x124 */
	int16_t m_matCountAlign;                   /* 0x126 */
	uint32_t m_stateC[18];                     /* 0x128..0x170 */
	WpGuiNodeBase **m_nodes;                   /* 0x170 */
	uint32_t m_stateD[3];                      /* 0x174..0x180 */
	uint8_t *m_materials;                      /* 0x180 */
};

/* 0x81131000 */
__attribute__((noinline)) void bxVFontPanelLinkBucketA(BxVFontPanelBucketState *panel)
{
	for (int i = 0; i < panel->m_nodeCount; ++i) {
		unsigned int bucketIdx = panel->m_nodes[i]->m_nameHash & 0x1Fu;
		BxVFontPanelBucketList *list = panel->m_nodeBuckets[bucketIdx];
		if (list == NULL) {
			void *mem = wpGuiAllocGfxObj(sizeof(BxVFontPanelBucketList));
			list = (mem != NULL) ? new (mem) BxVFontPanelBucketList() : NULL;
			panel->m_nodeBuckets[bucketIdx] = list;
		}
		void *nodeMem = wpGuiAllocGfxObj(sizeof(BxVFontPanelBucketNode));
		BxVFontPanelBucketNode *entry = (nodeMem != NULL) ? new (nodeMem) BxVFontPanelBucketNode() : NULL;
		entry->m_index = static_cast<uint16_t>(i);
		entry->m_prev = &list->m_sentinel;
		BxVFontPanelBucketNode *oldHead = list->m_sentinel.m_next;
		entry->m_next = oldHead;
		if (oldHead != NULL)
			oldHead->m_prev = entry;
		list->m_sentinel.m_next = entry;
	}
}

/* 0x81130f50 */
__attribute__((noinline)) void bxVFontPanelLinkBucketB(BxVFontPanelBucketState *panel)
{
	for (int i = 0; i < panel->m_matCount; ++i) {
		unsigned int hash = *reinterpret_cast<const unsigned int *>(panel->m_materials + i * 0x88 + 8);
		unsigned int bucketIdx = hash & 0x1Fu;
		BxVFontPanelBucketList *list = panel->m_matBuckets[bucketIdx];
		if (list == NULL) {
			void *mem = wpGuiAllocGfxObj(sizeof(BxVFontPanelBucketList));
			list = (mem != NULL) ? new (mem) BxVFontPanelBucketList() : NULL;
			panel->m_matBuckets[bucketIdx] = list;
		}
		void *nodeMem = wpGuiAllocGfxObj(sizeof(BxVFontPanelBucketNode));
		BxVFontPanelBucketNode *entry = (nodeMem != NULL) ? new (nodeMem) BxVFontPanelBucketNode() : NULL;
		entry->m_index = static_cast<uint16_t>(i);
		entry->m_prev = &list->m_sentinel;
		BxVFontPanelBucketNode *oldHead = list->m_sentinel.m_next;
		entry->m_next = oldHead;
		if (oldHead != NULL)
			oldHead->m_prev = entry;
		list->m_sentinel.m_next = entry;
	}
}

struct WpGuiPanelNodeBind {
	int16_t m_parentIndex;
	uint16_t m_vertexCount;
	uint16_t m_flags;
};

static int16_t *wpGuiAllocIndexList(const int16_t *src, int16_t count)
{
	int16_t *dst = static_cast<int16_t *>(
		bxVFontPoolAlloc(static_cast<unsigned int>(count + 1) * 2u, g_guiLibAllocator));
	if (count > 0)
		memcpy(dst, src, static_cast<size_t>(count) * 2u);
	dst[count] = -1;
	return dst;
}

/* 0x811310ae */
__attribute__((noinline)) int wpGuiPanelFindRootNode(BxVFontPanelBucketState *panel)
{
	uint8_t *base = reinterpret_cast<uint8_t *>(panel);
	int16_t nodeCount = *reinterpret_cast<const int16_t *>(base + 0x120);
	int *visits = static_cast<int *>(alloca(static_cast<size_t>(nodeCount) * sizeof(int)));
	memset(visits, 0, static_cast<size_t>(nodeCount) * sizeof(int));

	const int16_t *roots = *reinterpret_cast<const int16_t *const *>(base + 0x1F0);
	uint8_t *const *nodes = *reinterpret_cast<uint8_t *const *const *>(base + 0x170);
	int rootTotal = 0;
	int first = roots[0];
	for (const int16_t *it = roots; *it >= 0; ++it) {
		int16_t cur = *it;
		do {
			++visits[cur];
			cur = *reinterpret_cast<const int16_t *>(nodes[cur] + 0x298);
		} while (cur >= 0);
		++rootTotal;
	}

	int chosen = first;
	while (chosen >= 0 && visits[chosen] != rootTotal)
		chosen = *reinterpret_cast<const int16_t *>(nodes[chosen] + 0x298);

	if (chosen < 0 || *reinterpret_cast<const uint32_t *>(nodes[chosen] + 0x284) == 0u) {
		float bestVal = 0.0f;
		for (int i = 0; i < nodeCount; ++i) {
			const float *sphere = *reinterpret_cast<const float *const *>(nodes[i] + 0x284);
			if (sphere != NULL && sphere[3] > bestVal) {
				chosen = static_cast<int16_t>(i);
				bestVal = sphere[3];
			}
		}
	}
	return chosen;
}

/* 0x811311c8 */
__attribute__((noinline)) void wpGuiPanelBuildMesh(BxVFontPanelBucketState *panel)
{
	uint8_t *base = reinterpret_cast<uint8_t *>(panel);
	int16_t drawList[1024];
	int16_t type5List[1024];
	int16_t type6List[1024];
	int16_t type6Roots[1024];
	int16_t type8List[1024];
	int16_t type9List[1024];
	int16_t type10List[1024];
	int16_t type12List[1024];
	int16_t type14List[1024];
	int16_t flag80List[1024];
	int16_t mat200List[1024];
	int16_t highLodList[1024];
	int16_t opaqueList[1024];
	int16_t alphaTestList[1024];
	int16_t transList[1024];

	int16_t drawCount = 0;
	int16_t type5Count = 0;
	int16_t type6Count = 0;
	int16_t type8Count = 0;
	int16_t type9Count = 0;
	int16_t type10Count = 0;
	int16_t type12Count = 0;
	int16_t type14Count = 0;
	int16_t flag80Count = 0;
	int16_t mat200Count = 0;
	int16_t highLodCount = 0;
	uint16_t panelFlags = 0;

	int16_t nodeCount = *reinterpret_cast<const int16_t *>(base + 0x120);
	uint8_t *const *nodes = *reinterpret_cast<uint8_t *const *const *>(base + 0x170);

	for (int16_t i = 0; i < nodeCount; ++i) {
		uint8_t *node = nodes[i];
		*reinterpret_cast<uint32_t *>(node + 0x27C) = reinterpret_cast<uint32_t>(panel);
		switch (*reinterpret_cast<const int *>(node + 0x26C)) {
		case 1:
		case 15: {
			panelFlags |= 1u;
			uint16_t lodKind = *reinterpret_cast<const uint16_t *>(node + 0x346);
			if (lodKind == 4u) {
				highLodList[highLodCount++] = i;
			} else if (lodKind == 5u) {
				panelFlags |= 9u;
			} else {
				uint16_t meshFlags = *reinterpret_cast<const uint16_t *>(node + 0x348);
				if ((meshFlags & 8u) != 0u) {
					uint16_t nodeFlags = *reinterpret_cast<const uint16_t *>(node + 0x29C);
					if ((nodeFlags & 0x40u) == 0u)
						drawList[drawCount++] = i;
					if ((meshFlags & 4u) != 0u)
						panelFlags |= 5u;
					if ((meshFlags & 0x80u) != 0u)
						flag80List[flag80Count++] = i;
					const uint8_t *mat = *reinterpret_cast<const uint8_t *const *>(node + 0x354);
					if (mat != NULL && (*reinterpret_cast<const uint32_t *>(mat + 0x0C) & 0x200u) != 0u)
						mat200List[mat200Count++] = i;
				}
			}
			break;
		}
		case 5:  type5List[type5Count++] = i; break;
		case 6:  type6List[type6Count++] = i; break;
		case 7:  panelFlags |= 0x2000u; break;
		case 8:  type8List[type8Count++] = i; break;
		case 9:  type9List[type9Count++] = i; break;
		case 10: type10List[type10Count++] = i; break;
		case 12: type12List[type12Count++] = i; break;
		case 14: type14List[type14Count++] = i; break;
		default: break;
		}
	}

	*reinterpret_cast<int16_t **>(base + 0x1D0) = wpGuiAllocIndexList(drawList, drawCount);

	int16_t opaqueCount = 0;
	int16_t alphaTestCount = 0;
	int16_t transCount = 0;
	int16_t passCount = *reinterpret_cast<const int16_t *>(base + 0x122);
	for (int16_t i = 0; i < passCount; ++i) {
		uint8_t *node = nodes[i];
		int type = *reinterpret_cast<const int *>(node + 0x26C);
		if (type != 1 && type != 15)
			continue;
		uint16_t meshFlags = *reinterpret_cast<const uint16_t *>(node + 0x348);
		if ((meshFlags & 9u) == 0u)
			continue;
		if ((meshFlags & 1u) != 0u) {
			const uint8_t *mat = *reinterpret_cast<const uint8_t *const *>(node + 0x354);
			if ((meshFlags & 0x800u) != 0u ||
			    (mat != NULL && (*reinterpret_cast<const uint32_t *>(mat + 0x0C) & 0x100u) != 0u)) {
				alphaTestList[alphaTestCount++] = i;
			} else {
				opaqueList[opaqueCount++] = i;
			}
		}
		if ((meshFlags & 2u) != 0u)
			transList[transCount++] = i;
	}
	if (transCount > 0) {
		panelFlags |= 0x20u;
		*reinterpret_cast<int16_t **>(base + 0x1DC) = wpGuiAllocIndexList(transList, transCount);
	}
	if (alphaTestCount > 0) {
		panelFlags |= 0x10u;
		*reinterpret_cast<int16_t **>(base + 0x1D8) = wpGuiAllocIndexList(alphaTestList, alphaTestCount);
	}
	if (opaqueCount > 0) {
		panelFlags |= 0x10u;
		*reinterpret_cast<int16_t **>(base + 0x1D4) = wpGuiAllocIndexList(opaqueList, opaqueCount);
	}
	if (type5Count > 0) {
		panelFlags |= 0x40u;
		*reinterpret_cast<int16_t **>(base + 0x1B4) = wpGuiAllocIndexList(type5List, type5Count);
	}
	if (type9Count > 0) {
		panelFlags |= 0x400u;
		*reinterpret_cast<int16_t **>(base + 0x1B8) = wpGuiAllocIndexList(type9List, type9Count);
	}
	if (type6Count > 0) {
		*reinterpret_cast<int16_t **>(base + 0x1C0) = wpGuiAllocIndexList(type6List, type6Count);
		int16_t rootCount = 0;
		int skip = 0;
		for (int16_t i = 0; i < type6Count; ++i) {
			if (skip != 0) {
				--skip;
			} else {
				skip = *reinterpret_cast<const uint16_t *>(nodes[type6List[i]] + 0x2A2);
				type6Roots[rootCount++] = i;
			}
		}
		*reinterpret_cast<int16_t *>(base + 0x1C4) = rootCount;
		*reinterpret_cast<int16_t **>(base + 0x1C8) = wpGuiAllocIndexList(type6Roots, rootCount);
	}
	if (type14Count > 0) {
		*reinterpret_cast<int16_t **>(base + 0x1F0) = wpGuiAllocIndexList(type14List, type14Count);
		*reinterpret_cast<int16_t *>(base + 0x220) = static_cast<int16_t>(wpGuiPanelFindRootNode(panel));
	}
	if (type12Count > 0)
		*reinterpret_cast<int16_t **>(base + 0x1F4) = wpGuiAllocIndexList(type12List, type12Count);
	if (type8Count > 0) {
		panelFlags |= 0x200u;
		*reinterpret_cast<int16_t **>(base + 0x1E0) = wpGuiAllocIndexList(type8List, type8Count);
	}
	if (type10Count > 0) {
		panelFlags |= 0x100u;
		*reinterpret_cast<int16_t **>(base + 0x1E4) = wpGuiAllocIndexList(type10List, type10Count);
	}
	if (flag80Count > 0) {
		panelFlags |= 0x8000u;
		*reinterpret_cast<int16_t **>(base + 0x1E8) = wpGuiAllocIndexList(flag80List, flag80Count);
	}
	if (mat200Count > 0) {
		panelFlags |= 2u;
		*reinterpret_cast<int16_t **>(base + 0x1EC) = wpGuiAllocIndexList(mat200List, mat200Count);
	}
	if (highLodCount > 0) {
		panelFlags |= 0x1000u;
		*reinterpret_cast<int16_t **>(base + 0x1F8) = wpGuiAllocIndexList(highLodList, highLodCount);
	}
	*reinterpret_cast<uint16_t *>(base + 0x126) = panelFlags;
}

/* 0x81131a1c */
__attribute__((noinline)) void wpGuiPanelInitBindings(BxVFontPanelBucketState *panel)
{
	int count = panel->m_nodeCount;
	WpGuiPanelNodeBind *binds = static_cast<WpGuiPanelNodeBind *>(
		bxVFontPoolAlloc(static_cast<unsigned int>(count * 6), g_guiLibAllocator));
	panel->m_stateD[0] = reinterpret_cast<uint32_t>(binds);
	int16_t *type4Slots = reinterpret_cast<int16_t *>(
		reinterpret_cast<uint8_t *>(panel) + 0x1AC);
	int type4Count = 0;
	for (int i = 0; i < count; ++i) {
		uint8_t *node = reinterpret_cast<uint8_t *>(panel->m_nodes[i]);
		*reinterpret_cast<int16_t *>(node + 0x268) = static_cast<int16_t>(i);
		binds[i].m_parentIndex = -1;
		binds[i].m_flags = 0;
		int type = *reinterpret_cast<const int *>(node + 0x26C);
		if (type == 1 || type == 15) {
			binds[i].m_vertexCount = *reinterpret_cast<const uint16_t *>(node + 0x348);
		} else if (type == 4) {
			type4Slots[type4Count++] = static_cast<int16_t>(i);
		} else if (type == 7) {
			binds[i].m_flags = 3;
		}
	}
	for (int i = type4Count; i < 4; ++i)
		type4Slots[i] = -1;
	wpGuiPanelBuildMesh(panel);
	bxVFontPanelLinkBucketA(panel);
	bxVFontPanelLinkBucketB(panel);
}

struct WpGuiShaderProgramDesc {
	uint32_t m_header;
	const SceGxmProgramParameter *const *m_paramTable;
};

/* 0x8113669e */
__attribute__((noinline)) const SceGxmProgramParameter *wpGuiGetProgramParam(
	const WpGuiShaderProgramDesc *prog, int index)
{
	return prog->m_paramTable[index + 4];
}

struct WpGuiVertexDrawStream {
	uint32_t m_header[27];
	const void *const *m_streamPtr;
};

extern void wpGuiDrawIndexedMesh(void *mesh, SceGxmContext *ctx);

/* 0x81138880 */
__attribute__((noinline)) void wpGuiVertexStreamDraw(
	WpGuiVertexDrawStream *mesh, SceGxmContext *ctx)
{
	sceGxmSetVertexStream(ctx, 0, *mesh->m_streamPtr);
	wpGuiDrawIndexedMesh(mesh, ctx);
}

struct WpGuiAnimVecTrack : public WpGuiMaterialBase {
	uint32_t m_trackFlags;
	float m_offset[4];
	float m_scale[4];
	uint8_t m_active;
	uint8_t m_align[3];

	static inline void operator delete(void *ptr) { wpGuiMaterialFree(ptr); }
};

struct WpGuiAnimTarget : public WpGuiMaterialBase {
	float m_pos[4];
	float m_rot[4];
	float m_scale[4];
	uint32_t m_flags;
	WpGuiAnimVecTrack m_track;

	static inline void operator delete(void *ptr) { wpGuiMaterialFree(ptr); }
};

struct WpGuiMat4x4 {
	float m_col[4][4];
};

static inline void wpGuiMat4SetIdentity(WpGuiMat4x4 *m)
{
	const float32x4_t colX = { 1.0f, 0.0f, 0.0f, 0.0f };
	const float32x4_t colY = { 0.0f, 1.0f, 0.0f, 0.0f };
	const float32x4_t colZ = { 0.0f, 0.0f, 1.0f, 0.0f };
	const float32x4_t colW = { 0.0f, 0.0f, 0.0f, 1.0f };
	vst1q_f32(m->m_col[0], colX);
	vst1q_f32(m->m_col[1], colY);
	vst1q_f32(m->m_col[2], colZ);
	vst1q_f32(m->m_col[3], colW);
}

static inline float32x4_t wpGuiMat4MulVec(const WpGuiMat4x4 &m, float32x4_t v)
{
	float32x2_t lo = vget_low_f32(v);
	float32x2_t hi = vget_high_f32(v);
	float32x4_t partA = vmlaq_lane_f32(
		vmulq_lane_f32(vld1q_f32(m.m_col[0]), lo, 0), vld1q_f32(m.m_col[2]), hi, 0);
	float32x4_t partB = vmlaq_lane_f32(
		vmulq_lane_f32(vld1q_f32(m.m_col[1]), lo, 1), vld1q_f32(m.m_col[3]), hi, 1);
	return vaddq_f32(partA, partB);
}

static inline WpGuiMat4x4 wpGuiMat4Mul(const WpGuiMat4x4 &a, const WpGuiMat4x4 &b)
{
	WpGuiMat4x4 out;
	vst1q_f32(out.m_col[0], wpGuiMat4MulVec(a, vld1q_f32(b.m_col[0])));
	vst1q_f32(out.m_col[1], wpGuiMat4MulVec(a, vld1q_f32(b.m_col[1])));
	vst1q_f32(out.m_col[2], wpGuiMat4MulVec(a, vld1q_f32(b.m_col[2])));
	vst1q_f32(out.m_col[3], wpGuiMat4MulVec(a, vld1q_f32(b.m_col[3])));
	return out;
}

struct WpGuiPanelRef {
	uint32_t m_header[76];
	WpGuiMat4x4 m_worldMatrix;   /* 0x130 */
	uint8_t **m_nodes;           /* 0x170 */
};

struct WpGuiNodeBase2 : public WpGuiMaterialBase {
	uint32_t m_headerAlign;      /* 0x004 */
	WpGuiMat4x4 m_worldMatrix;   /* 0x008 */
	WpGuiMat4x4 m_invWorld;      /* 0x048 */
	WpGuiMat4x4 m_localMatrix;   /* 0x088 */
	WpGuiMat4x4 m_parentLocal;   /* 0x0C8 */
	WpGuiMat4x4 m_extraMatrix;   /* 0x108 */
	WpGuiMat4x4 m_bindMatrix;    /* 0x148 */
	float m_pivotPos[4];         /* 0x188 */
	WpGuiAnimTarget m_animA;     /* 0x198 */
	uint32_t m_animAAlign;       /* 0x1FC */
	WpGuiMat4x4 m_offsetMatrix;  /* 0x200 */
	float m_depth;               /* 0x240 */
	uint32_t m_depthAlign;       /* 0x244 */
	uint64_t m_nameHash;         /* 0x248 */
	void *m_animDataA;           /* 0x250 */
	WpGuiMaterialBase **m_animBuckets; /* 0x254 */
	void *m_animDataB;           /* 0x258 */
	uint32_t m_animState;        /* 0x25C */
	uint32_t m_stateA;           /* 0x260 */
	uint32_t m_stateB;           /* 0x264 */
	uint32_t m_nodeIndex;        /* 0x268 */
	int m_nodeType;              /* 0x26C */
	uint32_t m_flagsA;           /* 0x270 */
	const char *m_name;          /* 0x274 */
	int m_isAlias;               /* 0x278 */
	WpGuiPanelRef *m_ownerPanel; /* 0x27C */
	void *m_extraPtrA;           /* 0x280 */
	void *m_extraPtrB;           /* 0x284 */
	WpGuiNodeBase2 *m_parentPtr; /* 0x288 */
	uint32_t m_linkFlags;        /* 0x28C */
	uint32_t m_linkState;        /* 0x290 */
	uint8_t m_visDirty;          /* 0x294 */
	uint8_t m_animDirty;         /* 0x295 */
	uint8_t m_matDirty;          /* 0x296 */
	uint8_t m_alphaFlag;         /* 0x297 */
	int16_t m_parentIndex;       /* 0x298 */
	int16_t m_childIndex;        /* 0x29A */
	uint16_t m_nodeFlags;        /* 0x29C */
	uint16_t m_reservedAlign;    /* 0x29E */
	uint16_t m_maskFlags;        /* 0x2A0 */
	uint16_t m_subCount;         /* 0x2A2 */
	uint16_t m_subOffset;        /* 0x2A4 */
	uint8_t m_subFlag;           /* 0x2A6 */
	uint8_t m_subAlign;          /* 0x2A7 */
	uint32_t m_userState;        /* 0x2A8 */
	uint32_t m_userAlign;        /* 0x2AC */
	WpGuiAnimTarget m_animB;     /* 0x2B0 */
	uint32_t m_animBAlign;       /* 0x314 */
	float m_scaleX;              /* 0x318 */
	float m_scaleY;              /* 0x31C */
	float m_scaleZ;              /* 0x320 */

	static inline void operator delete(void *ptr) { wpGuiMaterialFree(ptr); }

	WpGuiNodeBase2(const WpGuiNodeBase2 &src)
	{
		memcpy(reinterpret_cast<uint8_t *>(this) + sizeof(void *),
		       reinterpret_cast<const uint8_t *>(&src) + sizeof(void *),
		       sizeof(WpGuiNodeBase2) - sizeof(void *));
	}

	__attribute__((noinline)) WpGuiNodeBase2()
	{
		m_animA.m_track.m_active = 0;
		m_animB.m_track.m_active = 0;
		wpGuiMat4SetIdentity(&m_worldMatrix);
		wpGuiMat4SetIdentity(&m_invWorld);
		m_name = "unknown";
		wpGuiMat4SetIdentity(&m_localMatrix);
		m_nodeType = 0;
		wpGuiMat4SetIdentity(&m_parentLocal);
		wpGuiMat4SetIdentity(&m_offsetMatrix);
		const float32x4_t zero = { 0.0f, 0.0f, 0.0f, 0.0f };
		const float32x4_t one = { 1.0f, 1.0f, 1.0f, 1.0f };
		m_animA.m_pos[0] = 0.0f; m_animA.m_pos[1] = 0.0f; m_animA.m_pos[2] = 0.0f; m_animA.m_pos[3] = 0.0f;
		m_animA.m_rot[0] = 0.0f; m_animA.m_rot[1] = 0.0f; m_animA.m_rot[2] = 0.0f; m_animA.m_rot[3] = 1.0f;
		m_animA.m_scale[0] = 0.0f; m_animA.m_scale[1] = 0.0f; m_animA.m_scale[2] = 0.0f; m_animA.m_scale[3] = 0.0f;
		m_animA.m_flags = 0;
		m_animA.m_track.m_offset[0] = 1.0f; m_animA.m_track.m_offset[1] = 1.0f;
		m_animA.m_track.m_offset[2] = 1.0f; m_animA.m_track.m_offset[3] = 1.0f;
		m_animA.m_track.m_scale[0] = 0.0f; m_animA.m_track.m_scale[1] = 0.0f;
		m_animA.m_track.m_scale[2] = 0.0f; m_animA.m_track.m_scale[3] = 1.0f;
		vst1q_f32(m_pivotPos, zero);
		m_userState = 0;
		m_visDirty = 0;
		m_animDirty = 0;
		m_matDirty = 0;
		m_parentIndex = -1;
		m_childIndex = -1;
		m_subOffset = 0;
		m_subFlag = 0;
		m_nodeFlags = 0;
		m_subCount = 0;
		m_maskFlags = 0xFF;
		m_extraPtrA = NULL;
		m_extraPtrB = NULL;
		m_isAlias = 0;
		m_animState = 0;
		m_linkState = 0;
		m_linkFlags = 0;
		m_scaleX = 1.0f;
		m_scaleY = 1.0f;
		m_scaleZ = 1.0f;
		m_animDataA = NULL;
		m_animBuckets = NULL;
		m_animDataB = NULL;
		m_nameHash = 0;
		(void)one;
	}

	__attribute__((noinline)) virtual ~WpGuiNodeBase2()
	{
		if (m_isAlias == 0) {
			if (m_extraPtrB != NULL)
				wpGuiMaterialFree(m_extraPtrB);
			if (m_extraPtrA != NULL)
				wpGuiMaterialFree(m_extraPtrA);
			if (m_animBuckets != NULL) {
				for (int i = 0; i < 32; ++i) {
					if (m_animBuckets[i] != NULL)
						delete m_animBuckets[i];
				}
				wpGuiMaterialFree(m_animBuckets);
				if (m_animDataA != NULL)
					wpGuiMaterialFree(m_animDataA);
			}
		}
	}

	__attribute__((noinline)) virtual void updateNode(void *streamPtr)
	{
		struct WpGuiStreamReader {
			uint32_t m_flags;
			uint8_t *m_cursor;
			uint16_t readU16()
			{
				uint16_t val = *reinterpret_cast<const uint16_t *>(m_cursor);
				m_cursor += 2;
				return val;
			}
			int16_t readS16()
			{
				int16_t val = *reinterpret_cast<const int16_t *>(m_cursor);
				m_cursor += 2;
				return val;
			}
			uint32_t readU32()
			{
				uint32_t val = *reinterpret_cast<const uint32_t *>(m_cursor);
				m_cursor += 4;
				return val;
			}
			float readF32()
			{
				float val = *reinterpret_cast<const float *>(m_cursor);
				m_cursor += 4;
				return val;
			}
			float readF16()
			{
				uint16_t bits = readU16();
				uint32_t sign = static_cast<uint32_t>(bits & 0x8000u) << 16;
				uint32_t exp = (bits >> 10) & 0x1Fu;
				uint32_t mant = bits & 0x3FFu;
				uint32_t outBits;
				if (exp == 0) {
					if (mant == 0) {
						outBits = sign;
					} else {
						exp = 113u;
						while ((mant & 0x400u) == 0) {
							mant <<= 1;
							--exp;
						}
						mant &= 0x3FFu;
						outBits = sign | (exp << 23) | (mant << 13);
					}
				} else if (exp == 31u) {
					outBits = sign | 0x7F800000u | (mant << 13);
				} else {
					outBits = sign | ((exp + 112u) << 23) | (mant << 13);
				}
				float result;
				memcpy(&result, &outBits, sizeof(result));
				return result;
			}
		};

		WpGuiStreamReader *stream = static_cast<WpGuiStreamReader *>(streamPtr);
		m_subCount = stream->readU16();
		m_flagsA = stream->readU32();
		m_nodeFlags = stream->readU16();
		m_parentIndex = stream->readS16();
		m_childIndex = stream->readS16();
		m_maskFlags = stream->readU16();
		m_reservedAlign = stream->readU16();
		float halfScale = stream->readF16();
		m_scaleX = halfScale;
		m_scaleY = halfScale;

		m_animA.m_pos[0] = stream->readF32();
		m_animA.m_pos[1] = stream->readF32();
		m_animA.m_pos[2] = stream->readF32();
		m_animA.m_pos[3] = 0.0f;
		m_animA.m_rot[0] = stream->readF32();
		m_animA.m_rot[1] = stream->readF32();
		m_animA.m_rot[2] = stream->readF32();
		m_animA.m_rot[3] = stream->readF32();
		m_animA.m_track.m_scale[0] = stream->readF32();
		m_animA.m_track.m_scale[1] = stream->readF32();
		m_animA.m_track.m_scale[2] = stream->readF32();
		m_animA.m_track.m_scale[3] = stream->readF32();
		m_animA.m_track.m_offset[0] = stream->readF32();
		m_animA.m_track.m_offset[1] = stream->readF32();
		m_animA.m_track.m_offset[2] = stream->readF32();
		m_animA.m_track.m_offset[3] = 0.0f;
		m_animA.m_track.m_active = 0;

		if ((m_nodeFlags & 1u) != 0) {
			for (int col = 0; col < 4; ++col) {
				for (int row = 0; row < 4; ++row)
					m_offsetMatrix.m_col[col][row] = stream->readF32();
			}
		}

		if ((m_nodeFlags & 4u) != 0) {
			float minVals[4] = { stream->readF32(), stream->readF32(), stream->readF32(), 0.0f };
			float maxVals[4] = { stream->readF32(), stream->readF32(), stream->readF32(), 0.0f };
			float32x4_t minVec = vld1q_f32(minVals);
			float32x4_t maxVec = vld1q_f32(maxVals);
			m_extraPtrA = bxVFontPoolAlloc(0x80u, g_guiLibAllocator);
			wpGuiNodeBoundsInit(static_cast<float32x4_t *>(m_extraPtrA), &minVec, &maxVec);

			float32x4_t diff = vsubq_f32(maxVec, minVec);
			float dx = vgetq_lane_f32(diff, 0);
			float dy = vgetq_lane_f32(diff, 1);
			float dz = vgetq_lane_f32(diff, 2);
			float lenSq = dx * dx + dy * dy + dz * dz;
			float radius = 0.0f;
			if (lenSq > 0.0f) {
				float32x2_t d = vdup_n_f32(lenSq);
				float32x2_t est = vrsqrte_f32(d);
				est = vmul_f32(est, vrsqrts_f32(vmul_f32(est, est), d));
				est = vmul_f32(est, vrsqrts_f32(vmul_f32(est, est), d));
				radius = vget_lane_f32(vmul_f32(d, est), 0) * 0.5f;
			}
			float *sphere = static_cast<float *>(bxVFontPoolAllocRaw(0x10u, g_guiLibAllocator));
			m_extraPtrB = sphere;
			if (sphere != NULL) {
				sphere[0] = (minVals[0] + maxVals[0]) * 0.5f;
				sphere[1] = (minVals[1] + maxVals[1]) * 0.5f;
				sphere[2] = (minVals[2] + maxVals[2]) * 0.5f;
				sphere[3] = radius;
			}
		}
	}
	virtual void updateMatrix()
	{
		WpGuiNodeBase2 *parent = m_parentPtr;
		if (parent == NULL && m_parentIndex >= 0)
			parent = reinterpret_cast<WpGuiNodeBase2 *>(m_ownerPanel->m_nodes[m_parentIndex]);

		if (parent != NULL) {
			m_parentLocal = wpGuiMat4Mul(parent->m_parentLocal, m_localMatrix);
			m_scaleY *= parent->m_scaleY;
		} else {
			m_parentLocal = wpGuiMat4Mul(m_ownerPanel->m_worldMatrix, m_localMatrix);
		}

		if ((m_nodeFlags & 1u) != 0)
			m_worldMatrix = wpGuiMat4Mul(m_parentLocal, m_offsetMatrix);
		else
			m_worldMatrix = m_parentLocal;

		if ((m_nodeFlags & 0x100u) != 0) {
			float32x4_t colX = vld1q_f32(m_worldMatrix.m_col[0]);
			float32x4_t colY = vld1q_f32(m_worldMatrix.m_col[1]);
			float32x4_t colZ = vld1q_f32(m_worldMatrix.m_col[2]);
			float32x4_t colW = vld1q_f32(m_worldMatrix.m_col[3]);
			float32x4_t rowX = { vgetq_lane_f32(colX, 0), vgetq_lane_f32(colY, 0), vgetq_lane_f32(colZ, 0), 0.0f };
			float32x4_t rowY = { vgetq_lane_f32(colX, 1), vgetq_lane_f32(colY, 1), vgetq_lane_f32(colZ, 1), 0.0f };
			float32x4_t rowZ = { vgetq_lane_f32(colX, 2), vgetq_lane_f32(colY, 2), vgetq_lane_f32(colZ, 2), 0.0f };
			vst1q_f32(m_invWorld.m_col[0], rowX);
			vst1q_f32(m_invWorld.m_col[1], rowY);
			vst1q_f32(m_invWorld.m_col[2], rowZ);
			float32x4_t negT = vnegq_f32(colW);
			float32x4_t invT = wpGuiMat4MulVec(m_invWorld, negT);
			invT = vsetq_lane_f32(1.0f, invT, 3);
			vst1q_f32(m_invWorld.m_col[3], invT);
		}

		if ((m_nodeFlags & 0x20u) != 0) {
			m_bindMatrix = wpGuiMat4Mul(m_parentLocal, m_extraMatrix);
		}
	}

	virtual float calcDepth(const WpGuiMat4x4 *view)
	{
		float32x4_t pos = vld1q_f32(m_worldMatrix.m_col[3]);
		pos = vsetq_lane_f32(1.0f, pos, 3);
		float32x4_t res = wpGuiMat4MulVec(*view, pos);
		float z = vgetq_lane_f32(res, 2);
		m_depth = z;
		return z;
	}
};

struct BxVFontRootNode : public WpGuiNodeBase2 {
	BxVFontRootNode() : WpGuiNodeBase2()
	{
		m_nodeType = 3;
	}
	__attribute__((noinline)) BxVFontRootNode(const BxVFontRootNode &src)
		: WpGuiNodeBase2(src)
	{
	}
	virtual ~BxVFontRootNode() {}
	__attribute__((noinline)) virtual void updateNode(void *streamPtr) { (void)streamPtr; }
};

/* 0x811335f2 */
__attribute__((noinline)) void *bxVFontRootNodeInit(void *mem)
{
	return new (mem) BxVFontRootNode();
}

struct BxVFontPanelLinkList : public WpGuiMaterialBase {
	WpGuiMaterialBase m_selfLink;
	uint32_t m_count;
	WpGuiMaterialBase *m_head;

	static inline void operator delete(void *ptr) { wpGuiMaterialFree(ptr); }
	BxVFontPanelLinkList() : m_count(0), m_head(NULL) {}
	virtual ~BxVFontPanelLinkList()
	{
		WpGuiMaterialBase *node = m_head;
		while (node != NULL) {
			WpGuiMaterialBase *next = reinterpret_cast<WpGuiMaterialBase **>(node)[2];
			delete node;
			node = next;
		}
		m_count = 0;
		m_head = NULL;
	}
};

struct WpGuiNode;
extern void wpGuiNodeSetParent(WpGuiNode *child, WpGuiNode *parent);
extern void wpGuiPanelDetachParent(void *parent, void *panel);

struct BxVFontPanel : public WpGuiMaterialBase {
	uint8_t m_header[4];
	uint16_t m_capacity;
	uint16_t m_capacityAlign;
	BxVFontPanelBucketList *m_nodeBuckets[32]; /* 0x00C */
	BxVFontPanelBucketList *m_matBuckets[32];  /* 0x08C */
	const char *m_name;                        /* 0x10C */
	uint32_t m_nameAlign;                      /* 0x110 */
	uint8_t m_dirty;                           /* 0x114 */
	uint8_t m_visible;                         /* 0x115 */
	uint16_t m_panelFlags;                     /* 0x116 */
	float m_scale;                             /* 0x118 */
	uint32_t m_refCount;                       /* 0x11C */
	int16_t m_nodeCount;                       /* 0x120 */
	int16_t m_rootIndex;                       /* 0x122 */
	int16_t m_matCount;                        /* 0x124 */
	int16_t m_extraFlags;                      /* 0x126 */
	uint32_t m_userAlign;                      /* 0x128 */
	void *m_parent;                            /* 0x12C */
	WpGuiMat4x4 m_worldMatrix;                 /* 0x130 */
	void **m_nodes;                            /* 0x170 */
	WpGuiPanelNodeBind *m_nodeBinds;           /* 0x174 */
	void *m_nodeVisA;                          /* 0x178 */
	void *m_nodeVisB;                          /* 0x17C */
	WpGuiMaterial *m_materials;                /* 0x180 */
	BxVFontPanelLinkList m_listA;              /* 0x184 */
	uint32_t m_listAAlign;                     /* 0x194 */
	BxVFontPanelLinkList m_listB;              /* 0x198 */
	uint32_t m_listBAlign;                     /* 0x1A8 */
	int16_t m_type4Slots[4];                   /* 0x1AC */
	void *m_meshDataA;                         /* 0x1B4 */
	void *m_meshDataB;                         /* 0x1B8 */
	void *m_meshDataC;                         /* 0x1BC */
	void *m_extraMeshA;                        /* 0x1C0 */
	void *m_extraMeshB;                        /* 0x1C4 */
	void *m_extraMeshC;                        /* 0x1C8 */
	void *m_parentBind;                        /* 0x1CC */
	const int16_t *m_hierarchyTable;           /* 0x1D0 */
	void *m_skinTable;                         /* 0x1D4 */
	void *m_boneTable;                         /* 0x1D8 */
	void *m_jointTable;                        /* 0x1DC */
	void *m_texNameTable;                      /* 0x1E0 */
	void *m_morphTable;                        /* 0x1E4 */
	void *m_matNameTable;                      /* 0x1E8 */
	void *m_nodeNameTable;                     /* 0x1EC */
	void *m_lightTable;                        /* 0x1F0 */
	void *m_cameraTable;                       /* 0x1F4 */
	void *m_drawOrderTable;                    /* 0x1F8 */
	uint32_t m_panelState;                     /* 0x1FC */

	static inline void operator delete(void *ptr) { wpGuiMaterialFree(ptr); }

	BxVFontPanel(const char *name, int faceCount, void *mats,
		     int nodeCount, void **nodes)
	{
		m_panelState = 0;
		wpGuiPanelStateInit(this);
		m_name = name;
		m_matCount = static_cast<int16_t>(faceCount);
		m_materials = static_cast<WpGuiMaterial *>(mats);
		m_nodeCount = static_cast<int16_t>(nodeCount);
		m_nodes = nodes;
		wpGuiPanelInitBindings(reinterpret_cast<BxVFontPanelBucketState *>(this));

		const int16_t *cur = m_hierarchyTable;
		for (;;) {
			int16_t parentIdx = *cur++;
			if (parentIdx < 0)
				break;
			uint8_t *node = static_cast<uint8_t *>(m_nodes[parentIdx]);
			int16_t limit = static_cast<int16_t>(
				parentIdx + *reinterpret_cast<const int16_t *>(node + 0x2A2));
			int16_t count = 0;
			for (;;) {
				int16_t child = *cur;
				if (child < 0 || child > limit)
					break;
				++count;
				++cur;
			}
			*reinterpret_cast<int16_t *>(node + 0x40C) = count;
		}
	}

	virtual ~BxVFontPanel()
	{
		if (m_parent != NULL) {
			if (m_parentBind != NULL)
				wpGuiMaterialFree(m_parentBind);
			for (int i = 0; i < m_nodeCount; ++i)
				wpGuiNodeSetParent(reinterpret_cast<WpGuiNode *>(m_nodes[i]), NULL);
			wpGuiPanelDetachParent(m_parent, this);
		} else {
			if (m_extraMeshC != NULL) wpGuiMaterialFree(m_extraMeshC);
			if (m_extraMeshA != NULL) wpGuiMaterialFree(m_extraMeshA);
			if (m_drawOrderTable != NULL) wpGuiMaterialFree(m_drawOrderTable);
			if (m_morphTable != NULL) wpGuiMaterialFree(m_morphTable);
			if (m_boneTable != NULL) wpGuiMaterialFree(m_boneTable);
			if (m_skinTable != NULL) wpGuiMaterialFree(m_skinTable);
			if (m_jointTable != NULL) wpGuiMaterialFree(m_jointTable);
			if (m_meshDataA != NULL) wpGuiMaterialFree(m_meshDataA);
			if (m_meshDataB != NULL) wpGuiMaterialFree(m_meshDataB);
			if (m_meshDataC != NULL) wpGuiMaterialFree(m_meshDataC);
			if (m_cameraTable != NULL) wpGuiMaterialFree(m_cameraTable);
			if (m_lightTable != NULL) wpGuiMaterialFree(m_lightTable);
			if (m_materials != NULL) {
				uint32_t *hdr = reinterpret_cast<uint32_t *>(m_materials);
				int count = static_cast<int>(hdr[-1]);
				for (int i = count - 1; i >= 0; --i)
					m_materials[i].~WpGuiMaterial();
				bxVFontArrayFree(hdr - 2);
			}
			if (m_texNameTable != NULL) wpGuiMaterialFree(m_texNameTable);
			if (m_matNameTable != NULL) wpGuiMaterialFree(m_matNameTable);
			if (m_nodeNameTable != NULL) wpGuiMaterialFree(m_nodeNameTable);
			for (int i = 0; i < 32; ++i) {
				if (m_nodeBuckets[i] != NULL) {
					delete m_nodeBuckets[i];
					m_nodeBuckets[i] = NULL;
				}
			}
			for (int i = 0; i < 32; ++i) {
				if (m_matBuckets[i] != NULL) {
					delete m_matBuckets[i];
					m_matBuckets[i] = NULL;
				}
			}
			if (m_hierarchyTable != NULL)
				wpGuiMaterialFree(const_cast<int16_t *>(m_hierarchyTable));
		}

		if (m_nodes != NULL) {
			for (void **p = m_nodes; *p != NULL; ++p)
				delete static_cast<WpGuiMaterialBase *>(*p);
		}
		if (m_nodeVisB != NULL) wpGuiMaterialFree(m_nodeVisB);
		if (m_nodeVisA != NULL) wpGuiMaterialFree(m_nodeVisA);
		if (m_nodeBinds != NULL) wpGuiMaterialFree(m_nodeBinds);
		if (m_nodes != NULL) wpGuiMaterialFree(m_nodes);
	}
};

static const SceGxmPrimitiveType g_guiPrimitiveTypes[8] = {
	SCE_GXM_PRIMITIVE_POINTS,         /* 0x08000000 */
	SCE_GXM_PRIMITIVE_LINES,          /* 0x04000000 */
	SCE_GXM_PRIMITIVE_LINES,          /* 0x04000000 */
	SCE_GXM_PRIMITIVE_LINES,          /* 0x04000000 */
	SCE_GXM_PRIMITIVE_TRIANGLES,      /* 0x00000000 */
	SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, /* 0x0C000000 */
	SCE_GXM_PRIMITIVE_TRIANGLE_FAN,   /* 0x10000000 */
	SCE_GXM_PRIMITIVE_TRIANGLES,      /* 0x00000000 */
};

extern void wpGuiBindShaderState(void *ctx, int flags);
extern void *wpGuiBindShaderProgram(void *ctx, int flags);
extern void wpGuiBindFragmentTexture(void *ctx, unsigned int index, void *tex);
extern const void *wpGuiGetShaderParam(void *program, int index);
struct WpGuiStreamReader {
	uint8_t *m_base;
	uint8_t *m_cur;
};

struct WpGuiPosKey {
	int16_t m_pos[3];
	bool operator<(const WpGuiPosKey &o) const
	{
		if (m_pos[0] != o.m_pos[0]) return m_pos[0] < o.m_pos[0];
		if (m_pos[1] != o.m_pos[1]) return m_pos[1] < o.m_pos[1];
		return m_pos[2] < o.m_pos[2];
	}
};

struct WpGuiPosNormKey {
	int16_t m_pos[3];
	int8_t m_norm[3];
	__attribute__((noinline)) bool operator<(const WpGuiPosNormKey &o) const
	{
		for (int i = 0; i < 3; ++i) {
			if (m_pos[i] != o.m_pos[i]) return m_pos[i] < o.m_pos[i];
		}
		for (int i = 0; i < 3; ++i) {
			if (m_norm[i] != o.m_norm[i]) return m_norm[i] < o.m_norm[i];
		}
		return false;
	}
};

/* 0x81130314 */
__attribute__((noinline)) void wpGuiMeshDedupPos(WpGuiVtxBuildDesc *desc)
{
	uint32_t *raw = reinterpret_cast<uint32_t *>(desc);
	int count = static_cast<int>(raw[0]);
	int16_t *scratch = static_cast<int16_t *>(
		bxVFontPoolAlloc(static_cast<unsigned int>(count * 6), g_guiLibAllocator));
	uint16_t *remap = static_cast<uint16_t *>(
		bxVFontPoolAlloc(static_cast<unsigned int>(count * 2), g_guiLibAllocator));
	uint16_t *uniqueIdx = static_cast<uint16_t *>(
		bxVFontPoolAlloc(static_cast<unsigned int>(count * 2), g_guiLibAllocator));
	raw[18] = reinterpret_cast<uint32_t>(remap);
	raw[19] = reinterpret_cast<uint32_t>(uniqueIdx);

	std::map<WpGuiPosKey, uint16_t> seen;
	const int16_t *posArr = reinterpret_cast<const int16_t *>(raw[2]);
	int uniqueCount = 0;
	for (int i = 0; i < count; ++i) {
		WpGuiPosKey key;
		key.m_pos[0] = posArr[i * 3 + 0];
		key.m_pos[1] = posArr[i * 3 + 1];
		key.m_pos[2] = posArr[i * 3 + 2];
		std::map<WpGuiPosKey, uint16_t>::iterator it = seen.find(key);
		if (it != seen.end()) {
			remap[i] = it->second;
		} else {
			uint16_t idx = static_cast<uint16_t>(uniqueCount++);
			remap[i] = idx;
			uniqueIdx[idx] = static_cast<uint16_t>(i);
			scratch[idx * 3 + 0] = key.m_pos[0];
			scratch[idx * 3 + 1] = key.m_pos[1];
			scratch[idx * 3 + 2] = key.m_pos[2];
			seen.insert(std::make_pair(key, idx));
		}
	}

	raw[15] = static_cast<uint32_t>(uniqueCount);
	int16_t *packed = static_cast<int16_t *>(
		bxVFontPoolAlloc(static_cast<unsigned int>(uniqueCount * 6), g_guiLibAllocator));
	raw[16] = reinterpret_cast<uint32_t>(packed);
	for (int i = 0; i < uniqueCount; ++i) {
		packed[i * 3 + 0] = scratch[i * 3 + 0];
		packed[i * 3 + 1] = scratch[i * 3 + 1];
		packed[i * 3 + 2] = scratch[i * 3 + 2];
	}
	g_guiLibAllocator->deallocate(scratch);
}

/* 0x81130670 */
__attribute__((noinline)) void wpGuiMeshDedupPosNorm(WpGuiVtxBuildDesc *desc)
{
	uint32_t *raw = reinterpret_cast<uint32_t *>(desc);
	int count = static_cast<int>(raw[0]);
	uint16_t *remap = static_cast<uint16_t *>(
		bxVFontPoolAlloc(static_cast<unsigned int>(count * 2), g_guiLibAllocator));
	uint16_t *uniqueIdx = static_cast<uint16_t *>(
		bxVFontPoolAlloc(static_cast<unsigned int>(count * 2), g_guiLibAllocator));
	raw[18] = reinterpret_cast<uint32_t>(remap);
	raw[19] = reinterpret_cast<uint32_t>(uniqueIdx);

	std::map<WpGuiPosNormKey, uint16_t> seen;
	std::vector<int16_t> scratchPos;
	std::vector<int8_t> scratchNorm;
	const int16_t *posArr = reinterpret_cast<const int16_t *>(raw[2]);
	const int8_t *normArr = reinterpret_cast<const int8_t *>(raw[6]);
	int uniqueCount = 0;
	for (int i = 0; i < count; ++i) {
		WpGuiPosNormKey key;
		for (int c = 0; c < 3; ++c) {
			key.m_pos[c] = posArr[i * 3 + c];
			key.m_norm[c] = normArr[i * 3 + c];
		}
		std::pair<std::map<WpGuiPosNormKey, uint16_t>::iterator, bool> ins =
			seen.insert(std::make_pair(key, static_cast<uint16_t>(uniqueCount)));
		if (!ins.second) {
			remap[i] = ins.first->second;
		} else {
			uint16_t idx = static_cast<uint16_t>(uniqueCount++);
			remap[i] = idx;
			uniqueIdx[idx] = static_cast<uint16_t>(i);
			for (int c = 0; c < 3; ++c) {
				scratchPos.push_back(key.m_pos[c]);
				scratchNorm.push_back(key.m_norm[c]);
			}
		}
	}

	raw[15] = static_cast<uint32_t>(uniqueCount);
	int16_t *packedPos = static_cast<int16_t *>(
		bxVFontPoolAlloc(static_cast<unsigned int>(uniqueCount * 6), g_guiLibAllocator));
	int8_t *packedNorm = static_cast<int8_t *>(
		bxVFontPoolAlloc(static_cast<unsigned int>(uniqueCount * 3), g_guiLibAllocator));
	raw[16] = reinterpret_cast<uint32_t>(packedPos);
	raw[17] = reinterpret_cast<uint32_t>(packedNorm);
	for (int i = 0; i < uniqueCount * 3; ++i) {
		packedPos[i] = scratchPos[i];
		packedNorm[i] = scratchNorm[i];
	}
}

extern float32x4_t wpGuiUnpackRgbU8(const uint8_t *rgb);

/* 0x8112b7a4 */
__attribute__((noinline)) void wpGuiDrawableReadAttrs(WpGuiVtxBuildDesc *desc, void *streamPtr,
						      void *nodePtr, float32x4_t *outColor)
{
	uint32_t *raw = reinterpret_cast<uint32_t *>(desc);
	WpGuiStreamReader *stream = static_cast<WpGuiStreamReader *>(streamPtr);
	const uint8_t *node = static_cast<const uint8_t *>(nodePtr);
	int count = static_cast<int>(raw[0]);
	int vec3Bytes = count * 3;

	float *cur = reinterpret_cast<float *>(stream->m_cur);
	raw[3] = reinterpret_cast<uint32_t>(cur);
	float posScale = *cur * (1.0f / 32767.0f);
	memcpy(&raw[3], &posScale, sizeof(float));
	uint8_t *posStart = reinterpret_cast<uint8_t *>(cur + 4);
	raw[2] = reinterpret_cast<uint32_t>(posStart);

	uintptr_t normAddr = ((reinterpret_cast<uintptr_t>(posStart) + static_cast<uintptr_t>(vec3Bytes * 2) + 3u) & ~3u);
	normAddr = (normAddr + 15u) & ~15u;
	raw[6] = static_cast<uint32_t>(normAddr);
	uintptr_t nextAddr = (normAddr + static_cast<uintptr_t>(vec3Bytes) + 3u) & ~3u;
	stream->m_cur = reinterpret_cast<uint8_t *>(nextAddr);

	const uint8_t *mat = *reinterpret_cast<const uint8_t *const *>(node + 0x354);
	float matAlpha = *reinterpret_cast<const float *>(mat + 0x74);
	uint32_t matFlags = *reinterpret_cast<const uint32_t *>(mat + 0x0C);
	uint16_t meshFlags = *reinterpret_cast<const uint16_t *>(node + 0x348);
	uint16_t descFlags = *reinterpret_cast<const uint16_t *>(raw + 1);
	uint8_t *normPtr = reinterpret_cast<uint8_t *>(normAddr);
	if (matAlpha >= 1.0f) {
		normPtr = NULL;
		raw[6] = 0u;
	}

	if ((matFlags & 4u) != 0u) {
		nextAddr = (nextAddr + 15u) & ~15u;
		raw[8] = static_cast<uint32_t>(nextAddr);
		nextAddr = ((nextAddr + static_cast<uintptr_t>(vec3Bytes) + 15u) & ~15u);
		raw[9] = static_cast<uint32_t>(nextAddr);
		nextAddr = (nextAddr + static_cast<uintptr_t>(vec3Bytes) + 3u) & ~3u;
		stream->m_cur = reinterpret_cast<uint8_t *>(nextAddr);
	}

	if ((meshFlags & 8u) != 0u) {
		if ((descFlags & 2u) != 0u) {
			raw[14] = static_cast<uint32_t>(nextAddr);
			nextAddr += static_cast<uintptr_t>(count * 4);
			stream->m_cur = reinterpret_cast<uint8_t *>(nextAddr);
			if (outColor != NULL)
				*outColor = vdupq_n_f32(1.0f);
		} else {
			raw[14] = static_cast<uint32_t>(nextAddr);
			const uint8_t *colorPtr = reinterpret_cast<const uint8_t *>(nextAddr);
			nextAddr += 4u;
			stream->m_cur = reinterpret_cast<uint8_t *>(nextAddr);
			if (outColor != NULL) {
				float32x4_t rgb = wpGuiUnpackRgbU8(colorPtr);
				*outColor = vsetq_lane_f32(matAlpha, rgb, 3);
			}
		}
	}

	if (*reinterpret_cast<const uint16_t *>(node + 0x346) == 0u) {
		uint32_t stride = static_cast<uint32_t>(count * 4);
		uint8_t ch0 = 0xFF, ch1 = 0xFF, ch2 = 0xFF, ch3 = 0xFF;
		if ((matFlags & 1u) != 0u) {
			ch0 = *reinterpret_cast<const uint8_t *>(*reinterpret_cast<const uint8_t *const *>(mat + 0x50) + 0x20);
			raw[10] = static_cast<uint32_t>(nextAddr);
			nextAddr += stride;
		}
		if ((matFlags & 0x1000u) != 0u) {
			ch1 = *reinterpret_cast<const uint8_t *>(*reinterpret_cast<const uint8_t *const *>(mat + 0x54) + 0x20);
			if (ch1 != ch0) {
				raw[11] = static_cast<uint32_t>(nextAddr);
				nextAddr += stride;
			}
		}
		if ((matFlags & 8u) != 0u) {
			ch2 = *reinterpret_cast<const uint8_t *>(*reinterpret_cast<const uint8_t *const *>(mat + 0x58) + 0x20);
			if (ch2 != ch0 && ch2 != ch1) {
				raw[12] = static_cast<uint32_t>(nextAddr);
				nextAddr += stride;
			}
		}
		if ((matFlags & 4u) != 0u) {
			ch3 = *reinterpret_cast<const uint8_t *>(*reinterpret_cast<const uint8_t *const *>(mat + 0x60) + 0x20);
			if (ch3 != ch0 && ch3 != ch1 && ch3 != ch2) {
				raw[13] = static_cast<uint32_t>(nextAddr);
				nextAddr += stride;
			}
		}
		if ((matFlags & 0x400u) != 0u) {
			uint8_t ch4 = *reinterpret_cast<const uint8_t *>(*reinterpret_cast<const uint8_t *const *>(mat + 0x58) + 0x20);
			if (ch4 != ch0 && ch4 != ch1 && ch4 != ch2 && ch4 != ch3) {
				raw[12] = static_cast<uint32_t>(nextAddr);
				nextAddr += stride;
			}
			uint8_t ch5 = *reinterpret_cast<const uint8_t *>(*reinterpret_cast<const uint8_t *const *>(mat + 0x54) + 0x20);
			if (ch5 != ch0 && ch5 != ch1 && ch5 != ch2 && ch5 != ch3 && ch5 != ch4) {
				raw[11] = static_cast<uint32_t>(nextAddr);
				nextAddr += stride;
			}
		}
		stream->m_cur = reinterpret_cast<uint8_t *>(nextAddr);
	}

	if ((meshFlags & 0x90u) != 0u) {
		if (normPtr != NULL)
			wpGuiMeshDedupPosNorm(desc);
		else
			wpGuiMeshDedupPos(desc);
	}
}

extern const uint8_t *wpGuiAnimDescFindType(const uint8_t *desc, uint8_t targetType);

struct WpGuiDakChannelDesc {
	uint8_t *m_data;
	int16_t m_stride;
	int16_t m_param;
	int16_t m_count;
	uint8_t m_type;
	uint8_t m_interp;
};

/* 0x812293f0 */
struct WpGuiDakTrackHeader : public WpGuiMaterialBase {
	WpGuiDakChannelDesc *m_channels;
	WpGuiMaterialBase m_linkBase;
	uint32_t m_linkNext;
	float32x4_t m_pos;
	float32x4_t m_rot;
	uint8_t m_localState[0x40 - 0x30];
	WpGuiMaterialBase m_subBase;
	uint8_t m_subState[0x68 - 0x44];
	uint8_t m_hasBind;
	uint8_t m_bindTail[0x70 - 0x69];
	float32x4_t m_invRow0;
	float32x4_t m_invRow1;
	float32x4_t m_invRow2;
	float32x4_t m_invRow3;
	float32x4_t m_baseScale;
	uint32_t m_hasTransform;
	int16_t m_channelCount;
	uint16_t m_flags;
	uint32_t m_reservedTail;
};

/* 0x8112cb18 */
__attribute__((noinline))
int wpGuiDakReadChannel(WpGuiDakChannelDesc *ch, WpGuiDakTrackHeader *track, WpGuiStreamReader *stream)
{
	uint8_t *p = stream->m_cur;
	uint8_t chType = p[0];
	uint8_t interp = p[1];
	ch->m_type = chType;
	ch->m_interp = interp;
	int16_t count = *reinterpret_cast<const int16_t *>(p + 2);
	uint8_t *data = p + 4;
	if (chType == 16) {
		ch->m_param = count;
		count = *reinterpret_cast<const int16_t *>(p + 6);
		data = p + 8;
	}
	ch->m_count = count;

	int16_t stride = ch->m_stride;
	int flags = 0;

	if (chType > 96) {
		if (chType > 129) {
			if (chType == 241) {
				stride = 10;
				flags = 2048;
			} else if (chType == 242) {
				stride = 1;
				flags = 2048;
			} else if (chType == 144) {
				stride = 4;
			}
		} else if (chType <= 98) {
			stride = 10;
			flags = 64;
		} else if (chType > 111) {
			switch (chType) {
			case 112: case 113: case 114: case 115: case 117: case 118:
				stride = 4;
				flags = 128;
				break;
			case 128:
				stride = 4;
				flags = 256;
				break;
			case 129:
				stride = 4;
				flags = 512;
				break;
			default:
				break;
			}
		}
	} else if (chType > 33) {
		if (chType > 80) {
			if (chType > 95) {
				stride = 4;
				flags = 64;
			}
		} else if (chType > 47) {
			switch (chType) {
			case '0': case '9':
				stride = 2;
				flags = 4;
				break;
			case '1':
				stride = 4;
				break;
			case '8':
				stride = 10;
				break;
			case '@': case 'B': case 'D':
				stride = 2;
				flags = 8;
				break;
			case 'A':
				stride = 4;
				flags = 8;
				break;
			case 'C':
				stride = 3;
				flags = 1024;
				break;
			case 'P':
				stride = 4;
				flags = 32;
				break;
			default:
				break;
			}
		}
	} else if (chType > 16) {
		if (chType > 31) {
			stride = 4;
			flags = 2;
		}
	} else if (chType > 0) {
		switch (chType) {
		case 1: {
			const float *vals = reinterpret_cast<const float *>(data);
			track->m_baseScale = vsetq_lane_f32(vals[3],
					     vsetq_lane_f32(vals[2],
					     vsetq_lane_f32(vals[1],
					     vsetq_lane_f32(vals[0], vdupq_n_f32(0.0f), 0), 1), 2), 3);
			data += 16;
			flags = 1;
			if (interp == 1) stride = 3;
			else if (interp == 2) stride = 4;
			else if (interp == 15) stride = 10;
			else if (interp == 18) stride = 6;
			break;
		}
		case 2:
			flags = 1;
			if (interp == 15) stride = 7;
			else if (interp == 1) stride = 3;
			else if (interp == 2) stride = 4;
			break;
		case 3:
			flags = 1;
			if (interp == 15) stride = 6;
			break;
		case 8: case 9: case 10:
			stride = 4;
			flags = 16385;
			break;
		case 16:
			stride = 4;
			flags = 16;
			break;
		default:
			break;
		}
	}

	ch->m_stride = stride;
	uint32_t byteSize;
	if (interp == 11) {
		if (ch->m_count <= 0)
			ch->m_count = 0x7FFF;
		byteSize = (stride == 4) ? 12u : 20u;
	} else {
		byteSize = static_cast<uint32_t>(4 * stride * ch->m_count);
	}
	ch->m_data = data;
	stream->m_cur = data + byteSize;
	return flags;
}

/* 0x8112cf54 */
__attribute__((noinline))
void wpGuiDakReadTrack(WpGuiDakTrackHeader *track, WpGuiDakChannelDesc *chPool, WpGuiStreamReader *stream)
{
	using namespace sce::Vectormath::Simd::Aos;
	const uint8_t *p = stream->m_cur;
	uint32_t hasXform = *reinterpret_cast<const uint32_t *>(p);
	int16_t chCount = *reinterpret_cast<const int16_t *>(p + 4);
	track->m_hasTransform = hasXform;
	track->m_channelCount = chCount;
	track->m_channels = NULL;
	track->m_flags = 0;
	stream->m_cur = const_cast<uint8_t *>(p + 8);

	if (hasXform != 0) {
		const float *vals = reinterpret_cast<const float *>(p + 8);
		Vector3 pos(vals[0], vals[1], vals[2]);
		Quat rot(vals[3], vals[4], vals[5], vals[6]);
		Vector3 scl(vals[7], vals[8], vals[9]);
		stream->m_cur = const_cast<uint8_t *>(p + 48);

		memcpy(&track->m_pos, &pos, sizeof(float32x4_t));
		memcpy(&track->m_rot, &rot, sizeof(float32x4_t));

		Matrix3 basis(rot);
		Matrix4 world(Transform3(basis, pos));
		Matrix4 inv = inverse(world);
		float32x4_t sclVec = vdupq_n_f32(1.0f);
		sclVec = vsetq_lane_f32(scl.getX(), sclVec, 0);
		sclVec = vsetq_lane_f32(scl.getY(), sclVec, 1);
		sclVec = vsetq_lane_f32(scl.getZ(), sclVec, 2);
		memcpy(&track->m_invRow0, &inv, 64u);
		track->m_baseScale = sclVec;
	}

	if (chCount > 0) {
		track->m_channels = chPool;
		uint16_t flags = 0;
		for (int i = 0; i < chCount; ++i) {
			flags |= static_cast<uint16_t>(wpGuiDakReadChannel(&chPool[i], track, stream));
			track->m_flags = flags;
		}
	}
}

/* 0x8112ce7e */
__attribute__((noinline))
/* 0x81229410 */
struct WpGuiPropEntry : public WpGuiMaterialBase {
	WpGuiPropEntry *m_prev;
	WpGuiPropEntry *m_next;
	int m_index;
	WpGuiPropEntry() : m_prev(NULL), m_next(NULL), m_index(0) {}
	virtual ~WpGuiPropEntry() {}
};

/* 0x81229400 */
struct WpGuiPropList : public WpGuiMaterialBase {
	WpGuiMaterialBase m_headBase;
	WpGuiPropEntry *m_prev;
	WpGuiPropEntry *m_head;
	WpGuiPropList() : m_prev(NULL), m_head(NULL) {}
	virtual ~WpGuiPropList()
	{
		WpGuiPropEntry *cur = m_head;
		while (cur != NULL) {
			WpGuiPropEntry *next = cur->m_next;
			delete cur;
			cur = next;
		}
		m_prev = NULL;
		m_head = NULL;
	}
};

/* 0x812293e0 */
struct WpGuiDakAnim : public WpGuiMaterialBase {
	void *m_channels;          /* 0x04 */
	uint8_t *m_endPtr;         /* 0x08 */
	const uint8_t *m_hashDesc; /* 0x0C */
	WpGuiPropList **m_buckets; /* 0x10 */
	uint32_t m_bucketPad;      /* 0x14 */
	const char *m_name;        /* 0x18 */
	WpGuiDakTrackHeader *m_tracks; /* 0x1C */
	uint32_t m_duration;       /* 0x20 */
	uint16_t m_flags;          /* 0x24 */
	int16_t m_trackCount;      /* 0x26 */
	int16_t m_eventCount;      /* 0x28 */
	uint16_t m_eventPad;       /* 0x2A */
	uint8_t *m_eventData;      /* 0x2C */

	WpGuiDakAnim() : m_hashDesc(NULL), m_buckets(NULL) {}
	__attribute__((noinline)) virtual ~WpGuiDakAnim()
	{
		if (m_buckets != NULL) {
			for (int i = 0; i < 32; ++i) {
				if (m_buckets[i] != NULL)
					delete m_buckets[i];
			}
			if (m_buckets != NULL)
				g_guiLibAllocator->deallocate(m_buckets);
		}
		g_guiLibAllocator->deallocate(m_channels);
		if (m_tracks != NULL) {
			uint8_t *raw = reinterpret_cast<uint8_t *>(m_tracks);
			int count = *reinterpret_cast<int *>(raw - 4);
			for (int i = count - 1; i >= 0; --i)
				m_tracks[i].~WpGuiDakTrackHeader();
			bxVFontArrayFree(raw - 8);
		}
	}
};

void wpGuiDakInitHash(uint8_t *dak, const uint8_t *desc)
{
	if (*reinterpret_cast<uint32_t *>(dak + 0x10) != 0u)
		return;
	*reinterpret_cast<const uint8_t **>(dak + 0x0C) = desc;
	WpGuiPropList **buckets = static_cast<WpGuiPropList **>(
		bxVFontPoolAlloc(0x80u, g_guiLibAllocator));
	*reinterpret_cast<WpGuiPropList ***>(dak + 0x10) = buckets;
	memset(buckets, 0, 0x80u);

	int16_t count = *reinterpret_cast<const int16_t *>(desc + 8);
	int16_t stride = *reinterpret_cast<const int16_t *>(desc + 4);
	const uint8_t *entries = *reinterpret_cast<const uint8_t *const *>(desc);
	for (int i = 0; i < count; ++i) {
		uint32_t hash = *reinterpret_cast<const uint32_t *>(entries + i * stride * 4 + 4);
		uint32_t slot = hash & 0x1Fu;
		WpGuiPropList *list = buckets[slot];
		if (list == NULL) {
			void *lmem = wpGuiAllocGfxObj(0x14u);
			list = (lmem != NULL) ? new (lmem) WpGuiPropList() : NULL;
			buckets[slot] = list;
		}
		void *nmem = wpGuiAllocGfxObj(0x10u);
		WpGuiPropEntry *node = (nmem != NULL) ? new (nmem) WpGuiPropEntry() : NULL;
		if (node != NULL) {
			node->m_index = i;
			node->m_prev = reinterpret_cast<WpGuiPropEntry *>(&list->m_headBase);
			node->m_next = list->m_head;
			if (list->m_head != NULL)
				list->m_head->m_prev = node;
			list->m_head = node;
		}
	}
}

/* 0x8112d77c */
__attribute__((noinline))
void wpGuiDakParse(uint8_t *dak, WpGuiStreamReader *stream)
{
	uint8_t *p = stream->m_cur;
	int16_t trackCount = static_cast<int16_t>(*reinterpret_cast<const uint32_t *>(p));
	uint32_t rawFlags = *reinterpret_cast<const uint32_t *>(p + 4);
	uint32_t duration = *reinterpret_cast<const uint32_t *>(p + 8);
	stream->m_cur = p + 12;

	*reinterpret_cast<int16_t *>(dak + 0x26) = trackCount;
	uint16_t flags = 0;
	if ((rawFlags & 1u) != 0u) flags |= 0x1000u;
	if ((rawFlags & 0x10u) != 0u) flags |= 0x2000u;
	*reinterpret_cast<uint16_t *>(dak + 0x24) = flags;
	*reinterpret_cast<uint32_t *>(dak + 0x20) = duration;

	uint8_t *trackArr = static_cast<uint8_t *>(
		bxVFontMaterialArrayNew(static_cast<size_t>(trackCount) * sizeof(WpGuiDakTrackHeader) + 8u));
	WpGuiDakTrackHeader *tracks = NULL;
	if (trackArr != NULL) {
		*reinterpret_cast<int *>(trackArr + 4) = trackCount;
		tracks = reinterpret_cast<WpGuiDakTrackHeader *>(trackArr + 8);
		for (int i = 0; i < trackCount; ++i) {
			new (&tracks[i]) WpGuiDakTrackHeader();
			tracks[i].m_hasBind = 0;
		}
	}
	*reinterpret_cast<WpGuiDakTrackHeader **>(dak + 0x1C) = tracks;

	WpGuiDakChannelDesc *chBase = static_cast<WpGuiDakChannelDesc *>(
		g_guiLibAllocator->allocate(static_cast<size_t>(trackCount) * 3072u));
	*reinterpret_cast<WpGuiDakChannelDesc **>(dak + 0x04) = chBase;

	WpGuiDakChannelDesc *chCur = chBase;
	for (int i = 0; i < trackCount; ++i) {
		uint32_t wordSpan = *reinterpret_cast<const uint32_t *>(stream->m_cur);
		stream->m_cur += 4;
		wpGuiDakReadTrack(&tracks[i], chCur, stream);
		chCur += tracks[i].m_channelCount;
		*reinterpret_cast<uint16_t *>(dak + 0x24) |= tracks[i].m_flags;
		if ((tracks[i].m_flags & 0x400u) != 0u) {
			const uint8_t *desc = wpGuiAnimDescFindType(
				reinterpret_cast<const uint8_t *>(&tracks[i]), 67);
			wpGuiDakInitHash(dak, desc);
		}
		stream->m_cur = stream->m_base + wordSpan * 4u;
	}

	uint32_t usedBytes = static_cast<uint32_t>(
		reinterpret_cast<uintptr_t>(chCur) - reinterpret_cast<uintptr_t>(chBase));
	*reinterpret_cast<void **>(dak + 0x04) = g_guiLibAllocator->reallocate(chBase, usedBytes);

	if ((*reinterpret_cast<const uint16_t *>(dak + 0x24) & 4u) != 0u) {
		uint8_t *ep = stream->m_cur;
		uint32_t wordSpan = *reinterpret_cast<const uint32_t *>(ep);
		int16_t eventCount = static_cast<int16_t>(*reinterpret_cast<const uint32_t *>(ep + 4));
		*reinterpret_cast<int16_t *>(dak + 0x28) = eventCount;
		*reinterpret_cast<uint8_t **>(dak + 0x2C) = ep + 8;
		stream->m_cur = stream->m_base + wordSpan * 4u;
	} else {
		*reinterpret_cast<int16_t *>(dak + 0x28) = 0;
	}
	*reinterpret_cast<uint8_t **>(dak + 0x08) = stream->m_cur;
	*reinterpret_cast<const char **>(dak + 0x18) = "dummy";
}

/* 0x8112d924 */
__attribute__((noinline))
void *wpGuiDakCreate(void *mem, void *data)
{
	WpGuiDakAnim *dak = new (mem) WpGuiDakAnim();
	uint32_t *src = static_cast<uint32_t *>(data);
	if (src[0] == 0x004B4144u) {
		WpGuiStreamReader stream;
		stream.m_base = reinterpret_cast<uint8_t *>(src);
		stream.m_cur = reinterpret_cast<uint8_t *>(src + 2);
		wpGuiDakParse(reinterpret_cast<uint8_t *>(dak), &stream);
	}
	return dak;
}

/* 0x8112b9da */
__attribute__((noinline)) void wpGuiDrawableReadMesh(WpGuiVtxBuildDesc *desc, void *streamPtr,
						     void *nodePtr, float32x4_t *outColor)
{
	uint32_t *raw = reinterpret_cast<uint32_t *>(desc);
	WpGuiStreamReader *stream = static_cast<WpGuiStreamReader *>(streamPtr);
	const uint8_t *node = static_cast<const uint8_t *>(nodePtr);

	const uint8_t *cur = stream->m_cur;
	uint32_t wordCount = *reinterpret_cast<const uint32_t *>(cur);
	int16_t vertCount = *reinterpret_cast<const int16_t *>(cur + 4);
	uint16_t descFlags = *reinterpret_cast<const uint16_t *>(cur + 6);
	raw[0] = static_cast<uint32_t>(vertCount);
	*reinterpret_cast<uint16_t *>(raw + 1) = descFlags;
	float16x4_t halfA = vreinterpret_f16_u16(vdup_n_u16(*reinterpret_cast<const uint16_t *>(cur + 8)));
	float fHalfA = vgetq_lane_f32(vcvt_f32_f16(halfA), 0);
	memcpy(&raw[23], &fHalfA, sizeof(float));

	if (vertCount > 0) {
		float16x4_t halfB = vreinterpret_f16_u16(vdup_n_u16(*reinterpret_cast<const uint16_t *>(cur + 10)));
		float fHalfB = vgetq_lane_f32(vcvt_f32_f16(halfB), 0);
		memcpy(&raw[24], &fHalfB, sizeof(float));
		stream->m_cur = const_cast<uint8_t *>(cur + 16);
		wpGuiDrawableReadAttrs(desc, stream, nodePtr, outColor);

		uintptr_t aligned = (reinterpret_cast<uintptr_t>(stream->m_cur) + 3u) & ~3u;
		if (*reinterpret_cast<const uint16_t *>(node + 0x346) != 5u) {
			if ((*reinterpret_cast<const uint16_t *>(node + 0x348) & 4u) != 0u) {
				int boneCount = *reinterpret_cast<const int *>(aligned);
				aligned += 4u;
				raw[20] = static_cast<uint32_t>(boneCount);
				uint8_t *boneBuf = static_cast<uint8_t *>(
					bxVFontPoolAlloc(static_cast<unsigned int>(boneCount * 72), g_guiLibAllocator));
				raw[21] = reinterpret_cast<uint32_t>(boneBuf);
				const float *src = reinterpret_cast<const float *>(aligned);
				for (int i = 0; i < boneCount; ++i) {
					*reinterpret_cast<uint16_t *>(boneBuf + i * 72) =
						static_cast<uint16_t>(*reinterpret_cast<const uint32_t *>(src));
					memcpy(boneBuf + i * 72 + 8, src + 1, 64u);
					src += 17;
				}
				uintptr_t skinAddr = (reinterpret_cast<uintptr_t>(src) + 15u) & ~15u;
				raw[22] = static_cast<uint32_t>(skinAddr);
				aligned = skinAddr + static_cast<uintptr_t>(raw[0] * 8u) + 4u;
			}
			raw[25] = static_cast<uint32_t>((aligned + 15u) & ~15u);
		}
	}
	stream->m_cur = stream->m_base + wordCount * 4u;
}

static inline float32x4_t wpGuiVec3Cross(float32x4_t a, float32x4_t b)
{
	float ax = vgetq_lane_f32(a, 0), ay = vgetq_lane_f32(a, 1), az = vgetq_lane_f32(a, 2);
	float bx = vgetq_lane_f32(b, 0), by = vgetq_lane_f32(b, 1), bz = vgetq_lane_f32(b, 2);
	float32x4_t r = vdupq_n_f32(0.0f);
	r = vsetq_lane_f32(ay * bz - az * by, r, 0);
	r = vsetq_lane_f32(az * bx - ax * bz, r, 1);
	r = vsetq_lane_f32(ax * by - ay * bx, r, 2);
	return r;
}

static inline float wpGuiVec3Dot(float32x4_t a, float32x4_t b)
{
	return vgetq_lane_f32(a, 0) * vgetq_lane_f32(b, 0) +
	       vgetq_lane_f32(a, 1) * vgetq_lane_f32(b, 1) +
	       vgetq_lane_f32(a, 2) * vgetq_lane_f32(b, 2);
}

static inline float32x4_t wpGuiVec3Normalize(float32x4_t v)
{
	float lenSq = wpGuiVec3Dot(v, v);
	float32x4_t invLen = vdupq_n_f32(1.0f / sqrtf(lenSq));
	return vmulq_f32(v, invLen);
}

/* 0x8112852a */
__attribute__((noinline))
sce::Vectormath::Simd::Aos::Matrix3 wpGuiBillboardCalc(void *node, const void *camPos, int mode)
{
	using namespace sce::Vectormath::Simd::Aos;
	const uint8_t *nb = static_cast<const uint8_t *>(node);
	const uint8_t *cb = static_cast<const uint8_t *>(camPos);
	const uint8_t *matDesc = *reinterpret_cast<const uint8_t *const *>(nb + 0x414);
	uint16_t matFlags = *reinterpret_cast<const uint16_t *>(matDesc + 4);
	float32x4_t nodeCol0 = *reinterpret_cast<const float32x4_t *>(nb + 0x08);
	float32x4_t nodeCol1 = *reinterpret_cast<const float32x4_t *>(nb + 0x18);
	float32x4_t nodeCol2 = *reinterpret_cast<const float32x4_t *>(nb + 0x28);

	if ((matFlags & 0x200u) == 0u) {
		float32x4_t camZ = *reinterpret_cast<const float32x4_t *>(cb + 0x20);
		float32x4_t right = wpGuiVec3Normalize(wpGuiVec3Cross(nodeCol1, camZ));
		float32x4_t fwd = wpGuiVec3Cross(right, nodeCol1);
		return Matrix3(Vector3(right), Vector3(nodeCol1), Vector3(fwd));
	}

	if (mode != 0) {
		const uint8_t *owner = *reinterpret_cast<const uint8_t *const *>(nb + 0x27C);
		uint16_t boneIdx = *reinterpret_cast<const uint16_t *>(nb + 0x268);
		const uint8_t *boneTbl = *reinterpret_cast<const uint8_t *const *>(owner + 0x174);
		uint16_t boneFlags = *reinterpret_cast<const uint16_t *>(boneTbl + boneIdx * 6u + 4u);
		if ((boneFlags & 1u) != 0u) {
			float32x4_t camZ = wpGuiVec3Normalize(*reinterpret_cast<const float32x4_t *>(cb + 0x20));
			float32x4_t nodeZ = wpGuiVec3Normalize(nodeCol2);
			Quat rot = Quat::rotation(Vector3(nodeZ), Vector3(camZ));
			Matrix3 rotMat(rot);
			Matrix3 basis = Matrix3(Vector3(nodeCol0), Vector3(nodeCol1), Vector3(nodeCol2));
			return rotMat * basis;
		}
	}

	float lenSq = wpGuiVec3Dot(nodeCol0, nodeCol0);
	float scale = (lenSq > 0.0f) ? sqrtf(lenSq) : 0.0f;
	float32x4_t scaledX = vmulq_n_f32(*reinterpret_cast<const float32x4_t *>(cb + 0x00), scale);
	float32x4_t scaledY = vmulq_n_f32(*reinterpret_cast<const float32x4_t *>(cb + 0x10), scale);
	float32x4_t scaledZ = vmulq_n_f32(*reinterpret_cast<const float32x4_t *>(cb + 0x20), scale);
	return Matrix3(Vector3(scaledX), Vector3(scaledY), Vector3(scaledZ));
}

/* 0x811387d8 */
__attribute__((noinline)) void wpGuiVertexDescFreeBufs(WpGuiVtxBuildDesc *desc)
{
	if (desc->m_shadowBuf != NULL) {
		WpGuiPackedVtxBuf *buf = desc->m_shadowBuf;
		g_guiLibVramAllocator->deallocate(reinterpret_cast<void *>(buf->m_handle));
		g_guiLibVramAllocator->deallocate(buf->m_data);
		g_guiLibAllocator->deallocate(buf);
	}
	if (desc->m_primaryBuf != NULL) {
		WpGuiPackedVtxBuf *buf = desc->m_primaryBuf;
		g_guiLibVramAllocator->deallocate(reinterpret_cast<void *>(buf->m_handle));
		g_guiLibVramAllocator->deallocate(buf->m_data);
		g_guiLibAllocator->deallocate(buf);
	}
}

/* 0x8113010e */
__attribute__((noinline)) void wpGuiVertexDescRelease(WpGuiVtxBuildDesc *desc)
{
	wpGuiVertexDescFreeBufs(desc);
	if (desc->m_mid[6] != 0u)
		g_guiLibAllocator->deallocate(reinterpret_cast<void *>(desc->m_mid[6]));
	if (desc->m_mid[1] != 0u)
		g_guiLibAllocator->deallocate(reinterpret_cast<void *>(desc->m_mid[1]));
	if (desc->m_mid[2] != 0u)
		g_guiLibAllocator->deallocate(reinterpret_cast<void *>(desc->m_mid[2]));
	if (desc->m_mid[3] != 0u)
		g_guiLibAllocator->deallocate(reinterpret_cast<void *>(desc->m_mid[3]));
	if (desc->m_mid[4] != 0u)
		g_guiLibAllocator->deallocate(reinterpret_cast<void *>(desc->m_mid[4]));
	if (desc->m_posMeta[1] != 0u) {
		if (desc->m_normals != NULL)
			g_guiLibAllocator->deallocate(const_cast<uint8_t *>(desc->m_normals));
		if (desc->m_positions != NULL)
			g_guiLibAllocator->deallocate(const_cast<uint16_t *>(desc->m_positions));
	}
}

/* 0x81133e90 */
__attribute__((noinline)) void *wpGuiAllocTempUniform(void *ctx, unsigned int words)
{
	struct WpGuiRenderScratch {
		uint32_t m_header[6];
		uint32_t *m_cursor;
	};
	WpGuiRenderScratch *scratch = static_cast<WpGuiRenderScratch *>(ctx);
	uint32_t *ptr = scratch->m_cursor;
	scratch->m_cursor = ptr + words;
	return ptr;
}

/* 0x811366b2 */
__attribute__((noinline)) const void *wpGuiGetShaderArrayParam(
	const void *program, int paramGroup, int index)
{
	struct WpGuiShaderParamArrays {
		uint32_t m_header[0x90 / 4];
		const void *const *m_groups[8];
	};
	struct WpGuiShaderHandle {
		uint32_t m_tag;
		const WpGuiShaderParamArrays *m_params;
	};
	const WpGuiShaderHandle *handle = static_cast<const WpGuiShaderHandle *>(program);
	return handle->m_params->m_groups[paramGroup][index];
}

/* 0x811382cc */
__attribute__((noinline)) void wpGuiDrawIndexedMesh(void *meshPtr, SceGxmContext *ctx)
{
	WpGuiVtxBuildDesc *desc = static_cast<WpGuiVtxBuildDesc *>(meshPtr);
	const int16_t *cursor = reinterpret_cast<const int16_t *>(desc->m_indexData);
	int batchCount = cursor[0];
	cursor += 2;
	for (int i = 0; i < batchCount; ++i) {
		uint16_t header = static_cast<uint16_t>(*cursor++);
		SceGxmPrimitiveType primType = g_guiPrimitiveTypes[(header >> 8) & 0xFFu];
		unsigned int indexCount = header & 0xFFu;
		if (primType == SCE_GXM_PRIMITIVE_LINES) {
			sceGxmSetFrontPolygonMode(ctx, SCE_GXM_POLYGON_MODE_LINE);
			for (unsigned int j = 1u; j < indexCount; ++j) {
				sceGxmDraw(ctx, SCE_GXM_PRIMITIVE_LINES, SCE_GXM_INDEX_FORMAT_U16,
					   cursor, 2u);
				++cursor;
			}
			++cursor;
		} else {
			sceGxmSetFrontPolygonMode(ctx, SCE_GXM_POLYGON_MODE_TRIANGLE_FILL);
			sceGxmDraw(ctx, primType, SCE_GXM_INDEX_FORMAT_U16, cursor, indexCount);
			cursor += indexCount;
		}
	}
}

/* 0x81138864 */
__attribute__((noinline)) void wpGuiDrawIndexedStream(void *vtxDesc, SceGxmContext *ctx)
{
	WpGuiVtxBuildDesc *desc = static_cast<WpGuiVtxBuildDesc *>(vtxDesc);
	sceGxmSetVertexStream(ctx, 0u, desc->m_primaryBuf->m_data);
	wpGuiDrawIndexedMesh(desc, ctx);
}

/* 0x81128354 */
__attribute__((noinline)) void wpGuiApplyLightUniforms(
	void *nodePtr, void *program, void *uniformBuf)
{
	struct WpGuiLightNode {
		uint32_t m_header[0x38 / 4];
		float m_pos[4];              /* 0x38 */
		uint32_t m_mid[0x2E8 / 4];
		float32x4_t m_colorA;        /* 0x330 */
		float32x4_t m_colorB;        /* 0x340 */
		float m_intensity;           /* 0x350 */
		float m_atten[3];            /* 0x354 */
		float m_attenW;              /* 0x360 */
		uint32_t m_attenTail[2];
		float m_innerCos;            /* 0x36C */
		float m_outerCos;            /* 0x370 */
		uint32_t m_coneTail[3];
		float m_dir[4];              /* 0x380 */
	};
	const uint8_t *nodeBytes = static_cast<const uint8_t *>(nodePtr);
	const WpGuiLightNode *mainLight =
		*reinterpret_cast<const WpGuiLightNode *const *>(nodeBytes + 0x424);
	sceGxmSetUniformDataF(uniformBuf,
			      static_cast<const SceGxmProgramParameter *>(wpGuiGetShaderParam(program, 6)),
			      0u, 3u, mainLight->m_dir);
	float32x4_t scaled = vmulq_n_f32(mainLight->m_colorA, mainLight->m_intensity);
	sceGxmSetUniformDataF(uniformBuf,
			      static_cast<const SceGxmProgramParameter *>(wpGuiGetShaderParam(program, 7)),
			      0u, 3u, reinterpret_cast<const float *>(&scaled));
	scaled = vmulq_n_f32(mainLight->m_colorB, mainLight->m_intensity);
	sceGxmSetUniformDataF(uniformBuf,
			      static_cast<const SceGxmProgramParameter *>(wpGuiGetShaderParam(program, 8)),
			      0u, 3u, reinterpret_cast<const float *>(&scaled));

	const WpGuiLightNode *const *slot =
		reinterpret_cast<const WpGuiLightNode *const *>(nodeBytes + 0x428);
	int idx = 0;
	while (*slot != NULL) {
		const WpGuiLightNode *light = *slot++;
		scaled = vmulq_n_f32(light->m_colorA, light->m_intensity);
		sceGxmSetUniformDataF(uniformBuf,
				      static_cast<const SceGxmProgramParameter *>(
					      wpGuiGetShaderArrayParam(program, 2, idx)),
				      0u, 3u, reinterpret_cast<const float *>(&scaled));
		sceGxmSetUniformDataF(uniformBuf,
				      static_cast<const SceGxmProgramParameter *>(
					      wpGuiGetShaderArrayParam(program, 0, idx)),
				      0u, 3u, light->m_pos);
		sceGxmSetUniformDataF(uniformBuf,
				      static_cast<const SceGxmProgramParameter *>(
					      wpGuiGetShaderArrayParam(program, 1, idx)),
				      0u, 3u, light->m_dir);
		float inner = light->m_innerCos;
		float outer = light->m_outerCos;
		sceGxmSetUniformDataF(uniformBuf,
				      static_cast<const SceGxmProgramParameter *>(
					      wpGuiGetShaderArrayParam(program, 3, idx)),
				      0u, 1u, &inner);
		sceGxmSetUniformDataF(uniformBuf,
				      static_cast<const SceGxmProgramParameter *>(
					      wpGuiGetShaderArrayParam(program, 4, idx)),
				      0u, 1u, &outer);
		float atten[4] = { light->m_atten[0], light->m_atten[1],
				   light->m_atten[2], light->m_attenW };
		sceGxmSetUniformDataF(uniformBuf,
				      static_cast<const SceGxmProgramParameter *>(
					      wpGuiGetShaderArrayParam(program, 5, idx)),
				      0u, 4u, atten);
		++idx;
	}
}

void *g_guiOpaqueQueue[1024];
void *g_guiTransQueue[1024];
int g_guiOpaqueCount;
int g_guiTransCount;

extern "C" {
int sceGxmReserveVertexDefaultUniformBuffer(SceGxmContext *context, void **uniformBuffer);
int sceGxmReserveFragmentDefaultUniformBuffer(SceGxmContext *context, void **uniformBuffer);
int sceGxmSetVertexUniformBuffer(SceGxmContext *context, unsigned int bufferIndex,
				 const void *bufferData);
}

static inline uint16_t wpFloatToHalfBits(float val)
{
	union { float f; uint32_t u; } conv;
	conv.f = val;
	uint32_t bits = conv.u;
	uint32_t sign = (bits >> 16) & 0x8000u;
	int32_t exp = static_cast<int32_t>((bits >> 23) & 0xFFu) - 127 + 15;
	uint32_t mant = bits & 0x7FFFFFu;
	if (exp <= 0) {
		if (exp < -10)
			return static_cast<uint16_t>(sign);
		mant |= 0x800000u;
		uint32_t shift = static_cast<uint32_t>(14 - exp);
		return static_cast<uint16_t>(sign | (mant >> shift));
	}
	if (exp >= 31)
		return static_cast<uint16_t>(sign | 0x7C00u);
	return static_cast<uint16_t>(sign | (static_cast<uint32_t>(exp) << 10) | (mant >> 13));
}

struct WpGuiDrawableNode : public WpGuiNodeBase2 {
	uint32_t m_drawableFlags;    /* 0x324 */
	uint32_t m_drawableRes0[2];  /* 0x328 */
	uint32_t m_meshTag;          /* 0x330 */
	uint32_t m_drawableRes1[4];  /* 0x334 */
	uint16_t m_drawId;           /* 0x344 */
	uint16_t m_charFlags;        /* 0x346 */
	uint16_t m_geomType;         /* 0x348 */
	uint16_t m_drawableAttrA;    /* 0x34A */
	uint16_t m_drawableAttrB;    /* 0x34C */
	uint16_t m_drawableAlign;    /* 0x34E */
	uint32_t m_drawState;        /* 0x350 */
	void *m_material;            /* 0x354 */
	void *m_materialData;        /* 0x358 */
	uint32_t m_drawableRes2;     /* 0x35C */
	float m_uvBasis0[4];         /* 0x360 */
	float m_uvBasis1[4];         /* 0x370 */
	float m_uvBasis2[4];         /* 0x380 */
	float m_uvBasis3[4];         /* 0x390 */
	float m_nodeBounds[4];       /* 0x3A0 */
	uint32_t m_drawableRes3[20]; /* 0x3B0 */
	float *m_pivotVec;           /* 0x400 */
	float *m_boundsBox;          /* 0x404 */
	float *m_boundsSphere;       /* 0x408 */
	uint16_t m_drawableRes4;     /* 0x40C */
	uint16_t m_quadCount;        /* 0x40E */
	uint16_t m_drawableAttrC;    /* 0x410 */
	uint16_t m_drawableAlign2;   /* 0x412 */
	WpGuiVtxBuildDesc *m_vtxCur; /* 0x414 */
	WpGuiVtxBuildDesc *m_vtxArr; /* 0x418 */
	uint32_t m_drawableRes5[2];  /* 0x41C */
	uint32_t m_drawExtraA;       /* 0x424 */
	uint32_t m_drawExtraB;       /* 0x428 */
	uint32_t m_drawableRes6[5];  /* 0x42C */
	float m_colorVec0[4];        /* 0x440 */
	float m_colorVec1[4];        /* 0x450 */
	float m_colorVec2[4];        /* 0x460 */
	float m_colorVec3[4];        /* 0x470 */
	uint8_t m_drawableTail;      /* 0x480 */

	__attribute__((noinline)) void initBounds(
		const float32x4_t *minVec, const float32x4_t *maxVec)
	{
		wpGuiNodeBoundsInit(reinterpret_cast<float32x4_t *>(m_boundsBox), minVec, maxVec);
		float32x4_t center = vmulq_f32(vaddq_f32(*minVec, *maxVec), vdupq_n_f32(0.5f));
		float32x4_t halfExt = vsubq_f32(*maxVec, center);
		float hx = vgetq_lane_f32(halfExt, 0);
		float hy = vgetq_lane_f32(halfExt, 1);
		float hz = vgetq_lane_f32(halfExt, 2);
		float lenSq = hx * hx + hy * hy + hz * hz;
		float rad = (lenSq > 0.0f) ? sqrtf(lenSq) : 0.0f;
		vst1q_f32(m_boundsSphere, center);
		m_boundsSphere[3] = rad;
	}

	__attribute__((noinline)) void copyFromNode(const WpGuiDrawableNode *src)
	{
		m_vtxArr = src->m_vtxArr;
		m_vtxCur = src->m_vtxCur;
		m_boundsBox = src->m_boundsBox;
		m_quadCount = src->m_quadCount;
		m_boundsSphere = src->m_boundsSphere;
		m_pivotVec = src->m_pivotVec;
		if (src->m_materialData != NULL) {
			float *copy = static_cast<float *>(
				bxVFontPoolAllocRaw(0x10u, g_guiLibAllocator));
			m_materialData = copy;
			vst1q_f32(copy, vld1q_f32(static_cast<const float *>(src->m_materialData)));
		}
		memcpy(m_uvBasis0, src->m_uvBasis0, sizeof(m_uvBasis0) * 4u);
		memcpy(m_nodeBounds, src->m_nodeBounds, sizeof(m_nodeBounds));
		memcpy(m_drawableRes3, src->m_drawableRes3, sizeof(m_drawableRes3));
		m_drawableRes4 = src->m_drawableRes4;
	}

	__attribute__((noinline)) WpGuiDrawableNode(const WpGuiDrawableNode &src)
		: WpGuiNodeBase2(src)
	{
		memcpy(&m_drawableFlags, &src.m_drawableFlags,
		       0x498u - offsetof(WpGuiDrawableNode, m_drawableFlags));
	}

	__attribute__((noinline)) WpGuiDrawableNode()
	{
		static const float32x4_t initColor = { 0.0f, 0.0f, 1.0f, 1.0f };
		m_meshTag = 0;
		m_drawState = 0;
		vst1q_f32(m_colorVec3, initColor);
		m_drawableFlags = 0;
		m_material = NULL;
		m_nodeType = 1;
		m_geomType = 11;
		vst1q_f32(m_colorVec2, vld1q_f32(m_colorVec3));
		m_materialData = NULL;
		m_drawId = 0xFFFFu;
		m_boundsBox = NULL;
		m_drawableAttrA = 0;
		m_drawableAttrB = 0;
		m_boundsSphere = NULL;
		m_pivotVec = NULL;
		vst1q_f32(m_colorVec1, vld1q_f32(m_colorVec2));
		m_quadCount = 0;
		m_drawableAttrC = 0;
		m_vtxArr = NULL;
		m_vtxCur = NULL;
		m_drawExtraA = 0;
		m_drawExtraB = 0;
		vst1q_f32(m_colorVec0, vld1q_f32(m_colorVec1));
		m_drawableTail = 0;
	}

	__attribute__((noinline)) void selectLod(float depth, const void *viewCtx)
	{
		const float screenScale =
			*reinterpret_cast<const float *>(reinterpret_cast<const uint8_t *>(viewCtx) + 0x104);
		int lodIdx = 0;
		WpGuiVtxBuildDesc *base = m_vtxArr;
		if (m_quadCount > 1u) {
			float absDepth = (depth == 0.0f) ? 0.0f : ((depth > 0.0f) ? depth : -depth);
			float invScale = 1.0f / (absDepth * screenScale);
			const float *lodDist = reinterpret_cast<const float *>(base);
			if (lodDist[0xCC / 4] * invScale < 0.01f)
				lodIdx = 1;
			if (m_quadCount > 2u) {
				if (lodDist[0x13C / 4] * invScale < 0.01f)
					lodIdx = 2;
				if (m_quadCount > 3u && lodDist[0x1AC / 4] * invScale < 0.01f)
					lodIdx = 3;
			}
		}
		m_drawableAttrC = static_cast<uint16_t>(lodIdx);
		WpGuiVtxBuildDesc *chosen = &base[lodIdx];
		if (chosen != m_vtxCur)
			m_vtxCur = chosen;
	}

	__attribute__((noinline)) virtual void updateNode(void *streamPtr)
	{
		struct WpGuiDrawableReader {
			uint32_t m_flags;
			uint8_t *m_cursor;
			uint8_t readU8() { return *m_cursor++; }
			int8_t readS8() { return *reinterpret_cast<int8_t *>(m_cursor++); }
			uint16_t readU16()
			{
				uint16_t val = *reinterpret_cast<const uint16_t *>(m_cursor);
				m_cursor += 2;
				return val;
			}
			int16_t readS16()
			{
				int16_t val = *reinterpret_cast<const int16_t *>(m_cursor);
				m_cursor += 2;
				return val;
			}
			float readF32()
			{
				float val = *reinterpret_cast<const float *>(m_cursor);
				m_cursor += 4;
				return val;
			}
		};

		WpGuiDrawableReader *reader = static_cast<WpGuiDrawableReader *>(streamPtr);
		m_charFlags = reader->readU8();
		*reinterpret_cast<float *>(&m_drawState) = static_cast<float>(reader->readS8() * 5);
		m_geomType = reader->readU16();
		uint8_t matIdx = reader->readU8();
		if (matIdx == 0xFFu) {
			static WpGuiMaterial s_defaultMaterial;
			m_material = &s_defaultMaterial;
		} else {
			const uint8_t *panelBytes = reinterpret_cast<const uint8_t *>(m_ownerPanel);
			WpGuiMaterial *mats = *reinterpret_cast<WpGuiMaterial *const *>(panelBytes + 0x180);
			m_material = &mats[matIdx];
		}
		m_drawableAttrA = 0;
		m_drawableAttrB = reader->readU8();
		reader->m_cursor += 2;
		if ((m_geomType & 0x40u) != 0u) {
			int16_t srcIdx = reader->readS16();
			m_drawId = static_cast<uint16_t>(srcIdx);
			const uint8_t *panelBytes = reinterpret_cast<const uint8_t *>(m_ownerPanel);
			void *const *nodes = *reinterpret_cast<void *const *const *>(panelBytes + 0x170);
			copyFromNode(static_cast<const WpGuiDrawableNode *>(nodes[srcIdx]));
			return;
		}
		if (m_charFlags != 5u && (m_geomType & 9u) == 0u)
			return;

		m_boundsBox = static_cast<float *>(bxVFontPoolAlloc(0x80u, g_guiLibAllocator));
		m_boundsSphere = static_cast<float *>(bxVFontPoolAllocRaw(0x10u, g_guiLibAllocator));
		float32x4_t minVec = { reader->readF32(), reader->readF32(), reader->readF32(), 0.0f };
		float32x4_t maxVec = { reader->readF32(), reader->readF32(), reader->readF32(), 0.0f };
		initBounds(&minVec, &maxVec);

		uint16_t lodCount = reader->readU16();
		reader->m_cursor += 2;
		m_quadCount = lodCount;
		uint32_t *raw = static_cast<uint32_t *>(
			bxVFontPoolAlloc(static_cast<size_t>(lodCount) * sizeof(WpGuiVtxBuildDesc) + 8u,
					 g_guiLibAllocator));
		WpGuiVtxBuildDesc *arr = NULL;
		if (raw != NULL) {
			raw[0] = sizeof(WpGuiVtxBuildDesc);
			raw[1] = lodCount;
			arr = reinterpret_cast<WpGuiVtxBuildDesc *>(raw + 2);
			for (uint16_t i = 0; i < lodCount; ++i)
				wpGuiVertexDataInit(reinterpret_cast<uint32_t *>(&arr[i]));
		}
		m_vtxArr = arr;
		float32x4_t tintColor = vdupq_n_f32(1.0f);
		for (uint16_t i = 0; i < m_quadCount; ++i) {
			reader->m_cursor = reinterpret_cast<uint8_t *>(
				(reinterpret_cast<uintptr_t>(reader->m_cursor) + 15u) & ~(uintptr_t)15u);
			wpGuiDrawableReadMesh(&m_vtxArr[i], reader, this, (i == 0u) ? &tintColor : NULL);
			if (m_charFlags != 5u)
				wpGuiVertexBufferBuild(&m_vtxArr[i], static_cast<char>(m_geomType),
						       reinterpret_cast<int>(m_material));
		}
		m_vtxCur = m_vtxArr;

		float32x4_t delta = vsubq_f32(tintColor, vdupq_n_f32(1.0f));
		float32x4_t sq = vmulq_f32(delta, delta);
		float distSq = vgetq_lane_f32(sq, 0) + vgetq_lane_f32(sq, 1) +
			       vgetq_lane_f32(sq, 2) + vgetq_lane_f32(sq, 3);
		if (distSq > 0.001f) {
			float *colorMem = static_cast<float *>(m_materialData);
			if (colorMem == NULL) {
				colorMem = static_cast<float *>(
					bxVFontPoolAllocRaw(0x10u, g_guiLibAllocator));
				m_materialData = colorMem;
			}
			vst1q_f32(colorMem, tintColor);
		}

		if ((m_geomType & 0x90u) != 0u) {
			for (uint16_t i = 0; i < m_quadCount; ++i) {
				WpGuiVtxBuildDesc *d = &m_vtxArr[i];
				d->m_posMeta[1] = reinterpret_cast<uint32_t>(d->m_positions);
				d->m_posMeta[2] = d->m_posMeta[0];
				d->m_positions = static_cast<const uint16_t *>(
					bxVFontPoolAlloc(static_cast<size_t>(d->m_count) * 6u,
							 g_guiLibAllocator));
				d->m_normMeta = reinterpret_cast<uint32_t>(d->m_normals);
				if (d->m_normals != NULL)
					d->m_normals = static_cast<const uint8_t *>(
						bxVFontPoolAlloc(static_cast<size_t>(d->m_count) * 3u,
								 g_guiLibAllocator));
			}
		}

		if ((m_geomType & 0x20u) != 0u) {
			float *pivot = static_cast<float *>(bxVFontPoolAllocRaw(0x10u, g_guiLibAllocator));
			pivot[0] = reader->readF32();
			pivot[1] = reader->readF32();
			pivot[2] = reader->readF32();
			pivot[3] = 0.0f;
			m_pivotVec = pivot;
			const uint32_t *matWords = reinterpret_cast<const uint32_t *>(m_material);
			if ((m_maskFlags & 0xE00u) != 0u || (matWords != NULL && (matWords[3] & 0x10u) != 0u)) {
				if (m_pivotVec != NULL)
					g_guiLibAllocator->deallocate(m_pivotVec);
				m_pivotVec = NULL;
			}
		}

		if (m_extraPtrB != NULL) {
			float32x4_t c = vld1q_f32(static_cast<const float *>(m_extraPtrB));
			float32x4_t negC = vmulq_f32(c, vdupq_n_f32(-1.0f));
			float *mBase = reinterpret_cast<float *>(m_drawableRes3);
			mBase[0] = 1.0f; mBase[1] = 0.0f; mBase[2] = 0.0f; mBase[3] = 0.0f;
			mBase[4] = 0.0f; mBase[5] = 1.0f; mBase[6] = 0.0f; mBase[7] = 0.0f;
			mBase[8] = 0.0f; mBase[9] = 0.0f; mBase[10] = 1.0f; mBase[11] = 0.0f;
			mBase[12] = vgetq_lane_f32(negC, 0);
			mBase[13] = vgetq_lane_f32(negC, 1);
			mBase[14] = vgetq_lane_f32(negC, 2);
			mBase[15] = 1.0f;
			float32x4_t ext = vabsq_f32(vsubq_f32(c, vld1q_f32(static_cast<const float *>(m_extraPtrA))));
			vst1q_f32(mBase + 16, ext);
		}
		if (m_boundsSphere != NULL) {
			float32x4_t c = vld1q_f32(m_boundsSphere);
			float32x4_t negC = vmulq_f32(c, vdupq_n_f32(-1.0f));
			m_uvBasis0[0] = 1.0f; m_uvBasis0[1] = 0.0f; m_uvBasis0[2] = 0.0f; m_uvBasis0[3] = 0.0f;
			m_uvBasis1[0] = 0.0f; m_uvBasis1[1] = 1.0f; m_uvBasis1[2] = 0.0f; m_uvBasis1[3] = 0.0f;
			m_uvBasis2[0] = 0.0f; m_uvBasis2[1] = 0.0f; m_uvBasis2[2] = 1.0f; m_uvBasis2[3] = 0.0f;
			m_uvBasis3[0] = vgetq_lane_f32(negC, 0);
			m_uvBasis3[1] = vgetq_lane_f32(negC, 1);
			m_uvBasis3[2] = vgetq_lane_f32(negC, 2);
			m_uvBasis3[3] = 1.0f;
			float32x4_t ext = vabsq_f32(vsubq_f32(c, vld1q_f32(m_boundsBox)));
			vst1q_f32(m_nodeBounds, ext);
		} else {
			m_uvBasis0[0] = 1.0f; m_uvBasis0[1] = 0.0f; m_uvBasis0[2] = 0.0f; m_uvBasis0[3] = 0.0f;
			m_uvBasis1[0] = 0.0f; m_uvBasis1[1] = 1.0f; m_uvBasis1[2] = 0.0f; m_uvBasis1[3] = 0.0f;
			m_uvBasis2[0] = 0.0f; m_uvBasis2[1] = 0.0f; m_uvBasis2[2] = 1.0f; m_uvBasis2[3] = 0.0f;
			m_uvBasis3[0] = 0.0f; m_uvBasis3[1] = 0.0f; m_uvBasis3[2] = 0.0f; m_uvBasis3[3] = 1.0f;
			m_nodeBounds[0] = 0.0f; m_nodeBounds[1] = 0.0f; m_nodeBounds[2] = 0.0f; m_nodeBounds[3] = 0.0f;
		}
		m_alphaFlag = static_cast<uint8_t>(
			wpGuiNodeCalcAlphaFlag(reinterpret_cast<const WpGuiNodeState *>(this)));
		wpGuiNodeUpdateFlags(reinterpret_cast<WpGuiNodeState *>(this));
	}

	__attribute__((noinline)) virtual float calcDepth(const WpGuiMat4x4 *viewProjMat)
	{
		const float32x4_t *viewProj = reinterpret_cast<const float32x4_t *>(viewProjMat);
		const float32x4_t *mat = reinterpret_cast<const float32x4_t *>(&m_worldMatrix);
		if ((m_geomType & 4u) != 0u) {
			const uint8_t *panelBytes = reinterpret_cast<const uint8_t *>(m_ownerPanel);
			void *const *boneNodes =
				*reinterpret_cast<void *const *const *>(panelBytes + 0x170);
			const int16_t *boneIdxPtr =
				*reinterpret_cast<const int16_t *const *>(
					reinterpret_cast<const uint8_t *>(m_vtxArr) + 0x54);
			mat = reinterpret_cast<const float32x4_t *>(
				reinterpret_cast<const uint8_t *>(boneNodes[boneIdxPtr[0]]) + 0x148);
		}
		float32x4_t sphere = vld1q_f32(m_boundsSphere);
		float32x4_t one = vdupq_n_f32(1.0f);
		float32x4_t worldPos = vaddq_f32(
			vmlaq_lane_f32(vmulq_n_f32(mat[0], vgetq_lane_f32(sphere, 0)),
				       mat[2], vget_high_f32(sphere), 0),
			vmlaq_f32(vmulq_lane_f32(mat[1], vget_low_f32(sphere), 1),
				  mat[3], one));
		float32x4_t clipPos = vaddq_f32(
			vmlaq_lane_f32(vmulq_n_f32(viewProj[0], vgetq_lane_f32(worldPos, 0)),
				       viewProj[2], vget_high_f32(worldPos), 0),
			vmlaq_lane_f32(vmulq_lane_f32(viewProj[1], vget_low_f32(worldPos), 1),
				       viewProj[3], vget_high_f32(worldPos), 1));
		float z = vgetq_lane_f32(clipPos, 2);
		m_depth = z;
		return z;
	}

	__attribute__((noinline)) virtual void queueDraw(const void *viewCtx)
	{
		float depth = calcDepth(reinterpret_cast<const WpGuiMat4x4 *>(viewCtx));
		selectLod(depth, viewCtx);
		if (m_vtxCur->m_count <= 0)
			return;
		const uint32_t *matWords = reinterpret_cast<const uint32_t *>(m_material);
		uint8_t isTrans = 0;
		if (m_scaleY < 1.0f || (m_geomType & 0x800u) != 0u ||
		    (matWords[3] & 0x900u) != 0u)
			isTrans = 1;
		m_alphaFlag = isTrans;
		wpGuiNodeUpdateFlags(reinterpret_cast<WpGuiNodeState *>(this));
		m_drawableRes1[3] = m_drawableRes1[1] | (m_drawableRes1[0] << 16);
		if (m_alphaFlag != 0) {
			float sortKey = depth + *reinterpret_cast<const float *>(&m_drawState);
			*reinterpret_cast<float *>(&m_drawableRes1[2]) = sortKey;
			g_guiTransQueue[g_guiTransCount++] = this;
		} else {
			g_guiOpaqueQueue[g_guiOpaqueCount++] = this;
		}
	}

	__attribute__((noinline)) virtual void draw(void *renderCtx, const void *camCtx)
	{
		uint8_t *rcBytes = reinterpret_cast<uint8_t *>(renderCtx);
		const uint8_t *camBytes = reinterpret_cast<const uint8_t *>(camCtx);
		uint32_t vsFlags = m_drawableRes1[0];
		wpGuiBindShaderState(renderCtx, static_cast<int>(vsFlags));
		const WpGuiShaderProgramDesc *vsDesc =
			*reinterpret_cast<const WpGuiShaderProgramDesc *const *>(rcBytes + 0x28);
		SceGxmContext *gxmCtx = *reinterpret_cast<SceGxmContext *const *>(rcBytes + 0x50);
		void *uniformBuf = NULL;
		sceGxmReserveVertexDefaultUniformBuffer(gxmCtx, &uniformBuf);
		if ((vsFlags & 4u) != 0u) {
			const uint8_t *extra = reinterpret_cast<const uint8_t *>(m_drawExtraA);
			sceGxmSetUniformDataF(uniformBuf, static_cast<const SceGxmProgramParameter *>(wpGuiGetProgramParam(vsDesc, 6)), 0, 16u,
					      reinterpret_cast<const float *>(extra + 0x410));
		}
		if ((vsFlags & 0x80u) != 0u) {
			sceGxmSetUniformDataF(uniformBuf, static_cast<const SceGxmProgramParameter *>(wpGuiGetProgramParam(vsDesc, 4)), 0, 4u,
					      m_colorVec0);
		}
		sceGxmSetUniformDataF(uniformBuf, static_cast<const SceGxmProgramParameter *>(wpGuiGetProgramParam(vsDesc, 0)), 0, 16u,
				      reinterpret_cast<const float *>(camBytes + 0x80));
		sceGxmSetUniformDataF(uniformBuf, static_cast<const SceGxmProgramParameter *>(wpGuiGetProgramParam(vsDesc, 2)), 0, 1u,
				      reinterpret_cast<const float *>(
					      reinterpret_cast<const uint8_t *>(m_vtxCur) + 0x0C));
		if ((m_geomType & 4u) != 0u) {
			int boneCount = static_cast<int>(
				*reinterpret_cast<const uint32_t *>(
					reinterpret_cast<const uint8_t *>(m_vtxCur) + 0x50));
			float32x4_t *skinBuf = static_cast<float32x4_t *>(
				wpGuiAllocTempUniform(renderCtx, static_cast<unsigned int>(boneCount * 16)));
			const uint8_t *panelBytes = reinterpret_cast<const uint8_t *>(m_ownerPanel);
			void *const *boneNodes =
				*reinterpret_cast<void *const *const *>(panelBytes + 0x170);
			const uint8_t *boneIdxBase =
				*reinterpret_cast<const uint8_t *const *>(
					reinterpret_cast<const uint8_t *>(m_vtxCur) + 0x54);
			for (int i = 0; i < boneCount; ++i) {
				int idx = *reinterpret_cast<const int16_t *>(boneIdxBase + i * 72);
				const float32x4_t *src = reinterpret_cast<const float32x4_t *>(
					reinterpret_cast<const uint8_t *>(boneNodes[idx]) + 0x148);
				skinBuf[i * 4 + 0] = src[0];
				skinBuf[i * 4 + 1] = src[1];
				skinBuf[i * 4 + 2] = src[2];
				skinBuf[i * 4 + 3] = src[3];
			}
			sceGxmSetVertexUniformBuffer(gxmCtx, 0u, skinBuf);
		} else if ((m_vtxCur->m_flags & 0x600u) != 0u) {
			const uint8_t *camNode = *reinterpret_cast<const uint8_t *const *>(camBytes + 0x100);
			sce::Vectormath::Simd::Aos::Matrix3 bb = wpGuiBillboardCalc(this, camNode + 8, 1);
			float worldCopy[16];
			const float *bbCols = reinterpret_cast<const float *>(&bb);
			worldCopy[0] = bbCols[0]; worldCopy[1] = bbCols[1]; worldCopy[2] = bbCols[2]; worldCopy[3] = 0.0f;
			worldCopy[4] = bbCols[4]; worldCopy[5] = bbCols[5]; worldCopy[6] = bbCols[6]; worldCopy[7] = 0.0f;
			worldCopy[8] = bbCols[8]; worldCopy[9] = bbCols[9]; worldCopy[10] = bbCols[10]; worldCopy[11] = 0.0f;
			worldCopy[12] = m_worldMatrix.m_col[3][0];
			worldCopy[13] = m_worldMatrix.m_col[3][1];
			worldCopy[14] = m_worldMatrix.m_col[3][2];
			worldCopy[15] = 1.0f;
			sceGxmSetUniformDataF(uniformBuf, static_cast<const SceGxmProgramParameter *>(wpGuiGetProgramParam(vsDesc, 1)), 0, 16u,
					      worldCopy);
		} else {
			sceGxmSetUniformDataF(uniformBuf, static_cast<const SceGxmProgramParameter *>(wpGuiGetProgramParam(vsDesc, 1)), 0, 16u,
					      &m_worldMatrix.m_col[0][0]);
		}

		uint32_t fsFlags = m_drawableRes1[1];
		void *fsProg = wpGuiBindShaderProgram(renderCtx, static_cast<int>(fsFlags));
		sceGxmReserveFragmentDefaultUniformBuffer(gxmCtx, &uniformBuf);
		const uint8_t *matBytes = reinterpret_cast<const uint8_t *>(m_material);
		if ((fsFlags & 4u) != 0u)
			wpGuiBindFragmentTexture(renderCtx, 0u,
						 *reinterpret_cast<void *const *>(matBytes + 0x50));
		if ((fsFlags & 0x10u) != 0u) {
			const float *colorPtr = static_cast<const float *>(m_materialData);
			float tint[4];
			if (colorPtr != NULL) {
				if (m_scaleY < 1.0f) {
					tint[0] = colorPtr[0];
					tint[1] = colorPtr[1];
					tint[2] = colorPtr[2];
					tint[3] = colorPtr[3] * m_scaleY;
					colorPtr = tint;
				}
			} else {
				tint[0] = 1.0f;
				tint[1] = 1.0f;
				tint[2] = 1.0f;
				tint[3] = m_scaleY;
				colorPtr = tint;
			}
			sceGxmSetUniformDataF(uniformBuf, static_cast<const SceGxmProgramParameter *>(wpGuiGetShaderParam(fsProg, 2)), 0, 4u,
					      colorPtr);
		}
		if (m_vtxCur->m_normals != NULL) {
			if ((fsFlags & 0x680u) != 0u) {
				const uint8_t *camNode =
					*reinterpret_cast<const uint8_t *const *>(camBytes + 0x100);
				sceGxmSetUniformDataF(uniformBuf, static_cast<const SceGxmProgramParameter *>(wpGuiGetShaderParam(fsProg, 0)),
						      0, 3u,
						      reinterpret_cast<const float *>(camNode + 0x38));
			}
			const uint8_t *panelBytes = reinterpret_cast<const uint8_t *>(m_ownerPanel);
			const uint8_t *sceneBytes =
				*reinterpret_cast<const uint8_t *const *>(panelBytes + 0x12C);
			const uint8_t *lightObj =
				*reinterpret_cast<const uint8_t *const *>(sceneBytes + 0xB0);
			float amb[4];
			memcpy(amb, lightObj + 0x400, 12u);
			amb[3] = 1.0f;
			sceGxmSetUniformDataF(uniformBuf, static_cast<const SceGxmProgramParameter *>(wpGuiGetShaderParam(fsProg, 1)), 0, 4u, amb);
			wpGuiApplyLightUniforms(this, fsProg, uniformBuf);
			uint32_t matFlags = *reinterpret_cast<const uint32_t *>(matBytes + 0x0C);
			if ((matFlags & 0x800Eu) != 0u) {
				float texParam[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
				if ((matFlags & 8u) != 0u)
					wpGuiBindFragmentTexture(
						renderCtx, 1u,
						*reinterpret_cast<void *const *>(matBytes + 0x58));
				if ((matFlags & 4u) != 0u) {
					void *tex2 = *reinterpret_cast<void *const *>(matBytes + 0x60);
					wpGuiBindFragmentTexture(renderCtx, 2u, tex2);
					texParam[0] = *reinterpret_cast<const float *>(
						reinterpret_cast<const uint8_t *>(tex2) + 0x1C);
				}
				if ((matFlags & 2u) != 0u)
					wpGuiBindFragmentTexture(
						renderCtx, 3u,
						*reinterpret_cast<void *const *>(matBytes + 0x5C));
				if ((matFlags & 0x8002u) != 0u) {
					const uint8_t *tex3 =
						*reinterpret_cast<const uint8_t *const *>(matBytes + 0x5C);
					texParam[2] = *reinterpret_cast<const float *>(tex3 + 0x1C);
					texParam[3] = *reinterpret_cast<const float *>(matBytes + 0x68);
					sceGxmSetUniformDataF(uniformBuf, static_cast<const SceGxmProgramParameter *>(wpGuiGetShaderParam(fsProg, 5)),
							      0, 4u, texParam);
				}
			}
			if ((fsFlags & 0x600u) != 0u) {
				float spec[4];
				memcpy(spec, matBytes + 0x30, 12u);
				spec[3] = *reinterpret_cast<const float *>(matBytes + 0x6C);
				sceGxmSetUniformDataF(uniformBuf, static_cast<const SceGxmProgramParameter *>(wpGuiGetShaderParam(fsProg, 4)),
						      0, 4u, spec);
			}
		}
		uint32_t matFlags = *reinterpret_cast<const uint32_t *>(matBytes + 0x0C);
		if ((m_geomType & 0x400u) != 0u)
			sceGxmSetFrontDepthWriteEnable(gxmCtx, SCE_GXM_DEPTH_WRITE_DISABLED);
		if ((matFlags & 0x10u) != 0u)
			sceGxmSetCullMode(gxmCtx, SCE_GXM_CULL_NONE);
		wpGuiDrawIndexedStream(m_vtxCur, gxmCtx);
		if ((m_geomType & 0x400u) != 0u)
			sceGxmSetFrontDepthWriteEnable(gxmCtx, SCE_GXM_DEPTH_WRITE_ENABLED);
		if ((matFlags & 0x10u) != 0u)
			sceGxmSetCullMode(gxmCtx, SCE_GXM_CULL_CW);
	}

	__attribute__((noinline)) virtual void drawDepth(void *renderCtx, const void *camCtx)
	{
		uint8_t *rcBytes = reinterpret_cast<uint8_t *>(renderCtx);
		const uint8_t *camBytes = reinterpret_cast<const uint8_t *>(camCtx);
		SceGxmContext *gxmCtx = *reinterpret_cast<SceGxmContext *const *>(rcBytes + 0x50);
		void *uniformBuf = NULL;
		sceGxmReserveVertexDefaultUniformBuffer(gxmCtx, &uniformBuf);
		const WpGuiShaderProgramDesc *vsDesc =
			*reinterpret_cast<const WpGuiShaderProgramDesc *const *>(rcBytes + 0x28);
		sceGxmSetUniformDataF(uniformBuf, static_cast<const SceGxmProgramParameter *>(wpGuiGetProgramParam(vsDesc, 0)), 0, 16u,
				      reinterpret_cast<const float *>(camBytes + 0x3D0));
		sceGxmSetUniformDataF(uniformBuf, static_cast<const SceGxmProgramParameter *>(wpGuiGetProgramParam(vsDesc, 1)), 0, 16u,
				      &m_worldMatrix.m_col[0][0]);
		sceGxmSetUniformDataF(uniformBuf, static_cast<const SceGxmProgramParameter *>(wpGuiGetProgramParam(vsDesc, 2)), 0, 1u,
				      reinterpret_cast<const float *>(
					      reinterpret_cast<const uint8_t *>(m_vtxCur) + 0x0C));
		wpGuiVertexStreamDraw(reinterpret_cast<WpGuiVertexDrawStream *>(m_vtxCur),
				      gxmCtx);
	}

	__attribute__((noinline)) virtual ~WpGuiDrawableNode()
	{
		if (m_isAlias != 0) {
			if (m_materialData != NULL)
				g_guiLibAllocator->deallocate(m_materialData);
		} else if ((m_geomType & 0x40u) == 0u) {
			if (m_pivotVec != NULL)
				g_guiLibAllocator->deallocate(m_pivotVec);
			if (m_boundsSphere != NULL)
				g_guiLibAllocator->deallocate(m_boundsSphere);
			if (m_boundsBox != NULL)
				g_guiLibAllocator->deallocate(m_boundsBox);
			if (m_materialData != NULL)
				g_guiLibAllocator->deallocate(m_materialData);
			if (m_vtxArr != NULL) {
				uint32_t *hdr = reinterpret_cast<uint32_t *>(m_vtxArr);
				int count = static_cast<int>(hdr[-1]);
				for (int i = count - 1; i >= 0; --i)
					wpGuiVertexDescRelease(&m_vtxArr[i]);
				g_guiLibAllocator->deallocate(hdr - 2);
			}
		}
	}
};

struct BxVFontCharNode : public WpGuiDrawableNode {
	BxVFontCharNode(
		void *mat,
		sce::Vectormath::Simd::Aos::Vector4 topLeft,
		sce::Vectormath::Simd::Aos::Vector4 bottomRight,
		sce::Vectormath::Simd::Aos::Vector4 uvTopLeft,
		sce::Vectormath::Simd::Aos::Vector4 uvBottomRight)
	{
		m_material = mat;
		m_charFlags = 0;
		m_drawState = 0;
		m_geomType = 40;
		m_quadCount = 1;

		uint32_t *raw = static_cast<uint32_t *>(
			bxVFontPoolAlloc(0x78u, g_guiLibAllocator));
		WpGuiVtxBuildDesc *desc = NULL;
		if (raw != NULL) {
			raw[0] = sizeof(WpGuiVtxBuildDesc);
			raw[1] = 1u;
			desc = reinterpret_cast<WpGuiVtxBuildDesc *>(raw + 2);
			wpGuiVertexDataInit(reinterpret_cast<uint32_t *>(desc));
		}
		m_vtxArr = desc;
		m_vtxCur = desc;
		desc->m_count = 4;

		float32x4_t posMin = topLeft.get128();
		float32x4_t posMax = bottomRight.get128();
		const float32x4_t maskX = { 1.0f, 0.0f, 0.0f, 0.0f };
		const float32x4_t maskY = { 0.0f, 1.0f, 0.0f, 0.0f };
		float32x4_t verts[4];
		verts[0] = posMin;
		verts[1] = vmlaq_f32(vmulq_f32(posMax, maskY), posMin, maskX);
		verts[2] = posMax;
		verts[3] = vmlaq_f32(vmulq_f32(posMax, maskX), posMin, maskY);

		void *posBuf = g_guiLibVramAllocator->allocateAligned(4u, 24u);
		m_vtxCur->m_positions = static_cast<const uint16_t *>(posBuf);
		wpGuiVertexPosUpload(reinterpret_cast<WpGuiVertexPosStream *>(m_vtxCur), verts);

		const float *matFloats = reinterpret_cast<const float *>(m_material);
		if (matFloats[0x74 / 4] < 1.0f) {
			void *colBuf = g_guiLibVramAllocator->allocateAligned(4u, 12u);
			float32x4_t cols[4];
			const float32x4_t white = { 0.0f, 0.0f, 1.0f, 1.0f };
			cols[0] = white;
			cols[1] = white;
			cols[2] = white;
			cols[3] = white;
			m_vtxCur->m_normals = static_cast<const uint8_t *>(colBuf);
			wpGuiVertexColorUpload(reinterpret_cast<WpGuiVertexColorStream *>(m_vtxCur), cols);
		}

		float32x4_t uvMin = uvTopLeft.get128();
		float32x4_t uvMax = uvBottomRight.get128();
		uint16_t minU = wpFloatToHalfBits(vgetq_lane_f32(uvMin, 0));
		uint16_t minV = wpFloatToHalfBits(vgetq_lane_f32(uvMin, 1));
		uint16_t maxU = wpFloatToHalfBits(vgetq_lane_f32(uvMax, 0));
		uint16_t maxV = wpFloatToHalfBits(vgetq_lane_f32(uvMax, 1));
		uint16_t *uvBuf = static_cast<uint16_t *>(
			g_guiLibVramAllocator->allocateAligned(4u, 16u));
		m_vtxCur->m_uvs = uvBuf;
		uvBuf[0] = minU;
		uvBuf[1] = minV;
		uvBuf[2] = minU;
		uvBuf[3] = maxV;
		uvBuf[4] = maxU;
		uvBuf[5] = maxV;
		uvBuf[6] = maxU;
		uvBuf[7] = minV;

		uint16_t *idxBuf = static_cast<uint16_t *>(
			g_guiLibVramAllocator->allocateAligned(4u, 14u));
		m_vtxCur->m_indexData = idxBuf;
		idxBuf[0] = 1u;
		idxBuf[1] = 4u;
		idxBuf[2] = 0x0504u;
		idxBuf[3] = 0u;
		idxBuf[4] = 1u;
		idxBuf[5] = 3u;
		idxBuf[6] = 2u;

		wpGuiVertexBufferBuild(m_vtxCur, static_cast<char>(m_geomType),
				       reinterpret_cast<int>(mat));

		m_boundsBox = static_cast<float *>(bxVFontPoolAlloc(0x80u, g_guiLibAllocator));
		m_boundsSphere = static_cast<float *>(bxVFontPoolAllocRaw(0x10u, g_guiLibAllocator));
		wpGuiNodeBoundsInit(reinterpret_cast<float32x4_t *>(m_boundsBox), &posMin, &posMax);

		float32x4_t diff = vsubq_f32(posMax, posMin);
		float dx = vgetq_lane_f32(diff, 0);
		float dy = vgetq_lane_f32(diff, 1);
		float dz = vgetq_lane_f32(diff, 2);
		float lenSq = dx * dx + dy * dy + dz * dz;
		float rad = (lenSq > 0.0f) ? (sqrtf(lenSq) * 0.5f) : 0.0f;
		float32x4_t center = vmulq_f32(vaddq_f32(posMin, posMax), vdupq_n_f32(0.5f));
		vst1q_f32(m_boundsSphere, center);
		m_boundsSphere[3] = rad;

		float *pivot = static_cast<float *>(bxVFontPoolAllocRaw(0x10u, g_guiLibAllocator));
		if (pivot != NULL) {
			pivot[0] = 0.0f;
			pivot[1] = 0.0f;
			pivot[2] = 1.0f;
			pivot[3] = 1.0f;
		}
		m_pivotVec = pivot;

		m_uvBasis0[0] = 1.0f; m_uvBasis0[1] = 0.0f; m_uvBasis0[2] = 0.0f; m_uvBasis0[3] = 0.0f;
		m_uvBasis1[0] = 0.0f; m_uvBasis1[1] = 1.0f; m_uvBasis1[2] = 0.0f; m_uvBasis1[3] = 0.0f;
		m_uvBasis2[0] = 0.0f; m_uvBasis2[1] = 0.0f; m_uvBasis2[2] = 1.0f; m_uvBasis2[3] = 0.0f;
		m_uvBasis3[0] = 0.0f; m_uvBasis3[1] = 0.0f; m_uvBasis3[2] = 0.0f; m_uvBasis3[3] = 1.0f;
		vst1q_f32(m_nodeBounds, vld1q_f32(m_boundsBox + 28));

		m_alphaFlag = static_cast<uint8_t>(
			wpGuiNodeCalcAlphaFlag(reinterpret_cast<const WpGuiNodeState *>(this)));
		wpGuiNodeUpdateFlags(reinterpret_cast<WpGuiNodeState *>(this));
	}

	virtual ~BxVFontCharNode()
	{
		g_guiLibVramAllocator->deallocate(
			const_cast<uint16_t *>(m_vtxArr->m_indexData));
		g_guiLibVramAllocator->deallocate(
			const_cast<uint16_t *>(m_vtxArr->m_uvs));
		g_guiLibVramAllocator->deallocate(
			const_cast<uint8_t *>(m_vtxArr->m_normals));
		g_guiLibVramAllocator->deallocate(
			const_cast<uint16_t *>(m_vtxArr->m_positions));
	}
};

/* 0x8112c61c */
BxVFontCharNode *bxVFontCharNodeInit(
	void *mem, void *mat, void *allMats, int offset,
	sce::Vectormath::Simd::Aos::Vector4 topLeft,
	sce::Vectormath::Simd::Aos::Vector4 bottomRight,
	sce::Vectormath::Simd::Aos::Vector4 uvTopLeft,
	sce::Vectormath::Simd::Aos::Vector4 uvBottomRight)
{
	(void)allMats;
	(void)offset;
	return new (mem) BxVFontCharNode(mat, topLeft, bottomRight, uvTopLeft, uvBottomRight);
}

/* 0x8112e59c */
__attribute__((noinline)) uint32_t wpGuiPackRgbe(float32x4_t color)
{
	float32x2_t maxXY = vpmax_f32(vget_low_f32(color),
				      vdup_lane_f32(vget_high_f32(color), 0));
	float maxComp = vget_lane_f32(vpmax_f32(maxXY, maxXY), 0);
	float expNorm = (maxComp - 1.0f) * 0.125f;
	expNorm = fmaxf(expNorm, 0.0f);
	expNorm = fminf(expNorm, 1.0f);
	float scale = 255.0f / (expNorm * 8.0f + 1.0f);
	uint32_t expByte = static_cast<uint32_t>(expNorm * 255.0f) & 0xFFu;
	float32x4_t scaled = vmulq_n_f32(color, scale);
	uint32_t r = static_cast<uint32_t>(vgetq_lane_f32(scaled, 0)) & 0xFFu;
	uint32_t g = static_cast<uint32_t>(vgetq_lane_f32(scaled, 1)) & 0xFFu;
	uint32_t b = static_cast<uint32_t>(vgetq_lane_f32(scaled, 2)) & 0xFFu;
	return r | (g << 8) | (b << 16) | (expByte << 24);
}

static inline float wpGuiReadHalfAsFloat(const uint16_t *p)
{
	__fp16 h;
	memcpy(&h, p, sizeof(h));
	return static_cast<float>(h);
}

struct WpGuiStreamReaderSimple {
	void *m_vtbl;
	uint8_t *m_cursor;
};

/* 0x8113a154 */
__attribute__((noinline)) static void wpGuiNodeMeshAllocShadow(void *sub)
{
	void *buf = bxVFontPoolAllocRaw(0x248u, g_guiLibAllocator);
	reinterpret_cast<void **>(sub)[0x114 / 4] = buf;
}

/* 0x8113a178 */
__attribute__((noinline)) static void wpGuiNodeMeshFreeShadow(void *sub)
{
	void *buf = reinterpret_cast<void **>(sub)[0x114 / 4];
	if (buf != NULL) {
		g_guiLibAllocator->deallocate(buf);
		reinterpret_cast<void **>(sub)[0x114 / 4] = NULL;
	}
}

/* Case 4: 0x81229674, size 0x378 */
struct WpGuiNodeMeshHolder : public WpGuiNodeBase2 {
	uint32_t m_meshRes0;       /* 0x324 */
	uint32_t m_meshParams[7];  /* 0x328 */
	uint32_t m_meshTail[11];   /* 0x344 */
	uint32_t m_meshTagA;       /* 0x370 */
	uint16_t m_meshTagB;       /* 0x374 */
	uint16_t m_meshAlign;      /* 0x376 */

	__attribute__((noinline)) WpGuiNodeMeshHolder()
		: WpGuiNodeBase2()
	{
		m_nodeType = 4u;
		m_meshTagB = 0u;
		m_meshParams[1] = 0x3F800000u; /* 1.0f @ 0x32C */
		m_meshParams[3] = 0x3F800000u; /* 1.0f @ 0x334 */
		m_meshParams[2] = 0x447A0000u; /* 1000.0f @ 0x330 */
		m_meshParams[4] = 0x447A0000u; /* 1000.0f @ 0x338 */
		m_meshParams[5] = 0x3F490FDBu; /* pi/4 @ 0x33C */
		m_meshParams[0] = 0x3F800000u; /* 1.0f @ 0x328 */
		m_meshTail[0] = 0x3F800000u;   /* 1.0f @ 0x344 */
		m_meshTail[1] = 0u;
		m_meshTail[2] = 0u;
		m_meshTail[3] = 0u;
		m_meshTail[4] = 0u;
		m_meshTail[5] = 0x3F800000u;   /* 1.0f @ 0x358 */
		m_meshTail[6] = 0x3DCCCCCDu;   /* 0.1f @ 0x35C */
		m_meshTail[7] = 0u;
		m_meshTail[8] = 0u;
		m_meshTail[9] = 0u;
		m_meshTail[10] = 0u;
		void *sub = bxVFontPoolAllocRaw(0x118u, g_guiLibAllocator);
		if (sub != NULL) {
			reinterpret_cast<uint32_t *>(sub)[0x110 / 4] = 0u;
			wpGuiNodeMeshAllocShadow(sub);
			reinterpret_cast<WpGuiNodeMeshHolder **>(sub)[0x100 / 4] = this;
		}
		m_meshRes0 = reinterpret_cast<uintptr_t>(sub);
	}
	__attribute__((noinline)) WpGuiNodeMeshHolder(const WpGuiNodeMeshHolder &src)
		: WpGuiNodeBase2(src)
	{
		memcpy(reinterpret_cast<uint8_t *>(this) + sizeof(void *),
		       reinterpret_cast<const uint8_t *>(&src) + sizeof(void *),
		       0x378u - sizeof(void *));
		void *sub = bxVFontPoolAllocRaw(0x118u, g_guiLibAllocator);
		if (sub != NULL) {
			reinterpret_cast<uint32_t *>(sub)[0x110 / 4] = 0u;
			wpGuiNodeMeshAllocShadow(sub);
			reinterpret_cast<WpGuiNodeMeshHolder **>(sub)[0x100 / 4] = this;
		}
		m_meshRes0 = reinterpret_cast<uintptr_t>(sub);
	}
	virtual ~WpGuiNodeMeshHolder()
	{
		void *sub = reinterpret_cast<void *>(m_meshRes0);
		if (sub != NULL) {
			wpGuiNodeMeshFreeShadow(sub);
			g_guiLibAllocator->deallocate(sub);
		}
	}
	__attribute__((noinline)) virtual void updateNode(void *streamPtr)
	{
		WpGuiStreamReaderSimple *stream = static_cast<WpGuiStreamReaderSimple *>(streamPtr);
		const uint16_t *words = reinterpret_cast<const uint16_t *>(stream->m_cursor);
		const uint32_t *dwords = reinterpret_cast<const uint32_t *>(stream->m_cursor);
		m_meshParams[0] = dwords[2];
		m_meshParams[1] = dwords[3];
		m_meshParams[2] = dwords[4];
		m_meshParams[3] = dwords[5];
		m_meshParams[4] = dwords[6];
		m_meshParams[5] = dwords[7];
		m_meshParams[6] = dwords[8];
		m_meshTagA = words[0];
		m_meshTagB = words[1];
		stream->m_cursor += 36u;
		m_nodeFlags |= 0x100u;
	}
};

/* Case 5: 0x81229690, size 0x458 */
struct WpGuiNodeEffect : public WpGuiNodeBase2 {
	int m_effectType;          /* 0x324 */
	uint16_t m_effectFlags;    /* 0x328 */
	uint16_t m_effectAlign;    /* 0x32A */
	uint32_t m_effectRes0;     /* 0x32C */
	float m_effectColorA[4];   /* 0x330 */
	float m_effectColorB[4];   /* 0x340 */
	uint8_t m_effectData[0x100]; /* 0x350 */
	void *m_effectBuf;         /* 0x450 */
	uint32_t m_effectAlign2;   /* 0x454 */

	__attribute__((noinline)) WpGuiNodeEffect()
		: WpGuiNodeBase2()
	{
		m_nodeType = 5u;
		m_effectType = 1;
		m_effectFlags = 0u;
		m_effectAlign = 0xFFFFu;
		for (int i = 0; i < 4; ++i) {
			m_effectColorA[i] = 0.0f;
			m_effectColorB[i] = 0.0f;
		}
		uint32_t *words = reinterpret_cast<uint32_t *>(m_effectData);
		words[0] = 0x3F800000u;  /* 1.0f */
		words[1] = 0x4CBEBC20u;  /* 1.0e8f */
		words[2] = 0x4CBEBC20u;
		words[3] = 0x4CBEBC20u;
		words[4] = 0xBF800000u;  /* -1.0f */
		words[5] = 0x4CBEBC20u;
		words[6] = 0x3F800000u;  /* 1.0f */
		words[7] = 0xC0000000u;  /* -2.0f */
		words[8] = 0x3F800000u;  /* 1.0f */
		words[9] = 0x3F800000u;  /* 1.0f */
		m_effectBuf = NULL;
	}
	__attribute__((noinline)) WpGuiNodeEffect(const WpGuiNodeEffect &src) : WpGuiNodeBase2(src)
	{
		memcpy(&m_effectType, &src.m_effectType, 0x458u - offsetof(WpGuiNodeEffect, m_effectType));
	}
	virtual ~WpGuiNodeEffect()
	{
		if (m_effectBuf != NULL) {
			g_guiLibAllocator->deallocate(m_effectBuf);
			m_effectBuf = NULL;
		}
	}
	__attribute__((noinline)) virtual void updateNode(void *streamPtr)
	{
		WpGuiStreamReaderSimple *stream = static_cast<WpGuiStreamReaderSimple *>(streamPtr);
		const uint8_t *b = stream->m_cursor;
		m_effectType = static_cast<int>(*reinterpret_cast<const int16_t *>(b));
		m_effectFlags = *reinterpret_cast<const uint16_t *>(b + 2);
		const float inv255 = 1.0f / 255.0f;
		m_effectColorA[0] = static_cast<float>(b[4]) * inv255;
		m_effectColorA[1] = static_cast<float>(b[5]) * inv255;
		m_effectColorA[2] = static_cast<float>(b[6]) * inv255;
		m_effectColorA[3] = static_cast<float>(b[7]) * inv255;
		m_effectColorB[0] = static_cast<float>(b[8]) * inv255;
		m_effectColorB[1] = static_cast<float>(b[9]) * inv255;
		m_effectColorB[2] = static_cast<float>(b[10]) * inv255;
		m_effectColorB[3] = static_cast<float>(b[11]) * inv255;
		stream->m_cursor += 12u;
	}
};

/* Case 6: 0x8122963C, size 0x340 */
struct WpGuiNodeLightFalloff : public WpGuiNodeBase2 {
	uint32_t m_lightRes;       /* 0x324 */
	float m_lightIntensity;    /* 0x328 */
	float m_lightScaled;       /* 0x32C */
	uint32_t m_lightColor;     /* 0x330 */
	uint32_t m_lightTail[3];   /* 0x334 */

	__attribute__((noinline)) WpGuiNodeLightFalloff()
		: WpGuiNodeBase2()
	{
		m_lightColor = 0u;
		m_nodeType = 6u;
		m_lightIntensity = 1.0f;
		m_lightTail[0] = 0u;
		m_lightTail[1] = 0u;
	}
	__attribute__((noinline)) WpGuiNodeLightFalloff(const WpGuiNodeLightFalloff &src) : WpGuiNodeBase2(src)
	{
		memcpy(&m_lightRes, &src.m_lightRes, 0x340u - offsetof(WpGuiNodeLightFalloff, m_lightRes));
	}
	virtual ~WpGuiNodeLightFalloff() {}
	__attribute__((noinline)) virtual void updateNode(void *streamPtr)
	{
		WpGuiStreamReaderSimple *stream = static_cast<WpGuiStreamReaderSimple *>(streamPtr);
		const float *f = reinterpret_cast<const float *>(stream->m_cursor);
		m_lightIntensity = *f;
		stream->m_cursor += 4u;
		m_lightScaled = powf(m_lightIntensity, 2.0f) * 0.8f;
		const uint16_t *h = reinterpret_cast<const uint16_t *>(stream->m_cursor);
		float32x4_t rgba = {
			wpGuiReadHalfAsFloat(&h[0]),
			wpGuiReadHalfAsFloat(&h[1]),
			wpGuiReadHalfAsFloat(&h[2]),
			wpGuiReadHalfAsFloat(&h[3])
		};
		stream->m_cursor += 8u;
		m_lightColor = wpGuiPackRgbe(vmulq_n_f32(rgba, 0.8f));
		m_nodeFlags |= 0x100u;
	}
};

/* Case 8: 0x81229658, size 0x330 */
struct WpGuiNodeSpriteIndex : public WpGuiNodeBase2 {
	uint32_t m_spriteMode;     /* 0x324 */
	float m_spriteBias;        /* 0x328 */
	uint32_t m_spriteFlags;    /* 0x32C */

	__attribute__((noinline)) WpGuiNodeSpriteIndex()
		: WpGuiNodeBase2()
	{
		m_spriteFlags = 0u;
		m_nodeType = 8u;
	}
	__attribute__((noinline)) WpGuiNodeSpriteIndex(const WpGuiNodeSpriteIndex &src) : WpGuiNodeBase2(src)
	{
		m_spriteMode = src.m_spriteMode;
		m_spriteBias = src.m_spriteBias;
		m_spriteFlags = src.m_spriteFlags;
	}
	virtual ~WpGuiNodeSpriteIndex() {}
	__attribute__((noinline)) virtual void updateNode(void *streamPtr)
	{
		WpGuiStreamReaderSimple *stream = static_cast<WpGuiStreamReaderSimple *>(streamPtr);
		const uint16_t *w = reinterpret_cast<const uint16_t *>(stream->m_cursor);
		m_spriteMode = w[0];
		m_spriteBias = static_cast<float>(static_cast<int16_t>(w[1])) * 0.0078125f;
		m_spriteFlags = *reinterpret_cast<const uint32_t *>(w + 2);
		stream->m_cursor += 8u;
	}
};

/* Case 12: 0x812296D8, size 0x380 */
struct WpGuiNodeCameraTarget : public WpGuiNodeBase2 {
	uint32_t m_camTargetMode;  /* 0x324 */
	float m_camTargetVec[4];   /* 0x328 */
	uint32_t m_camTargetTail[18]; /* 0x338 */

	__attribute__((noinline)) WpGuiNodeCameraTarget()
		: WpGuiNodeBase2()
	{
		m_nodeType = 12u;
		m_camTargetMode = 0u;
		m_camTargetVec[0] = 1.0f;
		m_camTargetVec[1] = 1.0f;
		m_camTargetVec[2] = 1.0f;
		m_camTargetVec[3] = 1.0f;
		m_camTargetTail[16] = static_cast<uint32_t>(-1);
	}
	__attribute__((noinline)) WpGuiNodeCameraTarget(const WpGuiNodeCameraTarget &src) : WpGuiNodeBase2(src)
	{
		memcpy(&m_camTargetMode, &src.m_camTargetMode,
		       0x380u - offsetof(WpGuiNodeCameraTarget, m_camTargetMode));
	}
	virtual ~WpGuiNodeCameraTarget() {}
	__attribute__((noinline)) virtual void updateNode(void *streamPtr)
	{
		WpGuiStreamReaderSimple *stream = static_cast<WpGuiStreamReaderSimple *>(streamPtr);
		const uint8_t *b = stream->m_cursor;
		m_camTargetMode = *reinterpret_cast<const uint16_t *>(b + 2);
		const float *f = reinterpret_cast<const float *>(b + 4);
		m_camTargetVec[0] = f[0];
		m_camTargetVec[1] = f[1];
		m_camTargetVec[2] = f[2];
		m_camTargetVec[3] = 0.0f;
		stream->m_cursor += 16u;
		m_nodeFlags |= 0x100u;
	}
	__attribute__((noinline))
	sce::Vectormath::Simd::Aos::Matrix4 calcCameraTargetMatrix() const
	{
		using namespace sce::Vectormath::Simd::Aos;
		if (m_camTargetMode != 0u)
			return Matrix4::identity();
		float sx = m_camTargetVec[0] * 0.5f;
		float sy = m_camTargetVec[1] * 0.5f;
		float sz = m_camTargetVec[2] * 0.5f;
		float invSx = 1.0f / sx;
		float invSy = 1.0f / sy;
		float invSz = 1.0f / sz;
		Matrix4 ortho(
			Vector4(invSx, 0.0f, 0.0f, 0.0f),
			Vector4(0.0f, invSy, 0.0f, 0.0f),
			Vector4(0.0f, 0.0f, invSz, 0.0f),
			Vector4(0.0f, 0.0f, -0.5f * m_camTargetVec[2] * invSz, 1.0f));
		const Matrix4 &world = *reinterpret_cast<const Matrix4 *>(
			reinterpret_cast<const uint8_t *>(this) + 0x48);
		return ortho * world;
	}
	virtual void updateMatrix()
	{
		WpGuiNodeBase2::updateMatrix();
		sce::Vectormath::Simd::Aos::Matrix4 m = calcCameraTargetMatrix();
		*reinterpret_cast<sce::Vectormath::Simd::Aos::Matrix4 *>(m_camTargetTail) = m;
	}
};

/* Case 14: 0x812296BC, size 0x350 */
struct WpGuiNodeLocator : public WpGuiNodeBase2 {
	uint32_t m_locRes[5];      /* 0x324 */
	float m_locOffset[4];      /* 0x338 */
	uint32_t m_locMode;        /* 0x348 */
	uint32_t m_locAlign;       /* 0x34C */

	__attribute__((noinline)) WpGuiNodeLocator()
		: WpGuiNodeBase2()
	{
		m_nodeType = 14u;
		m_locMode = 1u;
		m_locOffset[0] = 1.0f;
		m_locOffset[1] = 1.0f;
		m_locOffset[2] = 1.0f;
		m_locOffset[3] = 1.0f;
	}
	__attribute__((noinline)) WpGuiNodeLocator(const WpGuiNodeLocator &src) : WpGuiNodeBase2(src)
	{
		memcpy(&m_locRes[0], &src.m_locRes[0], 0x350u - offsetof(WpGuiNodeLocator, m_locRes));
	}
	virtual ~WpGuiNodeLocator() {}
	__attribute__((noinline)) virtual void updateNode(void *streamPtr)
	{
		WpGuiStreamReaderSimple *stream = static_cast<WpGuiStreamReaderSimple *>(streamPtr);
		const uint16_t *w = reinterpret_cast<const uint16_t *>(stream->m_cursor);
		m_locMode = w[0];
		const float *f = reinterpret_cast<const float *>(stream->m_cursor + 4);
		m_locOffset[0] = f[0];
		m_locOffset[1] = f[1];
		m_locOffset[2] = f[2];
		m_locOffset[3] = 0.0f;
		stream->m_cursor += 24u;
		if ((m_nodeFlags & 4u) == 0u) {
			float *copy = static_cast<float *>(bxVFontPoolAllocRaw(0x10u, g_guiLibAllocator));
			if (copy != NULL) {
				copy[0] = 0.0f;
				copy[1] = 0.0f;
				copy[2] = m_locOffset[0];
				copy[3] = 0.0f;
			}
			m_stateA = reinterpret_cast<uintptr_t>(copy);
		}
		m_nodeFlags |= 0x100u;
	}
	__attribute__((noinline)) void updateInvRowLengths()
	{
		float32x4_t row0 = vld1q_f32(reinterpret_cast<const float *>(this) + 2);
		float32x4_t row1 = vld1q_f32(reinterpret_cast<const float *>(this) + 6);
		float32x4_t row2 = vld1q_f32(reinterpret_cast<const float *>(this) + 10);
		float lenSq0 = vgetq_lane_f32(row0, 0) * vgetq_lane_f32(row0, 0) +
			       vgetq_lane_f32(row0, 1) * vgetq_lane_f32(row0, 1) +
			       vgetq_lane_f32(row0, 2) * vgetq_lane_f32(row0, 2);
		float lenSq1 = vgetq_lane_f32(row1, 0) * vgetq_lane_f32(row1, 0) +
			       vgetq_lane_f32(row1, 1) * vgetq_lane_f32(row1, 1) +
			       vgetq_lane_f32(row1, 2) * vgetq_lane_f32(row1, 2);
		float lenSq2 = vgetq_lane_f32(row2, 0) * vgetq_lane_f32(row2, 0) +
			       vgetq_lane_f32(row2, 1) * vgetq_lane_f32(row2, 1) +
			       vgetq_lane_f32(row2, 2) * vgetq_lane_f32(row2, 2);
		float32x4_t lens = { lenSq0, lenSq1, lenSq2, lenSq2 };
		float32x4_t est = vrecpeq_f32(lens);
		est = vmulq_f32(est, vrecpsq_f32(est, lens));
		est = vmulq_f32(est, vrecpsq_f32(est, lens));
		vst1q_f32(reinterpret_cast<float *>(reinterpret_cast<uint8_t *>(this) + 0x328), est);
	}
	virtual void updateMatrix()
	{
		WpGuiNodeBase2::updateMatrix();
		updateInvRowLengths();
	}
};

/* Case 7: 0x8122971C, size 0x360 */
struct WpGuiNodeJoint : public WpGuiNodeBase2 {
	float m_jointPos[3];       /* 0x324 */
	float m_jointParams[10];   /* 0x330 */
	float m_jointScale;        /* 0x358 */
	uint32_t m_jointAlign;     /* 0x35C */

	__attribute__((noinline)) WpGuiNodeJoint()
		: WpGuiNodeBase2()
	{
		m_nodeType = 7u;
		m_jointPos[0] = 1.0f;
		m_matDirty = 1u;
	}
	__attribute__((noinline)) WpGuiNodeJoint(const WpGuiNodeJoint &src) : WpGuiNodeBase2(src)
	{
		memcpy(&m_jointPos[0], &src.m_jointPos[0],
		       0x360u - offsetof(WpGuiNodeJoint, m_jointPos));
	}
	virtual ~WpGuiNodeJoint() {}
	__attribute__((noinline)) virtual void updateNode(void *streamPtr)
	{
		WpGuiStreamReaderSimple *stream = static_cast<WpGuiStreamReaderSimple *>(streamPtr);
		const uint16_t *h = reinterpret_cast<const uint16_t *>(stream->m_cursor);
		float jointScale = wpGuiReadHalfAsFloat(&h[1]);
		m_jointScale = jointScale;
		m_jointPos[0] = wpGuiReadHalfAsFloat(&h[0]);
		m_jointPos[1] = wpGuiReadHalfAsFloat(&h[2]);
		m_jointPos[2] = wpGuiReadHalfAsFloat(&h[3]);
		stream->m_cursor += 16u;
	}
	virtual void updateMatrix()
	{
		WpGuiNodeBase2::updateMatrix();
	}
};

/* 0x812296AC */
struct WpGuiCamAspectAux : public WpGuiMaterialBase {
	uint32_t m_auxFlag;
	float m_auxNear;
	uint32_t m_auxPad;
	WpGuiCamAspectAux() : m_auxFlag(0u), m_auxNear(0.1f), m_auxPad(0u) {}
	virtual ~WpGuiCamAspectAux() {}
};

/* Case 9: 0x81229738, size 0x398 */
struct WpGuiNodeCameraAspect : public WpGuiNodeBase2 {
	uint8_t m_camData[0x54];   /* 0x324 */
	uint32_t m_camMode;        /* 0x378 */
	uint32_t m_camFlags;       /* 0x37C */
	float m_camInvAspect;      /* 0x380 */
	uint32_t m_camExtra;       /* 0x384 */
	WpGuiCamAspectAux m_camAux; /* 0x388 */

	__attribute__((noinline)) WpGuiNodeCameraAspect()
		: WpGuiNodeBase2(), m_camAux()
	{
		m_camMode = 0u;
		m_nodeType = 9u;
		m_camFlags = 0x3F800000u;  /* 1.0f */
		m_camInvAspect = 0.0f;
		m_camExtra = 0u;
	}
	__attribute__((noinline)) WpGuiNodeCameraAspect(const WpGuiNodeCameraAspect &src) : WpGuiNodeBase2(src)
	{
		memcpy(&m_camData[0], &src.m_camData[0],
		       0x398u - offsetof(WpGuiNodeCameraAspect, m_camData));
	}
	virtual ~WpGuiNodeCameraAspect() {}
	__attribute__((noinline)) virtual void updateNode(void *streamPtr)
	{
		WpGuiStreamReaderSimple *stream = static_cast<WpGuiStreamReaderSimple *>(streamPtr);
		const uint16_t *w = reinterpret_cast<const uint16_t *>(stream->m_cursor);
		m_camMode = w[0];
		uint16_t hasExtra = w[1];
		m_camFlags = *reinterpret_cast<const uint32_t *>(w + 2);
		stream->m_cursor += 8u;
		if (hasExtra != 0u) {
			const float *f = reinterpret_cast<const float *>(stream->m_cursor);
			m_camInvAspect = 1.0f / f[0];
			m_camExtra = *reinterpret_cast<const uint32_t *>(f + 1);
			stream->m_cursor += 8u;
		}
	}
};

/* 0x81229770 */
struct WpGuiBlendLinkNode : public WpGuiMaterialBase {
	virtual ~WpGuiBlendLinkNode() {}
};

/* 0x81229780 */
struct WpGuiBlendLinkList : public WpGuiMaterialBase {
	WpGuiBlendLinkNode m_selfLink;
	uint32_t m_count;
	WpGuiMaterialBase *m_head;

	WpGuiBlendLinkList() : m_count(0), m_head(NULL) {}
	virtual ~WpGuiBlendLinkList()
	{
		WpGuiMaterialBase *cur = m_head;
		while (cur != NULL) {
			WpGuiMaterialBase *next = reinterpret_cast<WpGuiMaterialBase **>(cur)[2];
			delete cur;
			cur = next;
		}
		m_count = 0;
		m_head = NULL;
	}
};

/* Case 10: 0x81229754, size 0x3F0 */
struct WpGuiNodeBlendShape : public WpGuiNodeBase2 {
	uint8_t m_bsHead[0x24];    /* 0x324 */
	uint32_t m_bsIdxA;         /* 0x348 */
	uint32_t m_bsIdxB;         /* 0x34C */
	uint32_t m_bsIdxC;         /* 0x350 */
	uint32_t m_bsAlign;        /* 0x354 */
	float m_bsCenter[4];       /* 0x358 */
	uint8_t m_bsMid[0x08];     /* 0x368 */
	uint32_t m_bsTag;          /* 0x370 */
	float m_bsScaleX;          /* 0x374 */
	float m_bsScaleY;          /* 0x378 */
	float m_bsBias;            /* 0x37C */
	float m_bsGain;            /* 0x380 */
	uint8_t m_bsParams[0x48];  /* 0x384 */
	WpGuiBlendLinkList m_blendList; /* 0x3CC */
	uint32_t m_bsPostList;     /* 0x3DC */
	uint16_t m_bsMode;         /* 0x3E0 */
	uint16_t m_bsTail[7];      /* 0x3E2 */

	__attribute__((noinline)) WpGuiNodeBlendShape()
		: WpGuiNodeBase2()
	{
		m_nodeType = 10u;
	}
	__attribute__((noinline)) WpGuiNodeBlendShape(const WpGuiNodeBlendShape &src) : WpGuiNodeBase2(src)
	{
		memcpy(&m_bsHead[0], &src.m_bsHead[0],
		       0x3CCu - offsetof(WpGuiNodeBlendShape, m_bsHead));
		m_bsPostList = src.m_bsPostList;
		m_bsMode = src.m_bsMode;
		memcpy(m_bsTail, src.m_bsTail, sizeof(m_bsTail));
	}
	virtual ~WpGuiNodeBlendShape()
	{
		WpGuiMaterialBase *it = m_blendList.m_head;
		while (it != NULL) {
			WpGuiMaterialBase *item = reinterpret_cast<WpGuiMaterialBase **>(it)[3];
			if (item != NULL) {
				item->~WpGuiMaterialBase();
				g_guiLibAllocator->deallocate(item);
			}
			it = reinterpret_cast<WpGuiMaterialBase **>(it)[2];
		}
	}
	__attribute__((noinline)) virtual void updateNode(void *streamPtr)
	{
		WpGuiStreamReaderSimple *stream = static_cast<WpGuiStreamReaderSimple *>(streamPtr);
		const uint8_t *b = stream->m_cursor;
		m_bsIdxA = b[0];
		m_bsIdxB = b[1];
		m_bsIdxC = b[2];
		m_bsMode = *reinterpret_cast<const uint16_t *>(b + 4);
		const uint16_t *w = reinterpret_cast<const uint16_t *>(b + 8);
		m_bsCenter[0] = static_cast<float>(w[0]) * 0.5f;
		m_bsCenter[1] = static_cast<float>(w[1]) * 0.5f;
		m_bsCenter[2] = static_cast<float>(w[2]) * 0.5f;
		m_bsCenter[3] = 0.0f;
		m_bsBias = static_cast<float>(static_cast<int16_t>(w[3])) * 0.0625f;
		m_bsGain = static_cast<float>(w[4]) * 0.000015259022f;
		m_bsScaleX = static_cast<float>(static_cast<int16_t>(w[5])) * 0.00024414062f;
		m_bsScaleY = static_cast<float>(static_cast<int16_t>(w[6])) * 0.00024414062f;
		m_bsTag = b[22];
		stream->m_cursor += 23u;
	}
};

struct WpGuiNode;
extern void wpGuiSceneAppendNode(WpGuiNode *scene, WpGuiNode *node);
extern void wpGuiSceneUpdateMatrices(WpGuiNode *scene);
extern void wpGuiSceneUpdateInvMatrices(WpGuiNode *scene);

extern void *wpGuiAllocNodeShadowBuf(uint8_t *node);

/* 0x81135ac2 */
__attribute__((noinline)) void **wpGuiNodeCloneSubNodes(const BxVFontPanel *src, BxVFontPanel *dst)
{
	int16_t count = static_cast<int16_t>(src->m_nodeCount);
	void **out = static_cast<void **>(
		bxVFontPoolAlloc(static_cast<unsigned int>(count + 1) * 4u, g_guiLibAllocator));
	for (int i = 0; i < count; ++i) {
		WpGuiNodeBase2 *orig = reinterpret_cast<WpGuiNodeBase2 *>(src->m_nodes[i]);
		WpGuiNodeBase2 *copy = NULL;
		switch (orig->m_nodeType) {
		case 1: {
			void *mem = wpGuiAllocGfxObj(0x498u);
			if (mem != NULL) {
				copy = new (mem) WpGuiDrawableNode(*static_cast<WpGuiDrawableNode *>(orig));
			}
			WpGuiDrawableNode *origD = static_cast<WpGuiDrawableNode *>(orig);
			if (origD->m_materialData != NULL) {
				float *matCopy = static_cast<float *>(
					bxVFontPoolAllocRaw(0x10u, g_guiLibAllocator));
				static_cast<WpGuiDrawableNode *>(copy)->m_materialData = matCopy;
				vst1q_f32(matCopy, vld1q_f32(static_cast<const float *>(origD->m_materialData)));
			}
			break;
		}
		case 3: {
			void *mem = wpGuiAllocGfxObj(0x328u);
			if (mem != NULL)
				copy = new (mem) BxVFontRootNode(*static_cast<BxVFontRootNode *>(orig));
			break;
		}
		case 4: {
			void *mem = wpGuiAllocGfxObj(0x378u);
			if (mem != NULL)
				copy = new (mem) WpGuiNodeMeshHolder(*static_cast<WpGuiNodeMeshHolder *>(orig));
			break;
		}
		case 5: {
			void *mem = wpGuiAllocGfxObj(0x458u);
			if (mem != NULL)
				copy = new (mem) WpGuiNodeEffect(*static_cast<WpGuiNodeEffect *>(orig));
			if (static_cast<WpGuiNodeEffect *>(copy)->m_effectType == 2)
				wpGuiAllocNodeShadowBuf(reinterpret_cast<uint8_t *>(copy));
			break;
		}
		case 6: {
			void *mem = wpGuiAllocGfxObj(0x340u);
			if (mem != NULL)
				copy = new (mem) WpGuiNodeLightFalloff(*static_cast<WpGuiNodeLightFalloff *>(orig));
			break;
		}
		case 7: {
			void *mem = wpGuiAllocGfxObj(0x360u);
			if (mem != NULL)
				copy = new (mem) WpGuiNodeJoint(*static_cast<WpGuiNodeJoint *>(orig));
			break;
		}
		case 8: {
			void *mem = wpGuiAllocGfxObj(0x330u);
			if (mem != NULL)
				copy = new (mem) WpGuiNodeSpriteIndex(*static_cast<WpGuiNodeSpriteIndex *>(orig));
			break;
		}
		case 9: {
			void *mem = wpGuiAllocGfxObj(0x398u);
			if (mem != NULL)
				copy = new (mem) WpGuiNodeCameraAspect(*static_cast<WpGuiNodeCameraAspect *>(orig));
			break;
		}
		case 10: {
			void *mem = wpGuiAllocGfxObj(0x3F0u);
			if (mem != NULL)
				copy = new (mem) WpGuiNodeBlendShape(*static_cast<WpGuiNodeBlendShape *>(orig));
			break;
		}
		case 12: {
			void *mem = wpGuiAllocGfxObj(0x380u);
			if (mem != NULL)
				copy = new (mem) WpGuiNodeCameraTarget(*static_cast<WpGuiNodeCameraTarget *>(orig));
			break;
		}
		case 14: {
			void *mem = wpGuiAllocGfxObj(0x350u);
			if (mem != NULL)
				copy = new (mem) WpGuiNodeLocator(*static_cast<WpGuiNodeLocator *>(orig));
			break;
		}
		case 15: {
			void *mem = wpGuiAllocGfxObj(0x4A8u);
			if (mem != NULL) {
				copy = new (mem) WpGuiDrawableNode(*static_cast<WpGuiDrawableNode *>(orig));
				*reinterpret_cast<void **>(copy) = *reinterpret_cast<void *const *>(orig);
				uint32_t *dstWords = reinterpret_cast<uint32_t *>(copy);
				const uint32_t *srcWords = reinterpret_cast<const uint32_t *>(orig);
				dstWords[294] = srcWords[294];
				dstWords[295] = srcWords[295];
				dstWords[296] = srcWords[296];
			}
			WpGuiDrawableNode *origD = static_cast<WpGuiDrawableNode *>(orig);
			if (origD->m_materialData != NULL) {
				float *matCopy = static_cast<float *>(
					bxVFontPoolAllocRaw(0x10u, g_guiLibAllocator));
				static_cast<WpGuiDrawableNode *>(copy)->m_materialData = matCopy;
				vst1q_f32(matCopy, vld1q_f32(static_cast<const float *>(origD->m_materialData)));
			}
			break;
		}
		default:
			break;
		}
		copy->m_ownerPanel = reinterpret_cast<WpGuiPanelRef *>(dst);
		copy->m_extraPtrA = orig;
		out[i] = copy;
	}
	out[count] = NULL;
	return out;
}

/* 0x81135d30 */
__attribute__((noinline)) BxVFontPanel *wpSceneNodeCreate(
	void *mem, void *owner, WpGuiNode *srcPtr, int flags)
{
	BxVFontPanel *src = reinterpret_cast<BxVFontPanel *>(srcPtr);
	BxVFontPanel *dst = new (mem) BxVFontPanel(
		NULL, 0, NULL, 0, NULL);
	uint8_t *dstBytes = reinterpret_cast<uint8_t *>(dst);
	const uint8_t *srcBytes = reinterpret_cast<const uint8_t *>(src);

	memcpy(dstBytes + 0x004, srcBytes + 0x004, 0x180u);
	memcpy(dstBytes + 0x18C, srcBytes + 0x18C, 0x00Cu);
	memcpy(dstBytes + 0x1A0, srcBytes + 0x1A0, 0x08Cu);
	*reinterpret_cast<int *>(dstBytes + 0x128) = flags;
	*reinterpret_cast<void **>(dstBytes + 0x12C) = owner;
	*reinterpret_cast<uint32_t *>(dstBytes + 0x18C) = 0u;
	*reinterpret_cast<uint32_t *>(dstBytes + 0x190) = 0u;

	void **nodes = wpGuiNodeCloneSubNodes(src, dst);
	dst->m_nodes = nodes;
	int16_t count = *reinterpret_cast<const int16_t *>(srcBytes + 0x120);
	void *idxCopy = bxVFontPoolAlloc(static_cast<unsigned int>(count) * 6u, g_guiLibAllocator);
	memcpy(idxCopy, *reinterpret_cast<const void *const *>(srcBytes + 0x174),
	       static_cast<size_t>(count) * 6u);
	*reinterpret_cast<void **>(dstBytes + 0x174) = idxCopy;

	void *visA = bxVFontPoolAlloc(static_cast<unsigned int>(count), g_guiLibAllocator);
	memset(visA, 0, static_cast<size_t>(count));
	*reinterpret_cast<void **>(dstBytes + 0x178) = visA;

	void *visB = bxVFontPoolAlloc(static_cast<unsigned int>(count), g_guiLibAllocator);
	memset(visB, 0, static_cast<size_t>(count));
	*reinterpret_cast<void **>(dstBytes + 0x17C) = visB;

	if (*reinterpret_cast<const uint32_t *>(dstBytes + 0x1C8) != 0u) {
		uint16_t cap = *reinterpret_cast<const uint16_t *>(dstBytes + 0x1C4);
		int16_t *table = static_cast<int16_t *>(
			bxVFontPoolAlloc(static_cast<unsigned int>(cap + 1u) * 2u, g_guiLibAllocator));
		table[0] = -1;
		*reinterpret_cast<int16_t **>(dstBytes + 0x1CC) = table;
	}

	wpGuiSceneAppendNode(static_cast<WpGuiNode *>(owner), reinterpret_cast<WpGuiNode *>(dst));
	wpGuiSceneUpdateMatrices(reinterpret_cast<WpGuiNode *>(dst));
	wpGuiSceneUpdateInvMatrices(reinterpret_cast<WpGuiNode *>(dst));
	return dst;
}

/* 0x81131cd2 */
__attribute__((noinline)) void *bxVFontPanelInit(
	void *mem, const char *name, int faceCount,
	void *mats, int nodeCount, void **nodes, int flags, int extra)
{
	(void)flags;
	(void)extra;
	return new (mem) BxVFontPanel(name, faceCount, mats, nodeCount, nodes);
}

static const char *g_guiDefaultTexDir = "";

/* 0x811377c0 */
__attribute__((noinline))
WpGuiTexCacheEntry *wpGuiTexCacheEntryDestroy(WpGuiTexCacheEntry *entry)
{
	if (entry->m_name != NULL) {
		if (entry->m_prev != NULL) {
			entry->m_prev->m_next = entry->m_next;
		} else {
			g_guiTexCacheBuckets[wpGuiHashString(entry->m_name) & 0x1Fu] = entry->m_next;
		}
		if (entry->m_next != NULL)
			entry->m_next->m_prev = entry->m_prev;
		g_guiLibAllocator->deallocate(entry->m_name);
	}
	if (entry->m_data != NULL) {
		if (entry->m_loader != NULL) {
			entry->m_loader->release(entry->m_data);
		} else if (entry->m_allocator != NULL) {
			entry->m_allocator->deallocate(const_cast<void *>(entry->m_data));
		}
	}
	return entry;
}

/* 0x8113783e */
__attribute__((noinline))
WpGuiTexCacheEntry *wpGuiTexCacheLoad(const char *path, WpGuiTexLoader *loader)
{
	WpGuiTexCacheEntry *entry = static_cast<WpGuiTexCacheEntry *>(
		bxVFontPoolAlloc(sizeof(WpGuiTexCacheEntry), g_guiLibAllocator));
	if (entry != NULL) {
		if (path != NULL) {
			size_t len = strlen(path);
			char *copy = static_cast<char *>(g_guiLibAllocator->allocate(len + 1));
			strcpy(copy, path);
			entry->m_name = copy;
			unsigned int bucket = wpGuiHashString(copy) & 0x1Fu;
			entry->m_next = g_guiTexCacheBuckets[bucket];
			g_guiTexCacheBuckets[bucket] = entry;
			if (entry->m_next != NULL)
				entry->m_next->m_prev = entry;
		} else {
			entry->m_name = NULL;
			entry->m_next = NULL;
		}
		entry->m_prev = NULL;
		entry->m_refCount = 0;
		entry->m_data = NULL;
		entry->m_loader = NULL;
		entry->m_allocator = NULL;
	}
	WpGuiTexLoader *usedLoader = (loader != NULL) ? loader : g_guiDefaultTexLoader;
	const void *data = usedLoader->load(path, 0);
	entry->m_data = data;
	entry->m_loader = usedLoader;
	if (data != NULL)
		return entry;
	if (entry != NULL) {
		wpGuiTexCacheEntryDestroy(entry);
		g_guiLibAllocator->deallocate(entry);
	}
	return NULL;
}

/* 0x8113792e */
__attribute__((noinline))
int wpGuiTexLoadFile(WpGuiTexture *tex, const char *name, WpGuiTexLoader *loader, const char *dir)
{
	char fullPath[256];
	const char *baseDir = (dir != NULL) ? dir : g_guiDefaultTexDir;
	sprintf(fullPath, "%s%s.gxt", baseDir, name);
	WpGuiTexCacheEntry *entry = g_guiTexCacheBuckets[wpGuiHashString(fullPath) & 0x1Fu];
	while (entry != NULL && strcmp(fullPath, entry->m_name) != 0)
		entry = entry->m_next;
	tex->m_data = reinterpret_cast<const WpGuiTextureData *>(entry);
	if (entry != NULL) {
		printf("TEXTURE::Init:dup:[%s]\n", fullPath);
		entry->m_refCount++;
	} else {
		tex->m_data = reinterpret_cast<const WpGuiTextureData *>(
			wpGuiTexCacheLoad(fullPath, loader));
	}
	tex->m_scale = 1.0f;
	wpGuiTextureInit(tex);
	tex->m_valid = 1;
	sceGxmTextureSetUAddrModeSafe(&tex->m_gxmTexture, SCE_GXM_TEXTURE_ADDR_REPEAT);
	sceGxmTextureSetVAddrModeSafe(&tex->m_gxmTexture, SCE_GXM_TEXTURE_ADDR_REPEAT);
	if (tex->m_valid != 0) {
		sceGxmTextureSetMinFilter(&tex->m_gxmTexture, SCE_GXM_TEXTURE_FILTER_LINEAR);
		sceGxmTextureSetMagFilter(&tex->m_gxmTexture, SCE_GXM_TEXTURE_FILTER_LINEAR);
	}
	sceGxmTextureSetMipFilter(&tex->m_gxmTexture, SCE_GXM_TEXTURE_MIP_FILTER_ENABLED);
	return (tex->m_data != NULL) ? 0 : -1;
}

/* 0x81137a12 */
__attribute__((noinline))
int wpGuiTexObjInitCore(WpGuiTexture *tex, const char *name,
			const void *gxtData, WpMemAllocator *alloc)
{
	WpGuiTexCacheEntry *entry = static_cast<WpGuiTexCacheEntry *>(
		bxVFontPoolAllocRaw(sizeof(WpGuiTexCacheEntry), g_guiLibAllocator));
	if (entry != NULL) {
		if (name != NULL) {
			size_t len = strlen(name);
			char *nameCopy = static_cast<char *>(g_guiLibAllocator->allocate(len + 1));
			strcpy(nameCopy, name);
			entry->m_name = nameCopy;
			unsigned int bucket = wpGuiHashString(nameCopy) & 0x1Fu;
			entry->m_next = g_guiTexCacheBuckets[bucket];
			g_guiTexCacheBuckets[bucket] = entry;
			if (entry->m_next != NULL)
				entry->m_next->m_prev = entry;
		} else {
			entry->m_name = NULL;
			entry->m_next = NULL;
		}
		entry->m_prev = NULL;
		entry->m_refCount = 0;
		entry->m_loader = NULL;
		entry->m_data = const_cast<void *>(gxtData);
		entry->m_allocator = alloc;
	}
	tex->m_data = reinterpret_cast<const WpGuiTextureData *>(entry);
	tex->m_scale = 1.0f;
	wpGuiTextureInit(tex);
	tex->m_valid = 1;
	sceGxmTextureSetUAddrModeSafe(&tex->m_gxmTexture, SCE_GXM_TEXTURE_ADDR_REPEAT);
	sceGxmTextureSetVAddrModeSafe(&tex->m_gxmTexture, SCE_GXM_TEXTURE_ADDR_REPEAT);
	if (tex->m_valid != 0) {
		sceGxmTextureSetMinFilter(&tex->m_gxmTexture, SCE_GXM_TEXTURE_FILTER_LINEAR);
		sceGxmTextureSetMagFilter(&tex->m_gxmTexture, SCE_GXM_TEXTURE_FILTER_LINEAR);
	}
	sceGxmTextureSetMipFilter(&tex->m_gxmTexture, SCE_GXM_TEXTURE_MIP_FILTER_ENABLED);
	return (tex->m_data != NULL) ? 0 : -1;
}

/* 0x81137b1e */
__attribute__((noinline))
WpGuiTexture *wpGuiTexObjInit(WpGuiTexture *tex, const char *name,
			      const void *gxtData, WpMemAllocator *alloc)
{
	new (tex) WpGuiTexture();
	wpGuiTexObjInitCore(tex, name, gxtData, alloc);
	return tex;
}

/* 0x81137b3a */
__attribute__((noinline))
WpGuiTexture *wpGuiTexCreateFromName(WpGuiTexture *tex, const char *name,
				     WpGuiTexLoader *loader, const char *dir)
{
	new (tex) WpGuiTexture();
	wpGuiTexLoadFile(tex, name, loader, dir);
	return tex;
}

/* 0x81137b56 / 0x81137ba4 */
WpGuiTexture::~WpGuiTexture()
{
	WpGuiTexCacheEntry *entry =
		reinterpret_cast<WpGuiTexCacheEntry *>(const_cast<WpGuiTextureData *>(m_data));
	if (entry != NULL) {
		uint32_t prev = entry->m_refCount;
		entry->m_refCount = prev - 1;
		if (prev == 0) {
			wpGuiTexCacheEntryDestroy(entry);
			g_guiLibAllocator->deallocate(entry);
		}
	}
}

struct WpGuiVertexCopyStream {
	uint8_t *m_data;
	uint32_t m_unusedA;
	uint32_t m_unusedB;
	uint32_t m_count;
	uint32_t m_stride;
	uint32_t m_unusedC;
	uint32_t m_unusedD;
	uint32_t m_wordOffset;
};

/* 0x8113889c */
__attribute__((noinline))
WpGuiVertexCopyStream *wpGuiCopyIndexedInt16x3(WpGuiVertexCopyStream *stream,
					       const int16_t *src,
					       const int16_t *indices)
{
	uint8_t *dst = stream->m_data;
	uint32_t stride = stream->m_stride & 0xFFFFFFFCu;
	for (uint32_t i = 0; i < stream->m_count; ++i) {
		int idx = indices[i] * 3;
		int16_t *out = reinterpret_cast<int16_t *>(dst);
		out[0] = src[idx + 0];
		out[1] = src[idx + 1];
		out[2] = src[idx + 2];
		dst += stride;
	}
	return stream;
}

/* 0x811388e2 */
__attribute__((noinline))
WpGuiVertexCopyStream *wpGuiCopyIndexedSnorm8x3(WpGuiVertexCopyStream *stream,
						const int8_t *src,
						const int16_t *indices)
{
	uint8_t *dst = stream->m_data + stream->m_wordOffset * 4u;
	uint32_t stride = stream->m_stride & 0xFFFFFFFCu;
	for (uint32_t i = 0; i < stream->m_count; ++i) {
		int idx = indices[i] * 3;
		dst[0] = static_cast<uint8_t>(src[idx + 0] + 0x80);
		dst[1] = static_cast<uint8_t>(src[idx + 1] + 0x80);
		dst[2] = static_cast<uint8_t>(src[idx + 2] + 0x80);
		dst += stride;
	}
	return stream;
}

struct WpGuiFrustumPlanes {
	uint8_t m_header[0x1E8];
	sce::Vectormath::Simd::Aos::Vector4 m_planes[6];
};

struct WpGuiObb {
	sce::Vectormath::Simd::Aos::Matrix4 m_world;
	sce::Vectormath::Simd::Aos::Matrix3 m_transpose;
	sce::Vectormath::Simd::Aos::Vector4 m_halfExtents;
	float m_radius;
};

struct WpGuiPlane {
	sce::Vectormath::Simd::Aos::Vector4 m_point;
	sce::Vectormath::Simd::Aos::Vector4 m_normal;
};

/* 0x81138934 */
__attribute__((noinline))
uint32_t wpGuiFrustumCullSphere(const sce::Vectormath::Simd::Aos::Vector4 *sphere,
				const WpGuiFrustumPlanes *frustum)
{
	using namespace sce::Vectormath::Simd::Aos;
	Vector4 pt(sphere->getX(), sphere->getY(), sphere->getZ(), 1.0f);
	float radius = sphere->getW();
	uint32_t inside = 1u;
	float dist;

	dist = dot(frustum->m_planes[0], pt);
	if (dist > radius)
		return 2u;
	if (dist > -radius)
		inside = 0u;

	dist = dot(frustum->m_planes[1], pt);
	if (dist > radius)
		return 2u;
	if (dist > -radius)
		inside = 0u;

	dist = dot(frustum->m_planes[2], pt);
	if (dist > radius)
		return 2u;
	if (dist > -radius)
		inside = 0u;

	dist = dot(frustum->m_planes[3], pt);
	if (dist > radius)
		return 2u;
	if (dist > -radius)
		inside = 0u;

	dist = dot(frustum->m_planes[5], pt);
	if (dist > radius)
		return 2u;
	if (dist > -radius)
		inside = 0u;

	dist = dot(frustum->m_planes[4], pt);
	if (dist > radius)
		return 2u;
	if (dist > -radius)
		inside = 0u;

	return inside;
}

/* 0x81138a6e */
__attribute__((noinline))
uint32_t wpGuiFrustumCullNodeSphere(const uint8_t *node,
				    const sce::Vectormath::Simd::Aos::Matrix4 *world,
				    const WpGuiFrustumPlanes *frustum)
{
	using namespace sce::Vectormath::Simd::Aos;
	const Vector4 *localSphere = *reinterpret_cast<const Vector4 *const *>(node + 0x408);
	Vector4 worldCenter = (*world) * Point3(localSphere->getXYZ());
	Vector4 worldSphere(worldCenter.getX(), worldCenter.getY(), worldCenter.getZ(),
			    localSphere->getW());
	return wpGuiFrustumCullSphere(&worldSphere, frustum);
}

/* 0x81138ada */
__attribute__((noinline))
uint32_t wpGuiFrustumCullNode(uint8_t *node, const WpGuiFrustumPlanes *frustum)
{
	using namespace sce::Vectormath::Simd::Aos;
	float alpha = *reinterpret_cast<const float *>(node + 0x31C);
	uint16_t *cullState = reinterpret_cast<uint16_t *>(node + 0x2A4);
	uint8_t *culledFlag = node + 0x2A6;
	if (alpha <= 0.0f) {
		*cullState = 2u;
		*culledFlag = 1u;
		return 1u;
	}
	uint16_t nodeFlags = *reinterpret_cast<const uint16_t *>(node + 0x29C);
	if ((nodeFlags & 8u) != 0 || frustum == NULL) {
		*cullState = 1u;
		*culledFlag = 0u;
		return 0u;
	}
	if ((nodeFlags & 4u) != 0) {
		const Vector4 *sphere = *reinterpret_cast<const Vector4 *const *>(node + 0x284);
		const Matrix4 *world = reinterpret_cast<const Matrix4 *>(node + 0x08);
		Vector4 center = (*world) * Point3(sphere->getXYZ());
		Vector4 worldSphere(center.getX(), center.getY(), center.getZ(), sphere->getW());
		uint32_t res = wpGuiFrustumCullSphere(&worldSphere, frustum);
		*cullState = static_cast<uint16_t>(res);
		if (res != 0u) {
			uint32_t out = res & 2u;
			*culledFlag = static_cast<uint8_t>(out);
			return out;
		}
	} else {
		*cullState = 0u;
	}
	uint32_t nodeType = *reinterpret_cast<const uint32_t *>(node + 0x26C);
	uint16_t subKind = *reinterpret_cast<const uint16_t *>(node + 0x346);
	uint16_t drawFlags = *reinterpret_cast<const uint16_t *>(node + 0x348);
	const void *boundPtr = *reinterpret_cast<const void *const *>(node + 0x404);
	if ((nodeType == 1u || nodeType == 15u) && (subKind == 0u || subKind == 1u) &&
	    boundPtr != NULL && (drawFlags & 8u) != 0) {
		const Matrix4 *mat;
		if ((drawFlags & 4u) != 0) {
			const uint8_t *scene = *reinterpret_cast<const uint8_t *const *>(node + 0x27C);
			const uint8_t *const *nodes = *reinterpret_cast<const uint8_t *const *const *>(scene + 0x170);
			const uint8_t *meshDesc = *reinterpret_cast<const uint8_t *const *>(node + 0x418);
			int16_t boneIdx = **reinterpret_cast<const int16_t *const *>(meshDesc + 0x54);
			mat = reinterpret_cast<const Matrix4 *>(nodes[boneIdx] + 0x148);
		} else {
			mat = reinterpret_cast<const Matrix4 *>(node + 0x08);
		}
		uint32_t res = wpGuiFrustumCullNodeSphere(node, mat, frustum) & 2u;
		*culledFlag = static_cast<uint8_t>(res);
		return res;
	}
	*culledFlag = 0u;
	return 0u;
}

/* 0x81138ca0 */
__attribute__((noinline))
int wpGuiObbTestPlane(const WpGuiObb *obb, const WpGuiPlane *plane)
{
	using namespace sce::Vectormath::Simd::Aos;
	Vector3 localNormal = transpose(obb->m_world.getUpper3x3()) * plane->m_normal.getXYZ();
	Vector3 absProj = absPerElem(mulPerElem(localNormal, obb->m_halfExtents.getXYZ()));
	float radius = absProj.getX() + absProj.getY() + absProj.getZ();
	Vector3 delta = obb->m_world.getCol3().getXYZ() - plane->m_point.getXYZ();
	float dist = dot(plane->m_normal.getXYZ(), delta);
	if (dist > radius)
		return 1;
	if (-dist > radius)
		return 2;
	return 0;
}

/* 0x81138d8e */
__attribute__((noinline))
void wpGuiObbBuild(WpGuiObb *out, const sce::Vectormath::Simd::Aos::Matrix4 *world,
		   const sce::Vectormath::Simd::Aos::Vector4 *bounds,
		   const sce::Vectormath::Simd::Aos::Vector4 *sphere)
{
	using namespace sce::Vectormath::Simd::Aos;
	Vector3 center = sphere->getXYZ();
	Matrix4 xform(world->getUpper3x3(), ((*world) * Point3(center)).getXYZ());
	out->m_world = xform;
	out->m_transpose = transpose(xform.getUpper3x3());
	out->m_halfExtents = absPerElem(bounds[7] - bounds[0]) * 0.5f;
	out->m_radius = sphere->getW();
}

/* 0x81138e9c */
__attribute__((noinline))
uint32_t wpGuiObbCullNode(uint8_t *node, const WpGuiPlane *plane)
{
	using namespace sce::Vectormath::Simd::Aos;
	uint16_t nodeFlags = *reinterpret_cast<const uint16_t *>(node + 0x29C);
	uint16_t *cullState = reinterpret_cast<uint16_t *>(node + 0x2A4);
	uint8_t *culledFlag = node + 0x2A6;
	if ((nodeFlags & 4u) != 0) {
		WpGuiObb obb;
		wpGuiObbBuild(&obb,
			      reinterpret_cast<const Matrix4 *>(node + 0x08),
			      *reinterpret_cast<const Vector4 *const *>(node + 0x280),
			      *reinterpret_cast<const Vector4 *const *>(node + 0x284));
		int res = wpGuiObbTestPlane(&obb, plane);
		*cullState = static_cast<uint16_t>(res);
		if (res != 0) {
			uint32_t out = static_cast<uint32_t>(res) & 2u;
			*culledFlag = static_cast<uint8_t>(out);
			return out;
		}
	} else {
		*cullState = 0u;
	}
	uint32_t nodeType = *reinterpret_cast<const uint32_t *>(node + 0x26C);
	uint16_t subKind = *reinterpret_cast<const uint16_t *>(node + 0x346);
	const Vector4 *bounds = *reinterpret_cast<const Vector4 *const *>(node + 0x404);
	if ((nodeType == 1u || nodeType == 15u) && (subKind == 0u || subKind == 1u) &&
	    bounds != NULL) {
		Matrix4 mat;
		uint16_t drawFlags = *reinterpret_cast<const uint16_t *>(node + 0x348);
		if ((drawFlags & 4u) != 0) {
			const uint8_t *scene = *reinterpret_cast<const uint8_t *const *>(node + 0x27C);
			const uint8_t *const *nodes = *reinterpret_cast<const uint8_t *const *const *>(scene + 0x170);
			const uint8_t *meshDesc = *reinterpret_cast<const uint8_t *const *>(node + 0x418);
			int16_t boneIdx = **reinterpret_cast<const int16_t *const *>(meshDesc + 0x54);
			mat = *reinterpret_cast<const Matrix4 *>(nodes[boneIdx] + 0x148);
		} else {
			mat = *reinterpret_cast<const Matrix4 *>(node + 0x08);
		}
		WpGuiObb obb;
		wpGuiObbBuild(&obb, &mat, bounds,
			      *reinterpret_cast<const Vector4 *const *>(node + 0x408));
		uint32_t res = static_cast<uint32_t>(wpGuiObbTestPlane(&obb, plane)) & 2u;
		*culledFlag = static_cast<uint8_t>(res);
		return res;
	}
	*culledFlag = 0u;
	return 0u;
}

/* 0x81138fd0 */
__attribute__((noinline))
uint32_t wpGuiAabbContainsTransformedPoint(const sce::Vectormath::Simd::Aos::Vector4 *bounds,
					   const sce::Vectormath::Simd::Aos::Matrix4 *mat,
					   const sce::Vectormath::Simd::Aos::Vector4 *pt,
					   float pad)
{
	using namespace sce::Vectormath::Simd::Aos;
	Vector4 padVec(pad, pad, pad, pad);
	Vector4 minPt = minPerElem(bounds[0], bounds[7]) - padVec;
	Vector4 maxPt = maxPerElem(bounds[0], bounds[7]) + padVec;
	Vector4 xformed = (*mat) * Point3(pt->getXYZ());
	if (xformed.getX() > minPt.getX() && xformed.getY() > minPt.getY() &&
	    xformed.getZ() > minPt.getZ() && xformed.getX() < maxPt.getX() &&
	    xformed.getY() < maxPt.getY() && xformed.getZ() < maxPt.getZ())
		return 0u;
	return 2u;
}

/* 0x81139076 */
__attribute__((noinline))
bool wpGuiClipBoxContainsPoint(const uint8_t *node,
			       const sce::Vectormath::Simd::Aos::Vector4 *pt)
{
	using namespace sce::Vectormath::Simd::Aos;
	const Matrix4 *invMat = reinterpret_cast<const Matrix4 *>(node + 0x338);
	Vector4 local = (*invMat) * Point3(pt->getXYZ());
	Vector4 absLocal = absPerElem(local);
	return absLocal.getX() <= 1.0f && absLocal.getY() <= 1.0f && absLocal.getZ() <= 1.0f;
}

/* 0x811390e4 */
__attribute__((noinline))
int wpGuiClipBoxContainsChain(const uint8_t *node,
			      const sce::Vectormath::Simd::Aos::Vector4 *pt)
{
	if (wpGuiClipBoxContainsPoint(node, pt))
		return 1;
	int parentIdx = *reinterpret_cast<const int *>(node + 0x378);
	if (parentIdx < 0)
		return 0;
	const uint8_t *scene = *reinterpret_cast<const uint8_t *const *>(node + 0x27C);
	const uint8_t *const *nodes = *reinterpret_cast<const uint8_t *const *const *>(scene + 0x170);
	return wpGuiClipBoxContainsChain(nodes[parentIdx], pt);
}

/* 0x811393f6 */
__attribute__((noinline))
void *wpGuiAllocNodeShadowBuf(uint8_t *node)
{
	void *buf = bxVFontPoolAllocRaw(0x248u, g_guiLibAllocator);
	*reinterpret_cast<void **>(node + 0x450) = (buf != NULL) ? buf : NULL;
	return buf;
}

struct WpGuiFrustum {
	sce::Vectormath::Simd::Aos::Matrix4 m_world;       /* 0x00 */
	sce::Vectormath::Simd::Aos::Vector4 m_fovScale;    /* 0x40 */
	float m_rangeMin;                                  /* 0x50 */
	float m_rangeMax;                                  /* 0x54 */
	sce::Vectormath::Simd::Aos::Vector4 m_localPt[4];  /* 0x58 */
	sce::Vectormath::Simd::Aos::Vector4 m_localDir[4]; /* 0x98 */
	sce::Vectormath::Simd::Aos::Vector4 m_localNrm[4]; /* 0xD8 */
	sce::Vectormath::Simd::Aos::Vector4 m_worldPt[5];  /* 0x118 */
	sce::Vectormath::Simd::Aos::Vector4 m_worldDir[4]; /* 0x168 */
	sce::Vectormath::Simd::Aos::Vector4 m_worldNrm[4]; /* 0x1A8 */
	sce::Vectormath::Simd::Aos::Vector4 m_planes[6];   /* 0x1E8 */
};

/* 0x8113941a */
__attribute__((noinline))
void wpGuiFrustumUpdatePlanes(WpGuiFrustum *f)
{
	using namespace sce::Vectormath::Simd::Aos;
	const Matrix4 &m = f->m_world;
	Vector4 col0 = m.getCol0();
	Vector4 col1 = m.getCol1();
	Vector4 col2 = m.getCol2();
	Vector4 col3 = m.getCol3();

	Vector4 pt0 = col0 * f->m_localPt[0].getX() + col1 * f->m_localPt[0].getY() +
		      col2 * f->m_localPt[0].getZ() + col3;
	Vector4 pt1 = col0 * f->m_localPt[1].getX() + col1 * f->m_localPt[1].getY() +
		      col2 * f->m_localPt[1].getZ() + col3;
	Vector4 pt2 = col0 * f->m_localPt[2].getX() + col1 * f->m_localPt[2].getY() +
		      col2 * f->m_localPt[2].getZ() + col3;
	Vector4 pt3 = col0 * f->m_localPt[3].getX() + col1 * f->m_localPt[3].getY() +
		      col2 * f->m_localPt[3].getZ() + col3;

	f->m_worldPt[0] = col3;
	f->m_worldPt[1] = pt0;
	f->m_worldPt[2] = pt1;
	f->m_worldPt[3] = pt2;
	f->m_worldPt[4] = pt3;

	Vector4 nrm0 = col0 * f->m_localNrm[0].getX() + col1 * f->m_localNrm[0].getY() +
		       col2 * f->m_localNrm[0].getZ();
	Vector4 nrm1 = col0 * f->m_localNrm[1].getX() + col1 * f->m_localNrm[1].getY() +
		       col2 * f->m_localNrm[1].getZ();
	Vector4 nrm2 = col0 * f->m_localNrm[2].getX() + col1 * f->m_localNrm[2].getY() +
		       col2 * f->m_localNrm[2].getZ();
	Vector4 nrm3 = col0 * f->m_localNrm[3].getX() + col1 * f->m_localNrm[3].getY() +
		       col2 * f->m_localNrm[3].getZ();

	f->m_worldNrm[0] = nrm0;
	f->m_worldNrm[1] = nrm1;
	f->m_worldNrm[2] = nrm2;
	f->m_worldNrm[3] = nrm3;

	Vector3 fwd = col2.getXYZ();
	Vector3 negFwd = -fwd;
	f->m_planes[0] = Vector4(fwd, -dot(fwd, col3.getXYZ()));
	f->m_planes[1] = Vector4(negFwd, -dot(negFwd, pt0.getXYZ()));
	f->m_planes[2] = Vector4(nrm0.getXYZ(), -dot(nrm0.getXYZ(), pt1.getXYZ()));
	f->m_planes[3] = Vector4(nrm1.getXYZ(), -dot(nrm1.getXYZ(), pt0.getXYZ()));
	f->m_planes[4] = Vector4(nrm2.getXYZ(), -dot(nrm2.getXYZ(), pt2.getXYZ()));
	f->m_planes[5] = Vector4(nrm3.getXYZ(), -dot(nrm3.getXYZ(), pt0.getXYZ()));

	f->m_worldDir[0] = col0 * f->m_localDir[0].getX() +
			   col1 * f->m_localDir[0].getY() +
			   col2 * f->m_localDir[0].getZ();
	f->m_worldDir[1] = col0 * f->m_localDir[1].getX() +
			   col1 * f->m_localDir[1].getY() +
			   col2 * f->m_localDir[1].getZ();
	f->m_worldDir[2] = col0 * f->m_localDir[2].getX() +
			   col1 * f->m_localDir[2].getY() +
			   col2 * f->m_localDir[2].getZ();
	f->m_worldDir[3] = col0 * f->m_localDir[3].getX() +
			   col1 * f->m_localDir[3].getY() +
			   col2 * f->m_localDir[3].getZ();
}

/* 0x8113979a */
__attribute__((noinline))
void wpGuiFrustumBuildLocal(WpGuiFrustum *f)
{
	using namespace sce::Vectormath::Simd::Aos;
	Vector4 base = f->m_fovScale;
	Vector4 pt0 = base;
	Vector4 pt1(base.getX() * -1.0f, base.getY(), base.getZ(), base.getW());
	Vector4 pt2(base.getX(), base.getY() * -1.0f, base.getZ(), base.getW());
	Vector4 pt3(base.getX() * -1.0f, base.getY() * -1.0f, base.getZ(), base.getW());

	f->m_localPt[0] = pt0;
	f->m_localPt[1] = pt1;
	f->m_localPt[2] = pt2;
	f->m_localPt[3] = pt3;

	Vector3 dir0 = normalize(Vector3(pt0.getXYZ()));
	Vector3 dir1 = normalize(Vector3(pt1.getXYZ()));
	Vector3 dir2 = normalize(Vector3(pt2.getXYZ()));
	Vector3 dir3 = normalize(Vector3(pt3.getXYZ()));

	f->m_localDir[0] = Vector4(dir0, 0.0f);
	f->m_localDir[1] = Vector4(dir1, 0.0f);
	f->m_localDir[2] = Vector4(dir2, 0.0f);
	f->m_localDir[3] = Vector4(dir3, 0.0f);

	f->m_localNrm[0] = Vector4(normalize(cross(dir1, dir0)), 0.0f);
	f->m_localNrm[1] = Vector4(normalize(cross(dir0, dir2)), 0.0f);
	f->m_localNrm[2] = Vector4(normalize(cross(dir2, dir3)), 0.0f);
	f->m_localNrm[3] = Vector4(normalize(cross(dir3, dir1)), 0.0f);
}

/* 0x81139b26 */
__attribute__((noinline))
void wpGuiCameraUpdateFrustum(uint8_t *node)
{
	using namespace sce::Vectormath::Simd::Aos;
	WpGuiFrustum *f = *reinterpret_cast<WpGuiFrustum **>(node + 0x450);
	if (f == NULL)
		return;
	f->m_world = *reinterpret_cast<const Matrix4 *>(node + 0x08);
	float halfFov = *reinterpret_cast<const float *>(node + 0x368) * 0.5f;
	float aspect = *reinterpret_cast<const float *>(node + 0x364);
	float tanHalf = vget_lane_f32(sce_vectormath_tanf2(vdup_n_f32(halfFov)), 0);
	float scaled = aspect * tanHalf;
	f->m_fovScale = Vector4(scaled, scaled, -aspect, 0.0f);
	wpGuiFrustumBuildLocal(f);
	wpGuiFrustumUpdatePlanes(f);
}

/* 0x81139c94 */
__attribute__((noinline))
void wpGuiFreeNodeShadowBuf(uint8_t *node)
{
	void *buf = *reinterpret_cast<void **>(node + 0x450);
	if (buf != NULL) {
		g_guiLibAllocator->deallocate(buf);
		*reinterpret_cast<void **>(node + 0x450) = NULL;
	}
}

/* 0x81139cbe */
__attribute__((noinline))
void wpGuiNodeSetRootClipParent(uint8_t *node, int parentIdx)
{
	int cur = *reinterpret_cast<const int *>(node + 0x378);
	while (cur >= 0) {
		const uint8_t *scene = *reinterpret_cast<const uint8_t *const *>(node + 0x27C);
		uint8_t *const *nodes = *reinterpret_cast<uint8_t *const *const *>(scene + 0x170);
		node = nodes[cur];
		cur = *reinterpret_cast<const int *>(node + 0x378);
	}
	*reinterpret_cast<int *>(node + 0x378) = parentIdx;
}

/* 0x81139ee4 */
__attribute__((noinline))
void wpGuiSceneFrustumCullRange(uint8_t *scene, const WpGuiFrustumPlanes *frustum,
				int start, int count)
{
	int end = start + count;
	uint8_t *const *nodes = *reinterpret_cast<uint8_t *const *const *>(scene + 0x170);
	uint8_t *cullFlags = *reinterpret_cast<uint8_t **>(scene + 0x178);
	for (int i = start; i < end; ) {
		uint8_t *node = nodes[i];
		wpGuiFrustumCullNode(node, frustum);
		cullFlags[i] = node[0x2A6];
		int next = i + 1;
		uint16_t nodeFlags = *reinterpret_cast<const uint16_t *>(node + 0x29C);
		uint16_t cullState = *reinterpret_cast<const uint16_t *>(node + 0x2A4);
		uint16_t childCount = *reinterpret_cast<const uint16_t *>(node + 0x2A2);
		if (((nodeFlags & 0x80u) != 0 || cullState != 0u) && childCount != 0u) {
			memset(cullFlags + i + 1, node[0x2A6], childCount);
			int subEnd = i + childCount + 1;
			for (int j = next; j < subEnd; ++j) {
				uint8_t *child = nodes[j];
				if (*reinterpret_cast<const uint32_t *>(child + 0x288) != 0u) {
					uint16_t subCount = *reinterpret_cast<const uint16_t *>(child + 0x2A2);
					int innerEnd = j + subCount + 1;
					for (int k = j; k < innerEnd; ) {
						uint8_t *inner = nodes[k];
						wpGuiFrustumCullNode(inner, frustum);
						cullFlags[k] = inner[0x2A6];
						uint16_t innerFlags = *reinterpret_cast<const uint16_t *>(inner + 0x29C);
						uint16_t innerState = *reinterpret_cast<const uint16_t *>(inner + 0x2A4);
						uint16_t innerCount = *reinterpret_cast<const uint16_t *>(inner + 0x2A2);
						if (((innerFlags & 0x80u) != 0 || innerState != 0u) && innerCount != 0u) {
							memset(cullFlags + k + 1, inner[0x2A6], innerCount);
							k += innerCount;
						}
						++k;
					}
					j += subCount;
				}
			}
			next = subEnd;
		}
		i = next;
	}
}

struct WpGuiRandWalk {
	uint32_t m_mode;
	float m_value;
	float m_rate;
};

extern "C" int rand(void);
extern "C" float floorf(float x);
extern "C" float fmaxf(float x, float y);
extern void wpGuiEmitterSpawnOne(uint8_t *emitter);
extern void wpGuiAnimPlayerDestroy(void *anim);
extern int wpGuiAnimPlayerStep(void *anim, int frame, void *owner);

/* 0x811354a0 */
__attribute__((noinline))
float wpGuiRandSigned(void)
{
	const float kScale = 2.0f / 65534.0f;
	return static_cast<float>(static_cast<int>(static_cast<uint16_t>(rand()))) * kScale - 1.0f;
}

/* 0x811354c6 */
__attribute__((noinline))
float wpGuiRandWalkStep(WpGuiRandWalk *walk)
{
	float target = wpGuiRandSigned();
	float next = walk->m_value + (target - walk->m_value) * walk->m_rate;
	if (next > 1.0f)
		next = 1.0f;
	if (next < -1.0f)
		next = -1.0f;
	walk->m_value = next;
	return next;
}

/* 0x81135544 */
__attribute__((noinline))
float wpGuiRandUnit(void)
{
	const float kScale = 1.0f / 65535.0f;
	return static_cast<float>(static_cast<int>(static_cast<uint16_t>(rand()))) * kScale;
}

/* 0x81135564 */
__attribute__((noinline))
sce::Vectormath::Simd::Aos::Vector3 wpGuiRandUnitVec(void)
{
	using namespace sce::Vectormath::Simd::Aos;
	float x = wpGuiRandSigned();
	float y = wpGuiRandSigned();
	float z = wpGuiRandSigned();
	return normalize(Vector3(x, y, z));
}

/* 0x81134808 */
__attribute__((noinline))
void wpGuiEmitterSpawnStep(uint8_t *emitter)
{
	float rate = *reinterpret_cast<const float *>(emitter + 0x3E4);
	if (rate > 0.0f) {
		float base = floorf(rate);
		int count = static_cast<int>(base);
		if (wpGuiRandUnit() < (rate - base))
			++count;
		for (int i = 0; i < count; ++i)
			wpGuiEmitterSpawnOne(emitter);
	}
}

struct WpGuiParticleLink {
	void *m_vtable;
	WpGuiParticleLink *m_prev;
	WpGuiParticleLink *m_next;
	uint8_t *m_particle;
};

struct WpGuiParticleVtbl {
	void *m_dtor1;
	void *m_dtor0;
	void *m_updateNode;
	void (*m_updateMatrix)(uint8_t *self, float dt);
	void *m_calcDepth;
	void *m_queueDraw;
	void *m_draw;
	void *m_drawDepth;
	void (*m_step)(uint8_t *self, void *scene, float dt);
};

/* 0x81134862 */
__attribute__((noinline))
void wpGuiEmitterUpdate(uint8_t *emitter, void *scene, float dt)
{
	int ageStep = static_cast<int>(dt * 80.0f);
	int maxAge = *reinterpret_cast<const int *>(emitter + 0x398);
	WpGuiParticleLink *link = *reinterpret_cast<WpGuiParticleLink *const *>(emitter + 0x3D8);
	while (link != NULL) {
		uint8_t *pt = link->m_particle;
		int *age = reinterpret_cast<int *>(pt + 0x374);
		if (*age < maxAge) {
			WpGuiParticleVtbl *vt = *reinterpret_cast<WpGuiParticleVtbl *const *>(pt);
			vt->m_step(pt, scene, dt);
			vt = *reinterpret_cast<WpGuiParticleVtbl *const *>(pt);
			vt->m_updateMatrix(pt, dt);
			*age += ageStep;
		} else {
			pt[0x384] = 0u;
		}
		link = link->m_next;
	}
}

/* 0x8112aa60 */
__attribute__((noinline))
bool wpGuiColliderTestSphere(const uint8_t *node,
			     const sce::Vectormath::Simd::Aos::Vector4 *sphere)
{
	using namespace sce::Vectormath::Simd::Aos;
	const Matrix4 *invMat = reinterpret_cast<const Matrix4 *>(node + 0x48);
	const Vector4 *bounds = *reinterpret_cast<const Vector4 *const *>(node + 0x284);
	Vector3 localPos = ((*invMat) * Point3(sphere->getXYZ())).getXYZ();
	float dist = length(localPos - bounds->getXYZ());
	return dist <= (sphere->getW() + bounds->getW());
}

/* 0x8112ab36 */
__attribute__((noinline))
int wpGuiColliderResolveSphere(const uint8_t *node,
			       sce::Vectormath::Simd::Aos::Vector4 *outPush,
			       const sce::Vectormath::Simd::Aos::Vector4 *sphere)
{
	using namespace sce::Vectormath::Simd::Aos;
	const Matrix4 *world = reinterpret_cast<const Matrix4 *>(node + 0x08);
	const Matrix4 *invMat = reinterpret_cast<const Matrix4 *>(node + 0x48);
	Vector3 local = ((*invMat) * Point3(sphere->getXYZ())).getXYZ();
	float radius = sphere->getW();
	uint32_t kind = *reinterpret_cast<const uint32_t *>(node + 0x348);
	const Vector4 *extents = reinterpret_cast<const Vector4 *>(node + 0x338);
	if (kind == 0u) {
		float pen = local.getZ() - radius;
		if (pen < 0.0f) {
			Vector3 absLocal = absPerElem(local) - extents->getXYZ();
			if (absLocal.getX() < 0.0f && absLocal.getY() < 0.0f &&
			    (pen + 4.0f * radius) > 0.0f) {
				*outPush = world->getCol2() * (-pen);
				return 1;
			}
		}
	} else if (kind == 1u) {
		float dist = length(local);
		float sep = dist - radius;
		if (sep < 0.0f)
			sep = 0.0f;
		float colR = extents->getX();
		if (sep < colR) {
			const Vector4 *scale = reinterpret_cast<const Vector4 *>(node + 0x328);
			Vector3 dir = mulPerElem(normalize(local), scale->getXYZ());
			Vector3 pushLocal = normalize(dir) * (colR - sep);
			*outPush = Vector4(world->getUpper3x3() * pushLocal, 0.0f);
			return 1;
		}
	}
	return 0;
}

/* 0x8112ad38 */
__attribute__((noinline))
void wpGuiForceFieldUpdate(uint8_t *node)
{
	using namespace sce::Vectormath::Simd::Aos;
	float strength = *reinterpret_cast<const float *>(node + 0x37C);
	float scale = 0.129f;
	if (*reinterpret_cast<const uint32_t *>(node + 0x378) != 0u) {
		wpGuiRandWalkStep(reinterpret_cast<WpGuiRandWalk *>(node + 0x388));
		float rangeX = *reinterpret_cast<const float *>(node + 0x380);
		float rangeZ = *reinterpret_cast<const float *>(node + 0x384);
		Matrix4 basis(Vector4(rangeX, 0.0f, 0.0f, 0.0f),
			      Vector4(0.0f, rangeX, 0.0f, 0.0f),
			      Vector4(0.0f, 0.0f, rangeZ, 0.0f),
			      Vector4(0.0f, 0.0f, 0.0f, 1.0f));
		const Matrix4 *invMat = reinterpret_cast<const Matrix4 *>(node + 0x48);
		*reinterpret_cast<Matrix4 *>(node + 0x338) = basis * (*invMat);
		scale = strength + 1.0f;
	}
	const Vector4 *dir = reinterpret_cast<const Vector4 *>(node + 0x28);
	*reinterpret_cast<Vector4 *>(node + 0x328) = (*dir) * (strength * scale);
}

struct WpGuiTransformData;
extern sce::Vectormath::Simd::Aos::Matrix4 wpGuiTransformToMatrix(const WpGuiTransformData *tr);

/* 0x81139124 */
__attribute__((noinline))
void wpGuiNodeUpdateLights(uint8_t *node, const void *unusedCtx)
{
	using namespace sce::Vectormath::Simd::Aos;
	(void)unusedCtx;
	const Vector4 *sphere = *reinterpret_cast<const Vector4 *const *>(node + 0x408);
	const Matrix4 *world;
	const Matrix4 *invMat;
	Matrix4 localInv;
	const uint8_t *scene = *reinterpret_cast<const uint8_t *const *>(node + 0x27C);
	if ((*reinterpret_cast<const uint16_t *>(node + 0x348) & 4u) != 0u) {
		const uint8_t *const *nodes =
			*reinterpret_cast<const uint8_t *const *const *>(scene + 0x170);
		const uint8_t *meshDesc = *reinterpret_cast<const uint8_t *const *>(node + 0x418);
		int16_t boneIdx = **reinterpret_cast<const int16_t *const *>(meshDesc + 0x54);
		world = reinterpret_cast<const Matrix4 *>(nodes[boneIdx] + 0x148);
		localInv = Matrix4(orthoInverse(Transform3(world->getUpper3x3(),
							   world->getCol3().getXYZ())));
		invMat = &localInv;
	} else {
		world = reinterpret_cast<const Matrix4 *>(node + 0x08);
		invMat = reinterpret_cast<const Matrix4 *>(node + 0x48);
	}

	Vector4 worldCenter = (*world) * Point3(sphere->getXYZ());
	const uint8_t *owner = *reinterpret_cast<const uint8_t *const *>(scene + 0x12C);
	uint8_t *const *lightCtx = *reinterpret_cast<uint8_t *const *const *>(owner + 0xB0);

	uint8_t *const *zonePtr = lightCtx + 0x80;
	for (uint8_t *zone = *zonePtr; zone != NULL; zone = *++zonePtr) {
		int16_t clipIdx = *reinterpret_cast<const int16_t *>(zone + 0x32A);
		if (clipIdx < 0) {
			*reinterpret_cast<uint8_t **>(node + 0x424) = zone;
		} else {
			const uint8_t *zScene = *reinterpret_cast<const uint8_t *const *>(zone + 0x27C);
			const uint8_t *const *zNodes =
				*reinterpret_cast<const uint8_t *const *const *>(zScene + 0x170);
			if (wpGuiClipBoxContainsChain(zNodes[clipIdx], &worldCenter) != 0) {
				*reinterpret_cast<uint8_t **>(node + 0x424) = zone;
				break;
			}
		}
	}

	uint8_t **outLights = reinterpret_cast<uint8_t **>(node + 0x428);
	int count = 0;
	for (uint8_t *const *lp = lightCtx; *lp != NULL; ++lp) {
		uint8_t *light = *lp;
		uint32_t kind = *reinterpret_cast<const uint32_t *>(light + 0x324);
		if (kind == 1u) {
			const Vector4 *bounds = *reinterpret_cast<const Vector4 *const *>(node + 0x404);
			const Vector4 *pos = reinterpret_cast<const Vector4 *>(light + 0x38);
			float radius = *reinterpret_cast<const float *>(light + 0x364);
			if (wpGuiAabbContainsTransformedPoint(bounds, invMat, pos, radius) == 2u)
				continue;
		} else if (kind == 2u) {
			const WpGuiFrustumPlanes *frustum =
				*reinterpret_cast<const WpGuiFrustumPlanes *const *>(light + 0x450);
			if (wpGuiFrustumCullNodeSphere(node, world, frustum) == 2u)
				continue;
		} else {
			continue;
		}
		outLights[count++] = light;
		if (count >= 4)
			break;
	}
	outLights[count] = NULL;
}

/* 0x8113a004 */
__attribute__((noinline))
void wpGuiSceneUpdateLights(uint8_t *scene)
{
	const uint8_t *owner = *reinterpret_cast<const uint8_t *const *>(scene + 0x12C);
	const void *lightCtx = *reinterpret_cast<const void *const *>(owner + 0xB0);
	uint8_t *const *nodes = *reinterpret_cast<uint8_t *const *const *>(scene + 0x170);
	const uint8_t *cullFlags = *reinterpret_cast<const uint8_t *const *>(scene + 0x178);
	const int16_t *drawList = *reinterpret_cast<const int16_t *const *>(scene + 0x1D0);
	if (drawList != NULL) {
		for (int idx = *drawList; idx >= 0; idx = *++drawList) {
			if (cullFlags[idx] == 0u) {
				uint8_t *node = nodes[idx];
				if (*reinterpret_cast<const float *>(node + 0x31C) > 0.0f)
					wpGuiNodeUpdateLights(node, lightCtx);
			}
		}
	}
	if ((*reinterpret_cast<const uint16_t *>(scene + 0x126) & 0x100u) != 0u) {
		const int16_t *emitters = *reinterpret_cast<const int16_t *const *>(scene + 0x1E4);
		for (int idx = *emitters; idx >= 0; idx = *++emitters) {
			int16_t targetIdx = *reinterpret_cast<const int16_t *>(nodes[idx] + 0x3E0);
			wpGuiNodeUpdateLights(nodes[targetIdx], lightCtx);
		}
	}
}

/* 0x812295d0 */
struct WpGuiNodeBase3 : public WpGuiNodeBase2 {
	uint32_t m_base3Field; /* 0x324 */

	__attribute__((noinline)) WpGuiNodeBase3();
	__attribute__((noinline)) virtual ~WpGuiNodeBase3();

	virtual void queueDraw(const void *camCtx) = 0;
	virtual void draw(void *renderCtx, const void *camCtx) = 0;
	virtual void drawDepth(void *renderCtx, const void *camCtx) = 0;
};

/* 0x812297a0 */
struct WpGuiNodeProxy : public WpGuiNodeBase3 {
	uint8_t m_proxyPad[0x368 - 0x328]; /* 0x328 */
	uint8_t *m_emitter;                /* 0x368 */
	WpGuiNodeBase2 *m_target;          /* 0x36C */
	uint8_t m_proxyTail[0x380 - 0x370];/* 0x370 */
	void *m_animPlayer;                /* 0x380 */
	uint8_t m_active;                  /* 0x384 */
	uint8_t m_activePad[3];            /* 0x385 */

	WpGuiNodeProxy(uint8_t *emitter) : WpGuiNodeBase3()
	{
		m_emitter = emitter;
		m_nodeType = 32u;
		uint8_t *scene = *reinterpret_cast<uint8_t **>(emitter + 0x27C);
		m_ownerPanel = reinterpret_cast<WpGuiPanelRef *>(scene);
		uint8_t *const *nodes = *reinterpret_cast<uint8_t *const *const *>(scene + 0x170);
		int16_t meshIdx = *reinterpret_cast<const int16_t *>(emitter + 0x3E0);
		m_target = reinterpret_cast<WpGuiNodeBase2 *>(nodes[meshIdx]);
		m_animPlayer = NULL;
		m_active = 0u;
	}
	virtual ~WpGuiNodeProxy()
	{
		if (m_animPlayer != NULL) {
			wpGuiAnimPlayerDestroy(m_animPlayer);
			g_guiLibAllocator->deallocate(m_animPlayer);
		}
	}
	__attribute__((noinline)) virtual void updateMatrix();
	__attribute__((noinline)) virtual void queueDraw(const void *camCtx);
	__attribute__((noinline)) virtual void draw(void *renderCtx, const void *camCtx);
	__attribute__((noinline)) virtual void drawDepth(void *renderCtx, const void *camCtx);
	__attribute__((noinline)) virtual void integrate(void *scene, float dt);
};

/* 0x812297cc */
struct WpGuiParticleBillboardNode : public WpGuiNodeProxy {
	uint8_t m_billboardFields[0x3E8 - 0x388]; /* 0x388 */

	__attribute__((noinline)) WpGuiParticleBillboardNode(uint8_t *emitter)
		: WpGuiNodeProxy(emitter)
	{
		m_nodeType = 33u;
	}
	virtual ~WpGuiParticleBillboardNode() {}
	__attribute__((noinline)) virtual void updateMatrix();
	__attribute__((noinline)) virtual void integrate(void *scene, float dt);
};

/* 0x811351aa */
__attribute__((noinline))
void WpGuiParticleBillboardNode::updateMatrix()
{
	uint8_t *particle = reinterpret_cast<uint8_t *>(this);
	using namespace sce::Vectormath::Simd::Aos;
	Vector4 *pos = reinterpret_cast<Vector4 *>(particle + 0x348);
	const Vector4 *offset = reinterpret_cast<const Vector4 *>(particle + 0x398);
	*reinterpret_cast<Vector4 *>(particle + 0x1A0) = *pos + *offset;
	*reinterpret_cast<Vector4 *>(particle + 0x1B0) =
		*reinterpret_cast<const Vector4 *>(particle + 0x388);
	float scale = *reinterpret_cast<const float *>(particle + 0x3D8);
	if (scale == 1.0f) {
		*reinterpret_cast<Matrix4 *>(particle + 0x88) =
			wpGuiTransformToMatrix(reinterpret_cast<const WpGuiTransformData *>(particle + 0x198));
	} else {
		*reinterpret_cast<Vector4 *>(particle + 0x1D8) = Vector4(scale, scale, scale, scale);
		Matrix4 *local = reinterpret_cast<Matrix4 *>(particle + 0x88);
		*local = wpGuiTransformToMatrix(reinterpret_cast<const WpGuiTransformData *>(particle + 0x198));
		local->setCol0(local->getCol0() * scale);
		local->setCol1(local->getCol1() * scale);
		local->setCol2(local->getCol2() * scale);
	}
	const Matrix4 *parent = reinterpret_cast<const Matrix4 *>(particle + 0xC8);
	const Matrix4 *local = reinterpret_cast<const Matrix4 *>(particle + 0x88);
	Matrix4 world = (*parent) * (*local);
	*reinterpret_cast<Matrix4 *>(particle + 0x08) = world;
	*reinterpret_cast<Matrix4 *>(particle + 0x48) =
		Matrix4(orthoInverse(Transform3(world.getUpper3x3(), world.getCol3().getXYZ())));
	void *anim = *reinterpret_cast<void *const *>(particle + 0x380);
	if (anim != NULL) {
		*reinterpret_cast<uint32_t *>(particle + 0x290) = 1u;
		float time = *reinterpret_cast<const float *>(particle + 0x318);
		*reinterpret_cast<float *>(particle + 0x31C) = time;
		int frame = *reinterpret_cast<const int *>(particle + 0x374);
		wpGuiAnimPlayerStep(anim, frame, particle);
	}
}

/* 0x81135614 */
__attribute__((noinline))
void wpGuiCameraUpdateProjMatrix(uint8_t *node)
{
	using namespace sce::Vectormath::Simd::Aos;
	float fov = *reinterpret_cast<const float *>(node + 0x368);
	float aspect = *reinterpret_cast<const float *>(node + 0x374);
	Matrix4 proj;
	if (*reinterpret_cast<const uint32_t *>(node + 0x324) == 3u) {
		float halfH = aspect * tanf(fov * 0.5f);
		float left = -halfH;
		float right = halfH;
		proj = Matrix4::orthographic(left, right, left, right, 0.0f, aspect);
	} else {
		float farZ = *reinterpret_cast<const float *>(node + 0x364);
		float f = 1.0f / vget_lane_f32(sce_vectormath_tanf2(vdup_n_f32(fov * 0.5f)), 0);
		float rangeInv = 1.0f / (1.0f - farZ);
		proj = Matrix4(Vector4(f, 0.0f, 0.0f, 0.0f),
			       Vector4(0.0f, f, 0.0f, 0.0f),
			       Vector4(0.0f, 0.0f, (1.0f + farZ) * rangeInv, -1.0f),
			       Vector4(0.0f, 0.0f, (2.0f * farZ) * rangeInv, 0.0f));
	}
	Matrix4 view = *reinterpret_cast<const Matrix4 *>(node + 0x48);
	*reinterpret_cast<Matrix4 *>(node + 0x390) = view;
	Matrix4 viewProj = proj * view;
	*reinterpret_cast<Matrix4 *>(node + 0x3D0) = viewProj;
	Matrix4 bias(Vector4(0.5f, 0.0f, 0.0f, 0.0f),
		     Vector4(0.0f, -0.5f, 0.0f, 0.0f),
		     Vector4(0.0f, 0.0f, 0.5f, 0.0f),
		     Vector4(0.5f, 0.5f, 0.5f, 1.0f));
	*reinterpret_cast<Matrix4 *>(node + 0x410) = bias * viewProj;
}

/* 0x8112aea4 */
__attribute__((noinline))
sce::Vectormath::Simd::Aos::Vector4 wpGuiForceFieldEval(const uint8_t *node,
							const sce::Vectormath::Simd::Aos::Vector4 *pos,
							float dt)
{
	using namespace sce::Vectormath::Simd::Aos;
	const Vector4 *force = reinterpret_cast<const Vector4 *>(node + 0x328);
	if (*reinterpret_cast<const uint32_t *>(node + 0x378) == 0u)
		return (*force) * dt;
	const Matrix4 *xform = reinterpret_cast<const Matrix4 *>(node + 0x338);
	Vector4 local = (*xform) * Point3(pos->getXYZ());
	if (local.getZ() < 0.0f)
		return Vector4(0.0f, 0.0f, 0.0f, 0.0f);
	float attenZ = fmaxf(0.0f, 1.0f - local.getZ() * 0.5f);
	float rad = length(Vector3(local.getX(), local.getY(), 0.0f));
	float attenR = fmaxf(0.0f, 1.0f - rad * 0.5f);
	return (*force) * (attenR * attenZ * dt);
}

struct WpGuiSceneNodeList {
	void *m_vtable;
	WpGuiSceneNodeList *m_prev;
	WpGuiSceneNodeList *m_next;
	uint8_t *m_scene;
};

/* 0x8112b002 */
__attribute__((noinline))
sce::Vectormath::Simd::Aos::Vector4 wpGuiSceneResolveColliders(const uint8_t *root,
							       const sce::Vectormath::Simd::Aos::Vector4 *pos,
							       float radius)
{
	using namespace sce::Vectormath::Simd::Aos;
	Vector4 sphere(pos->getX(), pos->getY(), pos->getZ(), radius);
	const WpGuiSceneNodeList *entry =
		*reinterpret_cast<const WpGuiSceneNodeList *const *>(root + 0x94);
	while (entry != NULL) {
		const uint8_t *scene = entry->m_scene;
		if (scene[0x114] != 0u) {
			const int16_t *colliders =
				*reinterpret_cast<const int16_t *const *>(scene + 0x1F0);
			if (colliders != NULL) {
				const uint8_t *const *nodes =
					*reinterpret_cast<const uint8_t *const *const *>(scene + 0x170);
				int16_t rootIdx = *reinterpret_cast<const int16_t *>(scene + 0x220);
				if (wpGuiColliderTestSphere(nodes[rootIdx], &sphere)) {
					for (int idx = *colliders; idx >= 0; idx = *++colliders) {
						Vector4 push;
						if (wpGuiColliderResolveSphere(nodes[idx], &push, &sphere) != 0)
							return push;
					}
				}
			}
		}
		entry = entry->m_next;
	}
	return Vector4(0.0f, 0.0f, 0.0f, 0.0f);
}

/* 0x8112b0a4 */
__attribute__((noinline))
sce::Vectormath::Simd::Aos::Vector4 wpGuiApplyForceFields(const uint8_t *root,
							  const sce::Vectormath::Simd::Aos::Vector4 *pos,
							  sce::Vectormath::Simd::Aos::Vector4 *vel,
							  float weight, float dt)
{
	using namespace sce::Vectormath::Simd::Aos;
	Vector4 total(0.0f, 0.0f, 0.0f, 0.0f);
	const WpGuiSceneNodeList *entry =
		*reinterpret_cast<const WpGuiSceneNodeList *const *>(root + 0x94);
	while (entry != NULL) {
		const uint8_t *scene = entry->m_scene;
		if (scene[0x114] != 0u &&
		    (*reinterpret_cast<const uint16_t *>(scene + 0x126) & 0x400u) != 0u) {
			const int16_t *fields =
				*reinterpret_cast<const int16_t *const *>(scene + 0x1B8);
			const uint8_t *const *nodes =
				*reinterpret_cast<const uint8_t *const *const *>(scene + 0x170);
			Vector4 sum(0.0f, 0.0f, 0.0f, 0.0f);
			for (int idx = *fields; idx >= 0; idx = *++fields)
				sum += wpGuiForceFieldEval(nodes[idx], pos, weight);
			total += sum;
		}
		entry = entry->m_next;
	}
	(void)vel;
	(void)weight;
	return total;
}

/* 0x81134980 */
__attribute__((noinline))
void WpGuiNodeProxy::integrate(void *scene, float dt)
{
	uint8_t *particle = reinterpret_cast<uint8_t *>(this);
	using namespace sce::Vectormath::Simd::Aos;
	Vector4 *pos = reinterpret_cast<Vector4 *>(particle + 0x348);
	Vector4 *vel = reinterpret_cast<Vector4 *>(particle + 0x358);
	*pos += (*vel) * dt;
	wpGuiApplyForceFields(static_cast<const uint8_t *>(scene), pos, vel,
			      *reinterpret_cast<const float *>(particle + 0x378),
			      *reinterpret_cast<const float *>(particle + 0x37C));
	Vector3 accel = *reinterpret_cast<const Vector3 *>(particle + 0x378) * dt;
	const Matrix3 *basis = reinterpret_cast<const Matrix3 *>(particle + 0x108);
	*vel += Vector4((*basis) * accel, 0.0f);
}

/* 0x81134a04 */
__attribute__((noinline))
void WpGuiNodeProxy::updateMatrix()
{
	uint8_t *particle = reinterpret_cast<uint8_t *>(this);
	using namespace sce::Vectormath::Simd::Aos;
	const Matrix4 *local = reinterpret_cast<const Matrix4 *>(particle + 0xC8);
	const Vector4 *pos = reinterpret_cast<const Vector4 *>(particle + 0x348);
	Matrix4 world = (*local) * Matrix4::translation(pos->getXYZ());
	*reinterpret_cast<Matrix4 *>(particle + 0x08) = world;
	*reinterpret_cast<Matrix4 *>(particle + 0x48) =
		Matrix4(orthoInverse(Transform3(world.getUpper3x3(), world.getCol3().getXYZ())));
	void *anim = *reinterpret_cast<void *const *>(particle + 0x380);
	if (anim != NULL) {
		*reinterpret_cast<uint32_t *>(particle + 0x290) = 1u;
		float time = *reinterpret_cast<const float *>(particle + 0x318);
		*reinterpret_cast<float *>(particle + 0x31C) = time;
		int frame = *reinterpret_cast<const int *>(particle + 0x374);
		wpGuiAnimPlayerStep(anim, frame, particle);
	}
}

/* 0x811332ee */
__attribute__((noinline))
WpGuiNodeBase3::WpGuiNodeBase3()
	: WpGuiNodeBase2()
	, m_base3Field(0u)
{
}

/* 0x811c1940 / 0x811c1978 */
__attribute__((noinline))
WpGuiNodeBase3::~WpGuiNodeBase3()
{
}

/* 0x811331ba */
__attribute__((noinline))
void wpGuiNodeBase3Destroy(uint8_t *self)
{
	reinterpret_cast<WpGuiNodeBase2 *>(self)->WpGuiNodeBase2::~WpGuiNodeBase2();
}

struct WpGuiAnimTrackSlot;
extern void wpGuiAnimTrackInit(WpGuiAnimTrackSlot *slot, uint8_t *owner, void *ctx, const uint8_t *desc);
extern void *bxVFontPoolAllocRaw(unsigned int size, void *alloc);
const void *const g_wpGuiParticleLinkVtbl[1] = { 0 };
const void *const g_wpGuiAnimTrackVtblA[1] = { 0 };
const void *const g_wpGuiAnimTrackVtblB[1] = { 0 };

/* 0x811340f2 */
__attribute__((noinline))
uint8_t *wpGuiEmitterAcquireParticle(uint8_t *emitter)
{
	WpGuiParticleLink *link = *reinterpret_cast<WpGuiParticleLink **>(emitter + 0x3D8);
	while (link != NULL) {
		uint8_t *pt = link->m_particle;
		if (pt[0x384] == 0u)
			return pt;
		link = link->m_next;
	}

	uint8_t *particle = NULL;
	if (*reinterpret_cast<const uint32_t *>(emitter + 0x354) != 0u) {
		void *raw = wpGuiAllocGfxObj(0x3E8u);
		if (raw != NULL)
			particle = reinterpret_cast<uint8_t *>(new (raw) WpGuiParticleBillboardNode(emitter));
	} else {
		void *raw = wpGuiAllocGfxObj(0x388u);
		if (raw != NULL)
			particle = reinterpret_cast<uint8_t *>(new (raw) WpGuiNodeProxy(emitter));
	}

	WpGuiParticleLink *newLink = static_cast<WpGuiParticleLink *>(wpGuiAllocGfxObj(0x10u));
	if (newLink != NULL)
		newLink->m_vtable = const_cast<void *>(static_cast<const void *>(g_wpGuiParticleLinkVtbl));
	newLink->m_particle = particle;
	newLink->m_prev = reinterpret_cast<WpGuiParticleLink *>(emitter + 0x3D0);
	WpGuiParticleLink *oldHead = *reinterpret_cast<WpGuiParticleLink **>(emitter + 0x3D8);
	newLink->m_next = oldHead;
	if (oldHead != NULL)
		oldHead->m_prev = newLink;
	*reinterpret_cast<WpGuiParticleLink **>(emitter + 0x3D8) = newLink;
	return particle;
}

/* 0x811341bc */
__attribute__((noinline))
void wpGuiEmitterSpawnOne(uint8_t *emitter)
{
	using namespace sce::Vectormath::Simd::Aos;
	uint8_t *pt = wpGuiEmitterAcquireParticle(emitter);
	int baseLife = *reinterpret_cast<const int *>(emitter + 0x398);
	float lifeJitter = wpGuiRandSigned() * (*reinterpret_cast<const float *>(emitter + 0x394));
	float sizeBase = *reinterpret_cast<const float *>(emitter + 0x37C);
	*reinterpret_cast<int *>(pt + 0x374) = 0;
	*reinterpret_cast<int *>(pt + 0x370) = baseLife + static_cast<int>(lifeJitter);
	float size = sizeBase * (1.0f + (*reinterpret_cast<const float *>(emitter + 0x380)) * wpGuiRandSigned());

	*reinterpret_cast<Matrix4 *>(pt + 0xC8) = *reinterpret_cast<const Matrix4 *>(emitter + 0x08);
	*reinterpret_cast<Matrix4 *>(pt + 0x108) = *reinterpret_cast<const Matrix4 *>(emitter + 0x48);

	uint32_t spawnShape = *reinterpret_cast<const uint32_t *>(emitter + 0x348);
	Vector4 pos(0.0f, 0.0f, 0.0f, 0.0f);
	if (spawnShape == 1u) {
		Vector4 extents = *reinterpret_cast<const Vector4 *>(emitter + 0x358);
		Vector4 r(wpGuiRandSigned(), wpGuiRandSigned(), wpGuiRandSigned(), 0.0f);
		pos = mulPerElem(extents, r);
	}

	Vector4 vel;
	if (spawnShape == 0u) {
		float yaw = (*reinterpret_cast<const float *>(emitter + 0x38C)) * wpGuiRandSigned();
		float pitch = (*reinterpret_cast<const float *>(emitter + 0x390)) * wpGuiRandSigned();
		float sy = sinf(yaw);
		float cy = cosf(yaw);
		float sp = sinf(pitch);
		float cp = cosf(pitch);
		vel = Vector4(sy * cp, sp, cy * cp, 0.0f);
	} else {
		vel = *reinterpret_cast<const Vector4 *>(emitter + 0x328);
	}

	float speedBase = *reinterpret_cast<const float *>(emitter + 0x384);
	float speed = speedBase * (1.0f + (*reinterpret_cast<const float *>(emitter + 0x388)) * wpGuiRandSigned());
	*reinterpret_cast<uint32_t *>(pt + 0x378) = *reinterpret_cast<const uint32_t *>(emitter + 0x374);
	*reinterpret_cast<uint32_t *>(pt + 0x37C) = *reinterpret_cast<const uint32_t *>(emitter + 0x378);
	*reinterpret_cast<Vector4 *>(pt + 0x348) = pos;
	*reinterpret_cast<Vector4 *>(pt + 0x358) = vel * speed;

	if (*reinterpret_cast<const uint32_t *>(emitter + 0x354) == 1u) {
		int16_t axisMode = *reinterpret_cast<const int16_t *>(emitter + 0x3E2);
		Vector4 axis;
		if (axisMode == 0) {
			axis = Vector4(wpGuiRandUnitVec(), 0.0f);
		} else if (axisMode == 2) {
			axis = *reinterpret_cast<const Vector4 *>(emitter + 0x338);
		} else {
			axis = Vector4(0.0f, 0.0f, 1.0f, 0.0f);
		}

		float scaleBase = *reinterpret_cast<const float *>(emitter + 0x3AC);
		float scale = scaleBase * (1.0f + (*reinterpret_cast<const float *>(emitter + 0x3B0)) * wpGuiRandSigned());
		uint16_t rotPeriod = *reinterpret_cast<const uint16_t *>(emitter + 0x39C);
		float angVel = 0.0f;
		if (rotPeriod != 0u) {
			float inv = 1.0f / static_cast<float>(rotPeriod);
			float mag = (inv * 6.2831855f) *
				(1.0f - (*reinterpret_cast<const float *>(emitter + 0x3A8)) * wpGuiRandSigned());
			angVel = (wpGuiRandSigned() < 0.0f) ? -mag : mag;
		}
		float angle = wpGuiRandSigned() * 3.1415927f;
		Vector4 dir(cosf(angle), sinf(angle), 0.0f, 0.0f);
		float radiusBase = *reinterpret_cast<const float *>(emitter + 0x3B4);
		float radius = radiusBase * (1.0f - (*reinterpret_cast<const float *>(emitter + 0x3B8)) * wpGuiRandSigned());
		float orbitBase = *reinterpret_cast<const float *>(emitter + 0x3C0);
		float orbit = orbitBase * (1.0f + (*reinterpret_cast<const float *>(emitter + 0x3C4)) * wpGuiRandSigned());
		uint16_t orbitPeriod = *reinterpret_cast<const uint16_t *>(emitter + 0x39E);
		float orbitVel = ((1.0f / static_cast<float>(orbitPeriod)) * 6.2831855f) *
			(1.0f + (*reinterpret_cast<const float *>(emitter + 0x3BC)) * wpGuiRandSigned());

		*reinterpret_cast<float *>(pt + 0x3D8) = size;
		*reinterpret_cast<float *>(pt + 0x3DC) = size;
		*reinterpret_cast<int *>(pt + 0x3E0) =
			*reinterpret_cast<const int *>(emitter + 0x398) -
			static_cast<int>(*reinterpret_cast<const uint16_t *>(emitter + 0x3EA));
		*reinterpret_cast<Vector4 *>(pt + 0x3A8) = axis;
		*reinterpret_cast<float *>(pt + 0x3C8) = scale;
		*reinterpret_cast<float *>(pt + 0x3CC) = angVel;
		*reinterpret_cast<Vector4 *>(pt + 0x3B8) = dir * radius;
		*reinterpret_cast<float *>(pt + 0x3D0) = orbit;
		*reinterpret_cast<float *>(pt + 0x3D4) = orbitVel;
	}

	uint8_t *mesh = *reinterpret_cast<uint8_t **>(pt + 0x36C);
	uint8_t *animDesc = *reinterpret_cast<uint8_t **>(mesh + 0x28C);
	if (animDesc != NULL) {
		uint8_t *anim = *reinterpret_cast<uint8_t **>(pt + 0x380);
		if (anim == NULL || *reinterpret_cast<uint8_t **>(anim + 0x08) != animDesc) {
			if (anim != NULL) {
				wpGuiAnimPlayerDestroy(anim);
				g_guiLibAllocator->deallocate(anim);
			}
			uint8_t *raw = static_cast<uint8_t *>(bxVFontPoolAllocRaw(0x88u, g_guiLibAllocator));
			if (raw != NULL) {
				*reinterpret_cast<const void *const **>(raw + 0x18) = g_wpGuiAnimTrackVtblA;
				*reinterpret_cast<const void *const **>(raw + 0x50) = g_wpGuiAnimTrackVtblB;
				raw[0x78] = 0u;
			}
			*reinterpret_cast<uint8_t **>(pt + 0x380) = raw;
			wpGuiAnimTrackInit(reinterpret_cast<WpGuiAnimTrackSlot *>(raw), pt, NULL, animDesc);
			anim = raw;
		}
		wpGuiAnimPlayerStep(anim, 0, pt);
	} else {
		*reinterpret_cast<void **>(pt + 0x380) = NULL;
	}
	pt[0x384] = 1u;
}

/* 0x81134b70 */
__attribute__((noinline))
void WpGuiParticleBillboardNode::integrate(void *scene, float dt)
{
	uint8_t *particle = reinterpret_cast<uint8_t *>(this);
	using namespace sce::Vectormath::Simd::Aos;
	WpGuiNodeProxy::integrate(scene, dt);

	const float kTwoPi = 6.2831855f;
	float orbitPhase = *reinterpret_cast<const float *>(particle + 0x3D0) +
		(*reinterpret_cast<const float *>(particle + 0x3D4)) * dt;
	orbitPhase = fmodf(orbitPhase, kTwoPi);
	*reinterpret_cast<float *>(particle + 0x3D0) = orbitPhase;

	float spinPhase = *reinterpret_cast<const float *>(particle + 0x3C8) +
		(*reinterpret_cast<const float *>(particle + 0x3CC)) * dt;
	spinPhase = fmodf(spinPhase, kTwoPi);
	*reinterpret_cast<float *>(particle + 0x3C8) = spinPhase;

	float c = cosf(spinPhase);
	float s = sinf(spinPhase);
	const Vector4 *axis = reinterpret_cast<const Vector4 *>(particle + 0x3A8);
	Vector4 spinVec(axis->getX() * s, axis->getY() * s, axis->getZ() * s, c);
	*reinterpret_cast<Vector4 *>(particle + 0x388) = spinVec;

	Vector3 vel = reinterpret_cast<const Vector4 *>(particle + 0x358)->getXYZ();
	float velLenSq = lengthSqr(vel);
	if (velLenSq > 0.0f) {
		Vector3 dir = normalize(vel);
		Quat align = Quat::rotation(Vector3(0.0f, 0.0f, 1.0f), dir);
		Matrix3 rot(align);
		Vector3 orbitOff = reinterpret_cast<const Vector4 *>(particle + 0x3B8)->getXYZ();
		Vector3 offset = rot * (orbitOff * sinf(orbitPhase));
		*reinterpret_cast<Vector4 *>(particle + 0x398) = Vector4(offset, 0.0f);

		const uint8_t *emitter = *reinterpret_cast<const uint8_t *const *>(particle + 0x368);
		if (*reinterpret_cast<const uint16_t *>(emitter + 0x3E2) == 1u) {
			Quat cur = *reinterpret_cast<const Quat *>(particle + 0x1B0);
			*reinterpret_cast<Quat *>(particle + 0x1B0) = align * cur;
		}
	} else {
		*reinterpret_cast<Vector4 *>(particle + 0x398) = Vector4(0.0f, 0.0f, 0.0f, 0.0f);
	}

	const uint8_t *emitter = *reinterpret_cast<const uint8_t *const *>(particle + 0x368);
	int age = *reinterpret_cast<const int *>(particle + 0x374);
	int fadeStart = *reinterpret_cast<const int *>(particle + 0x3E0);
	if (age <= fadeStart) {
		uint32_t fadeIn = *reinterpret_cast<const uint16_t *>(emitter + 0x3E8);
		if (static_cast<uint32_t>(age) < fadeIn) {
			float base = *reinterpret_cast<const float *>(particle + 0x3DC);
			*reinterpret_cast<float *>(particle + 0x3D8) =
				base * (static_cast<float>(age) / static_cast<float>(fadeIn));
		}
	} else {
		uint32_t fadeOut = *reinterpret_cast<const uint16_t *>(emitter + 0x3EA);
		float base = *reinterpret_cast<const float *>(particle + 0x3DC);
		*reinterpret_cast<float *>(particle + 0x3D8) =
			base * (1.0f - static_cast<float>(fadeStart - age) / static_cast<float>(fadeOut));
	}
}

/* 0x8112b140 */
__attribute__((noinline))
void wpGuiParticleAlignToCamera(uint8_t *node, const uint8_t *camera, const uint8_t *scene, float dt)
{
	using namespace sce::Vectormath::Simd::Aos;
	if (dt <= 0.0f)
		return;

	Vector4 pos = *reinterpret_cast<const Vector4 *>(node + 0x38);
	Vector4 gravity(0.0f, *reinterpret_cast<const float *>(node + 0x32C), 0.0f, 0.0f);
	Vector4 vel = *reinterpret_cast<const Vector4 *>(node + 0x348);
	wpGuiApplyForceFields(scene, &pos, &vel, 1.0f, *reinterpret_cast<const float *>(node + 0x32C));
	vel += gravity;
	*reinterpret_cast<Vector4 *>(node + 0x348) = vel;

	Matrix4 camWorld = *reinterpret_cast<const Matrix4 *>(camera + 0xC8);
	Matrix4 localMat = *reinterpret_cast<const Matrix4 *>(node + 0x88);
	Matrix4 worldMat = camWorld * localMat;

	Vector4 curPos = pos + vel;
	Vector4 targetPos = worldMat * (*reinterpret_cast<const Vector4 *>(node + 0x230));
	Vector4 nextPos = curPos + (targetPos - curPos) * 0.1f;

	Vector4 up = worldMat * (*reinterpret_cast<const Vector4 *>(node + 0x210));
	Vector4 fwd = worldMat * (*reinterpret_cast<const Vector4 *>(node + 0x200));

	Vector4 push = wpGuiSceneResolveColliders(scene, &nextPos, *reinterpret_cast<const float *>(node + 0x324));
	nextPos += push * 0.99f;

	Vector3 camOrigin = reinterpret_cast<const Vector4 *>(camera + 0x38)->getXYZ();
	Vector3 toCam = normalize(camOrigin - nextPos.getXYZ());

	float blend = *reinterpret_cast<const float *>(node + 0x340);
	Vector3 effFwd = fwd.getXYZ();
	if (blend < 1.0f) {
		Vector3 prevFwd = reinterpret_cast<const Vector4 *>(node + 0x08)->getXYZ();
		effFwd = normalize(prevFwd * (1.0f - blend) + effFwd * (blend + 1.0f));
	}

	float dotVal = dot(toCam, effFwd);
	Vector3 right;
	Vector3 newUp;
	if (fabsf(dotVal) > 0.99f) {
		Vector3 effUp = up.getXYZ();
		if (blend < 1.0f) {
			Vector3 prevUp = reinterpret_cast<const Vector4 *>(node + 0x18)->getXYZ();
			effUp = normalize(prevUp * (1.0f - blend) + effUp * blend);
		}
		right = normalize(cross(effUp, toCam));
		newUp = cross(toCam, right);
	} else {
		newUp = normalize(cross(toCam, effFwd));
		right = cross(newUp, toCam);
	}

	*reinterpret_cast<Vector4 *>(node + 0xC8) = Vector4(right, 0.0f);
	*reinterpret_cast<Vector4 *>(node + 0xD8) = Vector4(newUp, 0.0f);
	*reinterpret_cast<Vector4 *>(node + 0xE8) = Vector4(toCam, 0.0f);

	Vector4 localAnchor = *reinterpret_cast<const Vector4 *>(node + 0x1A0);
	Vector4 newOrigin = camWorld * Vector4(localAnchor.getXYZ(), 1.0f);
	*reinterpret_cast<Vector4 *>(node + 0xF8) = newOrigin;

	Matrix4 basis(Vector4(right, 0.0f), Vector4(newUp, 0.0f), Vector4(toCam, 0.0f), newOrigin);
	*reinterpret_cast<Vector4 *>(node + 0x08) = basis * (*reinterpret_cast<const Vector4 *>(node + 0x200));
	*reinterpret_cast<Vector4 *>(node + 0x18) = basis * (*reinterpret_cast<const Vector4 *>(node + 0x210));
	*reinterpret_cast<Vector4 *>(node + 0x28) = basis * (*reinterpret_cast<const Vector4 *>(node + 0x220));
	Vector4 newPos = basis * (*reinterpret_cast<const Vector4 *>(node + 0x230));
	*reinterpret_cast<Vector4 *>(node + 0x38) = newPos;

	float damping = *reinterpret_cast<const float *>(node + 0x328);
	*reinterpret_cast<Vector4 *>(node + 0x348) = (newPos - pos) * damping;
}

/* 0x8113541a */
__attribute__((noinline))
void wpGuiSceneReleaseEmitterAnims(uint8_t *scene, const uint8_t *ownerNode)
{
	const int16_t *list = *reinterpret_cast<const int16_t *const *>(scene + 0x1E4);
	uint8_t *const *nodes = *reinterpret_cast<uint8_t *const *const *>(scene + 0x170);
	for (int idx = *list; idx >= 0; idx = *++list) {
		uint8_t *node = nodes[idx];
		int16_t ownerIdx = *reinterpret_cast<const int16_t *>(node + 0x3E0);
		if (ownerNode != nodes[ownerIdx])
			continue;
		WpGuiParticleLink *link = *reinterpret_cast<WpGuiParticleLink *const *>(node + 0x3D8);
		while (link != NULL) {
			uint8_t *pt = link->m_particle;
			void *anim = *reinterpret_cast<void *const *>(pt + 0x380);
			if (anim != NULL) {
				wpGuiAnimPlayerDestroy(anim);
				g_guiLibAllocator->deallocate(anim);
			}
			*reinterpret_cast<void **>(pt + 0x380) = NULL;
			link = link->m_next;
		}
	}
}

/* 0x812296f4, size 0x4A4 */
struct WpGuiNodeBoneDrawable : public WpGuiDrawableNode {
	uint8_t m_bonePad[0x498 - 0x481]; /* 0x481 */
	int m_boneCount;                  /* 0x498 */
	float *m_boneMatrices;            /* 0x49C */
	int16_t *m_boneIndices;           /* 0x4A0 */

	__attribute__((noinline)) WpGuiNodeBoneDrawable()
		: WpGuiDrawableNode()
	{
		m_nodeType = 15u;
		m_boneIndices = NULL;
		m_boneMatrices = NULL;
	}

	__attribute__((noinline)) virtual ~WpGuiNodeBoneDrawable()
	{
		if (m_boneMatrices != NULL)
			g_guiLibAllocator->deallocate(m_boneMatrices);
		if (m_boneIndices != NULL)
			g_guiLibAllocator->deallocate(m_boneIndices);
	}

	/* 0x8112c44e */
	__attribute__((noinline)) virtual void updateNode(void *streamPtr)
	{
		WpGuiDrawableNode::updateNode(streamPtr);
		const uint8_t *cur = *reinterpret_cast<const uint8_t *const *>(
			static_cast<uint8_t *>(streamPtr) + 4);
		int count = *reinterpret_cast<const int16_t *>(cur);
		m_boneCount = count;
		cur += 4;
		*reinterpret_cast<const uint8_t **>(
			static_cast<uint8_t *>(streamPtr) + 4) = cur;
		m_boneIndices = static_cast<int16_t *>(
			bxVFontPoolAlloc(static_cast<size_t>(count * 2), g_guiLibAllocator));
		void *matBuf = bxVFontPoolAlloc(static_cast<size_t>(m_boneCount << 6),
						g_guiLibAllocator);
		m_boneMatrices = (matBuf != NULL) ? static_cast<float *>(matBuf) : NULL;
		cur = *reinterpret_cast<const uint8_t *const *>(
			static_cast<uint8_t *>(streamPtr) + 4);
		for (int i = 0; i < m_boneCount; ++i) {
			m_boneIndices[i] = *reinterpret_cast<const int16_t *>(cur);
			const float *src = reinterpret_cast<const float *>(cur + 16);
			float *dst = m_boneMatrices + i * 16;
			for (int row = 0; row < 4; ++row) {
				for (int col = 0; col < 4; ++col) {
					dst[col * 4 + row] = src[row * 4 + col];
				}
			}
			cur += 0x50;
			*reinterpret_cast<const uint8_t **>(
				static_cast<uint8_t *>(streamPtr) + 4) = cur;
		}
	}

	/* 0x8112926e */
	__attribute__((noinline)) void drawBones(void *renderCtx, const void *camNode,
						 const void *camCtx)
	{
		(void)renderCtx;
		const uint8_t *panelBytes = reinterpret_cast<const uint8_t *>(m_ownerPanel);
		const uint8_t *camBytes = reinterpret_cast<const uint8_t *>(camCtx);
		for (int i = 0; i < m_boneCount; ++i) {
			int16_t boneIdx = m_boneIndices[i];
			const float *matSrc;
			if (boneIdx >= 0) {
				const uint8_t *const *boneArr =
					*reinterpret_cast<const uint8_t *const *const *>(
						panelBytes + 0x170);
				matSrc = reinterpret_cast<const float *>(
					boneArr[boneIdx] + 0xC8);
			} else {
				matSrc = reinterpret_cast<const float *>(panelBytes + 0x130);
			}
			const float *localPos = m_boneMatrices + i * 16 + 12;
			float worldX = matSrc[0] * localPos[0] + matSrc[4] * localPos[1]
				     + matSrc[8] * localPos[2] + matSrc[12] * localPos[3];
			float worldY = matSrc[1] * localPos[0] + matSrc[5] * localPos[1]
				     + matSrc[9] * localPos[2] + matSrc[13] * localPos[3];
			float worldZ = matSrc[2] * localPos[0] + matSrc[6] * localPos[1]
				     + matSrc[10] * localPos[2] + matSrc[14] * localPos[3];
			if (m_quadCount > 1u) {
				const float *viewMat = reinterpret_cast<const float *>(camBytes);
				float viewZ = viewMat[2] * worldX + viewMat[6] * worldY
					    + viewMat[10] * worldZ + viewMat[14];
				selectLod(viewZ, camCtx);
				if (static_cast<int>(m_vtxCur->m_flags) <= 0)
					continue;
			}
			if ((m_vtxCur->m_flags & 0x600u) != 0u) {
				wpGuiBillboardCalc(this,
						   reinterpret_cast<const uint8_t *>(camNode) + 8,
						   0);
			}
		}
	}

	/* 0x811293a6 */
	__attribute__((noinline)) virtual void draw(void *renderCtx, const void *camCtx)
	{
		WpGuiDrawableNode::draw(renderCtx, camCtx);
		const uint8_t *camNode = *reinterpret_cast<const uint8_t *const *>(
			reinterpret_cast<const uint8_t *>(camCtx) + 0x100);
		drawBones(renderCtx, camNode, camCtx);
	}

	/* 0x81137180 */
	__attribute__((noinline)) virtual void drawDepth(void *renderCtx, const void *camCtx)
	{
		(void)renderCtx;
		(void)camCtx;
	}
};

extern uint32_t g_guiDefaultRenderParam;

WpGuiRenderCtx::WpGuiRenderCtx()
{
	for (int i = 0; i < 3; ++i)
		m_ringBufs[i] = g_guiLibVramAllocator->allocateAligned(16u, 0x100000u);
	m_curRingBuf = m_ringBufs[0];
	m_ringIdx = 0u;
	m_tag = g_guiDefaultRenderParam;
	m_fenceB = -1;
	m_fenceA = -1;
	for (int i = 0; i < 8; ++i)
		m_counters[i] = 0u;
}

WpGuiRenderCtx::~WpGuiRenderCtx()
{
	for (int i = 0; i < 3; ++i)
		g_guiLibVramAllocator->deallocate(m_ringBufs[i]);
}

/* 0x81137f70 */
__attribute__((noinline))
float32x4_t wpGuiUnpackRgbU8(const uint8_t *rgb)
{
	float32x4_t vec = {
		static_cast<float>(rgb[0]),
		static_cast<float>(rgb[1]),
		static_cast<float>(rgb[2]),
		0.0f
	};
	return vmulq_n_f32(vec, 1.0f / 255.0f);
}

/* 0x81137778 */
__attribute__((noinline))
WpGuiTexture::WpGuiTexture(const WpGuiTexture &other)
	: m_data(other.m_data)
	, m_gxmTexture(other.m_gxmTexture)
	, m_valid(other.m_valid)
	, m_initialized(other.m_initialized)
	, m_scale(other.m_scale)
	, m_flag(other.m_flag)
{
	if (m_data != NULL) {
		int *refCount = reinterpret_cast<int *>(
			reinterpret_cast<uint8_t *>(const_cast<WpGuiTextureData *>(m_data)) + 0x18);
		(*refCount)++;
	}
}

static inline float wpHalfToFloat(uint16_t bits)
{
	uint32_t sign = static_cast<uint32_t>(bits & 0x8000u) << 16;
	uint32_t exp = (bits >> 10) & 0x1Fu;
	uint32_t mant = bits & 0x03FFu;
	uint32_t out;
	if (exp == 0u) {
		if (mant == 0u) {
			out = sign;
		} else {
			exp = 127u - 15u + 1u;
			while ((mant & 0x0400u) == 0u) {
				mant <<= 1;
				exp--;
			}
			mant &= 0x03FFu;
			out = sign | (exp << 23) | (mant << 13);
		}
	} else if (exp == 31u) {
		out = sign | 0x7F800000u | (mant << 13);
	} else {
		out = sign | ((exp + (127u - 15u)) << 23) | (mant << 13);
	}
	float res;
	memcpy(&res, &out, sizeof(res));
	return res;
}

static inline uint16_t wpFloatToHalf(float val)
{
	uint32_t bits;
	memcpy(&bits, &val, sizeof(bits));
	uint16_t sign = static_cast<uint16_t>((bits >> 16) & 0x8000u);
	int32_t exp = static_cast<int32_t>((bits >> 23) & 0xFFu) - 127 + 15;
	uint32_t mant = bits & 0x007FFFFFu;
	if (exp <= 0)
		return sign;
	if (exp >= 31)
		return static_cast<uint16_t>(sign | 0x7C00u);
	return static_cast<uint16_t>(sign | (static_cast<uint32_t>(exp) << 10) | (mant >> 13));
}

/* 0x81138148 */
__attribute__((noinline))
void wpGuiMeshApplyUvMatrix(uint8_t *subMeshPtr, const float32x4_t *uvMat)
{
	uint32_t *subMesh = reinterpret_cast<uint32_t *>(subMeshPtr);
	int count = static_cast<int>(subMesh[0]);
	uint16_t *tmp = static_cast<uint16_t *>(
		bxVFontPoolAlloc(static_cast<size_t>(count * 4), g_guiLibAllocator));
	const float32x4_t halfVec = { 0.5f, -0.5f, 0.5f, 0.0f };
	const float32x4_t unitVec = { 1.0f, -1.0f, 1.0f, 1.0f };
	const uint16_t *src = reinterpret_cast<const uint16_t *>(subMesh[10]);
	for (int i = 0; i < count; ++i) {
		float32x4_t uv = {
			wpHalfToFloat(src[i * 2 + 0]),
			wpHalfToFloat(src[i * 2 + 1]),
			0.0f,
			1.0f
		};
		uv = vsubq_f32(vmulq_f32(uv, unitVec), halfVec);
		float32x4_t transformed = vaddq_f32(
			vaddq_f32(
				vmlaq_lane_f32(
					vmulq_n_f32(uvMat[0], vgetq_lane_f32(uv, 0)),
					uvMat[2], vget_high_f32(uv), 0),
				vmlaq_lane_f32(
					vmulq_lane_f32(uvMat[1], vget_low_f32(uv), 1),
					uvMat[3], vget_high_f32(uv), 1)),
			halfVec);
		transformed = vmulq_f32(transformed, unitVec);
		tmp[i * 2 + 0] = wpFloatToHalf(vgetq_lane_f32(transformed, 0));
		tmp[i * 2 + 1] = wpFloatToHalf(vgetq_lane_f32(transformed, 1));
	}
	uint32_t *stream = reinterpret_cast<uint32_t *>(subMesh[26]);
	uint8_t *dstBytes = reinterpret_cast<uint8_t *>(stream[0] + stream[8] * 4u);
	uint32_t stride = stream[4] & ~3u;
	uint32_t vertCount = stream[3];
	for (uint32_t i = 0; i < vertCount; ++i) {
		uint16_t *dst = reinterpret_cast<uint16_t *>(dstBytes);
		dst[0] = tmp[i * 2 + 0];
		dst[1] = tmp[i * 2 + 1];
		dstBytes += stride;
	}
	if (tmp != NULL)
		g_guiLibAllocator->deallocate(tmp);
}

/* 0x811293c2 */
__attribute__((noinline)) void WpGuiNodeProxy::queueDraw(const void *camCtx)
{
	float alpha = *reinterpret_cast<const float *>(
		reinterpret_cast<const uint8_t *>(this) + 0x31C);
	if (alpha <= 0.0f)
		return;
	uint8_t *targetBytes = reinterpret_cast<uint8_t *>(m_target);
	if (targetBytes[0x297] != 0u) {
		calcDepth(static_cast<const WpGuiMat4x4 *>(camCtx));
		*reinterpret_cast<float *>(reinterpret_cast<uint8_t *>(this) + 0x33C) =
			alpha + *reinterpret_cast<const float *>(targetBytes + 0x350);
		g_guiTransQueue[g_guiTransCount++] = this;
	} else {
		uint32_t hi = *reinterpret_cast<const uint32_t *>(targetBytes + 0x334);
		uint32_t lo = *reinterpret_cast<const uint32_t *>(targetBytes + 0x338);
		*reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(this) + 0x340) =
			lo | (hi << 16);
		g_guiOpaqueQueue[g_guiOpaqueCount++] = this;
	}
}

/* 0x8112944c */
__attribute__((noinline)) void WpGuiNodeProxy::draw(void *renderCtx, const void *camCtx)
{
	uint8_t *src = reinterpret_cast<uint8_t *>(this);
	uint8_t *dst = reinterpret_cast<uint8_t *>(m_target);
	memcpy(dst + 8, src + 8, 64u);
	*reinterpret_cast<uint32_t *>(dst + 0x240) =
		*reinterpret_cast<const uint32_t *>(src + 0x240);
	*reinterpret_cast<uint32_t *>(dst + 0x31C) =
		*reinterpret_cast<const uint32_t *>(src + 0x31C);
	reinterpret_cast<WpGuiDrawableNode *>(m_target)->draw(renderCtx, camCtx);
}

/* 0x811294b4 */
__attribute__((noinline)) void WpGuiNodeProxy::drawDepth(void *renderCtx, const void *camCtx)
{
	uint8_t *src = reinterpret_cast<uint8_t *>(this);
	uint8_t *dst = reinterpret_cast<uint8_t *>(m_target);
	memcpy(dst + 8, src + 8, 64u);
	*reinterpret_cast<uint32_t *>(dst + 0x240) =
		*reinterpret_cast<const uint32_t *>(src + 0x240);
	*reinterpret_cast<uint32_t *>(dst + 0x31C) =
		*reinterpret_cast<const uint32_t *>(src + 0x31C);
	reinterpret_cast<WpGuiDrawableNode *>(m_target)->drawDepth(renderCtx, camCtx);
}

WpGuiTexture *g_guiDefaultWhiteTex;

static inline float32x4_t wpGuiReadRgbaU8(const uint8_t *src)
{
	float32x4_t v = {
		static_cast<float>(src[0]),
		static_cast<float>(src[1]),
		static_cast<float>(src[2]),
		static_cast<float>(src[3]),
	};
	return vmulq_f32(v, vdupq_n_f32(1.0f / 255.0f));
}

/* 0x8112dad4 */
__attribute__((noinline))
WpGuiTexture *wpGuiDvsReadTexture(WpGuiStreamReader *stream, void *texMgrCtx, const char *gxtDir)
{
	uint8_t *cur = stream->m_cur;
	int16_t scaleRaw = *reinterpret_cast<const int16_t *>(cur);
	uint8_t filterByte = cur[2];
	uint8_t addrFlags = cur[3];
	const char *texName = reinterpret_cast<const char *>(cur + 4);
	stream->m_cur = cur + 0x24;

	WpGuiTexture *tex = NULL;
	if (texName[0] != '\0') {
		void *mem = wpGuiAllocGfxObj(sizeof(WpGuiTexture));
		if (mem != NULL)
			tex = wpGuiTexCreateFromName(static_cast<WpGuiTexture *>(mem), texName,
						     static_cast<WpGuiTexLoader *>(texMgrCtx), gxtDir);
	} else {
		void *mem = wpGuiAllocGfxObj(sizeof(WpGuiTexture));
		if (mem != NULL)
			tex = new (mem) WpGuiTexture(*g_guiDefaultWhiteTex);
	}

	tex->m_flag = static_cast<uint8_t>(filterByte >> 4);
	tex->m_scale = static_cast<float>(scaleRaw) * 0.0078125f;
	SceGxmTextureFilter filt = ((filterByte & 0x0Fu) != 0u)
		? SCE_GXM_TEXTURE_FILTER_LINEAR
		: SCE_GXM_TEXTURE_FILTER_POINT;
	wpGuiTextureSetFilter(tex, filt, filt);

	SceGxmTextureAddrMode uMode;
	if ((addrFlags & 1u) != 0u)
		uMode = SCE_GXM_TEXTURE_ADDR_REPEAT;
	else if ((addrFlags & 4u) != 0u)
		uMode = SCE_GXM_TEXTURE_ADDR_MIRROR;
	else
		uMode = SCE_GXM_TEXTURE_ADDR_CLAMP;

	SceGxmTextureAddrMode vMode;
	if ((addrFlags & 2u) != 0u)
		vMode = SCE_GXM_TEXTURE_ADDR_REPEAT;
	else if ((addrFlags & 8u) != 0u)
		vMode = SCE_GXM_TEXTURE_ADDR_MIRROR;
	else
		vMode = SCE_GXM_TEXTURE_ADDR_CLAMP;

	wpGuiTextureSetAddrMode(tex, uMode, vMode);

	if (texName[0] != '\0' && tex->m_data == NULL) {
		delete tex;
		return NULL;
	}
	return tex;
}

/* 0x8112dbdc */
__attribute__((noinline))
void wpGuiDvsReadMaterial(WpGuiMaterial *mat, WpGuiStreamReader *stream,
			  void *texMgrCtx, const char *gxtDir)
{
	uint8_t *cur = stream->m_cur;
	uint32_t wordCount = *reinterpret_cast<const uint32_t *>(cur);
	uint32_t flags = *reinterpret_cast<const uint32_t *>(cur + 4);
	uint32_t dirtyFlags = *reinterpret_cast<const uint32_t *>(cur + 8);
	mat->m_flags = flags;
	mat->m_dirtyFlags = dirtyFlags;

	float32x4_t ambientColor = wpGuiReadRgbaU8(cur + 16);
	float32x4_t diffuseColor = wpGuiReadRgbaU8(cur + 20);
	float32x4_t specularColor = wpGuiReadRgbaU8(cur + 24);
	float32x4_t emissiveColor = wpGuiReadRgbaU8(cur + 28);
	vst1q_f32(mat->m_color0, ambientColor);
	vst1q_f32(mat->m_color1, diffuseColor);
	vst1q_f32(mat->m_color2, specularColor);
	vst1q_f32(mat->m_color3, emissiveColor);

	float shininess = static_cast<float>(cur[32]) * 0.03125f;
	float specularScale = static_cast<float>(cur[33]) * 0.0078125f;
	float32x4_t scaledSpecular = vmulq_n_f32(specularColor, specularScale);
	vst1q_f32(mat->m_color2, scaledSpecular);
	mat->m_params[0] = shininess;
	mat->m_params[2] = specularScale;
	mat->m_params[3] = static_cast<float>(cur[34]) * 0.0078125f;
	mat->m_params[1] = static_cast<float>(cur[35]);

	float sx = vgetq_lane_f32(scaledSpecular, 0);
	float sy = vgetq_lane_f32(scaledSpecular, 1);
	float sz = vgetq_lane_f32(scaledSpecular, 2);
	if (sx * sx + sy * sy + sz * sz > 0.0f) {
		dirtyFlags |= 0x02000000u;
		mat->m_dirtyFlags = dirtyFlags;
	}

	mat->m_params[4] = *reinterpret_cast<const float *>(cur + 36);
	mat->m_params[5] = *reinterpret_cast<const float *>(cur + 40);
	mat->m_params[6] = *reinterpret_cast<const float *>(cur + 44);
	stream->m_cur = cur + 48;

	WpGuiTexture *tex0 = NULL;
	if ((dirtyFlags & 1u) != 0u) {
		tex0 = wpGuiDvsReadTexture(stream, texMgrCtx, gxtDir);
		dirtyFlags = mat->m_dirtyFlags;
	}
	mat->m_textures[0] = tex0;

	WpGuiTexture *tex1 = NULL;
	if ((dirtyFlags & 0x1000u) != 0u) {
		tex1 = wpGuiDvsReadTexture(stream, texMgrCtx, gxtDir);
		dirtyFlags = mat->m_dirtyFlags;
		tex0 = static_cast<WpGuiTexture *>(mat->m_textures[0]);
	}
	mat->m_textures[1] = tex1;

	if (tex0 == NULL && tex1 != NULL) {
		mat->m_textures[0] = tex1;
		mat->m_textures[1] = NULL;
		dirtyFlags = (dirtyFlags & ~0x1000u) | 1u;
		mat->m_dirtyFlags = dirtyFlags;
	}

	WpGuiTexture *tex2 = NULL;
	if ((dirtyFlags & 8u) != 0u) {
		tex2 = wpGuiDvsReadTexture(stream, texMgrCtx, gxtDir);
		dirtyFlags = mat->m_dirtyFlags;
	}
	mat->m_textures[2] = tex2;

	WpGuiTexture *tex3 = NULL;
	if ((dirtyFlags & 0x8002u) != 0u) {
		tex3 = wpGuiDvsReadTexture(stream, texMgrCtx, gxtDir);
		dirtyFlags = mat->m_dirtyFlags;
	}
	mat->m_textures[3] = tex3;

	WpGuiTexture *tex4 = NULL;
	if ((dirtyFlags & 4u) != 0u) {
		tex4 = wpGuiDvsReadTexture(stream, texMgrCtx, gxtDir);
		dirtyFlags = mat->m_dirtyFlags;
	}
	mat->m_textures[4] = tex4;

	if ((dirtyFlags & 0x400u) != 0u) {
		mat->m_textures[2] = wpGuiDvsReadTexture(stream, texMgrCtx, gxtDir);
		mat->m_textures[1] = wpGuiDvsReadTexture(stream, texMgrCtx, gxtDir);
	}

	stream->m_cur = stream->m_base + wordCount * 4u;
}

/* 0x8112f49e */
__attribute__((noinline))
void wpGuiDvsReadMaterials(BxVFontPanelBucketState *panel, WpGuiStreamReader *stream,
			   void *texMgrCtx, const char *gxtDir)
{
	uint8_t *panelBytes = reinterpret_cast<uint8_t *>(panel);
	const uint32_t *hdr = reinterpret_cast<const uint32_t *>(stream->m_cur);
	uint32_t wordCount = hdr[0];
	int16_t matCount = static_cast<int16_t>(hdr[1]);
	*reinterpret_cast<int16_t *>(panelBytes + 0x124) = matCount;

	if (matCount <= 0) {
		*reinterpret_cast<WpGuiMaterial **>(panelBytes + 0x180) = NULL;
	} else {
		stream->m_cur += 8;
		void *raw = bxVFontMaterialArrayNew(static_cast<size_t>(matCount) * sizeof(WpGuiMaterial) + 8u);
		WpGuiMaterial *mats = NULL;
		if (raw != NULL) {
			static_cast<int *>(raw)[1] = matCount;
			mats = reinterpret_cast<WpGuiMaterial *>(static_cast<uint8_t *>(raw) + 8);
			for (int i = 0; i < matCount; ++i) {
				new (&mats[i]) WpGuiMaterial();
				mats[i].init();
			}
		}
		*reinterpret_cast<WpGuiMaterial **>(panelBytes + 0x180) = mats;
		for (int i = 0; i < matCount; ++i)
			wpGuiDvsReadMaterial(&mats[i], stream, texMgrCtx, gxtDir);
	}
	stream->m_cur = stream->m_base + wordCount * 4u;
}

struct WpGuiNodePropBucket {
	virtual ~WpGuiNodePropBucket() {}
	void *m_listVtable;
	void *m_head;
	void *m_tail;
};

struct WpGuiNodePropEntry {
	virtual ~WpGuiNodePropEntry() {}
	WpGuiNodePropEntry *m_prev;
	WpGuiNodePropEntry *m_next;
	int m_index;
};

/* 0x8112e4ae */
__attribute__((noinline))
void wpGuiNodeReadProps(WpGuiNodeBase2 *node, WpGuiStreamReader *stream)
{
	uint8_t *nodeBytes = reinterpret_cast<uint8_t *>(node);
	int propCount = *reinterpret_cast<const int *>(stream->m_cur);
	stream->m_cur += 4;

	uint8_t **props = static_cast<uint8_t **>(
		bxVFontPoolAlloc(static_cast<unsigned int>(propCount * 4), g_guiLibAllocator));
	*reinterpret_cast<uint8_t ***>(nodeBytes + 0x250) = props;

	WpGuiPropList **buckets = static_cast<WpGuiPropList **>(
		bxVFontPoolAlloc(0x80u, g_guiLibAllocator));
	*reinterpret_cast<WpGuiPropList ***>(nodeBytes + 0x254) = buckets;
	memset(buckets, 0, 0x80u);

	for (int i = 0; i < propCount; ++i) {
		uint8_t *propData = stream->m_cur;
		props[i] = propData;
		uint32_t bucketIdx = *reinterpret_cast<const uint32_t *>(propData) & 0x1Fu;
		WpGuiPropList *bucket = buckets[bucketIdx];
		if (bucket == NULL) {
			void *bmem = wpGuiAllocGfxObj(0x14u);
			bucket = (bmem != NULL) ? new (bmem) WpGuiPropList() : NULL;
			buckets[bucketIdx] = bucket;
		}
		void *emem = wpGuiAllocGfxObj(0x10u);
		WpGuiPropEntry *entry = (emem != NULL) ? new (emem) WpGuiPropEntry() : NULL;
		entry->m_index = i;
		entry->m_prev = reinterpret_cast<WpGuiPropEntry *>(&bucket->m_headBase);
		entry->m_next = bucket->m_head;
		if (bucket->m_head != NULL)
			bucket->m_head->m_prev = entry;
		bucket->m_head = entry;

		int16_t payloadLen = *reinterpret_cast<const int16_t *>(propData + 6);
		stream->m_cur += payloadLen + 8;
	}
}

/* 0x8112f102 */
__attribute__((noinline))
void wpGuiDvsReadNodes(BxVFontPanelBucketState *panel, WpGuiStreamReader *stream)
{
	uint8_t *panelBytes = reinterpret_cast<uint8_t *>(panel);
	int16_t nodeCount = *reinterpret_cast<const int16_t *>(stream->m_cur);
	*reinterpret_cast<int16_t *>(panelBytes + 0x120) = nodeCount;
	stream->m_cur += 4;

	WpGuiNodeBase2 **nodes = static_cast<WpGuiNodeBase2 **>(
		bxVFontPoolAlloc(static_cast<unsigned int>((nodeCount + 1) * 4), g_guiLibAllocator));
	*reinterpret_cast<WpGuiNodeBase2 ***>(panelBytes + 0x170) = nodes;

	uint8_t *nodeStates = static_cast<uint8_t *>(
		bxVFontPoolAlloc(static_cast<unsigned int>(nodeCount * 6), g_guiLibAllocator));
	*reinterpret_cast<uint8_t **>(panelBytes + 0x174) = nodeStates;

	const int16_t *meta = reinterpret_cast<const int16_t *>(stream->m_cur);
	*reinterpret_cast<int16_t *>(panelBytes + 0x1AC) = meta[0];
	*reinterpret_cast<int16_t *>(panelBytes + 0x1AE) = meta[1];
	*reinterpret_cast<int16_t *>(panelBytes + 0x1B0) = meta[2];
	*reinterpret_cast<int16_t *>(panelBytes + 0x1B2) = meta[3];
	stream->m_cur = reinterpret_cast<uint8_t *>(
		(reinterpret_cast<uintptr_t>(&meta[meta[4] + 6]) + 1u) & ~3u);

	for (int i = 0; i < nodeCount; ++i) {
		uint8_t *cur = stream->m_cur;
		uint32_t wordOffset = *reinterpret_cast<const uint32_t *>(cur);
		stream->m_cur = cur + 4;
		uint8_t *namePtr = cur + 6;
		uint8_t *state = nodeStates + i * 6;
		*reinterpret_cast<uint16_t *>(state + 2) = 0;
		*reinterpret_cast<uint16_t *>(state + 4) = 0;

		uint16_t nameLen = *reinterpret_cast<const uint16_t *>(cur + 4);
		stream->m_cur = namePtr + nameLen;
		int16_t nodeType = *reinterpret_cast<const int16_t *>(namePtr + nameLen);
		stream->m_cur += 2;

		WpGuiNodeBase2 *node = NULL;
		void *mem = NULL;
		switch (nodeType) {
		case 1:
			mem = wpGuiAllocGfxObj(0x498u);
			if (mem != NULL)
				node = new (mem) WpGuiDrawableNode();
			break;
		case 3:
			mem = wpGuiAllocGfxObj(0x328u);
			if (mem != NULL)
				node = static_cast<WpGuiNodeBase2 *>(bxVFontRootNodeInit(mem));
			break;
		case 4:
			mem = wpGuiAllocGfxObj(0x378u);
			if (mem != NULL)
				node = new (mem) WpGuiNodeMeshHolder();
			break;
		case 5:
			mem = wpGuiAllocGfxObj(0x458u);
			if (mem != NULL)
				node = new (mem) WpGuiNodeEffect();
			break;
		case 6:
			mem = wpGuiAllocGfxObj(0x340u);
			if (mem != NULL)
				node = new (mem) WpGuiNodeLightFalloff();
			if (*reinterpret_cast<int16_t *>(panelBytes + 0x122) < 0)
				*reinterpret_cast<int16_t *>(panelBytes + 0x122) = static_cast<int16_t>(i);
			break;
		case 7:
			mem = wpGuiAllocGfxObj(0x360u);
			if (mem != NULL)
				node = new (mem) WpGuiNodeJoint();
			break;
		case 8:
			mem = wpGuiAllocGfxObj(0x330u);
			if (mem != NULL)
				node = new (mem) WpGuiNodeSpriteIndex();
			break;
		case 9:
			mem = wpGuiAllocGfxObj(0x398u);
			if (mem != NULL)
				node = new (mem) WpGuiNodeCameraAspect();
			break;
		case 10:
			mem = wpGuiAllocGfxObj(0x3F0u);
			if (mem != NULL)
				node = new (mem) WpGuiNodeBlendShape();
			break;
		case 12:
			mem = wpGuiAllocGfxObj(0x380u);
			if (mem != NULL)
				node = new (mem) WpGuiNodeCameraTarget();
			break;
		case 14:
			mem = wpGuiAllocGfxObj(0x350u);
			if (mem != NULL)
				node = new (mem) WpGuiNodeLocator();
			break;
		case 15:
			mem = wpGuiAllocGfxObj(0x4A8u);
			if (mem != NULL)
				node = new (mem) WpGuiNodeBoneDrawable();
			break;
		default:
			break;
		}

		nodes[i] = node;
		uint8_t *nodeBytes = reinterpret_cast<uint8_t *>(node);
		*reinterpret_cast<uint8_t **>(nodeBytes + 0x274) = namePtr;
		*reinterpret_cast<int16_t *>(nodeBytes + 0x268) = static_cast<int16_t>(i);
		*reinterpret_cast<BxVFontPanelBucketState **>(nodeBytes + 0x27C) = panel;

		node->WpGuiNodeBase2::updateNode(stream);
		if ((*reinterpret_cast<const uint16_t *>(nodeBytes + 0x29C) & 0x10u) != 0u)
			wpGuiNodeReadProps(node, stream);

		uint8_t *afterNode = stream->m_base + wordOffset * 4u;
		uint32_t endWord = *reinterpret_cast<const uint32_t *>(afterNode);
		stream->m_cur = afterNode + 4;
		node->updateNode(stream);

		int16_t parentIdx = *reinterpret_cast<const int16_t *>(nodeBytes + 0x298);
		if (nodeType == 1 || nodeType == 15) {
			*reinterpret_cast<uint16_t *>(state + 2) =
				*reinterpret_cast<const uint16_t *>(nodeBytes + 0x348);
		} else if (nodeType == 7) {
			*reinterpret_cast<uint16_t *>(state + 4) = 1u;
		} else if (nodeType == 12 && parentIdx >= 0) {
			uint8_t *parentBytes = reinterpret_cast<uint8_t *>(nodes[parentIdx]);
			if (*reinterpret_cast<const uint32_t *>(parentBytes + 0x26C) == 12u)
				wpGuiNodeSetRootClipParent(parentBytes, i);
		}

		*reinterpret_cast<int16_t *>(state) = parentIdx;
		if (parentIdx >= 0) {
			uint8_t *pstate = nodeStates + parentIdx * 6;
			if ((*reinterpret_cast<const uint16_t *>(pstate + 4) & 1u) != 0u)
				*reinterpret_cast<uint16_t *>(state + 4) |= 1u;
		}
		stream->m_cur = stream->m_base + endWord * 4u;
	}

	nodes[nodeCount] = NULL;
	if (*reinterpret_cast<int16_t *>(panelBytes + 0x122) < 0)
		*reinterpret_cast<int16_t *>(panelBytes + 0x122) = nodeCount;
}

/* 0x81131afc */
__attribute__((noinline))
void wpGuiPanelBuildBindCounts(BxVFontPanelBucketState *panel)
{
	uint8_t *panelBytes = reinterpret_cast<uint8_t *>(panel);
	const int16_t *list = *reinterpret_cast<const int16_t *const *>(panelBytes + 0x1D0);
	WpGuiNodeBase2 **nodes = *reinterpret_cast<WpGuiNodeBase2 ***>(panelBytes + 0x170);
	for (;;) {
		int16_t nodeIdx = *list++;
		if (nodeIdx < 0)
			break;
		uint8_t *nodeBytes = reinterpret_cast<uint8_t *>(nodes[nodeIdx]);
		int16_t maxIdx = static_cast<int16_t>(
			nodeIdx + *reinterpret_cast<const uint16_t *>(nodeBytes + 0x2A2));
		int16_t count = 0;
		for (;;) {
			int16_t child = *list++;
			if (child < 0 || child > maxIdx)
				break;
			++count;
		}
		*reinterpret_cast<int16_t *>(nodeBytes + 0x40C) = count;
	}
}

/* 0x812293A8 */
struct WpGuiSceneAuxObj : public WpGuiMaterialBase {
	virtual ~WpGuiSceneAuxObj() {}
};

/* 0x8112f560 */
__attribute__((noinline))
void *wpGuiDvsCreate(void *mem, void *data, void *texMgrCtx, const char *gxtDir)
{
	uint8_t *panelBytes = static_cast<uint8_t *>(mem);
	BxVFontPanelBucketState *panel = static_cast<BxVFontPanelBucketState *>(mem);
	new (panelBytes + 0x188) WpGuiSceneAuxObj();
	*reinterpret_cast<uint32_t *>(panelBytes + 0x18C) = 0u;
	*reinterpret_cast<uint32_t *>(panelBytes + 0x190) = 0u;
	*reinterpret_cast<uint32_t *>(panelBytes + 0x1A0) = 0u;
	*reinterpret_cast<uint32_t *>(panelBytes + 0x1A4) = 0u;
	*reinterpret_cast<uint32_t *>(panelBytes + 0x1FC) = 0u;

	wpGuiPanelStateInit(panel);
	*reinterpret_cast<uint16_t *>(panelBytes + 0x08) |= 0x10u;
	*reinterpret_cast<int16_t *>(panelBytes + 0x120) = -1;

	uint8_t *src = static_cast<uint8_t *>(data);
	const char *name = reinterpret_cast<const char *>(src + 14);
	uint32_t version = *reinterpret_cast<const uint32_t *>(src + 4);
	uint32_t headerWords = *reinterpret_cast<const uint32_t *>(src + 8);
	*reinterpret_cast<uint32_t *>(panelBytes + 0x04) = version;
	*reinterpret_cast<const char **>(panelBytes + 0x10C) = name;
	*reinterpret_cast<uint32_t *>(panelBytes + 0x110) = wpGuiHashString(name);

	uint16_t nameLen = *reinterpret_cast<const uint16_t *>(src + 12);
	uint8_t *cur = src + 14 + nameLen;
	uint32_t panelColorFlags = static_cast<uint32_t>(cur[0]) |
		(static_cast<uint32_t>(cur[1]) << 8) |
		(static_cast<uint32_t>(cur[2]) << 16) |
		(static_cast<uint32_t>(cur[3]) << 24);
	*reinterpret_cast<uint32_t *>(panelBytes + 0x1FC) = panelColorFlags;

	float32x4_t color = wpGuiReadRgbaU8(cur + 4);
	vst1q_f32(reinterpret_cast<float *>(panelBytes + 0x200), color);

	WpGuiStreamReader stream;
	stream.m_base = src;
	stream.m_cur = src + headerWords * 4u;

	wpGuiDvsReadMaterials(panel, &stream, texMgrCtx, gxtDir);
	wpGuiDvsReadNodes(panel, &stream);
	wpGuiPanelBuildMesh(panel);
	bxVFontPanelLinkBucketA(panel);
	bxVFontPanelLinkBucketB(panel);
	wpGuiPanelBuildBindCounts(panel);
	return panel;
}

/* 0x8113a1a2 */
__attribute__((noinline))
void wpGuiFrustumBuildOrtho(WpGuiFrustum *frustum)
{
	using namespace sce::Vectormath::Simd::Aos;
	Vector4 fov = frustum->m_fovScale;
	frustum->m_localPt[0] = fov;
	frustum->m_localPt[1] = mulPerElem(fov, Vector4(-1.0f, 1.0f, 1.0f, 1.0f));
	frustum->m_localPt[2] = mulPerElem(fov, Vector4(1.0f, -1.0f, 1.0f, 1.0f));
	frustum->m_localPt[3] = mulPerElem(fov, Vector4(-1.0f, -1.0f, 1.0f, 1.0f));

	frustum->m_localDir[0] = Vector4(0.0f, 0.0f, -1.0f, 0.0f);
	frustum->m_localDir[1] = Vector4(0.0f, 0.0f, -1.0f, 0.0f);
	frustum->m_localDir[2] = Vector4(0.0f, 0.0f, -1.0f, 0.0f);
	frustum->m_localDir[3] = Vector4(0.0f, 0.0f, -1.0f, 0.0f);

	frustum->m_localNrm[0] = Vector4(-1.0f, 0.0f, 0.0f, 0.0f);
	frustum->m_localNrm[1] = Vector4(1.0f, 0.0f, 0.0f, 0.0f);
	frustum->m_localNrm[2] = Vector4(0.0f, -1.0f, 0.0f, 0.0f);
	frustum->m_localNrm[3] = Vector4(0.0f, 1.0f, 0.0f, 0.0f);
}

/* 0x8113a2d8 */
__attribute__((noinline))
void wpGuiFrustumLoadMatrix(uint8_t *light, const void *worldMat, float aspect)
{
	using namespace sce::Vectormath::Simd::Aos;
	WpGuiFrustum *frustum = *reinterpret_cast<WpGuiFrustum *const *>(light + 0x114);
	if (frustum == NULL)
		return;
	memcpy(&frustum->m_world, worldMat, sizeof(Matrix4));
	const uint8_t *node = *reinterpret_cast<const uint8_t *const *>(light + 0x100);
	float rangeMin = *reinterpret_cast<const float *>(node + 0x330);
	float fovTan = *reinterpret_cast<const float *>(light + 0x104);
	float halfH = rangeMin * fovTan;
	frustum->m_fovScale = Vector4(aspect * halfH, halfH, -rangeMin, 0.0f);

	uint16_t camFlags = *reinterpret_cast<const uint16_t *>(node + 0x374);
	if ((camFlags & 1u) != 0u)
		wpGuiFrustumBuildOrtho(frustum);
	else
		wpGuiFrustumBuildLocal(frustum);
	wpGuiFrustumUpdatePlanes(frustum);
}

/* 0x811296f4 */
__attribute__((noinline))
void wpGuiRenderLayerPrepareLight(void *lightPtr, void *nodePtr, void *targetPtr)
{
	using namespace sce::Vectormath::Simd::Aos;
	uint8_t *light = static_cast<uint8_t *>(lightPtr);
	uint8_t *node = static_cast<uint8_t *>(nodePtr);
	uint8_t *target = static_cast<uint8_t *>(targetPtr);

	float targetAspect = 1.0f;
	if (target != NULL) {
		uint32_t targetW = *reinterpret_cast<const uint32_t *>(target + 0x10);
		uint32_t targetH = *reinterpret_cast<const uint32_t *>(target + 0x14);
		targetAspect = static_cast<float>(targetW) / static_cast<float>(targetH);
	}

	float fov = *reinterpret_cast<const float *>(node + 0x33C);
	float zoom = *reinterpret_cast<const float *>(node + 0x358);
	*reinterpret_cast<uint8_t **>(light + 0x100) = node;
	float tanHalf = tanf((fov * zoom) * 0.5f);
	*reinterpret_cast<float *>(light + 0x104) = tanHalf;

	float invAspect = 1.0f / targetAspect;
	float nearZ = *reinterpret_cast<const float *>(node + 0x32C);
	float farZ = *reinterpret_cast<const float *>(node + 0x330);
	uint16_t camFlags = *reinterpret_cast<const uint16_t *>(node + 0x374);

	if ((camFlags & 1u) != 0u) {
		float orthoScale = *reinterpret_cast<const float *>(node + 0x340);
		float halfH = orthoScale * tanHalf;
		float halfW = invAspect * halfH;
		float left = -halfW;
		float right = halfW;
		if ((camFlags & 0x10u) != 0u) {
			left = halfW;
			right = -halfW;
		}
		Matrix4 orthoProj = Matrix4::orthographic(left, right, -halfH, halfH, nearZ, farZ);
		*reinterpret_cast<Matrix4 *>(light + 0x40) = orthoProj;
	} else {
		float fovY = atanf(tanHalf * invAspect) * 2.0f;
		Matrix4 perspProj = Matrix4::perspective(fovY, targetAspect, nearZ, farZ);
		*reinterpret_cast<Matrix4 *>(light + 0x40) = perspProj;
	}

	const Matrix4 *nodeWorld = reinterpret_cast<const Matrix4 *>(node + 0x08);
	if (zoom >= 1.0f) {
		Matrix4 viewMat = inverse(*nodeWorld);
		*reinterpret_cast<Matrix4 *>(light + 0x00) = viewMat;
		wpGuiFrustumLoadMatrix(light, nodeWorld, invAspect);
	} else {
		float yaw = atanf(tanf(fov * 0.5f) * *reinterpret_cast<const float *>(node + 0x348));
		float pitch = atanf(tanf(fov * 0.5f) * invAspect * *reinterpret_cast<const float *>(node + 0x34C));
		Matrix4 offsetRot = Matrix4::rotationY(yaw) * Matrix4::rotationX(pitch);
		Matrix4 worldMat = (*nodeWorld) * offsetRot;
		Matrix4 viewMat = inverse(worldMat);
		*reinterpret_cast<Matrix4 *>(light + 0x00) = viewMat;
		wpGuiFrustumLoadMatrix(light, &worldMat, invAspect);
	}

	Matrix4 prevVP = *reinterpret_cast<const Matrix4 *>(light + 0x80);
	*reinterpret_cast<Matrix4 *>(light + 0xC0) = prevVP;
	Matrix4 projMat = *reinterpret_cast<const Matrix4 *>(light + 0x40);
	Matrix4 viewMat = *reinterpret_cast<const Matrix4 *>(light + 0x00);
	*reinterpret_cast<Matrix4 *>(light + 0x80) = projMat * viewMat;
}

/* 0x81130e80 */
__attribute__((noinline))
void wpGuiMorphPackBuffers(uint8_t *morphDesc, const float32x4_t *positions,
			   const float32x4_t *normals, float scale)
{
	*reinterpret_cast<float *>(morphDesc + 0x0C) = scale;
	uint32_t count = *reinterpret_cast<const uint32_t *>(morphDesc + 0x3C);
	float invScale = 1.0f / scale;
	int16_t *dstPos = *reinterpret_cast<int16_t **>(morphDesc + 0x40);
	for (uint32_t i = 0; i < count; ++i) {
		float32x4_t pScaled = vmulq_n_f32(positions[i], invScale);
		dstPos[0] = static_cast<int16_t>(static_cast<int>(vgetq_lane_f32(pScaled, 0)));
		dstPos[1] = static_cast<int16_t>(static_cast<int>(vgetq_lane_f32(pScaled, 1)));
		dstPos[2] = static_cast<int16_t>(static_cast<int>(vgetq_lane_f32(pScaled, 2)));
		dstPos += 3;
	}

	int8_t *dstNrm = *reinterpret_cast<int8_t **>(morphDesc + 0x44);
	if (dstNrm != NULL) {
		for (uint32_t i = 0; i < count; ++i) {
			float32x4_t nScaled = vmulq_n_f32(normals[i], 127.0f);
			dstNrm[0] = static_cast<int8_t>(static_cast<int>(vgetq_lane_f32(nScaled, 0)));
			dstNrm[1] = static_cast<int8_t>(static_cast<int>(vgetq_lane_f32(nScaled, 1)));
			dstNrm[2] = static_cast<int8_t>(static_cast<int>(vgetq_lane_f32(nScaled, 2)));
			dstNrm += 3;
		}
	}
}

static inline float32x4_t wpGuiNormalizeVec3(float32x4_t v)
{
	float vx = vgetq_lane_f32(v, 0);
	float vy = vgetq_lane_f32(v, 1);
	float vz = vgetq_lane_f32(v, 2);
	float lenSq = vx * vx + vy * vy + vz * vz;
	float32x4_t d = vdupq_n_f32(lenSq);
	float32x4_t est = vrsqrteq_f32(d);
	est = vmulq_f32(est, vrsqrtsq_f32(vmulq_f32(est, est), d));
	est = vmulq_f32(est, vrsqrtsq_f32(vmulq_f32(est, est), d));
	return vmulq_f32(v, est);
}

/* 0x811327d8 */
__attribute__((noinline))
void wpGuiAnimSubmitTrack(void *ownerPtr, void *trackPtr)
{
	uint8_t *owner = static_cast<uint8_t *>(ownerPtr);
	uint8_t *track = static_cast<uint8_t *>(trackPtr);
	if (track[0x84] == 0u)
		return;
	track[0x84] = 0u;

	uint8_t *node = *reinterpret_cast<uint8_t *const *>(track + 0x04);
	uint8_t *trackDesc = *reinterpret_cast<uint8_t *const *>(track + 0x08);
	const float *weights = *reinterpret_cast<const float *const *>(track + 0x80);
	uint8_t *morph = *reinterpret_cast<uint8_t *const *>(node + 0x414);
	int count = *reinterpret_cast<const int *>(morph + 0x3C);
	int hasNormals = *reinterpret_cast<const int *>(morph + 0x18);
	const int16_t *vertMap = *reinterpret_cast<const int16_t *const *>(morph + 0x4C);
	const int16_t *basePos = *reinterpret_cast<const int16_t *const *>(morph + 0x10);
	float baseScale = *reinterpret_cast<const float *>(morph + 0x14);
	int16_t chanCount = *reinterpret_cast<const int16_t *>(trackDesc + 0xC8);
	const uint8_t *chanBase = *reinterpret_cast<const uint8_t *const *>(trackDesc + 0x04);
	uint8_t *const *nodes = *reinterpret_cast<uint8_t *const *const *>(owner + 0x170);
	uint16_t shapeSlot = *reinterpret_cast<const uint16_t *>(node + 0x410);
	float maxCoord = 1.0f;

	float32x4_t *posAccum = static_cast<float32x4_t *>(
		alloca((static_cast<size_t>(count) * sizeof(float32x4_t) + 7u) & ~7u));
	float32x4_t *nrmAccum = hasNormals
		? static_cast<float32x4_t *>(
			alloca((static_cast<size_t>(count) * sizeof(float32x4_t) + 7u) & ~7u))
		: NULL;

	for (int i = 0; i < count; ++i) {
		const int16_t *bp = basePos + vertMap[i] * 3;
		float32x4_t pv = {
			static_cast<float>(bp[0]),
			static_cast<float>(bp[1]),
			static_cast<float>(bp[2]),
			0.0f
		};
		posAccum[i] = vmulq_n_f32(pv, baseScale);
		if (hasNormals)
			nrmAccum[i] = vdupq_n_f32(0.0f);
	}

	float totalWeight = 0.0f;
	for (int c = 0; c < chanCount; ++c) {
		const uint8_t *ch = chanBase + c * 12;
		if (ch[10] != 16u)
			continue;
		float w = weights[c * 2];
		if (w == 0.0f)
			continue;
		totalWeight += w;
		int16_t targetIdx = *reinterpret_cast<const int16_t *>(ch + 6);
		const uint8_t *targetNode = nodes[targetIdx];
		const uint8_t *shapeBase = *reinterpret_cast<const uint8_t *const *>(targetNode + 0x418);
		const uint8_t *shape = shapeBase + shapeSlot * 112u;
		const int16_t *deltaPos = *reinterpret_cast<const int16_t *const *>(shape + 0x08);
		float deltaScale = *reinterpret_cast<const float *>(shape + 0x0C);
		const int8_t *deltaNrm = *reinterpret_cast<const int8_t *const *>(shape + 0x18);

		for (int i = 0; i < count; ++i) {
			int16_t vi = vertMap[i];
			const int16_t *dp = deltaPos + vi * 3;
			float32x4_t dv = {
				static_cast<float>(dp[0]),
				static_cast<float>(dp[1]),
				static_cast<float>(dp[2]),
				0.0f
			};
			posAccum[i] = vmlaq_n_f32(
				posAccum[i], vmulq_n_f32(dv, deltaScale), w);
			if (hasNormals) {
				const int8_t *dn = deltaNrm + vi * 3;
				float32x4_t nv = {
					static_cast<float>(dn[0]),
					static_cast<float>(dn[1]),
					static_cast<float>(dn[2]),
					0.0f
				};
				nrmAccum[i] = vmlaq_n_f32(
					nrmAccum[i],
					vmulq_n_f32(nv, 1.0f / 127.0f), w);
			}
		}
	}

	if (hasNormals) {
		float baseWeight = 1.0f - totalWeight;
		const int8_t *baseNrm = *reinterpret_cast<const int8_t *const *>(morph + 0x1C);
		for (int i = 0; i < count; ++i) {
			float32x4_t n = nrmAccum[i];
			if (baseWeight > 0.0f) {
				const int8_t *bn = baseNrm + vertMap[i] * 3;
				float32x4_t bv = {
					static_cast<float>(bn[0]),
					static_cast<float>(bn[1]),
					static_cast<float>(bn[2]),
					0.0f
				};
				n = vmlaq_n_f32(n, vmulq_n_f32(bv, 1.0f / 127.0f), baseWeight);
			}
			nrmAccum[i] = wpGuiNormalizeVec3(n);
		}
	}

	wpGuiMorphPackBuffers(morph, posAccum, nrmAccum, maxCoord);
	WpGuiVertexCopyStream *streamA = *reinterpret_cast<WpGuiVertexCopyStream *const *>(morph + 0x68);
	const int16_t *indices = *reinterpret_cast<const int16_t *const *>(morph + 0x48);
	const int16_t *packedPos = *reinterpret_cast<const int16_t *const *>(morph + 0x40);
	wpGuiCopyIndexedInt16x3(streamA, packedPos, indices);
	WpGuiVertexCopyStream *streamB = *reinterpret_cast<WpGuiVertexCopyStream *const *>(morph + 0x6C);
	if (streamB != NULL)
		wpGuiCopyIndexedInt16x3(streamB, packedPos, indices);
	if (hasNormals) {
		const int8_t *packedNrm = *reinterpret_cast<const int8_t *const *>(morph + 0x44);
		wpGuiCopyIndexedSnorm8x3(streamA, packedNrm, indices);
	}
}
