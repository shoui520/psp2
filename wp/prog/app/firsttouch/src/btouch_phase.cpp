#include "btouch_phase.h"

#include <arm_neon.h>
#include <kernel.h>
#include <motion.h>
#include <power.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <vectormath.h>

#include "firsttouch_seq.h"
#include "menu.h"
#include "model_resources.h"
#include "render_queue.h"
#include "sh_heap.h"
#include "snd_sys.h"
#include "touch_sys.h"
#include "wp_job_queue.h"

extern SndSys g_charaSndSysStorage;
extern TouchSys g_touchSys;
extern unsigned char g_charaBgmState[];
extern unsigned char g_hintAppState[];
extern unsigned char g_charaDisplayStorage[];
extern CharaManagerStorage g_charaHeapManager;
unsigned char g_charaBackTouchReady;
unsigned char g_charaBackTouchFlag;
unsigned char g_firstTouchBackIntroDone;
extern unsigned char g_trophyDialogState[];

extern int wpCharaMotionPlayByName(void *motCtrl, const char *name, int loop, int flag);
extern void wpCharaSubObjectReset(void *motCtrl);
extern void wpCharaSetBasePathStorages(const char *soundPath, const char *basePath);
extern int wpCharaTopMenuBgmSetVolume(void *state, float volume);
extern int wpCharaPlayNarration(int id, unsigned char flag);
extern int wpCharaPlayNarrationForce(int id);
extern void wpCharaManagerBeginScene(unsigned char *manager, GxmCmdBuffer *cmd, WpCamera *camera);
extern void wpCharaApplyCameraLighting(WpCamera *camera, GxmCmdBuffer *cmd, int arg);
extern void wpCharaManagerFlushQueue(unsigned char *manager, GxmCmdBuffer *cmd, unsigned char flag);
extern void wpMenuDigitBankReset(WpMenuDigitBank *bank);
extern void wpMenuSetResultTime(WpAppMenu *menu, int appId, uint64_t time);
extern void *wpTrophyDialogStateInit(void *storage);
extern "C" int wpCharaTrophyRequest(CharaTrophyRequestState *state, int trophyId);
extern void *wpCharaAllocTextureMem(unsigned int size, unsigned int align, int mode);
extern void *wpCharaLoadResource(const char *name, int heapIdx);
extern void wpBackTouchInitCamera();
extern void wpBackTouchStopCamera();
extern void wpBackTouchBindSingleAnim(uint32_t src, uint32_t *outHandle, int flag);
extern void wpBackTouchBindIndexedAnim(uint32_t src, uint32_t *outHandle, int idx, int flag);
class RenderSystem;
struct WpQuadDrawState;
extern WpQuadDrawState *wpCharaCreateQuadDrawState(RenderSystem *renderSys, void *target, int kind);

extern void wpDispatchPosePartNoGeom(WpPosePart *part, WpPosePartDrawContext *ctx);
extern "C" void _ZN15WpQuadDrawStateD1Ev(void *quad);

struct CBackTouchAdjRange {
	uint32_t m_start;
	uint32_t m_count;
};

struct CBackTouchModelPartData {
	uint8_t m_primType;
	uint8_t m_indexType;
	uint16_t m_flags;
	uint32_t m_indexCount;
	uint32_t m_vertexCount;
	uint32_t m_streamDescOffset;
	uint32_t m_indexOffset;
	uint32_t m_vertexStreamOffset;
};

struct CBackTouchModelPart {
	uint32_t m_header[2];
	uint32_t m_geomInfo;
	uint32_t m_dataOffset;
	uint32_t m_materialInfo;
	uint32_t m_paletteInfo;
};

struct CBackTouchSkinVertex {
	float m_pos[3];
	int8_t m_normal[4];
	uint16_t m_uv[2];
	uint8_t m_boneIdx[4];
	uint8_t m_boneWeight[4];
};

struct CBackTouchDrawCtx {
	uint8_t m_pad[0x88];
	GxmCmdBuffer *m_cmd;
	uint32_t m_drawCount;
	uint32_t m_indexCount;
};

struct CBackTouchAdjPart {
	void (*m_fn)(void *, WpPosePartDrawContext *);
	uint32_t m_reserved;
	const CBackTouchModelPart *m_part;
	void *m_faceIndexList;
	void *m_vertexFaceList;

	void skinAndDraw(WpPosePartDrawContext *ctx);
	void draw(WpPosePartDrawContext *ctx);
};

static inline uint32_t wpAtomicIncU32(volatile uint32_t *ptr)
{
	unsigned int *addr = const_cast<unsigned int *>(ptr);
	unsigned int val;
	do {
		val = __ldrex(addr);
	} while (__strex(val + 1u, addr) != 0);
	return val;
}

static inline void wpSkinVertexNeon(const CBackTouchSkinVertex *src,
				    CBackTouchSkinVertex *dst,
				    const float32x4_t *bones)
{
	const float inv255 = 0.003921569f;
	float weight0 = static_cast<float>(src->m_boneWeight[0]) * inv255;
	float weight1 = static_cast<float>(src->m_boneWeight[1]) * inv255;
	float weight2 = static_cast<float>(src->m_boneWeight[2]) * inv255;
	float weight3 = static_cast<float>(src->m_boneWeight[3]) * inv255;

	const float32x4_t *bone0 = bones + (src->m_boneIdx[0] * 4u);
	float32x4_t weightVec0 = vdupq_n_f32(weight0);
	float32x4_t col0 = vmulq_f32(bone0[0], weightVec0);
	float32x4_t col1 = vmulq_f32(bone0[1], weightVec0);
	float32x4_t col2 = vmulq_f32(bone0[2], weightVec0);
	float32x4_t col3 = vmulq_f32(bone0[3], weightVec0);

	if (weight1 > 0.0f) {
		const float32x4_t *bone1 = bones + (src->m_boneIdx[1] * 4u);
		float32x2_t weightVec1 = vdup_n_f32(weight1);
		col0 = vmlaq_lane_f32(col0, bone1[0], weightVec1, 0);
		col1 = vmlaq_lane_f32(col1, bone1[1], weightVec1, 0);
		col2 = vmlaq_lane_f32(col2, bone1[2], weightVec1, 0);
		col3 = vmlaq_lane_f32(col3, bone1[3], weightVec1, 0);
		if (weight2 > 0.0f) {
			const float32x4_t *bone2 = bones + (src->m_boneIdx[2] * 4u);
			float32x2_t weightVec2 = vdup_n_f32(weight2);
			col0 = vmlaq_lane_f32(col0, bone2[0], weightVec2, 0);
			col1 = vmlaq_lane_f32(col1, bone2[1], weightVec2, 0);
			col2 = vmlaq_lane_f32(col2, bone2[2], weightVec2, 0);
			col3 = vmlaq_lane_f32(col3, bone2[3], weightVec2, 0);
			if (weight3 > 0.0f) {
				const float32x4_t *bone3 = bones + (src->m_boneIdx[3] * 4u);
				float32x2_t weightVec3 = vdup_n_f32(weight3);
				col0 = vmlaq_lane_f32(col0, bone3[0], weightVec3, 0);
				col1 = vmlaq_lane_f32(col1, bone3[1], weightVec3, 0);
				col2 = vmlaq_lane_f32(col2, bone3[2], weightVec3, 0);
				col3 = vmlaq_lane_f32(col3, bone3[3], weightVec3, 0);
			}
		}
	}

	float32x4_t posX = vdupq_n_f32(src->m_pos[0]);
	float32x4_t posY = vdupq_n_f32(src->m_pos[1]);
	float32x4_t posZ = vdupq_n_f32(src->m_pos[2]);
	float32x4_t res = vaddq_f32(
		vmlaq_f32(vmulq_f32(col0, posX), col2, posZ),
		vaddq_f32(vmulq_f32(col1, posY), col3));
	float out[4];
	vst1q_f32(out, res);
	dst->m_pos[0] = out[0];
	dst->m_pos[1] = out[1];
	dst->m_pos[2] = out[2];
	dst->m_uv[0] = src->m_uv[0];
	dst->m_uv[1] = src->m_uv[1];
}

