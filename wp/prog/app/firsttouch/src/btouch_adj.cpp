#include "sh_heap.h"
#define WP_NO_STATIC_SINGLETONS
#include "btouch_phase.h"

#include <arm_neon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vectormath.h>

#include "model_resources.h"
#include "render_queue.h"
#include "wp_job_queue.h"

extern void wpCharaSetBasePathStorages(const char *soundPath, const char *basePath);
extern void *wpCharaAllocTextureMem(unsigned int size, unsigned int align, int mode);
extern void *wpCharaLoadResource(const char *name, int heapIdx);
extern void wpDispatchPosePartNoGeom(WpPosePart *part, WpPosePartDrawContext *ctx);

extern const float g_backTouchOverlayScale = 1.0f;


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
