/*
 * SceCompatDialogPlugin: PS1 4-bit CLUT icon texture builder
 * (0x8103B8C8..0x8103BB0C).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <plugin.h>
#include <graphics/surface/surface.h>
#include "ps1_icon_texture.h"

using namespace paf;

static Ps1IconTexture *s_ps1IconTex = NULL;

/* 0x8103B8C8 */
void Ps1IconTexture::Create(Plugin *plugin)
{
	if (s_ps1IconTex != NULL) {
		delete s_ps1IconTex;
		s_ps1IconTex = NULL;
	}

	Ps1IconTexture *inst = new Ps1IconTexture();
	if (inst != NULL) {
		inst->m_bppMode = 0;
		inst->m_paletteMode = 0;
		inst->m_plugin = plugin;
		inst->m_numColors = 0;
		inst->m_clut.clear();
		inst->m_surfacePool = plugin->m_surface_pool;
	}
	s_ps1IconTex = inst;
}

/* 0x8103B914 */
void Ps1IconTexture::Destroy(void)
{
	if (s_ps1IconTex != NULL) {
		delete s_ps1IconTex;
		s_ps1IconTex = NULL;
	}
}

/* 0x8103B942 */
Ps1IconTexture *Ps1IconTexture::Instance(void)
{
	return s_ps1IconTex;
}

/* 0x8103B94E */
SceInt32 Ps1IconTexture::SetPalette(SceInt32 paletteMode, SceInt32 bppMode,
	const SceUInt16 *rawClut)
{
	if (m_clut.get() != NULL)
		m_clut.clear();

	m_bppMode = bppMode;
	m_paletteMode = paletteMode;
	if (bppMode != 1)
		return (-2147483647);

	m_numColors = 16;
	if (paletteMode != 1)
		return (-2147483647);

	SceUInt32 rgba[16];
	for (SceInt32 i = 0; i < 16; ++i) {
		SceUInt16 entry = rawClut[i];
		SceUInt32 r = static_cast<SceUInt32>(entry & 0x1Fu) << 3;
		SceUInt32 g = static_cast<SceUInt32>((entry >> 5) & 0x1Fu) << 11;
		SceUInt32 b = static_cast<SceUInt32>((entry >> 10) & 0x1Fu) << 19;
		SceUInt32 a = (entry != 0) ? 0xFF000000u : 0x00000000u;
		rgba[i] = a | b | g | r;
	}

	intrusive_ptr<graph::SurfaceCLUT> clut(
		new graph::SurfaceCLUT(m_surfacePool, ImageMode_RGBA8888, 4 * m_numColors));
	m_clut = clut;
	ScePafGraphics_F4986A3A(m_clut.get(), rgba);
	return 0;
}

/* 0x8103BA5A */
SceInt32 Ps1IconTexture::CreateSurface(intrusive_ptr<graph::Surface> *outSurface,
	SceInt32 width, SceInt32 height, const void *pixels)
{
	if (m_bppMode != 1)
		return (-2147483647);

	intrusive_ptr<graph::Surface> surf(new graph::Surface(
		m_surfacePool, width, height, ImageMode_index4, ImageOrder_Linear, 1, 1, false));
	*outSurface = surf;

	void *dst = (*outSurface)->Lock(0);
	sce_paf_memcpy(dst, pixels, static_cast<size_t>((width * height) / 2));
	(*outSurface)->Unlock();
	(*outSurface)->AttachCLUT(m_clut);
	return 0;
}
