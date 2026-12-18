#include "surface_psp2.h"

#include <stddef.h>
#include <string.h>

#include "sh_heap.h"
#include "sh_log.h"

#define SURFACE_SOURCE_FILE "d:/sce_prj/psp2/wp/prog/graphics/src/surface_psp2.cpp"

SurfacePsp2 *SurfacePsp2::clear()
{
	m_flags = 0;
	m_width = 0;
	m_height = 0;
	m_strideBytes = 0;
	m_data = NULL;
	m_heapKind = 0;
	return this;
}

int SurfacePsp2::initializeSurface(unsigned int format, unsigned short width,
				   unsigned short height, int heapKind, unsigned int align)
{
	m_flags = format;
	m_heapKind = (unsigned int)heapKind;
	m_width = width;
	m_height = height;
	return initialize(format, width, height, heapKind, align);
}

SurfacePsp2::~SurfacePsp2()
{
	clear();
}

SurfacePsp2 *SurfacePsp2::release()
{
	return clear();
}

SurfacePsp2 *ColorSurfacePsp2::clear()
{
	m_syncObject = NULL;
	m_strideInPixels = 0;
	m_renderTarget = NULL;
	return this;
}

int ColorSurfacePsp2::initialize(unsigned int format, unsigned short width,
				 unsigned short height, int heapKind, unsigned int align)
{
	unsigned int bytesPerSample;
	if (format == SCE_GXM_COLOR_FORMAT_U8U8U8U8_ABGR ||
	    format == SCE_GXM_COLOR_FORMAT_U8U8U8U8_ARGB) {
		m_bytesPerSample = 4;
		bytesPerSample = 4;
	} else {
		wpHeapAssert("0", SURFACE_SOURCE_FILE, 54);
		bytesPerSample = m_bytesPerSample;
	}
	m_strideInPixels = width;
	unsigned int size = width * bytesPerSample * height;
	if (heapKind == 0) {
		m_data = g_wpHeaps[0].mHeap.allocateAligned(align, size);
	} else if (heapKind == 1) {
		m_data = g_wpHeaps[2].mHeap.allocateAligned(align, size);
	}
	if (m_data == NULL)
		wpHeapLog("m_p_buf_addr != 0", SURFACE_SOURCE_FILE, 86, "failed to surf alloc\n");
	memset(m_data, 0xFFFF00FF, size);
	if (sceGxmColorSurfaceInit(&m_surface, format, 0, 0, 0, width, height,
				   m_strideInPixels, m_data) != 0)
		wpHeapAssert("err == SCE_OK", SURFACE_SOURCE_FILE, 94);
	m_syncObject = NULL;
	SceGxmRenderTargetParams params;
	wpInitRenderTargetParams(&params, width, height, 0);
	int err = sceGxmCreateRenderTarget(&params, &m_renderTarget);
	if (err != 0)
		wpHeapLog("err == SCE_OK", SURFACE_SOURCE_FILE, 109,
			  "sceGxmCreateRenderTarget Error:%08x\n", err);
	unsigned int result = m_strideInPixels * m_bytesPerSample;
	m_strideBytes = result;
	return (int)result;
}

int ColorSurfacePsp2::initializeWithData(unsigned int format, unsigned short width,
					 unsigned short height, void *data)
{
	if (format == SCE_GXM_COLOR_FORMAT_U8U8U8U8_ABGR ||
	    format == SCE_GXM_COLOR_FORMAT_U8U8U8U8_ARGB) {
		m_bytesPerSample = 4;
	} else {
		wpHeapAssert("0", SURFACE_SOURCE_FILE, 125);
	}
	m_strideInPixels = width;
	m_data = data;
	if (sceGxmColorSurfaceInit(&m_surface, format, 0, 0, 0, width, height,
				   m_strideInPixels, m_data) != 0)
		wpHeapAssert("err == SCE_OK", SURFACE_SOURCE_FILE, 135);
	m_syncObject = NULL;
	SceGxmRenderTargetParams params;
	wpInitRenderTargetParams(&params, width, height, 0);
	if (sceGxmCreateRenderTarget(&params, &m_renderTarget) != 0)
		wpHeapAssert("err == SCE_OK", SURFACE_SOURCE_FILE, 144);
	unsigned int result = m_strideInPixels * m_bytesPerSample;
	m_strideBytes = result;
	return (int)result;
}

int ColorSurfacePsp2::deleteData()
{
	if (m_data != NULL) {
		void *ptr = m_data;
		ShHeap::getMyHeap(ptr)->free(ptr);
	}
	m_data = NULL;
	return 0;
}

ColorSurfacePsp2::~ColorSurfacePsp2()
{
	sceGxmDestroyRenderTarget(m_renderTarget);
	if (m_syncObject != NULL) {
		sceGxmSyncObjectDestroy(m_syncObject);
		m_syncObject = NULL;
	}
	if (m_data != NULL)
		deleteData();
}

SurfacePsp2 *ColorSurfacePsp2::release()
{
	sceGxmDestroyRenderTarget(m_renderTarget);
	if (m_syncObject != NULL) {
		sceGxmSyncObjectDestroy(m_syncObject);
		m_syncObject = NULL;
	}
	if (m_data != NULL)
		return (SurfacePsp2 *)(uintptr_t)deleteData();
	return NULL;
}

SceGxmSyncObject *ColorSurfacePsp2::createSyncObject()
{
	if (sceGxmSyncObjectCreate(&m_syncObject) != 0)
		wpHeapAssert("err == SCE_OK", SURFACE_SOURCE_FILE, 153);
	return m_syncObject;
}
