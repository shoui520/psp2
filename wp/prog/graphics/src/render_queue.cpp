#include "render_queue.h"
#include "model_resources.h"
#include "clear_obj.h"

#include <algorithm>
#include <math.h>
#include <string.h>

static inline unsigned int wpAtomicLoadU32(volatile uint32_t *ptr)
{
	unsigned int val;
	unsigned int *addr = const_cast<unsigned int *>(reinterpret_cast<volatile unsigned int *>(ptr));
	do {
		val = __ldrex(addr);
	} while (__strex(val, addr) != 0);
	return val;
}

WpUniformParams::WpUniformParams()
{
}

void WpUniformParams::setColor(const sce::Vectormath::Simd::Aos::Vector4 *color)
{
	m_color = sce::Vectormath::Simd::Aos::Vector4(color->getX(), color->getY(), color->getZ(), 1.0f);
}

__attribute__((noinline))
WpUniformParamsData::WpUniformParamsData(const WpUniformParams *params, GxmCmdBuffer *buffer)
{
	GxmCmdBufferPart *part = &buffer->m_third;
	uintptr_t aligned = (reinterpret_cast<uintptr_t>(part->m_cur) + 15u) & ~15u;
	if (static_cast<unsigned int>(aligned - reinterpret_cast<uintptr_t>(part->m_base)) + 48u >
	    part->m_size) {
		m_data = NULL;
		part->m_cur = reinterpret_cast<uint8_t *>(aligned);
		if (part->m_grow(part, 48) != 0)
			return;
		aligned = (reinterpret_cast<uintptr_t>(part->m_cur) + 15u) & ~15u;
	}
	m_data = reinterpret_cast<void *>(aligned);
	part->m_cur = reinterpret_cast<uint8_t *>(aligned + 48);
	memcpy(m_data, params->m_data, 48);
}

void WpUniformParamsData::emit(GxmCmdBuffer *buffer)
{
	GxmCmdBufferPart *dataPart = &buffer->m_third;
	uintptr_t aligned = (reinterpret_cast<uintptr_t>(dataPart->m_cur) + 3u) & ~3u;
	dataPart->m_cur = reinterpret_cast<uint8_t *>(aligned);
	if (static_cast<unsigned int>(dataPart->m_cur - dataPart->m_base) + 8u >
	    dataPart->m_size) {
		if (dataPart->m_grow(dataPart, 8) != 0)
			return;
		aligned = (reinterpret_cast<uintptr_t>(dataPart->m_cur) + 3u) & ~3u;
		dataPart->m_cur = reinterpret_cast<uint8_t *>(aligned);
	}
	uint32_t *args = reinterpret_cast<uint32_t *>(aligned);
	args[0] = 2;
	args[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(m_data));
	dataPart->m_cur = reinterpret_cast<uint8_t *>(args + 2);

	GxmCmdBufferPart *cmdPart = &buffer->m_first;
	if (static_cast<unsigned int>(cmdPart->m_cur - cmdPart->m_base) + 8u >
	    cmdPart->m_size) {
		if (cmdPart->m_grow(cmdPart, 8) != 0)
			return;
	}
	uint32_t *cmd = reinterpret_cast<uint32_t *>(cmdPart->m_cur);
	cmd[0] = 77;
	cmd[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args));
	cmdPart->m_cur = reinterpret_cast<uint8_t *>(cmd + 2);
}

void WpUniformParams::emit(GxmCmdBuffer *buffer)
{
	WpUniformParamsData data(this, buffer);
	data.emit(buffer);
}

static bool wpEntryLess(const WpRenderQueueEntry &a, const WpRenderQueueEntry &b)
{
	return a.m_sortKey < b.m_sortKey;
}

void WpRenderQueue::sortTransparentBucket()
{
	WpRenderQueueEntry *begin = m_entries[2];
	uint32_t count = wpAtomicLoadU32(&m_counts[2]);
	std::sort(begin, begin + count, wpEntryLess);
}

void WpRenderQueue::executeBucket(void *ctx, int bucket)
{
	int i = 0;
	while (i < static_cast<int>(wpAtomicLoadU32(&m_counts[bucket]))) {
		WpDrawItem *item = m_entries[bucket][i].m_item;
		if (item->m_draw != NULL)
			item->m_draw(item, ctx);
		i++;
	}
}

