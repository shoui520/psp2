#include <gxm.h>
#include <stddef.h>
#include <stdint.h>

struct WpGuiSurfaceHolderFields {
	void *m_vtbl;
	uint8_t m_ownsTarget;
	void *m_colorData;
	void *m_depthData;
	int m_width;
	int m_height;
	int m_pitch;
	void *m_syncObj;
	SceGxmRenderTarget *m_renderTarget;
	SceGxmColorSurface m_colorSurface;
	SceGxmDepthStencilSurface m_depthSurface;
};

extern uint8_t g_guiDisplaySurfacesA[];
extern uint8_t g_guiDisplaySurfacesB[];

struct WpGuiDisplaySurfaceSlot {
	WpGuiSurfaceHolderFields m_fields;

	WpGuiDisplaySurfaceSlot()
	{
		m_fields.m_ownsTarget = 0;
		m_fields.m_width = 0;
		m_fields.m_height = 0;
		m_fields.m_pitch = 0;
		m_fields.m_colorData = NULL;
		m_fields.m_renderTarget = NULL;
		m_fields.m_syncObj = NULL;
		sceGxmDepthStencilSurfaceInitDisabled(&m_fields.m_depthSurface);
	}
};

static WpGuiDisplaySurfaceSlot s_displaySlotGroupA[3];
static WpGuiDisplaySurfaceSlot s_displaySlotGroupB[3];
static WpGuiDisplaySurfaceSlot s_displaySlotGroupC;

/* 0x8112a8ec */
__attribute__((noinline))
void wpGuiTermDisplaySurfacesA()
{
	WpGuiSurfaceHolderFields *surfs =
		reinterpret_cast<WpGuiSurfaceHolderFields *>(g_guiDisplaySurfacesA);
	for (int i = 2; i >= 0; --i) {
		if (surfs[i].m_ownsTarget != 0 && surfs[i].m_renderTarget != NULL) {
			sceGxmDestroyRenderTarget(surfs[i].m_renderTarget);
			surfs[i].m_renderTarget = NULL;
		}
	}
}

/* 0x8112a93a */
__attribute__((noinline))
void wpGuiTermDisplaySurfacesB()
{
	WpGuiSurfaceHolderFields *surfs =
		reinterpret_cast<WpGuiSurfaceHolderFields *>(g_guiDisplaySurfacesB);
	for (int i = 2; i >= 0; --i) {
		if (surfs[i].m_ownsTarget != 0 && surfs[i].m_renderTarget != NULL) {
			sceGxmDestroyRenderTarget(surfs[i].m_renderTarget);
			surfs[i].m_renderTarget = NULL;
		}
	}
}
