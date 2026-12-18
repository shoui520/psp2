#include "wp_render_target.h"

#include <stdlib.h>
#include <string.h>

#include "sh_heap.h"

WpRenderTarget::~WpRenderTarget()
{
	sceGxmDestroyRenderTarget(m_renderTarget);
	void *data = m_data;
	if (data != NULL) {
		ShHeap *heap = ShHeap::getMyHeap(data);
		heap->free(data);
	}
	if (m_syncObject != NULL) {
		sceGxmSyncObjectDestroy(m_syncObject);
		m_syncObject = NULL;
	}
}

WpRenderTarget *WpRenderTarget::create(SceGxmColorFormat colorFormat, unsigned int width,
				       unsigned int height)
{
	unsigned int bytesPerSample = 4;
	if (colorFormat == SCE_GXM_COLOR_FORMAT_F32F32_RG)
		bytesPerSample = 8;
	unsigned int dataSize = bytesPerSample * width * height;
	void *data = g_wpHeaps[0].mHeap.allocateAligned(0x10, dataSize);
	memset(data, 0xFF, dataSize);
	WpRenderTarget *target = new WpRenderTarget;
	if (target != NULL) {
		target->m_width = width;
		target->m_height = height;
		target->m_data = data;
		target->m_renderTarget = NULL;
		memset(&target->m_surface, 0, sizeof(target->m_surface));
		target->m_syncObject = NULL;
		memset(&target->m_texture, 0, sizeof(target->m_texture));
		unsigned int outputRegisterSize =
			colorFormat == SCE_GXM_COLOR_FORMAT_F32F32_RG ? 1 : 0;
		sceGxmColorSurfaceInit(&target->m_surface, colorFormat,
				       SCE_GXM_COLOR_SURFACE_LINEAR,
				       SCE_GXM_COLOR_SURFACE_SCALE_NONE,
				       outputRegisterSize, width, height, width, target->m_data);
		SceGxmRenderTargetParams params;
		memset(&params, 0, sizeof(params));
		params.width = target->m_width;
		params.height = target->m_height;
		params.scenesPerFrame = 1;
		params.multisampleLocations = 0;
		params.driverMemBlock = -1;
		sceGxmCreateRenderTarget(&params, &target->m_renderTarget);
		sceGxmSyncObjectCreate(&target->m_syncObject);
		wpTextureInitFromSurface(&target->m_texture, &target->m_surface);
		sceGxmTextureSetUAddrModeSafe(&target->m_texture, 2);
		sceGxmTextureSetVAddrModeSafe(&target->m_texture, 2);
		sceGxmTextureSetMinFilter(&target->m_texture, SCE_GXM_TEXTURE_FILTER_LINEAR);
		sceGxmTextureSetMagFilter(&target->m_texture, SCE_GXM_TEXTURE_FILTER_LINEAR);
		return target;
	}
	return NULL;
}

unsigned int wpCmdSetRenderTarget(GxmCmdBuffer *buffer, WpRenderTarget *target,
				  unsigned int value)
{
	SceGxmColorSurface *surface = &target->m_surface;
	SceGxmRenderTarget *renderTarget = target->m_renderTarget;
	uint8_t *blockPtr = (uint8_t *)(((uintptr_t)buffer->m_second.m_cur + 3) & ~(uintptr_t)3);
	SceGxmSyncObject *syncObject = target->m_syncObject;
	unsigned int used = (unsigned int)(blockPtr - buffer->m_second.m_base);
	buffer->m_second.m_cur = blockPtr;
	unsigned int size = buffer->m_second.m_size;
	if (used + 0x1c > size) {
		int result = buffer->m_second.m_grow(&buffer->m_second, 0x1c);
		if (result != 0)
			return (unsigned int)result;
		blockPtr = (uint8_t *)(((uintptr_t)buffer->m_second.m_cur + 3) & ~(uintptr_t)3);
		buffer->m_second.m_cur = blockPtr;
	}
	uint32_t *block = (uint32_t *)blockPtr;
	block[0] = value;
	block[1] = (uint32_t)(uintptr_t)renderTarget;
	block[2] = 0;
	block[3] = 0;
	block[4] = (uint32_t)(uintptr_t)syncObject;
	block[5] = (uint32_t)(uintptr_t)surface;
	block[6] = 0;
	buffer->m_second.m_cur += 0x1c;
	if ((unsigned int)(buffer->m_first.m_cur - buffer->m_first.m_base) + 8 >
	    buffer->m_first.m_size) {
		int result = buffer->m_first.m_grow(&buffer->m_first, 8);
		if (result != 0)
			return (unsigned int)result;
	}
	uint32_t *pair = (uint32_t *)buffer->m_first.m_cur;
	pair[1] = (uint32_t)(uintptr_t)block;
	pair[0] = 0;
	uint8_t *resultPtr = buffer->m_first.m_cur + 8;
	buffer->m_first.m_cur = resultPtr;
	return (unsigned int)(uintptr_t)resultPtr;
}
