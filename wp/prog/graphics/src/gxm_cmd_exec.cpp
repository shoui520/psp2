#include <gxm.h>
#include <stdint.h>

extern "C" int _sceGxmSetVertexTexture(SceGxmContext *context, unsigned int textureIndex,
				       const SceGxmTexture *texture);

extern SceGxmContext *wpGxmGetContext();

struct WpGxmCmdPendingWrite {
	uint32_t *m_target;
	uint32_t m_value;
};

struct WpGxmCmdCallback {
	int (*m_fn)(SceGxmContext *context, uint32_t arg);
	uint32_t m_arg;
};

struct WpGxmBeginSceneArgs {
	unsigned int m_flags;
	const SceGxmRenderTarget *m_renderTarget;
	const SceGxmValidRegion *m_validRegion;
	SceGxmSyncObject *m_vertexSyncObject;
	SceGxmSyncObject *m_fragmentSyncObject;
	const SceGxmColorSurface *m_colorSurface;
	const SceGxmDepthStencilSurface *m_depthStencil;
};

struct WpGxmVisibilityBufferArgs {
	void *m_bufferBase;
	unsigned int m_stridePerCore;
};

struct WpGxmMidSceneFlushArgs {
	unsigned int m_flags;
	SceGxmSyncObject *m_vertexSyncObject;
	const SceGxmNotification *m_vertexNotification;
};

struct WpGxmEndSceneArgs {
	const SceGxmNotification *m_vertexNotification;
	const SceGxmNotification *m_fragmentNotification;
};

struct WpGxmStencilFuncArgs {
	SceGxmStencilFunc m_func;
	SceGxmStencilOp m_stencilFail;
	SceGxmStencilOp m_depthFail;
	SceGxmStencilOp m_depthPass;
	uint8_t m_compareMask;
	uint8_t m_writeMask;
};

struct WpGxmDepthBiasArgs {
	int m_factor;
	int m_units;
};

struct WpGxmViewportArgs {
	float m_xOffset;
	float m_xScale;
	float m_yOffset;
	float m_yScale;
	float m_zOffset;
	float m_zScale;
};

struct WpGxmRegionClipArgs {
	SceGxmRegionClipMode m_mode;
	unsigned int m_xMin;
	unsigned int m_yMin;
	unsigned int m_xMax;
	unsigned int m_yMax;
};

struct WpGxmTextureSlotArgs {
	SceGxmTexture m_texture;
	unsigned int m_index;
};

struct WpGxmUniformInlineArgs {
	const SceGxmProgramParameter *m_parameter;
	unsigned int m_componentOffset;
	unsigned int m_componentCount;
	float m_data[1];
};

struct WpGxmUniformPtrArgs {
	const SceGxmProgramParameter *m_parameter;
	unsigned int m_componentOffset;
	unsigned int m_componentCount;
	const float *m_sourceData;
};

struct WpGxmUniformBufferArgs {
	unsigned int m_bufferIndex;
	const void *m_bufferData;
};

struct WpGxmVertexStreamArgs {
	const void *m_streamData;
	unsigned int m_streamIndex;
};

struct WpGxmDrawArgs {
	const void *m_indexData;
	SceGxmPrimitiveType m_primType;
	SceGxmIndexFormat m_indexType;
	unsigned int m_indexCount;
	unsigned int m_indexWrap;
};

struct WpGxmDisplayQueueArgs {
	SceGxmSyncObject *m_oldBuffer;
	SceGxmSyncObject *m_newBuffer;
	const void *m_callbackData;
};

struct WpGxmHeartbeatArgs {
	const SceGxmColorSurface *m_displaySurface;
	SceGxmSyncObject *m_displaySyncObject;
};

static WpGxmCmdPendingWrite *g_gxmPendingWrite;
static void *g_gxmVertexDefaultUniformBuffer;
static void *g_gxmFragmentDefaultUniformBuffer;

__attribute__((noinline)) int wpGxmCmdReset()
{
	return 0;
}

__attribute__((noinline)) int wpGxmCmdApplyPending(WpGxmCmdPendingWrite *pending)
{
	if (pending != 0)
		*pending->m_target = pending->m_value;
	return 0;
}