static inline sce::Vectormath::Simd::Aos::Matrix4 wpLoadMat4(const float *m)
{
	return sce::Vectormath::Simd::Aos::Matrix4(
		sce::Vectormath::Simd::Aos::Vector4(vld1q_f32(&m[0])),
		sce::Vectormath::Simd::Aos::Vector4(vld1q_f32(&m[4])),
		sce::Vectormath::Simd::Aos::Vector4(vld1q_f32(&m[8])),
		sce::Vectormath::Simd::Aos::Vector4(vld1q_f32(&m[12])));
}

static inline void wpStoreMat4(float *dst, const sce::Vectormath::Simd::Aos::Matrix4 &mat)
{
	vst1q_f32(&dst[0], mat.getCol0().get128());
	vst1q_f32(&dst[4], mat.getCol1().get128());
	vst1q_f32(&dst[8], mat.getCol2().get128());
	vst1q_f32(&dst[12], mat.getCol3().get128());
}

void wpJointHierarchyUpdate(WpPoseJoint *joints, unsigned int count)
{
	for (unsigned int i = 0; i < count; ++i) {
		WpPoseJoint *joint = &joints[i];
		WpPoseJoint *parent = joint->m_parent;
		if ((joint->m_flags & 1) != 0) {
			if (parent != NULL) {
				sce::Vectormath::Simd::Aos::Matrix4 invParent =
					sce::Vectormath::Simd::Aos::inverse(
						wpLoadMat4(parent->m_world));
				wpStoreMat4(joint->m_local,
					    invParent * wpLoadMat4(joint->m_world));
			}
			joint->m_flags = 2;
		} else if (parent != NULL && (parent->m_flags & 2) != 0) {
			wpStoreMat4(joint->m_world,
				    wpLoadMat4(parent->m_world) * wpLoadMat4(joint->m_local));
			joint->m_flags |= 2;
		} else {
			joint->m_flags &= ~2u;
		}
	}
}

__attribute__((noinline))
void wpModelPoseUpdateJoints(WpModelPose *pose)
{
	const unsigned int *skel = reinterpret_cast<const unsigned int *>(*pose->m_skeleton);
	wpJointHierarchyUpdate(pose->m_joints, skel[2]);
}

struct WpSkinJointRef {
	int m_jointOffset;
	int m_invBindOffset;
};

struct WpSkinHeader {
	unsigned int m_count;
	int m_refsOffset;
	int m_reserved;
	int m_jointsBaseOffset;
};

void wpModelPoseApplyWorldMatrices(WpModelPose *pose,
				   const sce::Vectormath::Simd::Aos::Matrix4 *matrices)
{
	const WpSkinHeader *skin = reinterpret_cast<const WpSkinHeader *>(*pose->m_skeleton);
	for (unsigned int i = 0; i < skin->m_count; ++i) {
		const WpSkinJointRef *refs =
			skin->m_refsOffset != 0
				? reinterpret_cast<const WpSkinJointRef *>(
					  reinterpret_cast<uintptr_t>(skin) + skin->m_refsOffset + 4)
				: NULL;
		const WpSkinJointRef *ref = &refs[i];
		const uint8_t *jointAddr =
			ref->m_jointOffset != 0
				? reinterpret_cast<const uint8_t *>(
					  reinterpret_cast<uintptr_t>(ref) + ref->m_jointOffset)
				: NULL;
		const uint8_t *jointsBase =
			skin->m_jointsBaseOffset != 0
				? reinterpret_cast<const uint8_t *>(
					  reinterpret_cast<uintptr_t>(skin) +
					  skin->m_jointsBaseOffset + 12)
				: NULL;
		int jointIndex = static_cast<int>(jointAddr - jointsBase) / 20;
		WpPoseJoint *joint = &pose->m_joints[jointIndex];
		sce::Vectormath::Simd::Aos::Vector4 col0 = matrices[i].getCol0();
		sce::Vectormath::Simd::Aos::Vector4 col1 = matrices[i].getCol1();
		sce::Vectormath::Simd::Aos::Vector4 col2 = matrices[i].getCol2();
		sce::Vectormath::Simd::Aos::Vector4 col3 = matrices[i].getCol3();
		col0.setW(0.0f);
		col1.setW(0.0f);
		col2.setW(0.0f);
		col3.setW(1.0f);
		vst1q_f32(&joint->m_world[0], col0.get128());
		vst1q_f32(&joint->m_world[4], col1.get128());
		vst1q_f32(&joint->m_world[8], col2.get128());
		vst1q_f32(&joint->m_world[12], col3.get128());
		joint->m_flags |= 1u;
	}
}

