#pragma once

#include <stdint.h>

#include "sh_heap.h"
#include "surface_psp2.h"
#include "depthstencil_surface_psp2.h"
#include "clear_obj.h"

struct SceDisplayFrameBuf {
	uint32_t size;
	void *base;
	uint32_t pitch;
	uint32_t pixelformat;
	uint32_t width;
	uint32_t height;
};

#ifndef _SCE_GXM_STRUCTS_H
struct SceGxmNotification {
	volatile uint32_t *address;
	uint32_t value;
};

typedef int (*SceGxmDisplayQueueCallback)(const void *callbackData);

struct SceGxmContext;

struct SceGxmContextParams {
	void *hostMem;
	uint32_t hostMemSize;
	void *vdmRingBufferMem;
	uint32_t vdmRingBufferMemSize;
	void *vertexRingBufferMem;
	uint32_t vertexRingBufferMemSize;
	void *fragmentRingBufferMem;
	uint32_t fragmentRingBufferMemSize;
	void *fragmentUsseRingBufferMem;
	uint32_t fragmentUsseRingBufferMemSize;
	uint32_t fragmentUsseRingBufferOffset;
};

struct SceGxmInitializeParams {
	uint32_t flags;
	uint32_t displayQueueMaxPendingCount;
	SceGxmDisplayQueueCallback displayQueueCallback;
	uint32_t displayQueueCallbackDataSize;
	uint32_t parameterBufferSize;
};

extern "C" int sceGxmInitialize(const SceGxmInitializeParams *params);
extern "C" int sceGxmNotificationWait(const SceGxmNotification *notification);
extern "C" int sceGxmMapFragmentUsseMemory(void *base, uint32_t size, uint32_t *offset);
extern "C" int sceGxmCreateContext(const SceGxmContextParams *params, SceGxmContext **context);
extern "C" volatile uint32_t *sceGxmGetNotificationRegion(void);
extern "C" int sceGxmMapMemory(void *base, uint32_t size, uint32_t attribs);
#endif

extern "C" int sceDisplaySetFrameBuf(const SceDisplayFrameBuf *pParam, int sync);
extern "C" int sceDisplayWaitSetFrameBufMulti(unsigned int vcount);
#ifndef _SCE_KERNEL_SYSMEM_MEMBLOCK_H
extern "C" int sceKernelAllocMemBlock(const char *name, unsigned int type,
				      unsigned int size, void *options);
extern "C" int sceKernelGetMemBlockBase(int uid, void **base);
#endif

int wpDisplayAllocateMemoryBlock(int useCdram, unsigned int size,
				 unsigned int alignment, unsigned int attribs,
				 int *uidOut);

struct DisplayAllocator {
	GxmCmdBufferPart m_parts[3];
	unsigned int m_index;
	unsigned int m_ringBases[3];
};

struct DisplayCreateParams {
	unsigned int m_width;
	unsigned int m_height;
	unsigned int m_unknown;
	unsigned int m_flags;
};

struct DisplayCallbackData {
	void *m_base;
	unsigned int m_pitch;
	unsigned int m_width;
	unsigned int m_height;
};

int wpDisplayQueueCallback(const void *data);
int wpDisplayFlushStream(unsigned int *display);

static inline void wpEmitCmd(GxmCmdBuffer *buffer, uint32_t opcode, uint32_t arg)
{
	GxmCmdBufferPart *cmdPart = &buffer->m_first;
	if (static_cast<unsigned int>(cmdPart->m_cur - cmdPart->m_base) + 8u >
	    cmdPart->m_size) {
		if (cmdPart->m_grow(cmdPart, 8) != 0)
			return;
	}
	uint32_t *cmd = reinterpret_cast<uint32_t *>(cmdPart->m_cur);
	cmd[0] = opcode;
	cmd[1] = arg;
	cmdPart->m_cur = reinterpret_cast<uint8_t *>(cmd + 2);
}
unsigned int wpGetDisplayDataSize();
int wpProcessCmdBuffer(DisplayAllocator *allocator);
int wpCharaTextureSetLodBiasSafe(void *texture, int bias);
void *wpCharaTextureGetDataSafe(const void *texture);
bool wpCharaTextureIsNull(const void *texture);

class DisplayBuffersPsp2 {
public:
	DisplayBuffersPsp2();
	virtual ~DisplayBuffersPsp2();
	virtual int initializeGxm() = 0;
	virtual void update() = 0;
	virtual int createBuffers(const DisplayCreateParams *params) = 0;
	virtual int submit(int unusedFirst, int unusedSecond, int extraArg) = 0;
	virtual int getFrameCount() = 0;
	int getBuffers(unsigned int *width, unsigned int *height);

protected:
	unsigned int m_widthA;
	unsigned int m_heightA;
	uint8_t m_extraDims[8];
	unsigned int m_width;
	unsigned int m_height;
};

class RenderSystem;
class ColorDisplayBuffersPsp2 : public DisplayBuffersPsp2 {
	friend class RenderSystem;
	friend int wpCommonDialogUpdateCallback(void);
	friend int wpCommonDialogQueueUpdate(void);
	friend int wpCharaGetDisplayEntry(unsigned int **outA, unsigned int *outB,
					  unsigned int *outC, unsigned int **outD);
	friend unsigned int wpCharaSetDisplayFlag(unsigned int value);
	friend int wpCharaGetDisplayWord();
	friend int wpCharaFreeDisplayMemory(unsigned int unused, void *addr);
public:
	~ColorDisplayBuffersPsp2();

	int initializeGxm();
	void initializeContext();
	void update();
	int createBuffers(const DisplayCreateParams *params);
	int submit(int unusedFirst, int unusedSecond, int extraArg);
	int beginScene(ColorSurfacePsp2 *colorSurface, DepthStencilSurfacePsp2 *depthSurface,
		       unsigned char useSync);
	void endScene(unsigned char notify);
	void setUseShadowSurfaces(unsigned char enable);
	GxmCmdBuffer *getCmdBuffer() { return reinterpret_cast<GxmCmdBuffer *>(m_allocator.m_parts); }
	SceGxmContext *getContext() { return m_context; }

private:
	uint8_t m_displayState[12];
	SceGxmContext *m_context;
	DisplayAllocator m_allocator;
	ColorSurfacePsp2 *m_colorSurfaces;
	ColorSurfacePsp2 m_colorSurfacesArray[3];
	ColorSurfacePsp2 m_shadowSurfaces[3];
	DepthStencilSurfacePsp2 m_depthSurfaces[2];
	SceGxmNotification m_notifications[3];
	ClearObj m_clearObj;
	unsigned int m_frameCounter;
	unsigned int m_prevIndex;
	unsigned int m_curIndex;
	uint8_t m_notifyEnabled;
	uint8_t m_initFlag;
};