struct CBackTouchSkinVertexJob : public WpJob {
	CBackTouchSkinVertexJob()
		: m_cursor(NULL)
		, m_count(0)
	{
	}
	virtual void execute()
	{
		uint32_t idx = wpAtomicIncU32(m_cursor);
		while (idx < m_count) {
			wpSkinVertexNeon(&m_srcVerts[idx], &m_dstVerts[idx], m_bones);
			idx = wpAtomicIncU32(m_cursor);
		}
	}

	volatile uint32_t *m_cursor;
	uint32_t m_count;
	const CBackTouchSkinVertex *m_srcVerts;
	CBackTouchSkinVertex *m_dstVerts;
	const float32x4_t *m_bones;
};

struct CBackTouchFaceNormalJob : public WpJob {
	virtual void execute()
	{
		using namespace sce::Vectormath::Simd::Aos;
		uint32_t idx = wpAtomicIncU32(m_cursor);
		while (idx < m_count) {
			const int16_t *tri = &m_indices[idx * 3u];
			const CBackTouchSkinVertex &vertA = m_verts[tri[0]];
			const CBackTouchSkinVertex &vertB = m_verts[tri[1]];
			const CBackTouchSkinVertex &vertC = m_verts[tri[2]];
			Vector3 posA(vertA.m_pos[0], vertA.m_pos[1], vertA.m_pos[2]);
			Vector3 posB(vertB.m_pos[0], vertB.m_pos[1], vertB.m_pos[2]);
			Vector3 posC(vertC.m_pos[0], vertC.m_pos[1], vertC.m_pos[2]);
			m_faceNormals[idx] = normalize(cross(posB - posA, posC - posA));
			idx = wpAtomicIncU32(m_cursor);
		}
	}

	volatile uint32_t *m_cursor;
	uint32_t m_count;
	const int16_t *m_indices;
	const CBackTouchSkinVertex *m_verts;
	sce::Vectormath::Simd::Aos::Vector3 *m_faceNormals;
};

struct CBackTouchVertexNormalJob : public WpJob {
	virtual void execute()
	{
		using namespace sce::Vectormath::Simd::Aos;
		uint32_t idx = wpAtomicIncU32(m_cursor);
		while (idx < m_count) {
			Vector3 acc(0.0f);
			uint32_t start = m_ranges[idx].m_start;
			uint32_t count = m_ranges[idx].m_count;
			const uint16_t *faces = &m_faceIndices[start];
			for (uint32_t k = 0u; k < count; ++k)
				acc += m_faceNormals[faces[k]];
			Vector3 n = normalize(acc) * 127.5f;
			m_dstVerts[idx].m_normal[0] = static_cast<int8_t>(static_cast<int>(n.getX()));
			m_dstVerts[idx].m_normal[1] = static_cast<int8_t>(static_cast<int>(n.getY()));
			m_dstVerts[idx].m_normal[2] = static_cast<int8_t>(static_cast<int>(n.getZ()));
			idx = wpAtomicIncU32(m_cursor);
		}
	}

	volatile uint32_t *m_cursor;
	uint32_t m_count;
	const CBackTouchAdjRange *m_ranges;
	const uint16_t *m_faceIndices;
	const sce::Vectormath::Simd::Aos::Vector3 *m_faceNormals;
	CBackTouchSkinVertex *m_dstVerts;
};

struct CBackTouchAdjJob : public WpJob {
	virtual void execute()
	{
		uint32_t idx = wpAtomicIncU32(m_triCursor);
		uint16_t target = static_cast<uint16_t>(m_vertexIndex);
		while (idx < m_triCount) {
			const uint16_t *tri = &m_indices[idx * 3u];
			if (target == tri[0] || target == tri[1] || target == tri[2]) {
				uint32_t slot = wpAtomicIncU32(m_outCount);
				static_cast<uint16_t *>(m_part->m_faceIndexList)[slot] =
					static_cast<uint16_t>(idx);
			}
			idx = wpAtomicIncU32(m_triCursor);
		}
	}

	volatile uint32_t *m_triCursor;
	uint32_t m_triCount;
	uint32_t m_vertexIndex;
	volatile uint32_t *m_outCount;
	const uint8_t *m_vertexData;
	const uint16_t *m_indices;
	CBackTouchAdjPart *m_part;
};

static uint8_t g_backTouchJobPoolReady = 0;
static WpJob **g_backTouchJobBuf = NULL;
static WpJobWorkerPool g_backTouchJobPool;
static CBackTouchSkinVertexJob g_backTouchSkinJobs[3];
static CBackTouchFaceNormalJob g_backTouchFaceNormalJobs[3];
static CBackTouchVertexNormalJob g_backTouchVertexNormalJobs[3];
static CBackTouchAdjJob g_backTouchAdjJobs[3];

template <typename T, void (T::*Method)(WpPosePartDrawContext *)>
static void wpBackTouchDrawThunk(void *obj, WpPosePartDrawContext *ctx)
{
	static void (T::*const kMethod)(WpPosePartDrawContext *) = Method;
	(static_cast<T *>(obj)->*kMethod)(ctx);
}

static inline void *wpAllocSecondAligned(GxmCmdBuffer *cmd, uint32_t size, uint32_t align)
{
	uintptr_t cur = reinterpret_cast<uintptr_t>(cmd->m_second.m_cur);
	uintptr_t aligned = (cur + (align - 1u)) & ~(align - 1u);
	if (static_cast<uint32_t>(aligned - reinterpret_cast<uintptr_t>(cmd->m_second.m_base)) + size >
	    cmd->m_second.m_size) {
		cmd->m_second.m_cur = reinterpret_cast<uint8_t *>(aligned);
		if (cmd->m_second.m_grow(&cmd->m_second, size) != 0)
			return NULL;
		cur = reinterpret_cast<uintptr_t>(cmd->m_second.m_cur);
		aligned = (cur + (align - 1u)) & ~(align - 1u);
	}
	cmd->m_second.m_cur = reinterpret_cast<uint8_t *>(aligned + size);
	return reinterpret_cast<void *>(aligned);
}

