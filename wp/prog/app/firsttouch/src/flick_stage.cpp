#include "flick_stage.h"

#include "clear_obj.h"
#include "depthstencil_surface_psp2.h"
#include "display_buffers_psp2.h"
#include "render_queue.h"
#include "sh_heap.h"
#include "model_resources.h"
#include "shd_patcher.h"
#include "surface_psp2.h"

struct SceGxmTexture {
	uint32_t m_words[4];
};

extern "C" void *sceGxmColorSurfaceGetData(const SceGxmColorSurface *surface);
extern "C" int sceGxmTextureInitLinear(SceGxmTexture *texture, const void *data,
				       unsigned int texFormat, unsigned int width,
				       unsigned int height, unsigned int mipCount);

extern int wpCharaTextureSetMinFilterSafe(void *texture, int filter);
extern int wpCharaTextureSetMagFilterSafe(void *texture, int filter);
extern int wpCharaTextureSetUAddrModeSafe(void *texture, int mode);
extern int wpCharaTextureSetVAddrModeSafe(void *texture, int mode);

extern unsigned int wpGetProgramRegIndex(unsigned int prog, const char *name);

extern void wpCharaManagerBeginScene(unsigned char *manager, GxmCmdBuffer *cmd, WpCamera *camera);
extern void wpCharaManagerFlushQueue(unsigned char *manager, GxmCmdBuffer *cmd, unsigned char flag);
extern int wpCharaManagerSubmitData(unsigned char *manager);

struct WpFlickShaderCtx {
	uint32_t m_reserved[2];
	void *m_vpArchive;
	void *m_fpArchive;
	void *m_vpCache;
	void *m_fpCache;
};

WpFlickShaderCtx *g_charaShaderContext;
extern unsigned char g_charaDisplayStorage[];

static ColorSurfacePsp2 s_flickMainColor;
static ColorSurfacePsp2 s_flickBlurColors[4];
static DepthStencilSurfacePsp2 s_flickDepthStencil;
static WpVertexBuffer s_flickQuadVb;

static inline ColorSurfacePsp2 &flickMainColor()
{
	return s_flickMainColor;
}

static inline ColorSurfacePsp2 *flickBlurColors()
{
	return s_flickBlurColors;
}

static inline DepthStencilSurfacePsp2 &flickDepthStencil()
{
	return s_flickDepthStencil;
}

static inline WpVertexBuffer &flickQuadVb()
{
	return s_flickQuadVb;
}

static CharaObject *g_flickStickerObjs[10];
static CharaObject *g_flickBgObj;
static CharaObject *g_flickStageObj;

static void *g_flickBlurHVp;
static void *g_flickBlurHFp;
static void *g_flickBlurVVp;
static void *g_flickBlurVFp;

static const float g_flickBlurScaleH = 1.0f;
static const float g_flickScreenW = 480.0f;
static const float g_flickScreenH = 180.0f;

static void emitFlickSceneBegin(GxmCmdBuffer *cmd, SceGxmRenderTarget *rt,
				SceGxmColorSurface *color, SceGxmDepthStencilSurface *depth)
{
	uint32_t *rec = cmd->m_second.reserve(28);
	if (rec == NULL)
		return;
	rec[0] = 0;
	rec[1] = reinterpret_cast<uint32_t>(rt);
	rec[2] = 0;
	rec[3] = 0;
	rec[4] = 0;
	rec[5] = reinterpret_cast<uint32_t>(color);
	rec[6] = reinterpret_cast<uint32_t>(depth);
	cmd->m_second.m_cur += 28;
	cmd->m_first.push(0, reinterpret_cast<uint32_t>(rec));
}

static void emitFlickSceneEnd(GxmCmdBuffer *cmd)
{
	uint32_t *rec = cmd->m_second.reserve(8);
	if (rec == NULL)
		return;
	rec[0] = 0;
	rec[1] = 0;
	cmd->m_second.m_cur += 8;
	cmd->m_first.push(3, reinterpret_cast<uint32_t>(rec));
}

static inline void emitFlickDefaultUniform(GxmCmdBuffer *cmd, GxmCmdBufferPart *part,
				    uint32_t opcode, float x, float y, float z, float w)
{
	float *data = static_cast<float *>(part->allocAligned(16, 16));
	if (data == NULL)
		return;
	data[0] = x;
	data[1] = y;
	data[2] = z;
	data[3] = w;
	uint32_t *rec = part->reserve(12);
	if (rec == NULL)
		return;
	rec[0] = 5;
	rec[1] = reinterpret_cast<uint32_t>(data);
	rec[2] = 16;
	part->m_cur += 12;
	cmd->m_first.push(opcode, reinterpret_cast<uint32_t>(rec));
}

/* 0x8102bca0 */
void wpFlickSetBgObj(CharaObject *obj)
{
	g_flickBgObj = obj;
}

/* 0x8102bcac */
void wpFlickSetStickerObj(int slot, CharaObject *obj)
{
	g_flickStickerObjs[slot] = obj;
}

/* 0x8102bcba */
void wpFlickSetStageObj(CharaObject *obj)
{
	g_flickStageObj = obj;
}

