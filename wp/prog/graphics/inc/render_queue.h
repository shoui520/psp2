#pragma once

#include <stdint.h>
#include <vectormath/cpp/vectormath_aos.h>

#include "render_light_system.h"
#include "sh_heap.h"

struct GxmCmdBuffer;
struct WpModelPose;
struct WpPoseJoint;
struct WpPosePart;

struct WpDrawItem {
	void (*m_draw)(WpDrawItem *item, void *ctx);
};

struct WpRenderQueueEntry {
	float m_sortKey;
	WpDrawItem *m_item;
};

class WpRenderQueue {
public:
	uint32_t m_flags;
	WpRenderQueueEntry *m_entries[6];
	volatile uint32_t m_counts[6];

	void sortTransparentBucket();
	void executeBucket(void *ctx, int bucket);
};

class WpUniformParams;

class WpUniformParamsData : public WpLightDescBase {
public:
	WpUniformParamsData(const WpUniformParams *params, GxmCmdBuffer *buffer);
	virtual ~WpUniformParamsData() {}
	virtual void emit(GxmCmdBuffer *buffer);

	void *m_data;
};

class WpUniformParams {
public:
	WpUniformParams();
	virtual ~WpUniformParams() {}

	void setColor(const sce::Vectormath::Simd::Aos::Vector4 *color);
	void emit(GxmCmdBuffer *buffer);

	uint32_t m_flags;
	uint8_t m_data[0x20];
	sce::Vectormath::Simd::Aos::Vector4 m_color;
};

static inline sce::Vectormath::Simd::Aos::Matrix4 wpLoadMat4(const float *m)
{
	return sce::Vectormath::Simd::Aos::Matrix4(
		sce::Vectormath::Simd::Aos::Vector4(vld1q_f32(&m[0])),
		sce::Vectormath::Simd::Aos::Vector4(vld1q_f32(&m[4])),
		sce::Vectormath::Simd::Aos::Vector4(vld1q_f32(&m[8])),
		sce::Vectormath::Simd::Aos::Vector4(vld1q_f32(&m[12])));
}

void wpJointHierarchyUpdate(WpPoseJoint *joints, unsigned int count);
void wpModelPoseUpdateJoints(WpModelPose *pose);
void wpModelPoseApplyWorldMatrices(WpModelPose *pose,
				   const sce::Vectormath::Simd::Aos::Matrix4 *matrices);
void wpModelPoseWriteSkinMatrices(WpModelPose *pose,
				  sce::Vectormath::Simd::Aos::Matrix4 *outMatrices);

struct WpCharaAlphaParam {
	WpCharaAlphaParam();
	int update();
	void reset();
	void startFade(float startAlpha, float speed);
	void startFadeTo(float startAlpha, float targetAlpha, float speed);
	int isFading() const;

	float m_alpha;
	float m_target;
	float m_speed;
	uint8_t m_animating;
	uint8_t m_enabled;
	uint8_t m_pad[2];
};

struct WpCharaUvOffsetParam {
	WpCharaUvOffsetParam();
	void update(float dt);

	float m_u;
	float m_v;
	float m_speedU;
	float m_speedV;
	uint8_t m_filterUvScroll;
	uint8_t m_pad[3];
};

void wpCharaQueueDirect(WpRenderQueue *queue, WpModelPose *pose, unsigned int variant);

void wpCharaMaterialSetAlpha(const WpCharaAlphaParam *param,
			     GxmCmdBuffer *cmdBuffer,
			     WpModelPose *pose,
			     float overrideAlpha);
void wpCharaMaterialSetAlphaValue(GxmCmdBuffer *cmdBuffer,
				  WpModelPose *pose,
				  float alpha);
void wpCharaMaterialSetUvOffset(const WpCharaUvOffsetParam *param,
				GxmCmdBuffer *cmdBuffer,
				WpModelPose *pose);
sce::Vectormath::Simd::Aos::Vector4
wpPosePartTransformCenter(const WpPosePart *part,
			  const sce::Vectormath::Simd::Aos::Matrix4 *viewProj);
void wpUploadPosePalette(GxmCmdBuffer *buffer, WpModelPose *pose);

struct WpFrustum {
	sce::Vectormath::Simd::Aos::Vector4 m_planes[6];

	WpFrustum(sce::Vectormath::Simd::Aos::Matrix4 mvp);
	sce::Vectormath::Simd::boolInVec
	containsSphere(const sce::Vectormath::Simd::Aos::Vector4 &sphere) const;
};

void wpModelPoseCollectDrawItems(const sce::Vectormath::Simd::Aos::Matrix4 &proj,
				 const sce::Vectormath::Simd::Aos::Matrix4 &view,
				 WpRenderQueue *queue,
				 WpModelPose *pose,
				 unsigned int variant);
void wpModelPoseCollectDrawItems(const sce::Vectormath::Simd::Aos::Matrix4 &proj,
				 const sce::Vectormath::Simd::Aos::Matrix4 &view,
				 WpRenderQueue *queue,
				 WpModelPose *pose,
				 unsigned int variant,
				 unsigned int mask);

struct WpShaderParamDesc {
	uint8_t m_kind;
	uint8_t m_format;
	uint16_t m_reserved;
	uint32_t m_offset;
};

class WpDrawContext {
public:
	WpDrawContext()
		: m_reserved(0),
		  m_view(sce::Vectormath::Simd::Aos::Matrix4::identity()),
		  m_proj(sce::Vectormath::Simd::Aos::Matrix4::identity()),
		  m_cmdBuffer(NULL)
	{
		m_state[0] = 0;
		m_state[1] = 0;
		m_state[2] = 0;
	}
	virtual ~WpDrawContext();
	virtual void writeTransformParam(void *base, const WpPosePart *part,
					 const WpShaderParamDesc *desc);

	uint32_t m_reserved;
	sce::Vectormath::Simd::Aos::Matrix4 m_view;
	sce::Vectormath::Simd::Aos::Matrix4 m_proj;
	GxmCmdBuffer *m_cmdBuffer;
	uint32_t m_state[3];
	WpUniformParams m_params;
};

struct WpRenderManager {
	__attribute__((always_inline)) WpRenderManager()
	{
		m_words[0] = 0;
		m_words[1] = 0;
		m_words[2] = 0;
	}
	~WpRenderManager() {}
	uint8_t m_data[0x1820];
	uint32_t m_words[3];
	uint32_t m_pad;
	WpDrawContext m_drawCtx;
};

#ifndef WP_NO_STATIC_SINGLETONS
static WpRenderManager *const s_wpRenderMgrRef = &WpStaticSingleton<WpRenderManager>::s_instance;
#endif