/* 0x8102a5b2 */
__attribute__((noinline)) void CBackTouchAdjPart::skinAndDraw(WpPosePartDrawContext *ctxPtr)
{
	using namespace sce::Vectormath::Simd::Aos;
	CBackTouchDrawCtx *ctx = reinterpret_cast<CBackTouchDrawCtx *>(ctxPtr);
	GxmCmdBuffer *cmd = ctx->m_cmd;

	const uint8_t *geomBase = reinterpret_cast<const uint8_t *>(m_part->m_geomInfo);
	uint32_t dataOff = *reinterpret_cast<const uint32_t *>(geomBase + 0xC);
	const CBackTouchModelPartData *data = (dataOff != 0u)
		? reinterpret_cast<const CBackTouchModelPartData *>(geomBase + dataOff + 0xC)
		: NULL;

	const uint8_t *streamDesc = (data->m_streamDescOffset != 0u)
		? reinterpret_cast<const uint8_t *>(data) + data->m_streamDescOffset + 0xC
		: NULL;
	uint32_t strideOff = *reinterpret_cast<const uint32_t *>(streamDesc + 8);
	uint16_t stride = (strideOff != 0u)
		? *reinterpret_cast<const uint16_t *>(streamDesc + strideOff + 8)
		: *reinterpret_cast<const uint16_t *>(0);

	uint32_t triCount = data->m_indexCount / 3u;
	uint32_t vertexCount = data->m_vertexCount;
	uint32_t vtxBytes = stride * vertexCount;
	CBackTouchSkinVertex *dstVerts = static_cast<CBackTouchSkinVertex *>(
		wpAllocSecondAligned(cmd, vtxBytes, 16u));

	const uint8_t *streamBase = (data->m_vertexStreamOffset != 0u)
		? reinterpret_cast<const uint8_t *>(data) + data->m_vertexStreamOffset + 0x14
		: NULL;
	uint32_t vtxOff = (streamBase != NULL) ? *reinterpret_cast<const uint32_t *>(streamBase) : 0u;
	const CBackTouchSkinVertex *srcVerts = (vtxOff != 0u)
		? reinterpret_cast<const CBackTouchSkinVertex *>(streamBase + vtxOff)
		: NULL;

	const float32x4_t *bones = *reinterpret_cast<const float32x4_t *const *>(
		reinterpret_cast<const uint8_t *>(m_part->m_paletteInfo) + 0x5C);

	if (g_backTouchJobPoolReady != 0) {
		WpJobQueue queue(g_backTouchJobBuf, 1000u);
		volatile uint32_t cursor = 0u;
		for (int i = 0; i < 3; ++i) {
			g_backTouchSkinJobs[i].m_cursor = &cursor;
			g_backTouchSkinJobs[i].m_count = vertexCount;
			g_backTouchSkinJobs[i].m_srcVerts = srcVerts;
			g_backTouchSkinJobs[i].m_dstVerts = dstVerts;
			g_backTouchSkinJobs[i].m_bones = bones;
			queue.push(&g_backTouchSkinJobs[i]);
		}
		g_backTouchJobPool.dispatch(&queue);
		g_backTouchJobPool.flush();
	} else {
		for (uint32_t i = 0u; i < vertexCount; ++i)
			wpSkinVertexNeon(&srcVerts[i], &dstVerts[i], bones);
	}

	Vector3 *faceNormals = static_cast<Vector3 *>(
		wpAllocSecondAligned(cmd, 16u * triCount, 16u));
	const int16_t *indices = (data->m_indexOffset != 0u)
		? reinterpret_cast<const int16_t *>(
			  reinterpret_cast<const uint8_t *>(data) + data->m_indexOffset + 0x10)
		: NULL;

	if (g_backTouchJobPoolReady != 0) {
		WpJobQueue queue(g_backTouchJobBuf, 1000u);
		volatile uint32_t cursor = 0u;
		for (int i = 0; i < 3; ++i) {
			g_backTouchFaceNormalJobs[i].m_cursor = &cursor;
			g_backTouchFaceNormalJobs[i].m_count = triCount;
			g_backTouchFaceNormalJobs[i].m_indices = indices;
			g_backTouchFaceNormalJobs[i].m_verts = dstVerts;
			g_backTouchFaceNormalJobs[i].m_faceNormals = faceNormals;
			queue.push(&g_backTouchFaceNormalJobs[i]);
		}
		g_backTouchJobPool.dispatch(&queue);
		g_backTouchJobPool.flush();
	} else {
		for (uint32_t t = 0u; t < triCount; ++t) {
			const int16_t *tri = &indices[t * 3u];
			const CBackTouchSkinVertex &vertA = dstVerts[tri[0]];
			const CBackTouchSkinVertex &vertB = dstVerts[tri[1]];
			const CBackTouchSkinVertex &vertC = dstVerts[tri[2]];
			Vector3 posA(vertA.m_pos[0], vertA.m_pos[1], vertA.m_pos[2]);
			Vector3 posB(vertB.m_pos[0], vertB.m_pos[1], vertB.m_pos[2]);
			Vector3 posC(vertC.m_pos[0], vertC.m_pos[1], vertC.m_pos[2]);
			faceNormals[t] = normalize(cross(posB - posA, posC - posA));
		}
	}

	const CBackTouchAdjRange *ranges = static_cast<const CBackTouchAdjRange *>(m_vertexFaceList);
	const uint16_t *faceIndices = static_cast<const uint16_t *>(m_faceIndexList);

	if (g_backTouchJobPoolReady != 0) {
		WpJobQueue queue(g_backTouchJobBuf, 1000u);
		volatile uint32_t cursor = 0u;
		for (int i = 0; i < 3; ++i) {
			g_backTouchVertexNormalJobs[i].m_cursor = &cursor;
			g_backTouchVertexNormalJobs[i].m_count = vertexCount;
			g_backTouchVertexNormalJobs[i].m_ranges = ranges;
			g_backTouchVertexNormalJobs[i].m_faceIndices = faceIndices;
			g_backTouchVertexNormalJobs[i].m_faceNormals = faceNormals;
			g_backTouchVertexNormalJobs[i].m_dstVerts = dstVerts;
			queue.push(&g_backTouchVertexNormalJobs[i]);
		}
		g_backTouchJobPool.dispatch(&queue);
		g_backTouchJobPool.flush();
	} else {
		for (uint32_t v = 0u; v < vertexCount; ++v) {
			Vector3 acc(0.0f);
			uint32_t start = ranges[v].m_start;
			uint32_t count = ranges[v].m_count;
			const uint16_t *faces = &faceIndices[start];
			for (uint32_t k = 0u; k < count; ++k)
				acc += faceNormals[faces[k]];
			Vector3 normal = normalize(acc) * 127.5f;
			dstVerts[v].m_normal[0] = static_cast<int8_t>(static_cast<int>(normal.getX()));
			dstVerts[v].m_normal[1] = static_cast<int8_t>(static_cast<int>(normal.getY()));
			dstVerts[v].m_normal[2] = static_cast<int8_t>(static_cast<int>(normal.getZ()));
		}
	}

	uint32_t *streamCmd = static_cast<uint32_t *>(wpAllocSecondAligned(cmd, 8u, 4u));
	if (streamCmd != NULL) {
		streamCmd[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(dstVerts));
		streamCmd[1] = 0u;
		cmd->m_first.push(0x51u, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(streamCmd)));
	}

	uint32_t *drawCmd = static_cast<uint32_t *>(wpAllocSecondAligned(cmd, 16u, 4u));
	if (drawCmd != NULL) {
		drawCmd[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(indices));
		drawCmd[1] = static_cast<uint32_t>(data->m_primType) << 24;
		drawCmd[2] = static_cast<uint32_t>(data->m_indexType) << 24;
		drawCmd[3] = data->m_indexCount;
		cmd->m_first.push(0x52u, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(drawCmd)));
	}

	++ctx->m_drawCount;
	ctx->m_indexCount += data->m_indexCount;
}

/* 0x8102ae78 */
__attribute__((noinline)) void CBackTouchAdjPart::draw(WpPosePartDrawContext *ctx)
{
	wpDispatchPosePartNoGeom(
		reinterpret_cast<WpPosePart *>(const_cast<CBackTouchModelPart *>(m_part)), ctx);
	skinAndDraw(ctx);
}

static const wchar_t kBackTouchAdjStartMsg[] = L"\x96a3\x63a5\x3059\x308b\x30e2\x30c7\x30eb\x60c5\x5831\x306e\x4f5c\x6210\x4e2d\x2026\n";
static const wchar_t kBackTouchAdjEndMsg[] = L"\x7d42\x4e86.\n";
static const wchar_t kBackTouchFileEndMsg[] = L"\x30d5\x30a1\x30a4\x30eb\x8aad\x307f\x8fbc\x307f\x7d42\x4e86.\n";

