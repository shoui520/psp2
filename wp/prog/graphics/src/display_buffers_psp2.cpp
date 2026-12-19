#include "display_buffers_psp2.h"
#include "clear_obj.h"

#include <stddef.h>
#include <string.h>

#include "sh_log.h"
#include "sh_heap.h"

unsigned char g_charaDisplayStorage[sizeof(ColorDisplayBuffersPsp2)];

#define DISPLAY_BUFFERS_SOURCE_FILE "d:/sce_prj/psp2/wp/prog/graphics/src/display_buffers_psp2.cpp"
#define SCE_DISPLAY_SETBUF_NEXTFRAME 1

// Owned by the VRAM/display admin TU; declared here until it lands.
extern unsigned char g_displaySyncFlag;
int wpCmdBufferProcess(DisplayAllocator *allocator);
unsigned int wpCmdBufferGetIndex(DisplayAllocator *allocator);
int wpCmdBufferSubmit(DisplayAllocator *allocator);
int wpSubmitExtraCommand(unsigned int height, unsigned int width, unsigned int stride, int arg);

unsigned int g_displayWaitVcount = 1;
unsigned int g_displayDataSize;
unsigned char g_displaySyncFlag;

extern void wpCharaExtraCommandMarker();

struct CharaCmdRings {
	uint8_t m_head[0x2C];
	uint8_t m_ringBAlignArg[4];
	unsigned int m_ringBBase;
	unsigned int m_ringBCursor;
	unsigned int m_ringBSize;
	int (*m_ringBReserve)(unsigned int arg, unsigned int size);
	uint8_t m_ringAAlignArg[4];
	uint8_t m_ringAAlignArgHigh[4];
	unsigned int m_ringABase;
	unsigned int m_ringACursor;
	unsigned int m_ringASize;
	int (*m_ringAReserve)(unsigned int arg, unsigned int size);
};

static CharaCmdRings g_charaCmdRings;

int wpSubmitExtraCommand(unsigned int height, unsigned int width, unsigned int stride, int arg)
{
	(void)height;
	(void)width;
	(void)stride;
	(void)arg;
	unsigned int *cursor = (unsigned int *)(uintptr_t)((g_charaCmdRings.m_ringACursor + 3) & ~3u);
	g_charaCmdRings.m_ringACursor = (unsigned int)(uintptr_t)cursor;
	if ((unsigned int)(uintptr_t)cursor - g_charaCmdRings.m_ringABase + 8 >
	    g_charaCmdRings.m_ringASize) {
		int result = g_charaCmdRings.m_ringAReserve(
			(unsigned int)(uintptr_t)g_charaCmdRings.m_ringAAlignArgHigh, 8);
		if (result != 0)
			return result;
		cursor = (unsigned int *)(uintptr_t)((g_charaCmdRings.m_ringACursor + 3) & ~3u);
		g_charaCmdRings.m_ringACursor = (unsigned int)(uintptr_t)cursor;
	}
	cursor[0] = (unsigned int)(uintptr_t)&wpCharaExtraCommandMarker;
	cursor[1] = 0;
	g_charaCmdRings.m_ringACursor = (unsigned int)(uintptr_t)(cursor + 2);
	unsigned int *cursorB = (unsigned int *)(uintptr_t)g_charaCmdRings.m_ringBCursor;
	if ((unsigned int)(uintptr_t)cursorB - g_charaCmdRings.m_ringBBase + 8 >
	    g_charaCmdRings.m_ringBSize) {
		int result = g_charaCmdRings.m_ringBReserve(
			(unsigned int)(uintptr_t)g_charaCmdRings.m_ringBAlignArg, 8);
		if (result != 0)
			return result;
		cursorB = (unsigned int *)(uintptr_t)g_charaCmdRings.m_ringBCursor;
	}
	cursorB[1] = (unsigned int)(uintptr_t)cursor;
	cursorB[0] = 516;
	g_charaCmdRings.m_ringBCursor = (unsigned int)(uintptr_t)(cursorB + 2);
	return 516;
}