WpCharaAlphaParam::WpCharaAlphaParam()
	: m_alpha(1.0f), m_target(0.0f), m_speed(0.0f), m_animating(0), m_enabled(0)
{
}

WpCharaUvOffsetParam::WpCharaUvOffsetParam()
	: m_u(0.0f), m_v(0.0f), m_speedU(0.0f), m_speedV(0.0f), m_filterUvScroll(0)
{
}

int WpCharaAlphaParam::update()
{
	if (m_enabled == 0)
		return 0;
	if (m_speed == 0.0f)
		return 0;
	m_alpha += m_speed;
	if (m_speed > 0.0f) {
		if (m_alpha >= m_target) {
			m_alpha = m_target;
			m_animating = 1;
			return 1;
		}
	} else if (m_speed < 0.0f) {
		if (m_alpha <= m_target) {
			m_alpha = m_target;
			m_animating = 1;
			return 1;
		}
	}
	return 0;
}

void WpCharaAlphaParam::reset()
{
	m_animating = 0;
	m_enabled = 1;
	m_alpha = 1.0f;
	m_speed = 0.0f;
}

void WpCharaAlphaParam::startFade(float startAlpha, float speed)
{
	m_alpha = startAlpha;
	m_enabled = 1;
	m_speed = speed;
	m_animating = 0;
	m_target = (speed > 0.0f) ? 1.0f : 0.0f;
}

void WpCharaAlphaParam::startFadeTo(float startAlpha, float targetAlpha, float speed)
{
	m_alpha = startAlpha;
	m_enabled = 1;
	m_target = targetAlpha;
	m_animating = 0;
	m_speed = speed;
}

int WpCharaAlphaParam::isFading() const
{
	return m_animating == 0;
}

void WpCharaUvOffsetParam::update(float dt)
{
	m_u = fmodf(m_u + m_speedU * dt, 1.0f);
	m_v = fmodf(m_v + m_speedV * dt, 1.0f);
}

void wpCharaQueueDirect(WpRenderQueue *queue, WpModelPose *pose, unsigned int variant)
{
	unsigned int partCount = pose->m_partCount;
	for (unsigned int i = 0; i < partCount; ++i) {
		WpPosePart *part = pose->part(i, variant);
		int bucket = part->m_category;
		unsigned int *countPtr = const_cast<unsigned int *>(
			reinterpret_cast<volatile unsigned int *>(&queue->m_counts[bucket]));
		unsigned int index;
		do {
			index = __ldrex(countPtr);
		} while (__strex(index + 1, countPtr) != 0);
		WpRenderQueueEntry *entry = &queue->m_entries[bucket][index];
		entry->m_sortKey = 0.0f;
		entry->m_item = reinterpret_cast<WpDrawItem *>(part);
	}
}

void wpCharaMaterialSetAlphaValue(GxmCmdBuffer *cmdBuffer,
				  WpModelPose *pose,
				  float alpha)
{
	unsigned int partCount = pose->m_partCount;
	for (unsigned int i = 0; i < partCount; ++i) {
		WpPosePart *part = pose->part(i, 0);
		GxmCmdBufferPart *cmdPart = &cmdBuffer->m_third;
		uintptr_t aligned = (reinterpret_cast<uintptr_t>(cmdPart->m_cur) + 15u) & ~15u;
		void *dst = NULL;
		if (static_cast<unsigned int>(aligned - reinterpret_cast<uintptr_t>(cmdPart->m_base)) +
			    80u >
		    cmdPart->m_size) {
			cmdPart->m_cur = reinterpret_cast<uint8_t *>(aligned);
			if (cmdPart->m_grow(cmdPart, 80) == 0) {
				aligned = (reinterpret_cast<uintptr_t>(cmdPart->m_cur) + 15u) & ~15u;
				dst = reinterpret_cast<void *>(aligned);
				cmdPart->m_cur = reinterpret_cast<uint8_t *>(aligned + 80);
			}
		} else {
			dst = reinterpret_cast<void *>(aligned);
			cmdPart->m_cur = reinterpret_cast<uint8_t *>(aligned + 80);
		}
		const void *src = part->m_program->materialSecondary();
		memcpy(dst, src, 80);
		float *color = reinterpret_cast<float *>(dst);
		part->m_state[1] = static_cast<unsigned int>(reinterpret_cast<uintptr_t>(dst));
		color[3] = alpha;
	}
}

