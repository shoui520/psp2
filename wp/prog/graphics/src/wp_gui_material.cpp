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
	uint32_t m_tail[3];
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

extern void wpGuiPanelBuildMesh(BxVFontPanelBucketState *panel);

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