/* 0x8102a0d4 */
__attribute__((noinline)) void wpBackTouchInitCamera()
{
	g_backTouchJobBuf = static_cast<WpJob **>(wpCharaAllocTextureMem(4000u, 16u, 0));
	g_backTouchJobPool.create(0x10000100, 0x10000u);
	g_backTouchJobPoolReady = 1;
}

/* 0x8102a112 */
__attribute__((noinline)) void wpBackTouchStopCamera()
{
	g_backTouchJobPool.destroy();
	wpCharaFreeTextureObject(g_backTouchJobBuf, 0);
	g_backTouchJobPoolReady = 0;
}

/* 0x8102a140 */
__attribute__((noinline)) void wpBackTouchBuildAdjPart(
	CBackTouchAdjPart *outPart, const CBackTouchModelPart *part)
{
	outPart->m_part = part;
	outPart->m_fn = &wpBackTouchDrawThunk<CBackTouchAdjPart, &CBackTouchAdjPart::draw>;
	wpCharaWidePrintf(kBackTouchAdjStartMsg);

	const uint8_t *geomBase = reinterpret_cast<const uint8_t *>(part->m_geomInfo);
	uint32_t dataOff = *reinterpret_cast<const uint32_t *>(geomBase + 0xC);
	const CBackTouchModelPartData *data = (dataOff != 0u)
		? reinterpret_cast<const CBackTouchModelPartData *>(geomBase + dataOff + 0xC)
		: NULL;
	uint32_t indexCount = data->m_indexCount;
	uint32_t triCount = indexCount / 3u;
	uint32_t vertexCount = data->m_vertexCount;
	const uint8_t *streamBase = (data->m_vertexStreamOffset != 0u)
		? reinterpret_cast<const uint8_t *>(data) + data->m_vertexStreamOffset + 0x14
		: NULL;
	uint32_t vtxOff = (streamBase != NULL) ? *reinterpret_cast<const uint32_t *>(streamBase) : 0u;
	const uint8_t *vertexData = (vtxOff != 0u) ? (streamBase + vtxOff) : NULL;
	const uint16_t *indices = (data->m_indexOffset != 0u)
		? reinterpret_cast<const uint16_t *>(
			  reinterpret_cast<const uint8_t *>(data) + data->m_indexOffset + 0x10)
		: NULL;

	outPart->m_faceIndexList = wpCharaAllocTextureMem(40u * indexCount, 16u, 0);
	outPart->m_vertexFaceList = wpCharaAllocTextureMem(8u * vertexCount, 16u, 0);

	volatile uint32_t outCount = 0u;
	CBackTouchAdjRange *ranges = static_cast<CBackTouchAdjRange *>(outPart->m_vertexFaceList);
	for (uint32_t v = 0u; v < vertexCount; ++v) {
		ranges[v].m_start = outCount;
		if (g_backTouchJobPoolReady != 0) {
			WpJobQueue queue(g_backTouchJobBuf, 1000u);
			volatile uint32_t triCursor = 0u;
			for (int j = 0; j < 3; ++j) {
				CBackTouchAdjJob &job = g_backTouchAdjJobs[j];
				job.m_triCursor = &triCursor;
				job.m_triCount = triCount;
				job.m_vertexIndex = v;
				job.m_outCount = &outCount;
				job.m_vertexData = vertexData;
				job.m_indices = indices;
				job.m_part = outPart;
				queue.push(&job);
			}
			g_backTouchJobPool.dispatch(&queue);
			g_backTouchJobPool.flush();
		} else {
			uint16_t target = static_cast<uint16_t>(v);
			uint16_t *dst = static_cast<uint16_t *>(outPart->m_faceIndexList) + outCount;
			const uint16_t *tri = indices;
			for (uint32_t t = 0u; t < triCount; ++t, tri += 3) {
				if (target == tri[0] || target == tri[1] || target == tri[2]) {
					*dst++ = static_cast<uint16_t>(t);
					++outCount;
				}
			}
		}
		ranges[v].m_count = outCount - ranges[v].m_start;
	}
	wpCharaWidePrintf(kBackTouchAdjEndMsg);
}

/* 0x8102a2fc */
__attribute__((noinline)) void wpBackTouchBindSingleAnim(
	uint32_t src, uint32_t *outHandle, int flag)
{
	const WpModelPose *pose = reinterpret_cast<const WpModelPose *>(src);
	CBackTouchAdjList *list = reinterpret_cast<CBackTouchAdjList *>(outHandle);
	unsigned int count = pose->m_partCount;
	list->m_count = count;
	CBackTouchAdjPart *parts = static_cast<CBackTouchAdjPart *>(
		wpCharaAllocTextureMem(sizeof(CBackTouchAdjPart) * count, 16u, 0));
	for (unsigned int i = 0u; i < count; ++i) {
		CBackTouchAdjPart &p = parts[i];
		p.m_fn = NULL;
		p.m_reserved = 0u;
		p.m_part = NULL;
		uint8_t *raw = reinterpret_cast<uint8_t *>(&p);
		for (unsigned int b = 12u; b < sizeof(CBackTouchAdjPart); ++b)
			raw[b] = 0u;
	}
	list->m_parts = parts;
	for (unsigned int i = 0u; i < count; ++i) {
		const CBackTouchModelPart *part = reinterpret_cast<const CBackTouchModelPart *>(
			pose->part(i, static_cast<unsigned int>(flag)));
		wpBackTouchBuildAdjPart(&parts[i], part);
	}
}

/* 0x8102a38a */
__attribute__((noinline)) void wpBackTouchBindIndexedAnim(
	uint32_t src, uint32_t *outHandle, int idx, int flag)
{
	const WpModelPose *pose = reinterpret_cast<const WpModelPose *>(src);
	CBackTouchAdjList *list = reinterpret_cast<CBackTouchAdjList *>(outHandle);
	unsigned int count = pose->m_partCount;
	list->m_count = count;
	CBackTouchAdjPart *parts = static_cast<CBackTouchAdjPart *>(
		wpCharaAllocTextureMem(sizeof(CBackTouchAdjPart) * count, 16u, 0));
	for (unsigned int i = 0u; i < count; ++i) {
		CBackTouchAdjPart &p = parts[i];
		p.m_fn = NULL;
		p.m_reserved = 0u;
		p.m_part = NULL;
		uint8_t *raw = reinterpret_cast<uint8_t *>(&p);
		for (unsigned int b = 12u; b < sizeof(CBackTouchAdjPart); ++b)
			raw[b] = 0u;
	}
	list->m_parts = parts;

	static const char *const kAdjFiles[8] = {
		"model01_FaceIndexList_00.fil", "model01_VertexFaceList_00.vfl",
		"model01_FaceIndexList_01.fil", "model01_VertexFaceList_01.vfl",
		"model02_FaceIndexList_00.fil", "model02_VertexFaceList_00.vfl",
		"model02_FaceIndexList_01.fil", "model02_VertexFaceList_01.vfl",
	};
	const char *const *files = &kAdjFiles[idx * 4];
	for (unsigned int i = 0u; i < count; ++i, files += 2) {
		parts[i].m_part = reinterpret_cast<const CBackTouchModelPart *>(
			pose->part(i, static_cast<unsigned int>(flag)));
		parts[i].m_fn = &wpBackTouchDrawThunk<CBackTouchAdjPart, &CBackTouchAdjPart::draw>;
		wpCharaWidePrintf(kBackTouchAdjStartMsg);
		wpCharaSetBasePathStorages("graphics/firsttouch/03_backtouch/", "");
		parts[i].m_faceIndexList = wpCharaLoadResource(files[0], 2);
		parts[i].m_vertexFaceList = wpCharaLoadResource(files[1], 2);
		wpCharaWidePrintf(kBackTouchFileEndMsg);
	}
}

