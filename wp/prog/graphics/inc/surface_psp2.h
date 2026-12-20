#pragma once

#include <stdint.h>

#ifndef _SCE_GXM_STRUCTS_H
// SceGxmDepthStencilSurface layout and SceGxmDepthStencilFormat values are
// verbatim from SDK 0.996 DWARF (gxm/structs.h, gxm/constants.h).

enum SceGxmDepthStencilFormat {
	SCE_GXM_DEPTH_STENCIL_FORMAT_S8 = 0x22000,
	SCE_GXM_DEPTH_STENCIL_FORMAT_DF32 = 0x44000,
	SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24 = 0x1266000,
	SCE_GXM_DEPTH_STENCIL_FORMAT_D16 = 0x2444000
};

enum SceGxmDepthStencilSurfaceType {
	SCE_GXM_DEPTH_STENCIL_SURFACE_LINEAR = 0
};

struct SceGxmDepthStencilSurface {
	uint32_t zlsControl;
	void *depthData;
	void *stencilData;
	float backgroundDepth;
	uint32_t backgroundControl;
};

extern "C" int sceGxmDepthStencilSurfaceInit(SceGxmDepthStencilSurface *surface,
					     SceGxmDepthStencilFormat depthStencilFormat,
					     SceGxmDepthStencilSurfaceType surfaceType,
					     unsigned int strideInSamples, void *depthData, void *stencilData);

enum SceGxmColorFormat {
	SCE_GXM_COLOR_FORMAT_U8U8U8U8_ABGR = 0,
	SCE_GXM_COLOR_FORMAT_U8U8U8U8_ARGB = 0x100000,
	SCE_GXM_COLOR_FORMAT_F32F32_RG = 0x11100000
};

enum SceGxmColorSurfaceType {
	SCE_GXM_COLOR_SURFACE_LINEAR = 0
};

enum SceGxmColorSurfaceScaleMode {
	SCE_GXM_COLOR_SURFACE_SCALE_NONE = 0
};

// SceGxmColorSurface is opaque in SDK 0.996 headers; DWARF size is 0x30.
struct SceGxmColorSurface {
	uint32_t m_storage[12];
};

struct SceGxmRenderTarget;
struct SceGxmSyncObject;

struct SceGxmRenderTargetParams {
	uint32_t flags;
	uint16_t width;
	uint16_t height;
	uint16_t scenesPerFrame;
	uint16_t multisampleMode;
	uint32_t multisampleLocations;
	int driverMemBlock;
};

extern "C" int sceGxmColorSurfaceInit(SceGxmColorSurface *surface, unsigned int colorFormat,
				      int surfaceType, int scaleMode, int outputRegisterSize,
				      unsigned int width, unsigned int height,
				      unsigned int strideInPixels, void *data);
extern "C" int sceGxmCreateRenderTarget(const SceGxmRenderTargetParams *params,
					SceGxmRenderTarget **renderTarget);
extern "C" int sceGxmDestroyRenderTarget(SceGxmRenderTarget *renderTarget);
extern "C" int sceGxmSyncObjectCreate(SceGxmSyncObject **syncObject);
extern "C" int sceGxmSyncObjectDestroy(SceGxmSyncObject *syncObject);
#endif

// Implemented in display_buffers_psp2.cpp (0x8104c692); declared here for surface init.
SceGxmRenderTargetParams *wpInitRenderTargetParams(SceGxmRenderTargetParams *params,
						   unsigned short width, unsigned short height,
						   unsigned short multisampleMode);

class ColorDisplayBuffersPsp2;

class SurfacePsp2 {
public:
	friend class ColorDisplayBuffersPsp2;
	friend int wpCommonDialogUpdateCallback(void);
	SurfacePsp2() { SurfacePsp2::clear(); }
	virtual SurfacePsp2 *clear() __attribute__((noinline));
	virtual int initialize(unsigned int format, unsigned short width,
			       unsigned short height, int heapKind, unsigned int align) = 0;
	virtual int initializeWithData(unsigned int format, unsigned short width,
				       unsigned short height, void *data) = 0;
	virtual int deleteData() = 0;
	virtual ~SurfacePsp2();
	virtual SurfacePsp2 *release();
	int initializeSurface(unsigned int format, unsigned short width,
			      unsigned short height, int heapKind, unsigned int align);
	unsigned short getWidth() const { return m_width; }
	unsigned short getHeight() const { return m_height; }

protected:
	unsigned int m_flags;
	unsigned short m_width;
	unsigned short m_height;
	unsigned int m_bytesPerSample;
	unsigned int m_strideBytes;
	void *m_data;
	unsigned int m_heapKind;
};

class ColorSurfacePsp2 : public SurfacePsp2 {
public:
	friend class ColorDisplayBuffersPsp2;
	friend int wpCommonDialogUpdateCallback(void);
	friend int wpCharaGetDisplayEntry(unsigned int **outA, unsigned int *outB,
					  unsigned int *outC, unsigned int **outD);
	ColorSurfacePsp2() { ColorSurfacePsp2::clear(); }
	~ColorSurfacePsp2();

	SurfacePsp2 *clear();
	int initialize(unsigned int format, unsigned short width,
		       unsigned short height, int heapKind, unsigned int align);
	int initializeWithData(unsigned int format, unsigned short width,
			       unsigned short height, void *data);
	int deleteData() __attribute__((noinline));
	SurfacePsp2 *release();
	SceGxmSyncObject *createSyncObject();
	SceGxmColorSurface *getGxmSurface() { return &m_surface; }
	SceGxmRenderTarget *getRenderTarget() const { return m_renderTarget; }

private:
	SceGxmColorSurface m_surface;
	SceGxmSyncObject *m_syncObject;
	SceGxmRenderTarget *m_renderTarget;
	unsigned int m_strideInPixels;
};