void wpCharaMaterialSetAlpha(const WpCharaAlphaParam *param,
			     GxmCmdBuffer *cmdBuffer,
			     WpModelPose *pose,
			     float overrideAlpha)
{
	if (param->m_enabled == 0)
		return;
	unsigned int partCount = pose->m_partCount;
	for (unsigned int i = 0; i < partCount; ++i) {
		WpPosePart *part = pose->part(i, 0);
		GxmCmdBufferPart *cmdPart = &cmdBuffer->m_third;
		uintptr_t aligned = (reinterpret_cast<uintptr_t>(cmdPart->m_cur) + 15u) & ~15u;
		void *dst = NULL;
		if (static_cast<unsigned int>(aligned - reinterpret_cast<uintptr_t>(cmdPart->m_base)) +
			    80u >
		    cmdPart->m_size) {
			cmdPart->m_cur = reinterpret_cast<uint8_t *>(aligned);
			if (cmdPart->m_grow(cmdPart, 80) == 0) {
				aligned = (reinterpret_cast<uintptr_t>(cmdPart->m_cur) + 15u) & ~15u;
				dst = reinterpret_cast<void *>(aligned);
				cmdPart->m_cur = reinterpret_cast<uint8_t *>(aligned + 80);
			}
		} else {
			dst = reinterpret_cast<void *>(aligned);
			cmdPart->m_cur = reinterpret_cast<uint8_t *>(aligned + 80);
		}
		memcpy(dst, part->m_program->materialSecondary(), 80);
		float alpha = overrideAlpha;
		if (alpha <= 0.0f) {
			alpha = param->m_alpha;
			if (alpha > 1.0f)
				alpha = 1.0f;
		}
		float *dstFloats = reinterpret_cast<float *>(dst);
		dstFloats[3] = alpha;
		part->m_state[1] = static_cast<unsigned int>(reinterpret_cast<uintptr_t>(dst));
	}
}

void wpCharaMaterialSetUvOffset(const WpCharaUvOffsetParam *param,
				GxmCmdBuffer *cmdBuffer,
				WpModelPose *pose)
{
	GxmCmdBufferPart *cmdPart = &cmdBuffer->m_second;
	uintptr_t aligned = (reinterpret_cast<uintptr_t>(cmdPart->m_cur) + 15u) & ~15u;
	float *dst = NULL;
	if (static_cast<unsigned int>(aligned - reinterpret_cast<uintptr_t>(cmdPart->m_base)) + 32u >
	    cmdPart->m_size) {
		cmdPart->m_cur = reinterpret_cast<uint8_t *>(aligned);
		if (cmdPart->m_grow(cmdPart, 32) == 0) {
			aligned = (reinterpret_cast<uintptr_t>(cmdPart->m_cur) + 15u) & ~15u;
			dst = reinterpret_cast<float *>(aligned);
			cmdPart->m_cur = reinterpret_cast<uint8_t *>(aligned + 32);
		}
	} else {
		dst = reinterpret_cast<float *>(aligned);
		cmdPart->m_cur = reinterpret_cast<uint8_t *>(aligned + 32);
	}
	unsigned int partCount = pose->m_partCount;
	for (unsigned int i = 0; i < partCount; ++i) {
		WpPosePart *part = pose->part(i, 0);
		if (part == NULL)
			continue;
		bool apply = true;
		if (param->m_filterUvScroll != 0) {
			std::string name(reinterpret_cast<const char *>(
				part->m_program->materialRecordEntry()));
			if (name != "UV_scroll")
				apply = false;
		}
		if (apply)
			part->m_state[0] =
				static_cast<unsigned int>(reinterpret_cast<uintptr_t>(dst));
	}
	if (dst != NULL) {
		dst[0] = 1.0f;
		dst[1] = 0.0f;
		dst[2] = 0.0f;
		dst[3] = param->m_u;
		dst[4] = 0.0f;
		dst[5] = 1.0f;
		dst[6] = 0.0f;
		dst[7] = param->m_v;
	}
}

