/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): base effect DrawObj classes.
 */
#include "panorama_effect_obj.h"

#include <gxm.h>
#include <graphics/drawobj/draw_env.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_arl_frontend.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_vertex_array.h>
#include <math/using_vectormath/quaternion.h>

using namespace paf;
using namespace paf::graph;
using namespace paf::graph::arl;

const char EffectObj::m_drawobj_type[] = "EffectObj";
const char Effect2dObj::m_drawobj_type[] = "Effect2dObj";

VertexArray *Effect2dObj::s_quad = NULL;
int32_t Effect2dObj::s_refCount = 0;

struct PanoramaQuadVertex {
	float pos[4];
	float uv[4];
};

EffectObj::EffectObj(const DrawStyle &style)
	: PlaneObj(style),
	  m_effectPos(1.0f, 1.0f, 1.0f, 1.0f),
	  m_effectSize(0.0f, 0.0f, 0.0f, 0.0f),
	  m_effectPos2(1.0f, 1.0f, 1.0f, 1.0f),
	  m_effectSize2(0.0f, 0.0f, 0.0f, 0.0f),
	  m_effectOffset(0.0f, 0.0f),
	  m_worldMat(math::quaternion::Identity())
{
}

EffectObj::~EffectObj()
{
	m_effectSurface[0].clear();
	m_effectSurface[1].clear();
	m_effectSurface[2].clear();
	m_effectSurface[3].clear();
}

bool EffectObj::IsInherit(const char *type) const
{
	if (m_drawobj_type == type)
		return true;
	return PlaneObj::IsInherit(type);
}

const char *EffectObj::GetDrawObjType() const
{
	return m_drawobj_type;
}

void EffectObj::DrawCallback(const DrawCallbackArg &arg)
{
	arg.self->Draw(*arg.world_mat, arg.color, arg.alpha);
}

void EffectObj::OnDraw(const math::matrix &parent, uint32_t color, float alpha, DrawInfo &info)
{
	ScePafGraphics_B7EB9246(this, &color, &alpha);
	if (alpha > 0.0f) {
		m_worldMat = parent;
		uint32_t key = ((uint32_t)info.m_layer << 16) +
			       ((uint32_t)info.m_sub_layer << 8) +
			       (uint32_t)info.m_order;
		DrawCallbackArg arg;
		arg.self = this;
		arg.world_mat = &m_worldMat;
		arg.color = color;
		arg.alpha = alpha;
		if (g_scene_draw_layer.m_ptr != NULL)
			g_scene_draw_layer.m_ptr->Push(key & 0x7fffffffu, DrawCallback, arg);
		info.m_order++;
	}
}

void EffectObj::Draw(const math::matrix &world, uint32_t color, float alpha)
{
	(void)world;
	(void)color;
	(void)alpha;
}

void EffectObj::UpdateShaderTexture()
{
}

__attribute__((noinline)) math::v2 EffectObj::CalcAspectScale(int width, int height)
{
	float aspect = (float)width / (float)height;
	if (aspect >= (960.0f / 544.0f)) {
		float h = 960.0f / aspect;
		if (h < 1.0f)
			h = 1.0f;
		return math::v2(1.0f, 544.0f / h);
	}
	float w = aspect * 544.0f;
	if (w < 1.0f)
		w = 1.0f;
	return math::v2(960.0f / w, 1.0f);
}

void EffectObj::SetSurface(const intrusive_ptr<Surface> &texture, uint32_t index)
{
	(void)index;
	if (texture.get() != NULL) {
		m_effectSurface[0] = texture;
		m_effectPos = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
		m_effectSize = math::v4(960.0f, 544.0f, 0.0f, 0.0f);
	} else {
		m_effectSurface[0].clear();
		m_effectPos = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
		m_effectSize = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	}
}

Effect2dObj::Effect2dObj(const DrawStyle &style)
	: EffectObj(style),
	  m_worldMat2(math::quaternion::Identity())
{
	if (s_quad == NULL) {
		static const PanoramaQuadVertex kQuadVerts[4] = {
			{ { -0.5f,  0.5f, 0.0f, 1.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } },
			{ { -0.5f, -0.5f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f, 1.0f } },
			{ {  0.5f,  0.5f, 0.0f, 1.0f }, { 1.0f, 0.0f, 0.0f, 1.0f } },
			{ {  0.5f, -0.5f, 0.0f, 1.0f }, { 1.0f, 1.0f, 0.0f, 1.0f } }
		};
		ArlInstance *gl = Gl();
		common::SharedPtr<VertexArraySpec> spec(
			new VertexArraySpec(SCE_GXM_INDEX_SOURCE_INDEX_16BIT));
		spec->attribInfo(VertexArraySpec::ATTRIB0_F4_ATTRIB3_F4, 0);
		s_quad = new VertexArray(gl->m_default_allocator, spec, kQuadVerts, 4);
	}
	s_refCount++;
}

Effect2dObj::~Effect2dObj()
{
	s_refCount--;
	if (s_refCount == 0 && s_quad != NULL) {
		delete s_quad;
		s_quad = NULL;
	}
}

bool Effect2dObj::IsInherit(const char *type) const
{
	if (m_drawobj_type == type)
		return true;
	return EffectObj::IsInherit(type);
}

const char *Effect2dObj::GetDrawObjType() const
{
	return m_drawobj_type;
}

void Effect2dObj::DrawCallback(const DrawCallbackArg &arg)
{
	arg.self->Draw(*arg.world_mat, arg.color, arg.alpha);
}

void Effect2dObj::OnDraw(const math::matrix &parent, uint32_t color, float alpha, DrawInfo &info)
{
	ScePafGraphics_B7EB9246(this, &color, &alpha);
	if (alpha > 0.0f) {
		m_worldMat2 = parent;
		uint32_t key = ((uint32_t)info.m_layer << 16) +
			       ((uint32_t)info.m_sub_layer << 8) +
			       (uint32_t)info.m_order;
		DrawCallbackArg arg;
		arg.self = this;
		arg.world_mat = &m_worldMat2;
		arg.color = color;
		arg.alpha = alpha;
		if (g_scene_draw_layer.m_ptr != NULL)
			g_scene_draw_layer.m_ptr->Push(key & 0x7fffffffu, DrawCallback, arg);
		info.m_order++;
	}
}

void Effect2dObj::Draw(const math::matrix &world, uint32_t color, float alpha)
{
	(void)world;
	(void)color;
	(void)alpha;
}
