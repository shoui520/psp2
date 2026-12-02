#ifndef WP_PROG_GRAPHICS_GRAPHICS_SYS_H
#define WP_PROG_GRAPHICS_GRAPHICS_SYS_H

#include "wp_sdk.h"
#include "wp_pk.h"
#include <stddef.h>
#include <stdint.h>

namespace wp {

struct VrmBlock {
	SceUID uid;
	void *addr;
	SceSize size;
	uint32_t usseOffset;
	int kind; /* 0 = GPU main, 1 = CDRAM, 2 = vertex USSE, 3 = fragment USSE */
};

class VrmAdmin {
public:
	static bool allocGpu(SceSize size, uint32_t memType, uint32_t gxmAttribs, VrmBlock *out);
	static bool allocVertexUsse(SceSize size, VrmBlock *out);
	static bool allocFragmentUsse(SceSize size, VrmBlock *out);
	static void freeBlock(VrmBlock *blk);
};

class SurfacePsp2 {
public:
	SurfacePsp2();
	~SurfacePsp2();

	bool create(uint32_t width, uint32_t height, uint32_t strideInPixels, uint32_t colorFormat);
	void destroy();

	const WpGxmColorSurface &gxmSurface() const { return mSurface; }
	WpGxmColorSurface &gxmSurface() { return mSurface; }
	SceGxmSyncObject *syncObject() const { return mSyncObj; }
	void *data() const { return mMem.addr; }
	uint32_t width() const { return mWidth; }
	uint32_t height() const { return mHeight; }
	uint32_t stride() const { return mStride; }

private:
	VrmBlock mMem;
	WpGxmColorSurface mSurface;
	SceGxmSyncObject *mSyncObj;
	uint32_t mWidth;
	uint32_t mHeight;
	uint32_t mStride;
};

class DepthStencilSurfacePsp2 {
public:
	DepthStencilSurfacePsp2();
	~DepthStencilSurfacePsp2();

	bool create(uint32_t width, uint32_t height);
	void destroy();

	const WpGxmDepthStencilSurface &gxmSurface() const { return mSurface; }
	WpGxmDepthStencilSurface &gxmSurface() { return mSurface; }

private:
	VrmBlock mMem;
	WpGxmDepthStencilSurface mSurface;
};

class DisplayBuffersPsp2 {
public:
	static const uint32_t kBufferCount = 3U;

	DisplayBuffersPsp2();
	~DisplayBuffersPsp2();

	bool initialize();
	void finalize();

	SceGxmContext *gxmContext() const { return mGxmContext; }
	SceGxmRenderTarget *renderTarget() const { return mRenderTarget; }
	SurfacePsp2 &backBuffer() { return mColorBuffers[mBackBufferIdx]; }
	DepthStencilSurfacePsp2 &depthBuffer() { return mDepthBuffer; }

	bool beginScene();
	void endSceneAndSwap();
	void waitIdle();

private:
	static void displayCallback(const void *callbackData);

	VrmBlock mHostMem;
	VrmBlock mVdmRing;
	VrmBlock mVertexRing;
	VrmBlock mFragmentRing;
	VrmBlock mFragmentUsseRing;
	SceGxmContext *mGxmContext;
	SceGxmRenderTarget *mRenderTarget;
	SurfacePsp2 mColorBuffers[kBufferCount];
	DepthStencilSurfacePsp2 mDepthBuffer;
	uint32_t mBackBufferIdx;
	uint32_t mFrontBufferIdx;
	bool mInitialized;
};

struct VsdShaderEntry {
	uint32_t key;
	uint32_t uncompressedSize;
	uint32_t compressedSize;
	uint32_t dataOffset;
	uint8_t *gxpData;
	SceGxmShaderPatcherId programId;
};

class ShdPatcher {
public:
	ShdPatcher();
	~ShdPatcher();

	bool initialize();
	void finalize();