void wpModelPoseWriteSkinMatrices(WpModelPose *pose,
				  sce::Vectormath::Simd::Aos::Matrix4 *outMatrices)
{
	const WpSkinHeader *skin = reinterpret_cast<const WpSkinHeader *>(*pose->m_skeleton);
	for (unsigned int i = 0; i < skin->m_count; ++i) {
		const WpSkinJointRef *refs =
			skin->m_refsOffset != 0
				? reinterpret_cast<const WpSkinJointRef *>(
					  reinterpret_cast<uintptr_t>(skin) + skin->m_refsOffset + 4)
				: NULL;
		const WpSkinJointRef *ref = &refs[i];
		const uint8_t *jointAddr =
			ref->m_jointOffset != 0
				? reinterpret_cast<const uint8_t *>(
					  reinterpret_cast<uintptr_t>(ref) + ref->m_jointOffset)
				: NULL;
		const uint8_t *jointsBase =
			skin->m_jointsBaseOffset != 0
				? reinterpret_cast<const uint8_t *>(
					  reinterpret_cast<uintptr_t>(skin) +
					  skin->m_jointsBaseOffset + 12)
				: NULL;
		int jointIndex = static_cast<int>(jointAddr - jointsBase) / 20;
		const float *invBind =
			ref->m_invBindOffset != 0
				? reinterpret_cast<const float *>(
					  reinterpret_cast<uintptr_t>(ref) +
					  ref->m_invBindOffset + 4)
				: NULL;
		outMatrices[i] =
			wpLoadMat4(pose->m_joints[jointIndex].m_world) * wpLoadMat4(invBind);
	}
	pose->m_state = static_cast<unsigned int>(reinterpret_cast<uintptr_t>(outMatrices));
}

sce::Vectormath::Simd::Aos::Vector4
wpPosePartTransformCenter(const WpPosePart *part,
			  const sce::Vectormath::Simd::Aos::Matrix4 *viewProj)
{
	const WpPoseGroup *group = part->m_group;
	const uint32_t *partData = reinterpret_cast<const uint32_t *>(group->m_group);
	int offset = partData[0] != 0 ? static_cast<int>(partData[0]) + 4 : 4;
	const int *centerOffPtr =
		reinterpret_cast<const int *>(reinterpret_cast<uintptr_t>(partData) + offset);
	const float *center =
		*centerOffPtr != 0
			? reinterpret_cast<const float *>(
				  reinterpret_cast<uintptr_t>(centerOffPtr) + *centerOffPtr)
			: NULL;
	sce::Vectormath::Simd::Aos::Matrix4 world = wpLoadMat4(group->m_joint->m_world);
	sce::Vectormath::Simd::Aos::Matrix4 mvp = (*viewProj) * world;
	sce::Vectormath::Simd::Aos::Vector4 pt(vld1q_f32(center));
	pt.setW(1.0f);
	return mvp * pt;
}

void wpUploadPosePalette(GxmCmdBuffer *buffer, WpModelPose *pose)
{
	const WpSkinHeader *skin = reinterpret_cast<const WpSkinHeader *>(*pose->m_skeleton);
	unsigned int size = skin->m_count << 6;
	if (size == 0)
		return;
	GxmCmdBufferPart *part = &buffer->m_second;
	uintptr_t aligned = (reinterpret_cast<uintptr_t>(part->m_cur) + 15u) & ~15u;
	uint8_t *dst = NULL;
	if (static_cast<unsigned int>(aligned - reinterpret_cast<uintptr_t>(part->m_base)) + size >
	    part->m_size) {
		part->m_cur = reinterpret_cast<uint8_t *>(aligned);
		if (part->m_grow(part, size) == 0) {
			aligned = (reinterpret_cast<uintptr_t>(part->m_cur) + 15u) & ~15u;
			dst = reinterpret_cast<uint8_t *>(aligned);
			part->m_cur = dst + size;
		}
	} else {
		dst = reinterpret_cast<uint8_t *>(aligned);
		part->m_cur = dst + size;
	}
	wpModelPoseUpdateJoints(pose);
	wpModelPoseWriteSkinMatrices(pose,
				     reinterpret_cast<sce::Vectormath::Simd::Aos::Matrix4 *>(dst));
}