int wpFlushCmdBuffer(unsigned int base, unsigned int cur)
{
	uint32_t *cmd = reinterpret_cast<uint32_t *>(base);
	uint32_t *end = reinterpret_cast<uint32_t *>(cur);
	if (cmd == 0 || end == 0)
		return 1;
	wpGxmCmdReset();
	g_gxmPendingWrite = 0;
	if (cmd != end) {
		uint32_t *callStack[16];
		int stackDepth = 0;
		do {
			uint32_t opcode = cmd[0];
			if ((opcode & 0x200u) != 0) {
				switch (opcode & 0x3FFu) {
				case 0x200:
					cmd += 2;
					break;
				case 0x201:
					if (stackDepth == 16)
						return 9;
					callStack[stackDepth++] = cmd + 2;
					cmd = reinterpret_cast<uint32_t *>(cmd[1]);
					break;
				case 0x202:
					if (stackDepth == 0)
						return 8;
					cmd = callStack[--stackDepth];
					break;
				case 0x203:
					cmd = reinterpret_cast<uint32_t *>(cmd[1]);
					break;
				case 0x204: {
					const WpGxmCmdCallback *cb =
						reinterpret_cast<const WpGxmCmdCallback *>(cmd[1]);
					int err = cb->m_fn(wpGxmGetContext(), cb->m_arg);
					if (err != 0)
						return err;
					cmd += 2;
					break;
				}
				default:
					return 11;
				}
			} else {
				uint32_t arg = cmd[1];
				SceGxmContext *ctx = wpGxmGetContext();
				switch (opcode) {
				case 0: {
					const WpGxmBeginSceneArgs *a =
						reinterpret_cast<const WpGxmBeginSceneArgs *>(arg);
					sceGxmBeginScene(ctx, a->m_flags, a->m_renderTarget,
							 a->m_validRegion, a->m_vertexSyncObject,
							 a->m_fragmentSyncObject, a->m_colorSurface,
							 a->m_depthStencil);
					break;
				}
				case 1: {
					const WpGxmVisibilityBufferArgs *a =
						reinterpret_cast<const WpGxmVisibilityBufferArgs *>(arg);
					sceGxmSetVisibilityBuffer(ctx, a->m_bufferBase,
								  a->m_stridePerCore);
					break;
				}
				case 2: {
					const WpGxmMidSceneFlushArgs *a =
						reinterpret_cast<const WpGxmMidSceneFlushArgs *>(arg);
					sceGxmMidSceneFlush(ctx, a->m_flags, a->m_vertexSyncObject,
							    a->m_vertexNotification);
					break;
				}
				case 3: {
					const WpGxmEndSceneArgs *a =
						reinterpret_cast<const WpGxmEndSceneArgs *>(arg);
					sceGxmEndScene(ctx, a->m_vertexNotification,
						       a->m_fragmentNotification);
					g_gxmVertexDefaultUniformBuffer = 0;
					g_gxmFragmentDefaultUniformBuffer = 0;
					break;
				}
				case 4:
					g_gxmPendingWrite =
						reinterpret_cast<WpGxmCmdPendingWrite *>(arg);
					break;
				case 16:
					sceGxmSetFrontDepthFunc(ctx, static_cast<SceGxmDepthFunc>(arg));
					break;
				case 17:
					sceGxmSetBackDepthFunc(ctx, static_cast<SceGxmDepthFunc>(arg));
					break;
				case 20:
					sceGxmSetFrontDepthWriteEnable(
						ctx, static_cast<SceGxmDepthWriteMode>(arg));
					break;
				case 21:
					sceGxmSetBackDepthWriteEnable(
						ctx, static_cast<SceGxmDepthWriteMode>(arg));
					break;
				case 22:
					sceGxmSetFrontStencilRef(ctx, static_cast<uint8_t>(arg));
					break;
				case 23:
					sceGxmSetBackStencilRef(ctx, static_cast<uint8_t>(arg));
					break;
				case 24:
					sceGxmSetFrontPointLineWidth(ctx, arg);
					break;
				case 25:
					sceGxmSetBackPointLineWidth(ctx, arg);
					break;
				case 26:
					sceGxmSetFrontPolygonMode(
						ctx, static_cast<SceGxmPolygonMode>(arg));
					break;
				case 27:
					sceGxmSetBackPolygonMode(
						ctx, static_cast<SceGxmPolygonMode>(arg));
					break;
				case 28: {
					const WpGxmStencilFuncArgs *a =
						reinterpret_cast<const WpGxmStencilFuncArgs *>(arg);
					sceGxmSetFrontStencilFunc(ctx, a->m_func, a->m_stencilFail,
								  a->m_depthFail, a->m_depthPass,
								  a->m_compareMask, a->m_writeMask);
					break;
				}
				case 29: {
					const WpGxmStencilFuncArgs *a =
						reinterpret_cast<const WpGxmStencilFuncArgs *>(arg);
					sceGxmSetBackStencilFunc(ctx, a->m_func, a->m_stencilFail,
								 a->m_depthFail, a->m_depthPass,
								 a->m_compareMask, a->m_writeMask);
					break;
				}
				case 30: {
					const WpGxmDepthBiasArgs *a =
						reinterpret_cast<const WpGxmDepthBiasArgs *>(arg);
					sceGxmSetFrontDepthBias(ctx, a->m_factor, a->m_units);
					break;
				}
				case 31: {
					const WpGxmDepthBiasArgs *a =
						reinterpret_cast<const WpGxmDepthBiasArgs *>(arg);
					sceGxmSetBackDepthBias(ctx, a->m_factor, a->m_units);
					break;
				}
				case 32:
					sceGxmSetFrontLineFillLastPixelEnable(
						ctx, static_cast<SceGxmLineFillLastPixelMode>(arg));
					break;
				case 33:
					sceGxmSetBackLineFillLastPixelEnable(
						ctx, static_cast<SceGxmLineFillLastPixelMode>(arg));
					break;
				case 34:
					sceGxmSetTwoSidedEnable(
						ctx, static_cast<SceGxmTwoSidedMode>(arg));
					break;
				case 35: {
					const WpGxmViewportArgs *a =
						reinterpret_cast<const WpGxmViewportArgs *>(arg);
					sceGxmSetViewport(ctx, a->m_xOffset, a->m_xScale,
							  a->m_yOffset, a->m_yScale,
							  a->m_zOffset, a->m_zScale);
					break;
				}
				case 36:
					sceGxmSetWClampValue(
						ctx, *reinterpret_cast<const float *>(arg));
					break;
				case 37:
					sceGxmSetWClampEnable(
						ctx, static_cast<SceGxmWClampMode>(arg));
					break;
				case 38: {
					const WpGxmRegionClipArgs *a =
						reinterpret_cast<const WpGxmRegionClipArgs *>(arg);
					sceGxmSetRegionClip(ctx, a->m_mode, a->m_xMin, a->m_yMin,
							    a->m_xMax, a->m_yMax);
					break;
				}
				case 39:
					sceGxmSetCullMode(ctx, static_cast<SceGxmCullMode>(arg));
					break;
				case 40:
					sceGxmSetViewportEnable(
						ctx, static_cast<SceGxmViewportMode>(arg));
					break;
				case 41:
					sceGxmSetWBufferEnable(
						ctx, static_cast<SceGxmWBufferMode>(arg));
					break;
				case 42:
					sceGxmSetFrontVisibilityTestIndex(ctx, arg);
					break;
				case 43:
					sceGxmSetBackVisibilityTestIndex(ctx, arg);
					break;
				case 44:
					sceGxmSetFrontVisibilityTestOp(
						ctx, static_cast<SceGxmVisibilityTestOp>(arg));
					break;
				case 45:
					sceGxmSetBackVisibilityTestOp(
						ctx, static_cast<SceGxmVisibilityTestOp>(arg));
					break;
				case 46:
					sceGxmSetFrontVisibilityTestEnable(
						ctx, static_cast<SceGxmVisibilityTestMode>(arg));
					break;
				case 47:
					sceGxmSetBackVisibilityTestEnable(
						ctx, static_cast<SceGxmVisibilityTestMode>(arg));
					break;
				case 64:
					sceGxmSetVertexProgram(
						ctx,
						reinterpret_cast<const SceGxmVertexProgram *>(arg));
					g_gxmVertexDefaultUniformBuffer = 0;
					break;
				case 65: {
					const WpGxmTextureSlotArgs *a =
						reinterpret_cast<const WpGxmTextureSlotArgs *>(arg);
					if (a != 0)
						_sceGxmSetVertexTexture(ctx, a->m_index, &a->m_texture);
					break;
				}
				case 66:
					sceGxmSetFragmentProgram(
						ctx,
						reinterpret_cast<const SceGxmFragmentProgram *>(arg));
					g_gxmFragmentDefaultUniformBuffer = 0;
					break;
				case 67: {
					const WpGxmTextureSlotArgs *a =
						reinterpret_cast<const WpGxmTextureSlotArgs *>(arg);
					if (a != 0)
						sceGxmSetFragmentTexture(ctx, a->m_index,
									 &a->m_texture);
					break;
				}
				case 69: {
					const WpGxmUniformInlineArgs *a =
						reinterpret_cast<const WpGxmUniformInlineArgs *>(arg);
					if (g_gxmVertexDefaultUniformBuffer == 0)
						sceGxmReserveVertexDefaultUniformBuffer(
							ctx, &g_gxmVertexDefaultUniformBuffer);
					sceGxmSetUniformDataF(g_gxmVertexDefaultUniformBuffer,
							      a->m_parameter, a->m_componentOffset,
							      a->m_componentCount, a->m_data);
					break;
				}
				case 70: {
					const WpGxmUniformInlineArgs *a =
						reinterpret_cast<const WpGxmUniformInlineArgs *>(arg);
					if (g_gxmFragmentDefaultUniformBuffer == 0)
						sceGxmReserveFragmentDefaultUniformBuffer(
							ctx, &g_gxmFragmentDefaultUniformBuffer);
					sceGxmSetUniformDataF(g_gxmFragmentDefaultUniformBuffer,
							      a->m_parameter, a->m_componentOffset,
							      a->m_componentCount, a->m_data);
					break;
				}
				case 71: {
					const WpGxmUniformPtrArgs *a =
						reinterpret_cast<const WpGxmUniformPtrArgs *>(arg);
					if (g_gxmVertexDefaultUniformBuffer == 0)
						sceGxmReserveVertexDefaultUniformBuffer(
							ctx, &g_gxmVertexDefaultUniformBuffer);
					sceGxmSetUniformDataF(g_gxmVertexDefaultUniformBuffer,
							      a->m_parameter, a->m_componentOffset,
							      a->m_componentCount, a->m_sourceData);
					break;
				}
				case 72: {
					const WpGxmUniformPtrArgs *a =
						reinterpret_cast<const WpGxmUniformPtrArgs *>(arg);
					if (g_gxmFragmentDefaultUniformBuffer == 0)
						sceGxmReserveFragmentDefaultUniformBuffer(
							ctx, &g_gxmFragmentDefaultUniformBuffer);
					sceGxmSetUniformDataF(g_gxmFragmentDefaultUniformBuffer,
							      a->m_parameter, a->m_componentOffset,
							      a->m_componentCount, a->m_sourceData);
					break;
				}
				case 73:
					g_gxmVertexDefaultUniformBuffer = 0;
					break;
				case 74:
					g_gxmFragmentDefaultUniformBuffer = 0;
					break;
				case 75:
				case 76: {
					const WpGxmUniformBufferArgs *a =
						reinterpret_cast<const WpGxmUniformBufferArgs *>(arg);
					sceGxmSetVertexUniformBuffer(ctx, a->m_bufferIndex,
								     a->m_bufferData);
					break;
				}
				case 77:
				case 78: {
					const WpGxmUniformBufferArgs *a =
						reinterpret_cast<const WpGxmUniformBufferArgs *>(arg);
					sceGxmSetFragmentUniformBuffer(ctx, a->m_bufferIndex,
								       a->m_bufferData);
					break;
				}
				case 79:
					sceGxmSetPrecomputedVertexState(
						ctx,
						reinterpret_cast<const SceGxmPrecomputedVertexState *>(arg));
					break;
				case 80:
					sceGxmSetPrecomputedFragmentState(
						ctx,
						reinterpret_cast<const SceGxmPrecomputedFragmentState *>(arg));
					break;
				case 81: {
					const WpGxmVertexStreamArgs *a =
						reinterpret_cast<const WpGxmVertexStreamArgs *>(arg);
					sceGxmSetVertexStream(ctx, a->m_streamIndex, a->m_streamData);
					break;
				}
				case 82: {
					const WpGxmDrawArgs *a =
						reinterpret_cast<const WpGxmDrawArgs *>(arg);
					sceGxmDraw(ctx, a->m_primType, a->m_indexType,
						   a->m_indexData, a->m_indexCount);
					break;
				}
				case 83: {
					const WpGxmDrawArgs *a =
						reinterpret_cast<const WpGxmDrawArgs *>(arg);
					sceGxmDrawInstanced(ctx, a->m_primType, a->m_indexType,
							    a->m_indexData, a->m_indexCount,
							    a->m_indexWrap);
					break;
				}
				case 84:
					sceGxmDrawPrecomputed(
						ctx,
						reinterpret_cast<const SceGxmPrecomputedDraw *>(arg));
					break;
				case 112: {
					const WpGxmDisplayQueueArgs *a =
						reinterpret_cast<const WpGxmDisplayQueueArgs *>(arg);
					sceGxmDisplayQueueAddEntry(a->m_oldBuffer, a->m_newBuffer,
								   a->m_callbackData);
					break;
				}
				case 120: {
					const WpGxmHeartbeatArgs *a =
						reinterpret_cast<const WpGxmHeartbeatArgs *>(arg);
					sceGxmSetPrecomputedVertexState(ctx, 0);
					sceGxmSetPrecomputedFragmentState(ctx, 0);
					sceGxmPadHeartbeat(a->m_displaySurface,
							   a->m_displaySyncObject);
					break;
				}
				case 121:
					sceGxmSetUserMarker(ctx, reinterpret_cast<const char *>(arg));
					break;
				case 122:
					sceGxmPushUserMarker(ctx, reinterpret_cast<const char *>(arg));
					break;
				case 123:
					sceGxmPopUserMarker(ctx);
					break;
				default:
					break;
				}
				cmd += 2;
			}
		} while (cmd != end);
	}
	int err = wpGxmCmdApplyPending(g_gxmPendingWrite);
	if (err == 0)
		return 0;
	return err;
}