/* 0x8102a4e0 */
__attribute__((noinline)) void wpBackTouchReleaseAdjList(CBackTouchAdjList *list)
{
	for (uint32_t i = 0u; i < list->m_count; ++i) {
		CBackTouchAdjPart &part = list->m_parts[i];
		if (part.m_faceIndexList != NULL) {
			void *ptr = part.m_faceIndexList;
			ShHeap::getMyHeap(ptr)->free(ptr);
		}
		if (part.m_vertexFaceList != NULL) {
			void *ptr = part.m_vertexFaceList;
			ShHeap::getMyHeap(ptr)->free(ptr);
		}
	}
	if (list->m_parts != NULL)
		wpCharaFreeTextureObject(list->m_parts, 0);
}

static const int g_backTouchSpawnInterval = 3;

struct CBackTouchQuadHdr {
	uint8_t m_opaque[0x58];
	uint8_t m_finished;
};

struct CBackTouchPatternEntry {
	int m_mode;
	int m_leftSlots[5];
	int m_rightSlots[5];
};

float g_backTouchDropStep = 0.7f;
int g_backTouchWaitFrames = 20;
float g_backTouchStrengthScale = 0.13f;
int g_backTouchMaxStrength = 105;
int g_backTouchMinStrength = 0;

/* 0x810273b2 */
int CBackTouchBall::stepDrop()
{
	int finished = 0;
	if (m_state == 1) {
		m_velY -= g_backTouchDropStep;
		m_offsetY += m_velY;
		if (m_velY <= 0.0f) {
			wpCharaMotionPlayByName(&m_obj->m_layers, "down", 1, -1);
			m_state = 2;
		}
	} else if (m_state == 2) {
		m_velY += g_backTouchDropStep;
		m_offsetY -= m_velY;
		if (m_offsetY > 0.0f && m_offsetY < 20.0f && m_landedSePlayed == 0) {
			void *fxMot = &m_effectObj->m_layers;
			if (m_velY > 10.0f)
				wpCharaMotionPlayByName(fxMot, "down_high", 1, -1);
			else if (m_velY > 5.0f)
				wpCharaMotionPlayByName(fxMot, "down_mid", 1, -1);
			else
				wpCharaMotionPlayByName(fxMot, "down_low", 1, -1);

			switch (m_strength / 60) {
			case 0:
				g_charaSndSysStorage.playByName("1ST_SLIDE_DROPDOWN5", 1);
				break;
			case 1:
				g_charaSndSysStorage.playByName("1ST_SLIDE_DROPDOWN4", 1);
				break;
			case 2:
				g_charaSndSysStorage.playByName("1ST_SLIDE_DROPDOWN3", 1);
				break;
			case 3:
				g_charaSndSysStorage.playByName("1ST_SLIDE_DROPDOWN2", 1);
				break;
			case 4:
				g_charaSndSysStorage.playByName("1ST_SLIDE_DROPDOWN1", 1);
				break;
			default:
				break;
			}
			m_landedSePlayed = 1;
		}
	}

	if (m_offsetY < 0.0f) {
		m_strength = 0;
		m_offsetY = 0.0f;
		m_velY = 0.0f;
		finished = 1;
	}
	return finished;
}

/* 0x81027590 */
void CBackTouchBall::update(float dt)
{
	if (m_active == 0)
		return;

	switch (m_state) {
	case 0:
		break;
	case 1:
	case 2:
	case 3:
		if (stepDrop() != 0)
			m_state = 4;
		break;
	case 4:
		m_state = 0;
		break;
	case 5:
		m_waitTimer++;
		if (m_waitTimer > g_backTouchWaitFrames)
			m_state = 6;
		break;
	case 6:
		m_waitTimer = 0;
		m_posX = m_startX;
		wpCharaMotionPlayByName(&m_obj->m_layers, "down", 1, -1);
		m_state = 2;
		break;
	default:
		break;
	}

	m_posY = m_baseY + m_offsetY;
	m_obj->m_position.x = m_posX;
	m_obj->m_position.y = m_posY;
	m_obj->m_position.z = m_posZ;
	m_obj->m_position.w = m_rotY;
	m_obj->update(0.0f);
	m_effectObj->update(dt);
}

/* 0x810276aa */
void CBackTouchBall::triggerRise(int strength)
{
	int clamped = strength * 2 + 62;
	if (clamped >= 256)
		clamped = 255;
	if (m_state != 0 || g_backTouchMinStrength > clamped)
		return;
	if (g_backTouchMaxStrength < clamped)
		clamped = g_backTouchMaxStrength;

	m_strength = clamped;
	m_state = 1;
	m_landedSePlayed = 0;
	m_velY = static_cast<float>(clamped) * g_backTouchStrengthScale;
	wpCharaMotionPlayByName(&m_obj->m_layers, "up", 1, -1);

	void *fxMot = &m_effectObj->m_layers;
	wpCharaSubObjectReset(fxMot);
	float span = static_cast<float>(g_backTouchMaxStrength - g_backTouchMinStrength);
	int rel = clamped - g_backTouchMinStrength;
	if (rel > static_cast<int>(span * 0.7f))
		wpCharaMotionPlayByName(fxMot, "up_high", 1, -1);
	else if (rel > static_cast<int>(span * 0.4f))
		wpCharaMotionPlayByName(fxMot, "up_mid", 1, -1);
	else
		wpCharaMotionPlayByName(fxMot, "up_low", 1, -1);

	switch (clamped / 60) {
	case 0:
		g_charaSndSysStorage.playByName("1ST_SLIDE_DROP5", 1);
		break;
	case 1:
		g_charaSndSysStorage.playByName("1ST_SLIDE_DROP4", 1);
		break;
	case 2:
		g_charaSndSysStorage.playByName("1ST_SLIDE_DROP3", 1);
		break;
	case 3:
		g_charaSndSysStorage.playByName("1ST_SLIDE_DROP2", 1);
		break;
	case 4:
		g_charaSndSysStorage.playByName("1ST_SLIDE_DROP1", 1);
		break;
	default:
		break;
	}
}

/* 0x81027868 */
int CFirstTouchBackState::loadPatternData()
{
	wpCharaSetBasePathStorages("graphics/firsttouch/", "");
	CBackTouchPatternFile *file =
		static_cast<CBackTouchPatternFile *>(
			wpCharaLoadResource("first_touch_backtouch.dat", 2));
	m_patternFile = file;
	int count = file->m_count;
	for (int i = 0; i < count; i++)
		m_patterns.push_back(&file->m_records[i]);
	return 1;
}