static inline sce::Vectormath::Simd::Aos::Vector4
wpNormalizePlane(const sce::Vectormath::Simd::Aos::Vector4 &plane)
{
	sce::Vectormath::Simd::floatInVec lenSq =
		sce::Vectormath::Simd::Aos::lengthSqr(plane.getXYZ());
	sce::Vectormath::Simd::floatInVec zero(0.0f);
	sce::Vectormath::Simd::boolInVec valid = lenSq > zero;
	sce::Vectormath::Simd::floatInVec len =
		sce::Vectormath::Simd::select(
			sce::Vectormath::Simd::floatInVec(0.0f),
			sce::Vectormath::Simd::Aos::length(plane.getXYZ()), valid);
	return plane / len;
}

WpFrustum::WpFrustum(sce::Vectormath::Simd::Aos::Matrix4 mvp)
{
	sce::Vectormath::Simd::Aos::Matrix4 transposed =
		sce::Vectormath::Simd::Aos::transpose(mvp);
	sce::Vectormath::Simd::Aos::Vector4 row0 = transposed.getCol0();
	sce::Vectormath::Simd::Aos::Vector4 row1 = transposed.getCol1();
	sce::Vectormath::Simd::Aos::Vector4 row2 = transposed.getCol2();
	sce::Vectormath::Simd::Aos::Vector4 row3 = transposed.getCol3();

	m_planes[0] = wpNormalizePlane(row3 - row0);
	m_planes[1] = wpNormalizePlane(row3 + row0);
	m_planes[2] = wpNormalizePlane(row3 - row1);
	m_planes[3] = wpNormalizePlane(row3 + row1);
	m_planes[4] = wpNormalizePlane(row3 - row2);
	m_planes[5] = wpNormalizePlane(row3 + row2);
}

sce::Vectormath::Simd::boolInVec
WpFrustum::containsSphere(const sce::Vectormath::Simd::Aos::Vector4 &sphere) const
{
	sce::Vectormath::Simd::Aos::Vector3 center = sphere.getXYZ();
	sce::Vectormath::Simd::floatInVec negRadius = -sphere.getW();
	sce::Vectormath::Simd::boolInVec insideRight =
		sce::Vectormath::Simd::Aos::dot(m_planes[0].getXYZ(), center) >=
		(negRadius - m_planes[0].getW());
	sce::Vectormath::Simd::boolInVec insideLeft =
		sce::Vectormath::Simd::Aos::dot(m_planes[1].getXYZ(), center) >=
		(negRadius - m_planes[1].getW());
	sce::Vectormath::Simd::boolInVec insideTop =
		sce::Vectormath::Simd::Aos::dot(m_planes[2].getXYZ(), center) >=
		(negRadius - m_planes[2].getW());
	sce::Vectormath::Simd::boolInVec insideBottom =
		sce::Vectormath::Simd::Aos::dot(m_planes[3].getXYZ(), center) >=
		(negRadius - m_planes[3].getW());
	sce::Vectormath::Simd::boolInVec insideFar =
		sce::Vectormath::Simd::Aos::dot(m_planes[4].getXYZ(), center) >=
		(negRadius - m_planes[4].getW());
	sce::Vectormath::Simd::boolInVec insideNear =
		sce::Vectormath::Simd::Aos::dot(m_planes[5].getXYZ(), center) >=
		(negRadius - m_planes[5].getW());
	return insideRight & insideLeft & insideTop & insideBottom & insideFar & insideNear;
}

static inline unsigned int wpAtomicIncrementU32(volatile uint32_t *ptr)
{
	unsigned int val;
	unsigned int *addr = const_cast<unsigned int *>(reinterpret_cast<volatile unsigned int *>(ptr));
	do {
		val = __ldrex(addr);
	} while (__strex(val + 1, addr) != 0);
	return val;
}

