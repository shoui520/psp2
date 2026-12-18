#pragma once

#include <stdint.h>

#include "clear_obj.h"
#include "surface_psp2.h"
#include "wp_font.h"

// Off-screen color render target with its backing heap buffer, color surface,
// synchronization object and sampled texture view.
class WpRenderTarget {
public:
	~WpRenderTarget();

	static WpRenderTarget *create(SceGxmColorFormat colorFormat, unsigned int width,
				      unsigned int height);

	unsigned int m_width;
	unsigned int m_height;
	void *m_data;
	SceGxmRenderTarget *m_renderTarget;
	SceGxmColorSurface m_surface;
	SceGxmSyncObject *m_syncObject;
	SceGxmTexture m_texture;
};

extern "C" {
int sceGxmTextureSetUAddrModeSafe(void *texture, int mode);
int sceGxmTextureSetVAddrModeSafe(void *texture, int mode);
}

int wpTextureInitFromSurface(void *texturePtr, void *surfacePtr);
unsigned int wpCmdSetRenderTarget(GxmCmdBuffer *buffer, WpRenderTarget *target,
				  unsigned int value);