SceGxmRenderTargetParams *wpInitRenderTargetParams(SceGxmRenderTargetParams *params,
						   unsigned short width, unsigned short height,
						   unsigned short multisampleMode)
{
	params->flags = 0;
	params->width = width;
	params->height = height;
	params->scenesPerFrame = 1;
	params->multisampleMode = multisampleMode;
	params->multisampleLocations = 0;
	params->driverMemBlock = -1;
	return params;
}

int wpDisplayQueueCallback(const void *arg)
{
	const DisplayCallbackData *data = (const DisplayCallbackData *)arg;
	SceDisplayFrameBuf param;
	param.size = 24;
	param.pitch = data->m_pitch;
	param.pixelformat = 0;
	param.base = data->m_base;
	param.width = data->m_width;
	param.height = data->m_height;
	if (sceDisplaySetFrameBuf(&param, SCE_DISPLAY_SETBUF_NEXTFRAME) != 0)
		wpHeapAssert("err == SCE_OK", DISPLAY_BUFFERS_SOURCE_FILE, 374);
	int result = sceDisplayWaitSetFrameBufMulti(g_displayWaitVcount);
	if (result != 0)
		return (int)(uintptr_t)wpHeapAssert("err == SCE_OK", DISPLAY_BUFFERS_SOURCE_FILE, 379);
	return result;
}

unsigned int wpGetDisplayDataSize()
{
	return g_displayDataSize;
}

DisplayBuffersPsp2::~DisplayBuffersPsp2()
{
}

int DisplayBuffersPsp2::getBuffers(unsigned int *width, unsigned int *height)
{
	*width = m_width;
	*height = m_height;
	return (int)m_height;
}

ColorDisplayBuffersPsp2::~ColorDisplayBuffersPsp2()
{
}

int ColorDisplayBuffersPsp2::initializeGxm()
{
	SceGxmInitializeParams params;
	params.flags = 0;
	params.displayQueueMaxPendingCount = 2;
	params.displayQueueCallback = wpDisplayQueueCallback;
	params.displayQueueCallbackDataSize = 16;
	params.parameterBufferSize = 0x1000000;
	if (sceGxmInitialize(&params) != 0)
		wpHeapAssert("err == SCE_OK", DISPLAY_BUFFERS_SOURCE_FILE, 32);
	m_initFlag = 0;
	return 0;
}

void ColorDisplayBuffersPsp2::update()
{
}

int ColorDisplayBuffersPsp2::createBuffers(const DisplayCreateParams *params)
{
	m_widthA = params->m_width;
	m_width = params->m_width;
	m_heightA = params->m_height;
	m_height = params->m_height;
	ColorSurfacePsp2 *color = m_colorSurfacesArray;
	ColorSurfacePsp2 *shadow = m_shadowSurfaces;
	for (unsigned int i = 0; i < 3; i++, color++, shadow++) {
		unsigned short width = (unsigned short)m_width;
		unsigned short height = (unsigned short)m_height;
		color->initializeSurface(0, width, height, 1, 256);
		color->createSyncObject();
		if ((params->m_flags & 2) != 0) {
			*shadow = *color;
			shadow->m_width = 720;
			shadow->m_height = 408;
			sceGxmColorSurfaceInit(&shadow->m_surface, color->m_flags, 0, 0, 0,
					       720, 408, color->m_strideInPixels, color->m_data);
			SceGxmRenderTargetParams rtParams;
			rtParams.flags = 0;
			rtParams.width = 720;
			rtParams.height = 408;
			rtParams.scenesPerFrame = 1;
			rtParams.multisampleMode = 0;
			rtParams.multisampleLocations = 0;
			rtParams.driverMemBlock = -1;
			sceGxmCreateRenderTarget(&rtParams, &shadow->m_renderTarget);
		}
	}
	m_colorSurfaces = m_colorSurfacesArray;
	m_depthSurfaces[0].initializeSurface(SCE_GXM_DEPTH_STENCIL_FORMAT_DF32,
					     (unsigned short)m_width, (unsigned short)m_height, 1, 256);
	return m_clearObj.createShaders(0);
}