/* 0x81027bcc */
void CFirstTouchBackState::onEnter()
{
	g_charaBackTouchFlag = 1;
	int err = scePowerSetConfigurationMode(0x10880);
	if (err != 0)
		wpHeapLog("err == 0",
			  "d:/sce_prj/psp2/wp/prog/app/firsttouch/src/btouch_phase.cpp",
			  69, "power is failed\n");

	wpBackTouchSetupMotion(1.0f / 60.0f);
	wpBackTouchInitCamera();

	for (int i = 0; i < 2; i++) {
		CBackTouchSlot &slot = m_slots[i];
		float side = (i == 0) ? -1.0f : 1.0f;
		float posX = side * 40.0f;
		slot.m_ball.m_obj = &m_seq->m_objsJ[i];
		slot.m_ball.m_effectObj = &m_seq->m_objsI[i];
		slot.m_ball.m_posX = posX;
		slot.m_ball.m_posY = 0.0f;
		slot.m_ball.m_posZ = 0.0f;
		slot.m_ball.m_startX = posX;
		slot.m_ball.m_baseY = -20.0f;
		slot.m_ball.m_offsetY = 0.0f;
		slot.m_ball.m_velY = 0.0f;
		slot.m_ball.m_waitTimer = 0;
		slot.m_ball.m_strength = 0;
		slot.m_ball.m_reserved = static_cast<uint32_t>(i);
		slot.m_ball.m_state = 0;
		slot.m_ball.m_active = 1;
		slot.m_ball.m_landedSePlayed = 1;
		slot.m_animList.m_reserved = 0;
		uint32_t animSrc = *reinterpret_cast<uint32_t *>(
			reinterpret_cast<uint8_t *>(slot.m_ball.m_effectObj) + 0x18C);
		if (i >= 0)
			wpBackTouchBindIndexedAnim(animSrc, reinterpret_cast<uint32_t *>(&slot.m_animList), i, 0);
		else
			wpBackTouchBindSingleAnim(animSrc, reinterpret_cast<uint32_t *>(&slot.m_animList), 0);
		slot.m_ball.m_active = 1;
	}

	loadPatternData();
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->startApp("back_app");
	m_menuInputEnabled = 0;
	m_timer.create("backtouch_timer");

	WpMenuDigitBank *bank = *reinterpret_cast<WpMenuDigitBank **>(
		reinterpret_cast<uint8_t *>(m_seq) + 0x729D4);
	wpMenuDigitBankReset(bank);
	*reinterpret_cast<uint64_t *>(reinterpret_cast<uint8_t *>(bank) + 0xD0) =
		0x0000000165A0BBFFULL;
	wpCharaTopMenuBgmSetVolume(g_charaBgmState, 1.0f);

	m_round = 0;
	m_missTargets[0] = -1;
	m_missTargets[1] = -1;
	m_leftDownForce = 0;
	m_leftUpForce = 0;
	m_rightDownForce = 0;
	m_rightUpForce = 0;
	m_phase = (g_charaBackTouchReady != 0) ? 1 : 0;
}

/* 0x81027df6 */
int CFirstTouchBackState::pollBackTouch()
{
	TouchPanel *panel = g_touchSys.getPanel(1);
	TouchSlot *slots = NULL;
	unsigned int count = 0;
	if (panel->getCurrentTouches(&slots, &count) != 0) {
		for (int i = 0; i < 6; i++) {
			const TouchSlot &slot = slots[i];
			if (slot.m_id == -1)
				continue;
			uint16_t touchX = static_cast<uint16_t>(slot.m_x);
			uint16_t touchY = static_cast<uint16_t>(slot.m_y);
			uint8_t force = slot.m_force;
			if (touchX != 0 && touchX <= 0x3C0u && touchY != 0 && touchY <= 0x440u) {
				if (slot.m_frame_count == 0) {
					m_leftDownForce = force;
				} else if (slot.m_frame_count == 1) {
					m_leftUpForce = force;
					int peak = (m_leftDownForce >= force) ? m_leftDownForce : force;
					m_slots[0].m_ball.triggerRise(peak);
					m_leftUpForce = 0;
					m_leftDownForce = 0;
				}
			} else if (touchX > 0x3C0u && touchX <= 0x780u &&
				   touchY != 0 && touchY <= 0x440u) {
				if (slot.m_frame_count == 0) {
					m_rightDownForce = force;
				} else if (slot.m_frame_count == 1) {
					m_rightUpForce = force;
					int peak = (m_rightDownForce >= force) ? m_rightDownForce : force;
					m_slots[1].m_ball.triggerRise(peak);
					m_rightUpForce = 0;
					m_rightDownForce = 0;
				}
			}
		}
		return 1;
	}
	if (m_leftDownForce > 0 && m_leftUpForce == 0) {
		m_slots[0].m_ball.triggerRise(m_leftDownForce);
		m_leftUpForce = 0;
		m_leftDownForce = 0;
	}
	if (m_rightDownForce > 0 && m_rightUpForce == 0) {
		m_slots[1].m_ball.triggerRise(m_rightDownForce);
		m_rightUpForce = 0;
		m_rightDownForce = 0;
	}
	return 0;
}

static __attribute__((noinline)) void
btouchPushTarget(std::vector<CBackTouchTarget> &vec, const CBackTouchTarget &target)
{
	vec.push_back(target);
}

/* 0x81027f32 */
void CFirstTouchBackState::initRound(int roundIdx)
{
	float sideX[2] = { -40.0f, 40.0f };
	uint8_t used[2][5];
	memset(used, 0, sizeof(used));

	const CBackTouchPatternEntry *entries =
		reinterpret_cast<const CBackTouchPatternEntry *>(m_patterns[roundIdx]);
	m_targets.clear();
	srand(static_cast<unsigned int>(time(NULL)));

	int side = -1;
	for (int idx = 0; idx < 5; idx++) {
		const CBackTouchPatternEntry &entry = entries[idx];
		if (entry.m_mode < 0)
			return;

		const int *choices = NULL;
		switch (entry.m_mode) {
		case 0:
			side = rand() % 2;
			choices = (side == 0) ? entry.m_leftSlots : entry.m_rightSlots;
			break;
		case 1:
			if (side < 0)
				side = rand() % 2;
			else
				side = (side == 0) ? 1 : 0;
			choices = (side == 0) ? entry.m_leftSlots : entry.m_rightSlots;
			break;
		case 2:
			if (side < 0)
				side = rand() % 2;
			choices = (side == 0) ? entry.m_leftSlots : entry.m_rightSlots;
			break;
		case 3:
			side = 0;
			choices = entry.m_leftSlots;
			break;
		case 4:
			side = 1;
			choices = entry.m_rightSlots;
			break;
		default:
			break;
		}

		for (int attempt = 0; attempt <= 200; attempt++) {
			int slotIdx = choices[rand() % 5];
			if (slotIdx == -1 || used[side][slotIdx] != 0)
				continue;
			for (int fill = slotIdx; fill >= 0; fill--)
				used[side][fill] = 1;

			uint8_t *seqBase = reinterpret_cast<uint8_t *>(m_seq);
			CBackTouchTarget target;
			memset(&target, 0, sizeof(target));
			target.m_active = 1;
			target.init(
				reinterpret_cast<CharaObject *>(seqBase + 407216 + side * 14440 +
								idx * 2888),
				reinterpret_cast<CharaObject *>(seqBase + 436096 + idx * 2888),
				reinterpret_cast<CharaObject *>(seqBase + 450536 + idx * 2888),
				reinterpret_cast<CBackTouchRingAnim *>(seqBase + 464976 + idx * 896),
				idx, sideX[side], static_cast<float>(slotIdx) * 12.0f, 0.0f);
			target.m_active = 0;
			btouchPushTarget(m_targets, target);
			break;
		}
	}
}