void wpModelPoseCollectDrawItems(const sce::Vectormath::Simd::Aos::Matrix4 &proj,
				 const sce::Vectormath::Simd::Aos::Matrix4 &view,
				 WpRenderQueue *queue,
				 WpModelPose *pose,
				 unsigned int variant)
{
	sce::Vectormath::Simd::Aos::Matrix4 model = wpLoadMat4(pose->m_transform);
	sce::Vectormath::Simd::Aos::Matrix4 viewModel = view * model;
	sce::Vectormath::Simd::Aos::Matrix4 viewProj = proj * viewModel;

	for (unsigned int i = 0; i < pose->m_partCount; ++i) {
		WpPosePart *part = pose->part(i, variant);

		float depth;
		if (part->m_program->usesPoseTransform()) {
			sce::Vectormath::Simd::Aos::Vector4 pos =
				wpPosePartTransformCenter(part, &viewModel);
			depth = pos.getZ();
		} else {
			const WpPoseGroup *group = part->m_group;
			const uint32_t *partData = reinterpret_cast<const uint32_t *>(group->m_group);
			int offset = partData[0] != 0 ? static_cast<int>(partData[0]) + 4 : 4;
			const int *sphereOffPtr = reinterpret_cast<const int *>(
				reinterpret_cast<uintptr_t>(partData) + offset);
			const float *spherePtr =
				*sphereOffPtr != 0
					? reinterpret_cast<const float *>(
						  reinterpret_cast<uintptr_t>(sphereOffPtr) +
						  *sphereOffPtr)
					: NULL;
			sce::Vectormath::Simd::Aos::Vector4 sphere(vld1q_f32(spherePtr));
			sce::Vectormath::Simd::Aos::Matrix4 jointWorld =
				wpLoadMat4(group->m_joint->m_world);
			WpFrustum frustum(viewProj * jointWorld);
			if (!frustum.containsSphere(sphere).getAsBool())
				continue;
			sce::Vectormath::Simd::Aos::Vector4 pos =
				(viewModel * jointWorld) * sphere;
			depth = pos.getZ();
		}

		unsigned int slot = wpAtomicIncrementU32(&queue->m_counts[part->m_category]);
		WpRenderQueueEntry *entry = &queue->m_entries[part->m_category][slot];
		entry->m_sortKey = depth;
		entry->m_item = reinterpret_cast<WpDrawItem *>(part);
	}
}

void wpModelPoseCollectDrawItems(const sce::Vectormath::Simd::Aos::Matrix4 &proj,
				 const sce::Vectormath::Simd::Aos::Matrix4 &view,
				 WpRenderQueue *queue,
				 WpModelPose *pose,
				 unsigned int variant,
				 unsigned int mask)
{
	if ((static_cast<unsigned int>(pose->m_index) & mask) == 0)
		return;

	sce::Vectormath::Simd::Aos::Matrix4 model = wpLoadMat4(pose->m_transform);
	sce::Vectormath::Simd::Aos::Matrix4 viewModel = view * model;
	sce::Vectormath::Simd::Aos::Matrix4 viewProj = proj * viewModel;

	for (unsigned int i = 0; i < pose->m_partCount; ++i) {
		WpPosePart *part = pose->part(i, variant);
		if ((part->m_flags & mask) == 0)
			continue;

		float depth;
		if (part->m_program->usesPoseTransform()) {
			sce::Vectormath::Simd::Aos::Vector4 pos =
				wpPosePartTransformCenter(part, &viewModel);
			depth = pos.getZ();
		} else {
			const WpPoseGroup *group = part->m_group;
			const uint32_t *partData = reinterpret_cast<const uint32_t *>(group->m_group);
			int offset = partData[0] != 0 ? static_cast<int>(partData[0]) + 4 : 4;
			const int *sphereOffPtr = reinterpret_cast<const int *>(
				reinterpret_cast<uintptr_t>(partData) + offset);
			const float *spherePtr =
				*sphereOffPtr != 0
					? reinterpret_cast<const float *>(
						  reinterpret_cast<uintptr_t>(sphereOffPtr) +
						  *sphereOffPtr)
					: NULL;
			sce::Vectormath::Simd::Aos::Vector4 sphere(vld1q_f32(spherePtr));
			sce::Vectormath::Simd::Aos::Matrix4 jointWorld =
				wpLoadMat4(group->m_joint->m_world);
			WpFrustum frustum(viewProj * jointWorld);
			if (!frustum.containsSphere(sphere).getAsBool())
				continue;
			sce::Vectormath::Simd::Aos::Vector4 pos =
				(viewModel * jointWorld) * sphere;
			depth = pos.getZ();
		}

		unsigned int slot = wpAtomicIncrementU32(&queue->m_counts[part->m_category]);
		WpRenderQueueEntry *entry = &queue->m_entries[part->m_category][slot];
		entry->m_sortKey = depth;
		entry->m_item = reinterpret_cast<WpDrawItem *>(part);
	}
}