/* 0x8102bcc6 */
void wpFlickStageInit(uint8_t lowRes)
{
	int width = 480;
	int height = 272;
	if (lowRes != 0) {
		width = 360;
		height = 204;
	}

	flickMainColor().initializeSurface(0, static_cast<unsigned short>(width),
					   static_cast<unsigned short>(height), 1, 0x100u);
	flickDepthStencil().initializeSurface(0x44000u, static_cast<unsigned short>(width),
					      static_cast<unsigned short>(height), 1, 0x100u);
	for (int i = 0; i < 4; i++) {
		int bw = (i > 1) ? (width >> 1) : width;
		int bh = (i > 1) ? (height >> 1) : height;
		flickBlurColors()[i].initializeSurface(0, static_cast<unsigned short>(bw),
						       static_cast<unsigned short>(bh), 1, 0x100u);
	}

	flickQuadVb().setupQuad(0xFFFFFFFFu, -1.0f, 1.0f, 0.0f, 2.0f, 2.0f);

	WpFlickShaderCtx *ctx = g_charaShaderContext;
	struct SceGxmVertexAttributeLocal {
		uint16_t streamIndex;
		uint16_t offset;
		uint8_t format;
		uint8_t componentCount;
		uint16_t regIndex;
	};
	struct SceGxmVertexStreamLocal {
		uint16_t stride;
		uint16_t indexSource;
	};

	const unsigned int blurIds[2] = { 0x80000005u, 0x80000006u };
	void **blurVps[2] = { &g_flickBlurHVp, &g_flickBlurVVp };
	void **blurFps[2] = { &g_flickBlurHFp, &g_flickBlurVFp };

	for (int pass = 0; pass < 2; pass++) {
		unsigned int id = blurIds[pass];
		WpShaderContext *sctx = reinterpret_cast<WpShaderContext *>(ctx);
		WpShaderCache *vpCache = static_cast<WpShaderCache *>(ctx->m_vpCache);
		WpShaderCache *fpCache = static_cast<WpShaderCache *>(ctx->m_fpCache);
		const WpShaderArchive *vpArch = static_cast<const WpShaderArchive *>(ctx->m_vpArchive);
		const WpShaderArchive *fpArch = static_cast<const WpShaderArchive *>(ctx->m_fpArchive);
		wpGetCachedShaderProgram(sctx, vpCache, vpArch, id);
		wpGetCachedShaderProgram(sctx, fpCache, fpArch, id);
		WpShaderCacheEntry *vpEntry = wpGetCachedShaderEntry(sctx, vpCache, vpArch, id);
		WpShaderCacheEntry *fpEntry = wpGetCachedShaderEntry(sctx, fpCache, fpArch, id);

		SceGxmVertexAttribute attrs[2];
		attrs[0].streamIndex = 0;
		attrs[0].offset = 0;
		attrs[0].format = 9;
		attrs[0].componentCount = 3;
		attrs[0].regIndex = static_cast<uint16_t>(wpGetProgramRegIndex(vpEntry->m_id, "aPosition"));

		attrs[1].streamIndex = 0;
		attrs[1].offset = 28;
		attrs[1].format = 9;
		attrs[1].componentCount = 3;
		attrs[1].regIndex = static_cast<uint16_t>(wpGetProgramRegIndex(vpEntry->m_id, "aTexcoord"));

		SceGxmVertexStream stream;
		stream.stride = 36;
		stream.indexSource = 0;

		wpGxmCreateVertexProgram(vpEntry->m_id, attrs, 2u, &stream, 1u,
					 reinterpret_cast<SceGxmVertexProgram **>(blurVps[pass]));
		int loadFlags = static_cast<int>(wpCharaTextureLoadFlags());
		wpGxmCreateFragmentProgram(fpEntry->m_id, loadFlags, 0, NULL, NULL,
					   reinterpret_cast<SceGxmFragmentProgram **>(blurFps[pass]));
	}

	g_flickStageObj->m_position.x = 0.0f;
	g_flickStageObj->m_position.y = 0.0f;
	g_flickStageObj->m_position.z = -120.0f;
	g_flickStageObj->m_useLocalMatrix = 0;
	g_flickStageObj->m_eulerX = 90.0f;
	g_flickStageObj->m_eulerY = 0.0f;
	g_flickStageObj->m_eulerZ = 0.0f;
}

/* 0x8102bf76 */
void wpFlickStageRelease()
{
	flickMainColor().release();
	flickDepthStencil().release();
	for (int i = 0; i < 4; i++)
		flickBlurColors()[i].release();
	flickQuadVb().reset();
}

