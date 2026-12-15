#include "stitch_core_internal.h"
#include <stdlib.h>

extern "C" int sceClibPrintf(const char *fmt, ...);

uint32_t StitchAlignUp(uint32_t value, uint32_t alignment) {
	return (value + alignment - 1) & ~(alignment - 1);
}

int GraphicsAlloc(GraphicsMemBlock *block) {
	block->m_size = (block->m_align + block->m_size - 1) & ~(block->m_align - 1);
	block->m_uid = sceKernelAllocMemBlock("GraphicsAlloc", block->m_type, block->m_size, NULL);
	if (block->m_uid < 0)
		return block->m_uid;

	int ret = sceKernelGetMemBlockBase(block->m_uid, &block->m_base);
	if (ret < 0) {
		sceKernelFreeMemBlock(block->m_uid);
		return ret;
	}

	ret = sceGxmMapMemory(block->m_base, block->m_size, (SceGxmMemoryAttribFlags)block->m_attribOrOffset);
	if (ret != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "GraphicsAlloc::error: 0x%08x\n", ret);
		sceClibPrintf(buf);
		sceKernelFreeMemBlock(block->m_uid);
		return ret;
	}
	return 0;
}

__attribute__((noinline)) int GraphicsFree(GraphicsMemBlock *block) {
	int ret = sceGxmUnmapMemory(block->m_base);
	if (ret != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "GraphicsFree::error: 0x%08x\n", ret);
		sceClibPrintf(buf);
		return ret;
	}
	ret = sceKernelFreeMemBlock(block->m_uid);
	if (ret != 0)
		return ret;
	return 0;
}

int VertexUsseAlloc(GraphicsMemBlock *block) {
	block->m_size = (block->m_align + block->m_size - 1) & ~(block->m_align - 1);
	block->m_uid = sceKernelAllocMemBlock("VertexUsseAlloc", block->m_type, block->m_size, NULL);
	if (block->m_uid < 0)
		return block->m_uid;

	int ret = sceKernelGetMemBlockBase(block->m_uid, &block->m_base);
	if (ret < 0) {
		sceKernelFreeMemBlock(block->m_uid);
		return ret;
	}

	ret = sceGxmMapVertexUsseMemory(block->m_base, block->m_size, &block->m_attribOrOffset);
	if (ret != 0) {
		sceKernelFreeMemBlock(block->m_uid);
		return ret;
	}
	return 0;
}

__attribute__((noinline)) int VertexUsseFree(GraphicsMemBlock *block) {
	int ret = sceGxmUnmapVertexUsseMemory(block->m_base);
	if (ret != 0)
		return ret;
	ret = sceKernelFreeMemBlock(block->m_uid);
	if (ret != 0)
		return ret;
	return 0;
}

int FragmentUsseAlloc(GraphicsMemBlock *block) {
	block->m_size = (block->m_align + block->m_size - 1) & ~(block->m_align - 1);
	block->m_uid = sceKernelAllocMemBlock("FragmentUsseAlloc", block->m_type, block->m_size, NULL);
	if (block->m_uid < 0)
		return block->m_uid;

	int ret = sceKernelGetMemBlockBase(block->m_uid, &block->m_base);
	if (ret < 0) {
		sceKernelFreeMemBlock(block->m_uid);
		return ret;
	}

	ret = sceGxmMapFragmentUsseMemory(block->m_base, block->m_size, &block->m_attribOrOffset);
	if (ret != 0) {
		sceKernelFreeMemBlock(block->m_uid);
		return ret;
	}
	return 0;
}

__attribute__((noinline)) int FragmentUsseFree(GraphicsMemBlock *block) {
	int ret = sceGxmUnmapFragmentUsseMemory(block->m_base);
	if (ret != 0)
		return ret;
	ret = sceKernelFreeMemBlock(block->m_uid);
	if (ret != 0)
		return ret;
	return 0;
}