int ColorDisplayBuffersPsp2::submit(int unusedFirst, int unusedSecond, int extraArg)
{
	(void)unusedFirst;
	(void)unusedSecond;
	ColorSurfacePsp2 *cur = &m_colorSurfaces[m_curIndex];
	unsigned int packet[4];
	packet[0] = (unsigned int)(uintptr_t)cur->m_data;
	packet[1] = cur->m_strideInPixels;
	packet[2] = cur->m_width;
	packet[3] = cur->m_height;
	wpSubmitExtraCommand(cur->m_height, cur->m_width, cur->m_strideInPixels, extraArg);
	ColorSurfacePsp2 *prev = &m_colorSurfaces[m_prevIndex];
	unsigned int prevSync = (unsigned int)(uintptr_t)prev->m_syncObject;
	unsigned int curSync = (unsigned int)(uintptr_t)cur->m_syncObject;
	unsigned int dataSize = wpGetDisplayDataSize();
	int error = 0;
	uint8_t *dst = (uint8_t *)(((uintptr_t)m_allocator.m_parts[2].m_cur + 3) & ~(uintptr_t)3);
	m_allocator.m_parts[2].m_cur = dst;
	if ((unsigned int)(dst - m_allocator.m_parts[2].m_base) + dataSize >
	    m_allocator.m_parts[2].m_size) {
		error = m_allocator.m_parts[2].m_grow(&m_allocator.m_parts[2], dataSize);
		if (error == 0) {
			dst = (uint8_t *)(((uintptr_t)m_allocator.m_parts[2].m_cur + 3) & ~(uintptr_t)3);
			m_allocator.m_parts[2].m_cur = dst;
		}
	}
	uint8_t *packetDst = dst;
	if (error == 0) {
		memcpy(dst, packet, dataSize);
		uint8_t *headerDst = (uint8_t *)(((uintptr_t)(dst + dataSize) + 3) & ~(uintptr_t)3);
		m_allocator.m_parts[2].m_cur = headerDst;
		if ((unsigned int)(headerDst - m_allocator.m_parts[2].m_base) + 12 >
		    m_allocator.m_parts[2].m_size) {
			error = m_allocator.m_parts[2].m_grow(&m_allocator.m_parts[2], 12);
			if (error == 0) {
				headerDst = (uint8_t *)(((uintptr_t)m_allocator.m_parts[2].m_cur + 3) &
							 ~(uintptr_t)3);
				m_allocator.m_parts[2].m_cur = headerDst;
			}
		}
		if (error == 0) {
			uint32_t *header = (uint32_t *)headerDst;
			header[0] = prevSync;
			header[1] = curSync;
			header[2] = (unsigned int)(uintptr_t)packetDst;
			m_allocator.m_parts[2].m_cur = headerDst + 12;
			GxmCmdBufferPart *first = &m_allocator.m_parts[0];
			uint8_t *cmdDst = first->m_cur;
			if ((unsigned int)(cmdDst - first->m_base) + 8 <= first->m_size) {
				uint32_t *words = (uint32_t *)cmdDst;
				words[0] = 112;
				words[1] = (unsigned int)(uintptr_t)headerDst;
				first->m_cur = cmdDst + 8;
			} else {
				error = first->m_grow(&m_allocator.m_parts[0], 8);
				if (error == 0) {
					cmdDst = first->m_cur;
					uint32_t *words = (uint32_t *)cmdDst;
					words[0] = 112;
					words[1] = (unsigned int)(uintptr_t)headerDst;
					first->m_cur = cmdDst + 8;
				}
			}
		}
	}
	if (error != 0)
		wpHeapAssert("err == SCE_OK", DISPLAY_BUFFERS_SOURCE_FILE, 184);
	wpCmdBufferProcess(&m_allocator);
	unsigned int shownIndex = m_curIndex;
	m_prevIndex = shownIndex;
	unsigned int nextIndex;
	if (g_displaySyncFlag != 0)
		nextIndex = (shownIndex == 0) ? 1 : 0;
	else
		nextIndex = (shownIndex + 1) % 3;
	unsigned char flag = m_notifyEnabled;
	m_curIndex = nextIndex;
	if (flag != 0) {
		SceGxmNotification *notification = &m_notifications[wpCmdBufferGetIndex(&m_allocator)];
		sceGxmNotificationWait(notification);
		m_frameCounter++;
		notification->value = m_frameCounter;
	}
	return wpCmdBufferSubmit(&m_allocator);
}