/* 0x810281c2 */
int CFirstTouchBackState::updateIntro()
{
	int finished = 0;
	uint8_t *seqBase = reinterpret_cast<uint8_t *>(m_seq);
	CFirstTouchHand *hand = reinterpret_cast<CFirstTouchHand *>(seqBase + 470560);
	CharaObject *handModel = &hand->m_hand;

	switch (m_introPhase) {
	case 1: {
		m_targets.clear();
		CBackTouchTarget targets[3];
		for (int i = 0; i < 3; i++) {
			memset(&targets[i], 0, 20);
			targets[i].m_active = 1;
		}
		targets[0].init(reinterpret_cast<CharaObject *>(seqBase + 421656),
				reinterpret_cast<CharaObject *>(seqBase + 436096),
				reinterpret_cast<CharaObject *>(seqBase + 450536),
				reinterpret_cast<CBackTouchRingAnim *>(seqBase + 464976),
				0, 40.0f, 24.0f, 0.0f);
		targets[1].init(reinterpret_cast<CharaObject *>(seqBase + 410104),
				reinterpret_cast<CharaObject *>(seqBase + 438984),
				reinterpret_cast<CharaObject *>(seqBase + 453424),
				reinterpret_cast<CBackTouchRingAnim *>(seqBase + 465872),
				1, -40.0f, 12.0f, 0.0f);
		targets[2].init(reinterpret_cast<CharaObject *>(seqBase + 412992),
				reinterpret_cast<CharaObject *>(seqBase + 441872),
				reinterpret_cast<CharaObject *>(seqBase + 456312),
				reinterpret_cast<CBackTouchRingAnim *>(seqBase + 466768),
				2, -40.0f, 48.0f, 0.0f);
		targets[0].m_active = 0;
		targets[1].m_active = 0;
		targets[2].m_active = 0;
		btouchPushTarget(m_targets, targets[0]);
		btouchPushTarget(m_targets, targets[1]);
		btouchPushTarget(m_targets, targets[2]);
		m_targetCursor = 0;
		m_spawnIdx = 0;
		m_frameCounter = 0;
		m_introPhase = 2;
		wpCharaPlayNarration(16, 0);
		break;
	}
	case 2:
		if (m_spawnIdx >= static_cast<int>(m_targets.size())) {
			if (m_targets[m_spawnIdx - 1].isDone() == 0) {
				handModel->ensureAlphaParam();
				handModel->getTransparency()->m_enabled = 0;
				hand->play("hand_back");
				m_introVisible = 1;
				m_introPhase = 3;
			}
		} else {
			if (m_frameCounter % 10 == 0) {
				m_targets[m_spawnIdx].m_active = 1;
				m_targets[m_spawnIdx].start();
				m_spawnIdx++;
			}
			m_frameCounter++;
		}
		break;
	case 3: {
		float dt = m_seq->getFrameTime();
		int frame = hand->update(dt);
		if (frame == wpBackTouchFrameToTick(136)) {
			handModel->getTransparency()->m_enabled = 1;
			handModel->getTransparency()->m_alpha = 0.5f;
			m_introVisible = 0;
		}
		if (frame == wpBackTouchFrameToTick(247)) {
			m_slots[1].m_ball.triggerRise(static_cast<int>(
				static_cast<float>(g_backTouchMaxStrength) * 0.8f));
			hand->triggerRear(0);
		}
		if (frame == wpBackTouchFrameToTick(280)) {
			m_slots[0].m_ball.triggerRise(static_cast<int>(
				static_cast<float>(g_backTouchMaxStrength)));
			hand->triggerRear(1);
		}
		for (int i = 0; i < 2; i++) {
			CBackTouchBall &ball = m_slots[i].m_ball;
			if (ball.m_state != 1)
				continue;
			float riseY = ball.m_baseY + ball.m_offsetY;
			int hitIdx = -1;
			for (size_t t = 0; t < m_targets.size(); t++) {
				if (m_targets[t].isCleared() == 0 &&
				    m_targets[t].isHit(ball.m_startX, riseY) != 0) {
					hitIdx = m_targets[t].m_index;
					break;
				}
			}
			if (hitIdx == m_targetCursor) {
				m_targets[m_targetCursor].markHit();
				m_targetCursor++;
			} else if (hitIdx > m_targetCursor &&
				   m_targets[hitIdx].m_active != 0) {
				ball.m_velY = 0.0f;
				ball.m_state = 5;
				ball.m_offsetY = m_targets[hitIdx].getPosY() - ball.m_baseY;
				wpCharaSubObjectReset(&ball.m_obj->m_layers);
				wpCharaMotionPlayByName(&ball.m_obj->m_layers, "up", 1, 18);
				wpCharaMotionPlayByName(&ball.m_obj->m_layers, "bind", 9, -1);
				g_charaSndSysStorage.playByName("1ST_SLIDE_NG", 1);
			}
		}
		if (frame < 0)
			m_introPhase = 4;
		break;
	}
	case 4:
		handModel->getTransparency()->m_alpha = 1.0f;
		handModel->getTransparency()->m_enabled = 0;
		g_firstTouchBackIntroDone = 1;
		finished = 1;
		break;
	default:
		break;
	}
	return finished;
}