/* 0x8102bfc4 */
void wpFlickBlurPass(GxmCmdBuffer *cmd,
		     void *vertexProgram,
		     void *fragmentProgram,
		     SceGxmColorSurface *dstSurface,
		     SceGxmColorSurface *srcSurface,
		     unsigned int width,
		     unsigned int height,
		     SceGxmRenderTarget *renderTarget)
{
	cmd->m_first.push(40, 0);
	emitFlickSceneBegin(cmd, renderTarget, dstSurface, NULL);

	SceGxmTexture texture;
	void *data = sceGxmColorSurfaceGetData(srcSurface);
	sceGxmTextureInitLinear(&texture, data, 0x0C000000u, width, height, 0);
	wpCharaTextureSetMinFilterSafe(&texture, 1);
	wpCharaTextureSetMagFilterSafe(&texture, 1);
	wpCharaTextureSetUAddrModeSafe(&texture, 2);
	wpCharaTextureSetVAddrModeSafe(&texture, 2);

	cmd->m_first.push(79, 0);
	cmd->m_first.push(80, 0);
	cmd->m_first.push(16, 0x01C00000u);
	cmd->m_first.push(64, reinterpret_cast<uint32_t>(vertexProgram));
	cmd->m_first.push(66, reinterpret_cast<uint32_t>(fragmentProgram));
	cmd->setTexture(0, texture.m_words);
	cmd->m_first.push(39, 0);

	flickQuadVb().emitVertexData(cmd);
	emitFlickSceneEnd(cmd);
}

/* 0x8102c33e */
void wpFlickRenderStage(GxmCmdBuffer *cmd, WpCamera *camera)
{
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	(void)&WpStaticSingleton<WpUniformParams>::instance();
	(void)&WpStaticSingleton<ShHeapEntry[6]>::instance();
	display->endScene(0);

	emitFlickDefaultUniform(cmd, &cmd->m_second, 76, 0.0f, g_flickBlurScaleH, 0.0f, 0.0f);
	emitFlickDefaultUniform(cmd, &cmd->m_third, 78, g_flickScreenW, g_flickScreenH, 0.0f, 0.0f);
	cmd->m_first.push(16, 0x00C00000u);

	display->beginScene(&flickMainColor(), &flickDepthStencil(), 1);
	wpDisplayFlushStream(reinterpret_cast<unsigned int *>(display));
	cmd->m_first.push(26, 0);

	g_flickStageObj->render(0);
	g_flickBgObj->render(0);
	for (int i = 0; i < 5; i++) {
		g_flickStickerObjs[i * 2]->render(0);
		g_flickStickerObjs[i * 2 + 1]->render(0);
	}

	unsigned char *mgr = reinterpret_cast<unsigned char *>(&g_charaHeapManager);
	wpCharaManagerBeginScene(mgr, cmd, camera);
	wpCharaManagerFlushQueue(mgr, cmd, 0);
	display->endScene(0);
	wpCharaManagerSubmitData(mgr);

	wpFlickBlurPass(cmd, g_flickBlurHVp, g_flickBlurHFp,
			flickBlurColors()[0].getGxmSurface(), flickMainColor().getGxmSurface(),
			flickMainColor().getWidth(), flickMainColor().getHeight(),
			flickBlurColors()[0].getRenderTarget());
	wpFlickBlurPass(cmd, g_flickBlurVVp, g_flickBlurVFp,
			flickBlurColors()[1].getGxmSurface(), flickBlurColors()[0].getGxmSurface(),
			flickBlurColors()[0].getWidth(), flickBlurColors()[0].getHeight(),
			flickBlurColors()[1].getRenderTarget());
	wpFlickBlurPass(cmd, g_flickBlurHVp, g_flickBlurHFp,
			flickBlurColors()[2].getGxmSurface(), flickBlurColors()[1].getGxmSurface(),
			flickBlurColors()[1].getWidth(), flickBlurColors()[1].getHeight(),
			flickBlurColors()[2].getRenderTarget());
	wpFlickBlurPass(cmd, g_flickBlurVVp, g_flickBlurVFp,
			flickBlurColors()[3].getGxmSurface(), flickBlurColors()[2].getGxmSurface(),
			flickBlurColors()[2].getWidth(), flickBlurColors()[2].getHeight(),
			flickBlurColors()[3].getRenderTarget());

	SceGxmTexture texture;
	void *data = sceGxmColorSurfaceGetData(flickBlurColors()[3].getGxmSurface());
	sceGxmTextureInitLinear(&texture, data, 0x0C000000u,
				flickBlurColors()[3].getWidth(), flickBlurColors()[3].getHeight(), 0);
	wpCharaTextureSetMinFilterSafe(&texture, 1);
	wpCharaTextureSetMagFilterSafe(&texture, 1);
	wpCharaTextureSetUAddrModeSafe(&texture, 2);
	wpCharaTextureSetVAddrModeSafe(&texture, 2);
	cmd->setTexture(5, texture.m_words);

	cmd->m_first.push(40, 0);
	cmd->m_first.push(16, 0x00C00000u);
	display->beginScene(NULL, NULL, 1);
	cmd->m_first.push(26, 0);

	g_flickStageObj->render(1);
	g_flickBgObj->render(1);
	for (int i = 0; i < 5; i++) {
		g_flickStickerObjs[i * 2]->render(1);
		g_flickStickerObjs[i * 2 + 1]->render(1);
	}

	wpCharaManagerBeginScene(mgr, cmd, camera);
	wpCharaManagerFlushQueue(mgr, cmd, 1);
	wpCharaManagerSubmitData(mgr);
}