extern "C" int sceGxmTextureSetMinFilter(void *texture, int filter);
extern "C" int sceGxmTextureSetMagFilter(void *texture, int filter);
extern "C" int sceGxmTextureSetLodBias(void *texture, unsigned int bias);
extern "C" int sceGxmTextureSetUAddrModeSafe(void *texture, int mode);
extern "C" int sceGxmTextureSetVAddrModeSafe(void *texture, int mode);
extern "C" int sceGxmTextureSetMipFilter(void *texture, int filter);
extern "C" unsigned int sceGxmTextureGetType(const void *texture);
extern "C" void *sceGxmTextureGetData(const void *texture);
extern "C" int sceGxmTextureSetGammaMode(void *texture, int gammaMode);

int wpTextureInitFromSurface(void *texturePtr, void *surfacePtr)
{
	if (texturePtr == NULL || surfacePtr == NULL)
		return 1;
	unsigned int *texture = (unsigned int *)texturePtr;
	unsigned int *surface = (unsigned int *)surfacePtr;
	texture[0] = surface[8];
	texture[1] = surface[9];
	texture[2] = surface[10];
	texture[3] = surface[11];
	sceGxmTextureSetMinFilter(texturePtr, 0);
	sceGxmTextureSetMagFilter(texturePtr, 0);
	return 0;
}

int wpCharaTextureSetUAddrModeSafe(void *texture, int mode)
{
	if (texture == NULL)
		return 1;
	if (sceGxmTextureSetUAddrModeSafe(texture, mode) == 0)
		return 0;
	return 13;
}

int wpCharaTextureSetVAddrModeSafe(void *texture, int mode)
{
	if (texture == NULL)
		return 1;
	if (sceGxmTextureSetVAddrModeSafe(texture, mode) == 0)
		return 0;
	return 13;
}

int wpCharaTextureSetMinFilterSafe(void *texture, int filter)
{
	if (texture == NULL)
		return 1;
	if (sceGxmTextureSetMinFilter(texture, filter) == 0)
		return 0;
	return 13;
}

int wpCharaTextureSetMagFilterSafe(void *texture, int filter)
{
	if (texture == NULL)
		return 1;
	if (sceGxmTextureSetMagFilter(texture, filter) == 0)
		return 0;
	return 13;
}

int wpCharaTextureSetMipFilterSafe(void *texture, int filter)
{
	if (texture == NULL)
		return 1;
	if (sceGxmTextureSetMipFilter(texture, filter) == 0)
		return 0;
	return 13;
}

unsigned int wpCharaTextureGetTypeSafe(const void *texture)
{
	if (texture == NULL)
		return 0x60000000u;
	return sceGxmTextureGetType(texture);
}

int wpCharaTextureSetGammaModeSafe(void *texture, int gammaMode)
{
	if (texture == NULL)
		return 1;
	if (sceGxmTextureSetGammaMode(texture, gammaMode) == 0)
		return 0;
	return 13;
}

int wpCharaTextureSetLodBiasSafe(void *texture, int bias)
{
	if (texture == NULL)
		return 1;
	if (sceGxmTextureSetLodBias(texture, (unsigned int)bias) == 0)
		return 0;
	return 13;
}

void *wpCharaTextureGetDataSafe(const void *texture)
{
	if (texture == NULL)
		return NULL;
	return sceGxmTextureGetData(texture);
}

bool wpCharaTextureIsNull(const void *texture)
{
	return texture == NULL;
}

extern int wpCmdBufferInit(DisplayAllocator *allocator, int setupA, int setupB,
			   int setupC, int setupD);

int wpDisplayFlushStream(unsigned int *display)
{
	return (int)((ClearObj *)&display[202])->submitClear(
		(GxmCmdBuffer *)&display[11]);
}

int wpDisplayInitCmdBuffer(unsigned int *display, int arg)
{
	return wpCmdBufferInit((DisplayAllocator *)&display[11],
			       (int)display[10], arg,
			       (int)(uintptr_t)&wpDisplayQueueCallback, 16);
}