GraphicsContext::GraphicsContext()
	: m_context(NULL),
	  m_renderTarget(NULL),
	  m_shaderPatcher(NULL) {
	memset(&m_depthSurface, 0, sizeof(m_depthSurface));
	m_displayBufs = new GraphicsMemBlock[2];
	m_displaySurfaces = new SceGxmColorSurface[2];
	m_displaySyncs = new SceGxmSyncObject *[2];
	for (int i = 0; i < 2; ++i) {
		memset(&m_displayBufs[i], 0, sizeof(GraphicsMemBlock));
		memset(&m_displaySurfaces[i], 0, sizeof(SceGxmColorSurface));
		m_displaySyncs[i] = NULL;
	}
}

GraphicsContext *GraphicsContext::GetInstance() {
	static GraphicsContext s_instance;
	return &s_instance;
}

void GraphicsContext::Init() {
	m_notification.address = sceGxmGetNotificationRegion();
	m_notification.value = 0;

	m_vdmRingBuf.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
	m_vdmRingBuf.m_size = 0x20000;
	m_vdmRingBuf.m_align = 4096;
	m_vdmRingBuf.m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ;
	GraphicsAlloc(&m_vdmRingBuf);

	m_vertexRingBuf.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
	m_vertexRingBuf.m_size = 0x200000;
	m_vertexRingBuf.m_align = 4096;
	m_vertexRingBuf.m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ;
	GraphicsAlloc(&m_vertexRingBuf);

	m_fragmentRingBuf.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
	m_fragmentRingBuf.m_size = 0x80000;
	m_fragmentRingBuf.m_align = 4096;
	m_fragmentRingBuf.m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ;
	GraphicsAlloc(&m_fragmentRingBuf);

	m_fragmentUsseRingBuf.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
	m_fragmentUsseRingBuf.m_size = 0x4000;
	m_fragmentUsseRingBuf.m_align = 4096;
	FragmentUsseAlloc(&m_fragmentUsseRingBuf);

	SceGxmContextParams ctxParams;
	memset(&ctxParams, 0, sizeof(ctxParams));
	ctxParams.hostMem = malloc(2048);
	ctxParams.hostMemSize = 2048;
	ctxParams.vdmRingBufferMem = m_vdmRingBuf.m_base;
	ctxParams.vdmRingBufferMemSize = 0x20000;
	ctxParams.vertexRingBufferMem = m_vertexRingBuf.m_base;
	ctxParams.vertexRingBufferMemSize = 0x200000;
	ctxParams.fragmentRingBufferMem = m_fragmentRingBuf.m_base;
	ctxParams.fragmentRingBufferMemSize = 0x80000;
	ctxParams.fragmentUsseRingBufferMem = m_fragmentUsseRingBuf.m_base;
	ctxParams.fragmentUsseRingBufferMemSize = 0x4000;
	ctxParams.fragmentUsseRingBufferOffset = m_fragmentUsseRingBuf.m_attribOrOffset;
	sceGxmCreateContext(&ctxParams, &m_context);

	SceGxmRenderTargetParams rtParams;
	memset(&rtParams, 0, sizeof(rtParams));
	rtParams.flags = 0;
	rtParams.width = 960;
	rtParams.height = 544;
	rtParams.scenesPerFrame = 1;
	rtParams.multisampleMode = SCE_GXM_MULTISAMPLE_NONE;
	rtParams.multisampleLocations = 0;
	rtParams.driverMemBlock = SCE_UID_INVALID_UID;
	sceGxmCreateRenderTarget(&rtParams, &m_renderTarget);

	for (int i = 0; i < 2; ++i) {
		m_displayBufs[i].m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RWDATA;
		m_displayBufs[i].m_size = 0x1FE000;
		m_displayBufs[i].m_align = 0x100000;
		m_displayBufs[i].m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE;
		GraphicsAlloc(&m_displayBufs[i]);

		uint32_t *pixels = (uint32_t *)m_displayBufs[i].m_base;
		for (int y = 0; y < 544; ++y) {
			uint32_t *row = pixels + y * 960;
			for (int x = 0; x < 960; ++x) {
				row[x] = 0xFF000000;
			}
		}

		sceGxmColorSurfaceInit(
			&m_displaySurfaces[i],
			SCE_GXM_COLOR_FORMAT_U8U8U8U8_ABGR,
			SCE_GXM_COLOR_SURFACE_LINEAR,
			SCE_GXM_COLOR_SURFACE_SCALE_NONE,
			SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT,
			960,
			544,
			960,
			pixels);

		sceGxmSyncObjectCreate(&m_displaySyncs[i]);
	}

	m_patcherBufferMem.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
	m_patcherBufferMem.m_size = 0x10000;
	m_patcherBufferMem.m_align = 4096;
	m_patcherBufferMem.m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE;
	GraphicsAlloc(&m_patcherBufferMem);

	m_patcherVertexUsseMem.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
	m_patcherVertexUsseMem.m_size = 0x10000;
	m_patcherVertexUsseMem.m_align = 4096;
	VertexUsseAlloc(&m_patcherVertexUsseMem);

	m_patcherFragmentUsseMem.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
	m_patcherFragmentUsseMem.m_size = 0x10000;
	m_patcherFragmentUsseMem.m_align = 4096;
	FragmentUsseAlloc(&m_patcherFragmentUsseMem);

	SceGxmShaderPatcherParams patcherParams;
	memset(&patcherParams, 0, sizeof(patcherParams));
	patcherParams.hostAllocCallback = PatcherHostAlloc;
	patcherParams.hostFreeCallback = PatcherHostFree;
	patcherParams.bufferMem = m_patcherBufferMem.m_base;
	patcherParams.bufferMemSize = m_patcherBufferMem.m_size;
	patcherParams.vertexUsseMem = m_patcherVertexUsseMem.m_base;
	patcherParams.vertexUsseMemSize = m_patcherVertexUsseMem.m_size;
	patcherParams.vertexUsseOffset = m_patcherVertexUsseMem.m_attribOrOffset;
	patcherParams.fragmentUsseMem = m_patcherFragmentUsseMem.m_base;
	patcherParams.fragmentUsseMemSize = m_patcherFragmentUsseMem.m_size;
	patcherParams.fragmentUsseOffset = m_patcherFragmentUsseMem.m_attribOrOffset;
	sceGxmShaderPatcherCreate(&patcherParams, &m_shaderPatcher);
}