	SceGxmShaderPatcher *handle() const { return mPatcher; }
	bool loadVsdArchive(const void *vsdData, size_t vsdSize, bool isVertex);
	SceGxmShaderPatcherId findShaderByKey(uint32_t key, bool isVertex) const;
	uint32_t vertexShaderCount() const { return mVertexCount; }
	uint32_t fragmentShaderCount() const { return mFragmentCount; }

private:
	VrmBlock mBufferMem;
	VrmBlock mVertexUsseMem;
	VrmBlock mFragmentUsseMem;
	SceGxmShaderPatcher *mPatcher;
	VsdShaderEntry *mVertexShaders;
	uint32_t mVertexCount;
	VsdShaderEntry *mFragmentShaders;
	uint32_t mFragmentCount;
	uint8_t *mVertexVsdCopy;
	uint8_t *mFragmentVsdCopy;
};

struct RenderModelInstance {
	char name[64];
	Pk::Mat4 transform;
	Pk::Vec4 colorTint;
	uint32_t layer; /* 0=object, 1=bg_gauge, 2=gauge, 3=shadowcast */
	bool visible;
	bool active;
};

struct RenderLightInstance {
	Pk::Vec3 direction;
	Pk::Vec4 diffuse;
	Pk::Vec4 ambient;
	bool active;
};

class ClearObj {
public:
	ClearObj();
	void setColor(float r, float g, float b, float a);
	void clearFramebuffer(SurfacePsp2 &target) const;
	const float *color() const { return mColor; }

private:
	float mColor[4];
};

struct GpuVertex2D {
	float x, y, z, w;
	float r, g, b, a;
	float u, v, pad0, pad1;
};

class RenderSystem {
public:
	static const uint32_t kMaxInstances = 256U;
	static const uint32_t kMaxLights = 8U;
	static const uint32_t kMaxCoreShaders = 24U;
	static const uint32_t kDynVertCap = 16384U;
	static const uint32_t kDynIdxCap = 32768U;

	RenderSystem();
	~RenderSystem();

	bool initialize();
	void finalize();

	void beginFrame(float r, float g, float b, float a);
	void drawRect2D(float x, float y, float w, float h, uint32_t abgrColor);
	void drawCircle2D(float cx, float cy, float radius, uint32_t abgrColor);
	void drawLine2D(float x0, float y0, float x1, float y1, uint32_t abgrColor);
	void drawTexture2D(const uint32_t *rgba, uint32_t tw, uint32_t th, float dx, float dy, float dw, float dh);
	void endFrame();

	int32_t addInstance(const char *name, uint32_t layer);
	void removeInstance(int32_t handle);
	RenderModelInstance *instance(int32_t handle);

	int32_t addLight(const RenderLightInstance &light);
	void removeLight(int32_t handle);

	DisplayBuffersPsp2 &display() { return mDisplay; }
	ShdPatcher &shaderPatcher() { return mPatcher; }
	Pk::Context &pkContext() { return mPkContext; }
	SceGxmShaderPatcherId coreShaderId(uint32_t index) const;

private:
	bool initCoreGpuPipelines();
	void destroyCoreGpuPipelines();
	void submitColoredQuadNdc(float x0, float y0, float x1, float y1, uint32_t abgrColor);

	DisplayBuffersPsp2 mDisplay;
	ShdPatcher mPatcher;
	ClearObj mClearObj;
	Pk::Context mPkContext;
	RenderModelInstance mInstances[kMaxInstances];
	RenderLightInstance mLights[kMaxLights];

	SceGxmShaderPatcherId mCoreProgramIds[kMaxCoreShaders];
	SceGxmVertexProgram *mColor2DVertProg;
	SceGxmFragmentProgram *mColor2DFragProg;
	SceGxmVertexProgram *mTex2DVertProg;
	SceGxmFragmentProgram *mTex2DFragProg;
	SceGxmVertexProgram *mVideo2DVertProg;
	SceGxmFragmentProgram *mVideo2DFragProg;
	VrmBlock mDynVertBuf;
	VrmBlock mDynIdxBuf;
	uint32_t mDynVertCursor;
	uint32_t mDynIdxCursor;
	Pk::Texture mScratchTex;
	bool mGpuPipelinesReady;
	bool mInitialized;
};

RenderSystem &getRenderSystem();

} /* namespace wp */

#endif