/* 0x81028712 */
int CFirstTouchBackState::update()
{
	int nextState = -1;
	if (m_menuInputEnabled != 0 && m_menuButton != -1 && m_menuKind == 1) {
		if (m_menuAction == 3 && m_menuButton == 5)
			return 7;
		if (m_menuButton == 1 || m_menuButton == 7) {
			m_paused = 1;
			m_timer.stop();
			wpCharaTopMenuBgmSetVolume(g_charaBgmState, 0.25f);
		}
		if ((m_menuAction == 1 && m_menuButton == 8) || m_menuButton == 9 ||
		    (m_menuAction == 3 && m_menuButton == 6) ||
		    (m_menuAction == 3 && m_menuButton == 2)) {
			m_paused = 0;
			m_timer.start();
			wpCharaTopMenuBgmSetVolume(g_charaBgmState, 1.0f);
		}
	}

	if (m_menuButton != -1 && m_menuAction == 3 && m_menuButton == 2)
		m_phase = 11;

	if (m_paused != 0)
		return nextState;

	uint8_t *ownerBase = reinterpret_cast<uint8_t *>(m_owner);
	void **quadSlot = reinterpret_cast<void **>(ownerBase + 600);

	switch (m_phase) {
	case 0:
		if (updateIntro() != 0)
			m_phase = 1;
		break;
	case 1:
		if (*quadSlot != NULL) {
			_ZN15WpQuadDrawStateD1Ev(*quadSlot);
			operator delete(*quadSlot);
		}
		*quadSlot = wpCharaCreateQuadDrawState(
			reinterpret_cast<RenderSystem *>(ownerBase + 56), ownerBase + 4, 2);
		g_charaSndSysStorage.playByName("COM_START", 0);
		wpCharaPlayNarrationForce(23);
		m_phase = 2;
		m_menuInputEnabled = 0;
		break;
	case 2:
		if (reinterpret_cast<CBackTouchQuadHdr *>(*quadSlot)->m_finished != 0) {
			m_round = 0;
			m_timer.reset();
			m_timer.start();
			m_menuInputEnabled = 1;
			m_phase = 3;
		}
		break;
	case 3:
		initRound(m_round);
		m_targetCursor = 0;
		m_frameCounter = 0;
		m_spawnIdx = 0;
		m_phase = 4;
		break;
	case 4:
		m_elapsedTime = m_timer.getTime();
		if (m_spawnIdx >= static_cast<int>(m_targets.size())) {
			if (m_targets[m_spawnIdx - 1].isDone() == 0)
				m_phase = 5;
		} else {
			if (m_frameCounter % g_backTouchSpawnInterval == 0) {
				m_targets[m_spawnIdx].m_active = 1;
				m_targets[m_spawnIdx].start();
				m_spawnIdx++;
			}
			m_frameCounter++;
		}
		break;
	case 5: {
		pollBackTouch();
		m_elapsedTime = m_timer.getTime();
		for (int i = 0; i < 2; i++) {
			CBackTouchBall &ball = m_slots[i].m_ball;
			if (ball.m_state == 1) {
				float riseY = ball.m_baseY + ball.m_offsetY;
				int hitIdx = -1;
				for (size_t t = 0; t < m_targets.size(); t++) {
					if (m_targets[t].isCleared() == 0 &&
					    m_targets[t].isHit(ball.m_startX, riseY) != 0) {
						hitIdx = m_targets[t].m_index;
						break;
					}
				}
				if (hitIdx == m_targetCursor) {
					m_targets[m_targetCursor].markHit();
					m_targetCursor++;
				} else if (hitIdx > m_targetCursor &&
					   m_targets[hitIdx].m_active != 0) {
					ball.m_velY = 0.0f;
					ball.m_state = 5;
					ball.m_offsetY =
						m_targets[hitIdx].getPosY() - ball.m_baseY;
					wpCharaSubObjectReset(&ball.m_obj->m_layers);
					wpCharaMotionPlayByName(&ball.m_obj->m_layers,
								"up", 1, 18);
					wpCharaMotionPlayByName(&ball.m_obj->m_layers,
								"bind", 9, -1);
					g_charaSndSysStorage.playByName("1ST_SLIDE_NG", 1);
					m_targets[hitIdx].markMiss();
					m_missTargets[i] = hitIdx;
				}
			} else if (ball.m_state == 6) {
				m_missTargets[i] = -1;
			}
		}
		bool allCleared = true;
		for (size_t t = 0; t < m_targets.size(); t++) {
			if (m_targets[t].isCleared() == 0)
				allCleared = false;
		}
		if (allCleared) {
			m_phase = 6;
			m_frameCounter = 24;
		}
		break;
	}
	case 6:
		m_elapsedTime = m_timer.getTime();
		m_frameCounter--;
		if (m_frameCounter <= 0) {
			g_charaSndSysStorage.playByName("1ST_SLIDE_SUCCESS", 1);
			m_phase = 7;
		}
		break;
	case 7: {
		m_elapsedTime = m_timer.getTime();
		bool ballsIdle = (m_slots[0].m_ball.m_state == 0 &&
				  m_slots[1].m_ball.m_state == 0);
		bool targetsDone = true;
		for (size_t t = 0; t < m_targets.size(); t++) {
			if (m_targets[t].m_active != 0)
				targetsDone = false;
		}
		if (targetsDone && ballsIdle) {
			m_round++;
			if (m_round < 10) {
				m_phase = 3;
			} else {
				if (*quadSlot != NULL) {
					_ZN15WpQuadDrawStateD1Ev(*quadSlot);
					operator delete(*quadSlot);
				}
				*quadSlot = wpCharaCreateQuadDrawState(
					reinterpret_cast<RenderSystem *>(ownerBase + 56),
					ownerBase + 4, 3);
				g_charaSndSysStorage.playByName("COM_CLEAR", 0);
				wpCharaPlayNarrationForce(24);
				m_menuInputEnabled = 0;
				m_phase = 8;
			}
		}
		break;
	}
	case 8:
		if (reinterpret_cast<CBackTouchQuadHdr *>(*quadSlot)->m_finished != 0) {
			m_menuInputEnabled = 1;
			WpAppMenu *menu = reinterpret_cast<WpAppMenu *>(g_hintAppState);
			menu->startApp("back_result");
			wpMenuSetResultTime(menu, 2, m_elapsedTime);
			wpCharaTopMenuBgmSetVolume(g_charaBgmState, 0.25f);
			m_phase = 10;
			uint64_t ms = m_elapsedTime / 1000ULL;
			*reinterpret_cast<uint64_t *>(ownerBase + 493720) = ms;
			if (ms <= 20000ULL)
				wpCharaTrophyRequest(reinterpret_cast<CharaTrophyRequestState *>(wpTrophyDialogStateInit(g_trophyDialogState)),
						    5);
		}
		break;
	case 9:
		m_phase = 10;
		break;
	case 10:
		if (m_menuInputEnabled != 0 && m_menuButton != -1 && m_menuKind == 1) {
			if (m_menuButton == 2)
				m_phase = 11;
			else if (m_menuButton == 3)
				nextState = 5;
			else if (m_menuButton == 5)
				nextState = 7;
		}
		break;
	case 11:
		m_targets.clear();
		m_timer.reset();
		wpCharaTopMenuBgmSetVolume(g_charaBgmState, 1.0f);
		for (int i = 0; i < 2; i++) {
			CBackTouchBall &ball = m_slots[i].m_ball;
			ball.m_active = 1;
			ball.m_posY = 0.0f;
			ball.m_offsetY = 0.0f;
			ball.m_velY = 0.0f;
			ball.m_waitTimer = 0;
			ball.m_strength = 0;
			ball.m_state = 0;
			ball.m_landedSePlayed = 1;
			wpCharaSubObjectReset(&ball.m_obj->m_layers);
			wpCharaMotionPlayByName(&ball.m_obj->m_layers, "default", 1, -1);
		}
		m_elapsedTime = 0;
		reinterpret_cast<WpFadeState *>(ownerBase + 470536)->reset();
		m_phase = 1;
		break;
	default:
		break;
	}

	float dt = CFirstTouchSeq::getFrameTime();
	m_slots[0].m_ball.update(dt);
	m_slots[1].m_ball.update(dt);
	for (size_t t = 0; t < m_targets.size(); t++) {
		if (m_targets[t].step(dt) != 0)
			m_targets[t].m_active = 0;
	}
	return nextState;
}

/* 0x81028ddc */
void CFirstTouchBackState::render()
{
	GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(g_charaDisplayStorage + 0x2C);
	unsigned char *manager = reinterpret_cast<unsigned char *>(&g_charaHeapManager);

	cmd->m_first.push(20, 0);
	cmd->m_first.push(26, 0);
	cmd->m_first.push(16, 0x400000);
	m_camera->lookAt(0.0f, 170.0f, 300.0f, 0.0f, 36.0f, 0.0f, 0.0f);
	m_camera->setOrthographic(5.8f, 0.1f, 2048.0f);
	wpCharaManagerBeginScene(manager, cmd, m_camera);
	wpCharaApplyCameraLighting(m_camera, cmd, 0);

	for (int i = 0; i < 2; i++) {
		CBackTouchSlot &slot = m_slots[i];
		if (slot.m_ball.m_active != 0) {
			slot.m_ball.m_obj->render(0);
			slot.m_ball.m_effectObj->renderWithMatrices(&slot.m_animList, 0);
		}
	}

	for (size_t t = 0; t < m_targets.size(); t++)
		m_targets[t].render();

	if (m_phase == 0) {
		wpCharaManagerFlushQueue(manager, cmd, 0);
		wpCharaManagerSubmitData(manager);
		cmd->m_first.push(20, 0x100000);
		cmd->m_first.push(16, 0x1C00000);
		m_camera->setOrthographic(1.0f, 0.1f, 2048.0f);
		m_camera->lookAt(0.0f, 1000.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
		wpCharaManagerBeginScene(manager, cmd, m_camera);
		reinterpret_cast<CFirstTouchHand *>(
			reinterpret_cast<uint8_t *>(m_seq) + 470560)->render();
	}
}

/* 0x810290b6 */
void CFirstTouchBackState::renderOverlay(GxmCmdBuffer *cmd)
{
	if (m_phase == 0)
		return;
	WpMenuDigitBank *bank = *reinterpret_cast<WpMenuDigitBank **>(
		reinterpret_cast<uint8_t *>(m_seq) + 0x729D4);
	bank->draw(cmd, 1, 2, 8.0f, 8.0f, 1.0f, m_elapsedTime, 0xFFE0E0E0);
}

/* 0x81027d8e */
void CFirstTouchBackState::onPause()
{
	sceMotionStopSampling();
	m_timer.stop();
	m_timer.destroy();
	int err = scePowerSetConfigurationMode(0x80);
	if (err != 0)
		wpHeapLog("err == 0",
			  "d:/sce_prj/psp2/wp/prog/app/firsttouch/src/btouch_phase.cpp",
			  129, "power is failed\n");
	wpBackTouchClearState();
	wpBackTouchStopCamera();
	if (m_patternFile != NULL) {
		void *ptr = m_patternFile;
		ShHeap::getMyHeap(ptr)->free(ptr);
		m_patternFile = NULL;
	}
}
