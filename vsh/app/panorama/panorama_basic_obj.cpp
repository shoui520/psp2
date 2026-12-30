/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): basic textured quad DrawObj.
 */
#include "panorama_basic_obj.h"

#include <arm_neon.h>
#include <gxm.h>
#include <graphics/color.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_arl_frontend.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_framebuffer_copy.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_vertex_array.h>

using namespace paf;
using namespace paf::graph;
using namespace paf::graph::arl;

const char BasicObj::m_drawobj_type[] = "BasicObj";

BasicObj::BasicObj(const DrawStyle &style)
	: Effect2dObj(style)
{
	ArlInstance *gl = Gl();
	common::SharedPtr<VertexArraySpec> spec = s_quad->m_spec;
	common::SharedPtr<VertexArraySpec> emptySpec;

	m_vertShader.m_object.init(*gl, gl->m_patcher, spec, emptySpec, emptySpec, emptySpec);
	m_fragShader.m_object.init(*gl, gl->m_patcher);
}

BasicObj::~BasicObj()
{
}

bool BasicObj::IsInherit(const char *type) const
{
	if (m_drawobj_type == type)
		return true;
	return Effect2dObj::IsInherit(type);
}

const char *BasicObj::GetDrawObjType() const
{
	return m_drawobj_type;
}

void BasicObj::Draw(const math::matrix &world, uint32_t color, float alpha)
{
	Surface *surf = m_tex_surface[0].get();
	if (surf == NULL)
		return;

	ArlInstance *gl = Gl();
	BindDrawStyle();

	float32x4_t col = vmulq_f32(
		vcvtq_f32_u32(vmovl_u16(vget_low_u16(vmovl_u8(
			vreinterpret_u8_u32(vdup_n_u32(color)))))),
		vdupq_n_f32(1.0f / 255.0f));
	math::v4 colorVec(sce::Vectormath::Simd::Aos::Vector4(
		vgetq_lane_f32(col, 0), vgetq_lane_f32(col, 1),
		vgetq_lane_f32(col, 2), alpha));

	(void)CalcAspectScale(surf->GetWidth(), surf->GetHeight());

	m_vertShader.m_interface.m_mvp.Set(world);
	surf->Texturize(0, 0.0f, 0.0f, 1.0f, 1.0f);
	m_fragShader.m_interface.m_tex0.Set(m_tex_surface[0]);
	m_fragShader.m_interface.m_color.Set(colorVec);

	m_vertShader.m_object.begin();
	m_fragShader.m_object.begin();

	gl->m_dirty_vertex |= s_quad->m_spec->m_kinds;
	gl->m_dirty_fragment |= 1u;
	sceGxmSetVertexStream(gl->GetRawContext(), 0, s_quad->m_buffer->m_memory->m_addr);
	VertexArray::DrawArrays(*gl, paf::graph::arl::TRIANGLE_STRIP, 0, 4);
	gl->m_dirty_vertex = 0;
	gl->m_dirty_fragment = 0;

	m_fragShader.m_object.end();
	m_vertShader.m_object.end();
}

void BasicObj::UpdateShaderTexture()
{
	m_fragShader.m_interface.m_tex0.Set(TextureSource());
}
