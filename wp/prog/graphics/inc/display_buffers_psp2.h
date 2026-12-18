#pragma once

#include <stdint.h>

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

struct SceGxmNotification {
	unsigned int value;
	unsigned int reserved;
};

typedef int (*SceGxmDisplayQueueCallback)(const void *callbackData);

struct SceGxmInitializeParams {
	uint32_t flags;
	uint32_t displayQueueMaxPendingCount;
	SceGxmDisplayQueueCallback displayQueueCallback;
	uint32_t displayQueueCallbackDataSize;
	uint32_t parameterBufferSize;
};

extern "C" int sceDisplaySetFrameBuf(const SceDisplayFrameBuf *pParam, int sync);
extern "C" int sceDisplayWaitSetFrameBufMulti(unsigned int vcount);
extern "C" int sceGxmInitialize(const SceGxmInitializeParams *params);
extern "C" int sceGxmNotificationWait(const SceGxmNotification *notification);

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
unsigned int wpGetDisplayDataSize();

class DisplayBuffersPsp2 {
public:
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

class ColorDisplayBuffersPsp2 : public DisplayBuffersPsp2 {
public:
	~ColorDisplayBuffersPsp2();

	int initializeGxm();
	void update();
	int createBuffers(const DisplayCreateParams *params);
	int submit(int unusedFirst, int unusedSecond, int extraArg);

private:
	uint8_t m_headFields[16];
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