void ColorDisplayBuffersPsp2::initializeContext()
{
	void *vdm = g_wpHeaps[0].mHeap.allocateAligned(4, 0x20000);
	void *vertex = g_wpHeaps[0].mHeap.allocateAligned(4, 0x200000);
	void *fragment = g_wpHeaps[0].mHeap.allocateAligned(4, 0x80000);
	void *usse = g_wpHeaps[0].mHeap.allocateAligned(0x1000, 0x4000);
	unsigned int offset;
	if (sceGxmMapFragmentUsseMemory(usse, 0x4000, &offset) != 0)
		wpHeapAssert("err == SCE_OK", DISPLAY_BUFFERS_SOURCE_FILE, 52);
	SceGxmContextParams params;
	memset(&params, 0, sizeof(params));
	params.hostMem = g_wpHeaps[2].mHeap.allocateAligned(4, 0x800);
	params.hostMemSize = 2048;
	params.vdmRingBufferMem = vdm;
	params.vdmRingBufferMemSize = 0x20000;
	params.vertexRingBufferMem = vertex;
	params.vertexRingBufferMemSize = 0x200000;
	params.fragmentRingBufferMem = fragment;
	params.fragmentRingBufferMemSize = 0x80000;
	params.fragmentUsseRingBufferMem = usse;
	params.fragmentUsseRingBufferMemSize = 0x4000;
	params.fragmentUsseRingBufferOffset = offset;
	if (sceGxmCreateContext(&params, &m_context) != 0)
		wpHeapAssert("err == SCE_OK", DISPLAY_BUFFERS_SOURCE_FILE, 68);
	volatile uint32_t *region = sceGxmGetNotificationRegion();
	m_notifications[0].address = region;
	m_notifications[0].value = 0;
	region[0] = 0;
	m_notifications[1].address = region + 1;
	m_notifications[1].value = 0;
	region[1] = 0;
	m_notifications[2].address = region + 2;
	m_notifications[2].value = 0;
	region[2] = 0;
	m_prevIndex = 0;
	m_curIndex = 0;
	m_frameCounter = 0;
	m_notifyEnabled = 1;
}

int wpDisplayAllocateMemoryBlock(int useCdram, unsigned int size,
				 unsigned int alignment, unsigned int attribs,
				 int *uidOut)
{
	unsigned int alignedSize;
	unsigned int memoryType;
	if (useCdram == 1) {
		alignedSize = (alignment * ((size + alignment - 1) / alignment) +
			       0x3FFFFu) & 0xFFFC0000u;
		memoryType = 0x09408060u;
	} else {
		alignedSize = (alignment * ((size + alignment - 1) / alignment) +
			       0xFFFu) & 0xFFFFF000u;
		memoryType = 0x0C208060u;
	}
	int uid = sceKernelAllocMemBlock("basic", memoryType, alignedSize, NULL);
	*uidOut = uid;
	if (uid < 0) {
		wpHeapLog("*uid >= SCE_OK", DISPLAY_BUFFERS_SOURCE_FILE, 432,
			  "ret:%08x", uid);
		uid = *uidOut;
	}
	void *base = NULL;
	if (sceKernelGetMemBlockBase(uid, &base) != 0)
		wpHeapAssert("err == SCE_OK", DISPLAY_BUFFERS_SOURCE_FILE, 437);
	if (sceGxmMapMemory(base, alignedSize, attribs) != 0)
		wpHeapAssert("err == SCE_OK", DISPLAY_BUFFERS_SOURCE_FILE, 441);
	return alignment *
	       ((reinterpret_cast<uintptr_t>(base) + alignment - 1) / alignment);
}