int GraphicsContext::Term() {
	sceGxmFinish(m_context);
	sceGxmShaderPatcherDestroy(m_shaderPatcher);
	FragmentUsseFree(&m_patcherFragmentUsseMem);
	VertexUsseFree(&m_patcherVertexUsseMem);
	GraphicsFree(&m_patcherBufferMem);

	for (int i = 0; i < 2; ++i) {
		sceGxmSyncObjectDestroy(m_displaySyncs[i]);
		GraphicsFree(&m_displayBufs[i]);
	}

	sceGxmDestroyContext(m_context);
	FragmentUsseFree(&m_fragmentUsseRingBuf);
	GraphicsFree(&m_fragmentRingBuf);
	GraphicsFree(&m_vertexRingBuf);
	GraphicsFree(&m_vdmRingBuf);
	return sceGxmTerminate();
}

void GraphicsContext::Finish() {
	sceGxmFinish(m_context);
}

SceGxmContext *GraphicsContext::GetContext() {
	return m_context;
}

SceGxmShaderPatcher *GraphicsContext::GetShaderPatcher() {
	return m_shaderPatcher;
}

void GraphicsContext::SetDepthWriteEnable(bool enable) {
	if (enable)
		sceGxmSetFrontDepthWriteEnable(m_context, SCE_GXM_DEPTH_WRITE_ENABLED);
	else
		sceGxmSetFrontDepthWriteEnable(m_context, SCE_GXM_DEPTH_WRITE_DISABLED);
}

SceGxmNotification *GraphicsContext::GetNotification() {
	return &m_notification;
}

GraphicsContext::~GraphicsContext() {
	if (m_displayBufs != NULL) {
		delete[] m_displayBufs;
		m_displayBufs = NULL;
	}
	if (m_displaySurfaces != NULL) {
		delete[] m_displaySurfaces;
		m_displaySurfaces = NULL;
	}
	if (m_displaySyncs != NULL) {
		delete[] m_displaySyncs;
		m_displaySyncs = NULL;
	}
}

void *GraphicsContext::PatcherHostAlloc(void *userData, SceSize size) {
	(void)userData;
	return malloc(size);
}

void GraphicsContext::PatcherHostFree(void *userData, void *mem) {
	(void)userData;
	free(mem);
}