WpDrawContext::WpDrawContext()
	: m_reserved(0),
	  m_view(sce::Vectormath::Simd::Aos::Matrix4::identity()),
	  m_proj(sce::Vectormath::Simd::Aos::Matrix4::identity()),
	  m_cmdBuffer(NULL)
{
	m_state[0] = 0;
	m_state[1] = 0;
	m_state[2] = 0;
}

WpDrawContext::~WpDrawContext()
{
}

void WpDrawContext::writeTransformParam(void *base, const WpPosePart *part,
					const WpShaderParamDesc *desc)
{
	uint8_t *dst = reinterpret_cast<uint8_t *>(base) + desc->m_offset;
	const WpPartProgram *program = part->m_program;
	if (desc->m_kind == 6) {
		unsigned int count = program->options();
		const void *uvData = reinterpret_cast<const void *>(part->m_state[0]);
		if (uvData != NULL) {
			memcpy(dst, uvData, count * 32u);
		} else {
			float *mat = reinterpret_cast<float *>(dst);
			mat[0] = 1.0f; mat[1] = 0.0f; mat[2] = 0.0f; mat[3] = 0.0f;
			mat[4] = 0.0f; mat[5] = 1.0f; mat[6] = 0.0f; mat[7] = 0.0f;
			if (static_cast<int>(program->options()) > 1) {
				mat[8] = 1.0f; mat[9] = 0.0f; mat[10] = 0.0f; mat[11] = 0.0f;
				mat[12] = 0.0f; mat[13] = 1.0f; mat[14] = 0.0f; mat[15] = 0.0f;
			}
		}
		return;
	}

	sce::Vectormath::Simd::Aos::Matrix4 jointWorld =
		sce::Vectormath::Simd::Aos::Matrix4::identity();
	if (!program->usesPoseTransform())
		jointWorld = wpLoadMat4(part->m_group->m_joint->m_world);

	sce::Vectormath::Simd::Aos::Matrix4 mat;
	switch (desc->m_kind) {
	case 5:
		mat = m_view;
		break;
	case 4:
		mat = wpLoadMat4(part->m_pose->m_transform) * jointWorld;
		break;
	case 3:
		mat = (m_view * wpLoadMat4(part->m_pose->m_transform)) * jointWorld;
		break;
	case 0:
		mat = (m_proj * wpLoadMat4(part->m_pose->m_transform)) * jointWorld;
		break;
	default:
		break;
	}

	sce::Vectormath::Simd::Aos::Matrix4 out;
	switch (desc->m_format) {
	case 0:
		out = sce::Vectormath::Simd::Aos::transpose(mat);
		break;
	case 1:
		out = sce::Vectormath::Simd::Aos::inverse(
			sce::Vectormath::Simd::Aos::transpose(mat));
		break;
	case 2:
		out = mat;
		break;
	case 3:
		out = sce::Vectormath::Simd::Aos::transpose(
			sce::Vectormath::Simd::Aos::inverse(mat));
		break;
	case 4:
		out = sce::Vectormath::Simd::Aos::inverse(mat);
		break;
	default:
		break;
	}

	sce::Vectormath::Simd::Aos::Matrix4 *outPtr =
		reinterpret_cast<sce::Vectormath::Simd::Aos::Matrix4 *>(dst);
	*outPtr = out;
}