int ColorDisplayBuffersPsp2::beginScene(ColorSurfacePsp2 *colorSurface,
					DepthStencilSurfacePsp2 *depthSurface,
					unsigned char useSync)
{
	void *sync = NULL;
	void *gxmColor;
	void *gxmRt;
	if (colorSurface == NULL) {
		ColorSurfacePsp2 *cur = &m_colorSurfaces[m_curIndex];
		gxmColor = &cur->m_surface;
		if (useSync != 0)
			sync = cur->m_syncObject;
		gxmRt = cur->m_renderTarget;
	} else if (colorSurface == reinterpret_cast<ColorSurfacePsp2 *>(-1)) {
		gxmColor = NULL;
		gxmRt = depthSurface->m_renderTarget;
	} else {
		gxmColor = &colorSurface->m_surface;
		if (useSync != 0)
			sync = colorSurface->m_syncObject;
		gxmRt = colorSurface->m_renderTarget;
	}

	void *gxmDepth;
	if (depthSurface == NULL) {
		gxmDepth = &m_depthSurfaces[0].m_surface;
	} else if (depthSurface == reinterpret_cast<DepthStencilSurfacePsp2 *>(-1)) {
		gxmDepth = NULL;
	} else {
		gxmDepth = &depthSurface->m_surface;
	}

	GxmCmdBufferPart *dataPart = &m_allocator.m_parts[1];
	uintptr_t aligned = (reinterpret_cast<uintptr_t>(dataPart->m_cur) + 3u) & ~3u;
	dataPart->m_cur = reinterpret_cast<uint8_t *>(aligned);
	if (static_cast<unsigned int>(dataPart->m_cur - dataPart->m_base) + 28u > dataPart->m_size) {
		int err = dataPart->m_grow(dataPart, 28);
		if (err != 0)
			return err;
		aligned = (reinterpret_cast<uintptr_t>(dataPart->m_cur) + 3u) & ~3u;
		dataPart->m_cur = reinterpret_cast<uint8_t *>(aligned);
	}

	void **args = reinterpret_cast<void **>(aligned);
	args[0] = NULL;
	args[1] = gxmRt;
	args[2] = NULL;
	args[3] = NULL;
	args[4] = sync;
	args[5] = gxmColor;
	args[6] = gxmDepth;
	dataPart->m_cur = reinterpret_cast<uint8_t *>(args + 7);

	GxmCmdBufferPart *cmdPart = &m_allocator.m_parts[0];
	if (static_cast<unsigned int>(cmdPart->m_cur - cmdPart->m_base) + 8u > cmdPart->m_size) {
		int err = cmdPart->m_grow(cmdPart, 8);
		if (err != 0)
			return err;
	}

	uint32_t *cmd = reinterpret_cast<uint32_t *>(cmdPart->m_cur);
	cmd[0] = 0;
	cmd[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args));
	cmdPart->m_cur = reinterpret_cast<uint8_t *>(cmd + 2);
	return 0;
}

static inline int wpEmitEndScene(DisplayAllocator *allocator, SceGxmNotification *notification)
{
	GxmCmdBufferPart *dataPart = &allocator->m_parts[1];
	uintptr_t aligned = (reinterpret_cast<uintptr_t>(dataPart->m_cur) + 3u) & ~3u;
	dataPart->m_cur = reinterpret_cast<uint8_t *>(aligned);
	if (static_cast<unsigned int>(dataPart->m_cur - dataPart->m_base) + 8u >
	    dataPart->m_size) {
		int err = dataPart->m_grow(dataPart, 8);
		if (err != 0)
			return err;
		aligned = (reinterpret_cast<uintptr_t>(dataPart->m_cur) + 3u) & ~3u;
		dataPart->m_cur = reinterpret_cast<uint8_t *>(aligned);
	}
	void **args = reinterpret_cast<void **>(aligned);
	args[0] = NULL;
	args[1] = notification;
	dataPart->m_cur = reinterpret_cast<uint8_t *>(args + 2);

	GxmCmdBufferPart *cmdPart = &allocator->m_parts[0];
	if (static_cast<unsigned int>(cmdPart->m_cur - cmdPart->m_base) + 8u >
	    cmdPart->m_size) {
		int err = cmdPart->m_grow(cmdPart, 8);
		if (err != 0)
			return err;
	}
	uint32_t *cmd = reinterpret_cast<uint32_t *>(cmdPart->m_cur);
	cmd[0] = 3;
	cmd[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args));
	cmdPart->m_cur = reinterpret_cast<uint8_t *>(cmd + 2);
	return 0;
}

void ColorDisplayBuffersPsp2::endScene(unsigned char notify)
{
	int err;
	if (notify != 0) {
		unsigned int index = wpCmdBufferGetIndex(&m_allocator);
		err = wpEmitEndScene(&m_allocator, &m_notifications[index]);
	} else {
		err = wpEmitEndScene(&m_allocator, NULL);
	}
	if (err != 0)
		wpHeapAssert("err == SCE_OK", DISPLAY_BUFFERS_SOURCE_FILE, 0x15B);
}
