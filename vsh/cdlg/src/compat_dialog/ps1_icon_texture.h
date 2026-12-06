/*
 * SceCompatDialogPlugin (vs0:sys/external/libcdlg_compat.suprx):
 * PS1 16x16 4-bit indexed CLUT icon texture builder (0x8103B8C8..0x8103BB0C).
 */
#ifndef PS1_ICON_TEXTURE_H
#define PS1_ICON_TEXTURE_H

#include <scetypes.h>
#include <std/memory>
#include <plugin.h>
#include <graphics/surface/surface.h>

class Ps1IconTexture {
public:
	static void Create(paf::Plugin *plugin);
	static void Destroy(void);
	static Ps1IconTexture *Instance(void);

	SceInt32 SetPalette(SceInt32 paletteMode, SceInt32 bppMode, const SceUInt16 *rawClut);
	SceInt32 CreateSurface(paf::intrusive_ptr<paf::graph::Surface> *outSurface,
			       SceInt32 width, SceInt32 height, const void *pixels);

	SceInt32 m_bppMode;
	SceInt32 m_paletteMode;
	paf::Plugin *m_plugin;
	SceInt32 m_numColors;
	paf::intrusive_ptr<paf::graph::SurfaceCLUT> m_clut;
	paf::graph::SurfacePool *m_surfacePool;
};

typedef char Ps1IconTextureSizeCheck[sizeof(Ps1IconTexture) == 24 ? 1 : -1];

#endif /* PS1_ICON_TEXTURE_H */
