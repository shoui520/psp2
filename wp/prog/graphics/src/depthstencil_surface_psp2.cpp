#include "depthstencil_surface_psp2.h"

#include <string.h>

#include "sh_heap.h"
#include "sh_log.h"

#define DEPTHSTENCIL_SURFACE_SOURCE_FILE "d:/sce_prj/psp2/wp/prog/graphics/src/depthstencil_surface_psp2.cpp"

void operator delete(void *ptr);

SurfacePsp2 *DepthStencilSurfacePsp2::clear()
{
	m_strideInSamples = 0;
	m_data = NULL;
	return this;
}

int DepthStencilSurfacePsp2::initialize(unsigned int format, unsigned short width,
					unsigned short height, int heapKind, unsigned int align)
{
	switch (format) {
	case SCE_GXM_DEPTH_STENCIL_FORMAT_D16:
		m_bytesPerSample = 2;
		m_hasStencil = 0;
		break;
	case SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24:
		m_bytesPerSample = 4;
		m_hasStencil = 1;
		break;
	case SCE_GXM_DEPTH_STENCIL_FORMAT_DF32:
		m_bytesPerSample = 4;
		break;
	case SCE_GXM_DEPTH_STENCIL_FORMAT_S8:
		m_bytesPerSample = 0;
		m_hasStencil = 1;
		break;
	default:
		wpHeapAssert("0", DEPTHSTENCIL_SURFACE_SOURCE_FILE, 59);
		break;
	}
	unsigned int strideInSamples = width;
	if ((width & 31) != 0)
		strideInSamples = (width + ((width + 31) >> 31) + 31) & ~31u;
	m_strideInSamples = strideInSamples;
	unsigned int size = (strideInSamples * m_bytesPerSample * height + 0xFFFFF) & 0xFFF00000u;
	if (heapKind == 0) {
		m_data = g_wpHeaps[0].mHeap.allocateAligned(align, size);
	} else if (heapKind == 1) {
		m_data = g_wpHeaps[2].mHeap.allocateAligned(align, size);
	}
	memset(m_data, 128, size);
	if (sceGxmDepthStencilSurfaceInit(&m_surface, (SceGxmDepthStencilFormat)format, SCE_GXM_DEPTH_STENCIL_SURFACE_LINEAR,
					  m_strideInSamples, m_data, NULL) != 0)
		wpHeapAssert("err == SCE_OK", DEPTHSTENCIL_SURFACE_SOURCE_FILE, 82);
	unsigned int strideBytes = m_strideInSamples * m_bytesPerSample;
	m_renderTarget = 0;
	m_strideBytes = strideBytes;
	return (int)strideBytes;
}

int DepthStencilSurfacePsp2::initializeWithData(unsigned int format, unsigned short width,
						unsigned short height, void *data)
{
	switch (format) {
	case SCE_GXM_DEPTH_STENCIL_FORMAT_D16:
		m_bytesPerSample = 2;
		m_hasStencil = 0;
		break;
	case SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24:
		m_bytesPerSample = 4;
		m_hasStencil = 1;
		break;
	case SCE_GXM_DEPTH_STENCIL_FORMAT_DF32:
		m_bytesPerSample = 4;
		break;
	case SCE_GXM_DEPTH_STENCIL_FORMAT_S8:
		m_bytesPerSample = 0;
		m_hasStencil = 1;
		break;
	default:
		wpHeapAssert("0", DEPTHSTENCIL_SURFACE_SOURCE_FILE, 126);
		break;
	}
	unsigned int strideInSamples = width;
	if ((width & 31) != 0)
		strideInSamples = (width + ((width + 31) >> 31) + 31) & ~31u;
	m_strideInSamples = strideInSamples;
	m_data = data;
	memset(data, 128, (strideInSamples * m_bytesPerSample * height + 0xFFFFF) & 0xFFF00000u);
	if (sceGxmDepthStencilSurfaceInit(&m_surface, (SceGxmDepthStencilFormat)format, SCE_GXM_DEPTH_STENCIL_SURFACE_LINEAR,
					  m_strideInSamples, m_data, NULL) != 0)
		wpHeapAssert("err == SCE_OK", DEPTHSTENCIL_SURFACE_SOURCE_FILE, 142);
	unsigned int strideBytes = m_strideInSamples * m_bytesPerSample;
	m_renderTarget = 0;
	m_strideBytes = strideBytes;
	return (int)strideBytes;
}

int DepthStencilSurfacePsp2::deleteData()
{
	operator delete(m_data);
	m_data = NULL;
	return 0;
}

DepthStencilSurfacePsp2::~DepthStencilSurfacePsp2()
{
	m_strideInSamples = 0;
	if (m_data != NULL) {
		void *ptr = m_data;
		ShHeap::getMyHeap(ptr)->free(ptr);
	}
	m_data = NULL;
}

SurfacePsp2 *DepthStencilSurfacePsp2::release()
{
	void *data = m_data;
	m_strideInSamples = 0;
	if (data != NULL) {
		void *ptr = data;
		ShHeap::getMyHeap(ptr)->free(ptr);
	}
	m_data = NULL;
	return NULL;
}
