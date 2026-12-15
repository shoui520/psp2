#include "stitch_core_internal.h"

static SceKernelLwMutexWork s_computePermitMutex;

ComputeShader::ComputeShader()
	: m_renderTarget(NULL) {
	memset(&m_colorSurface, 0, sizeof(m_colorSurface));
}

ComputeShader::~ComputeShader() {
}

int ComputeShader::InitGlobal() {
	if (sceKernelCreateLwMutex(&s_computePermitMutex, "ComputeShader::permit execute", 0x2000, 1, NULL) != 0)
		return -1;
	return 0;
}

int ComputeShader::TermGlobal() {
	if (sceKernelDeleteLwMutex(&s_computePermitMutex) != 0)
		return -1;
	return 0;
}

int ComputeShader::Create(
	unsigned int width,
	unsigned int height,
	SceGxmColorFormat format,
	SceGxmOutputRegisterSize regSize) {
	SceGxmRenderTargetParams rtParams;
	memset(&rtParams, 0, sizeof(rtParams));
	rtParams.flags = 0;
	rtParams.width = (uint16_t)width;
	rtParams.height = (uint16_t)height;
	rtParams.scenesPerFrame = 1;
	rtParams.multisampleMode = SCE_GXM_MULTISAMPLE_NONE;
	rtParams.multisampleLocations = 0;
	rtParams.driverMemBlock = SCE_UID_INVALID_UID;
	sceGxmCreateRenderTarget(&rtParams, &m_renderTarget);

	SceSize size = 0;
	if (regSize == SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT) {
		size = 4 * width * height;
	} else if (regSize == SCE_GXM_OUTPUT_REGISTER_SIZE_64BIT) {
		size = 8 * width * height;
	}

	m_outputMem.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RWDATA;
	m_outputMem.m_size = size;
	m_outputMem.m_align = 0x40000;
	m_outputMem.m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE;
	GraphicsAlloc(&m_outputMem);

	return sceGxmColorSurfaceInit(
		&m_colorSurface,
		format,
		SCE_GXM_COLOR_SURFACE_LINEAR,
		SCE_GXM_COLOR_SURFACE_SCALE_NONE,
		regSize,
		width,
		height,
		width,
		m_outputMem.m_base);
}

int ComputeShader::Destroy(bool freeMemory) {
	int ret = sceGxmDestroyRenderTarget(m_renderTarget);
	m_renderTarget = NULL;
	if (freeMemory)
		return GraphicsFree(&m_outputMem);
	return ret;
}

GraphicsMemBlock ComputeShader::GetOutputMem() const {
	return m_outputMem;
}

int ComputeShader::SetExecuteLock(bool lock) {
	if (lock)
		return sceKernelLockLwMutex(&s_computePermitMutex, 1, NULL);
	else
		return sceKernelUnlockLwMutex(&s_computePermitMutex, 1);
}

int ComputeShader::BeginScene() {
	SceGxmContext *ctx = GraphicsContext::GetInstance()->GetContext();
	return sceGxmBeginScene(ctx, 0, m_renderTarget, NULL, NULL, NULL, &m_colorSurface, NULL);
}

int ComputeShader::EndScene() {
	SceGxmNotification *notify = GraphicsContext::GetInstance()->GetNotification();
	notify->value += 1;
	SceGxmContext *ctx = GraphicsContext::GetInstance()->GetContext();
	return sceGxmEndScene(ctx, NULL, notify);
}

int ComputeShader::WaitNotification() {
	SceGxmNotification *notify = GraphicsContext::GetInstance()->GetNotification();
	int ret = sceGxmNotificationWait(notify);
	if (ret != 0)
		printf("notification error\n");
	return ret;
}
