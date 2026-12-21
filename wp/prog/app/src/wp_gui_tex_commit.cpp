#include "wp_gui_material.h"
#include <gxm.h>

extern void *g_defaultTexA;
extern void *g_defaultTexB;
extern void wpGuiSurfaceHolderInit(void *holder);
extern void wpGuiSurfaceHolderTerm(void *holder);
extern void wpGuiTexAttachSurface(void *surface, void *tex, int flag);

struct WpGuiSurfaceHolder : public WpGuiMaterialBase {
	uint8_t m_data[0x84];

	WpGuiSurfaceHolder()
	{
		wpGuiSurfaceHolderInit(this);
	}
	virtual ~WpGuiSurfaceHolder()
	{
		wpGuiSurfaceHolderTerm(this);
	}
};

WpGuiSurfaceHolder g_defaultSurfaceA;
WpGuiSurfaceHolder g_defaultSurfaceB;

/* 0x81137304 */
__attribute__((noinline)) void wpGuiTexCommitDefault()
{
	void *memA = wpGuiAllocGfxObj(0x24u);
	g_defaultTexA = (memA != NULL) ? bxVFontTexInit(static_cast<WpGuiTexture *>(memA)) : NULL;
	bxVFontTexSetup(static_cast<WpGuiTexture *>(g_defaultTexA), 64, 64,
			SCE_GXM_TEXTURE_FORMAT_U8_1RRR, 1, 0x80000000u);
	wpGuiTexAttachSurface(&g_defaultSurfaceA, g_defaultTexA, 0);

	void *memB = wpGuiAllocGfxObj(0x24u);
	g_defaultTexB = (memB != NULL) ? bxVFontTexInit(static_cast<WpGuiTexture *>(memB)) : NULL;
	bxVFontTexSetup(static_cast<WpGuiTexture *>(g_defaultTexB), 64, 64,
			SCE_GXM_TEXTURE_FORMAT_U8_1RRR, 1, 0x80000000u);
	wpGuiTexAttachSurface(&g_defaultSurfaceB, g_defaultTexB, 0);
}
