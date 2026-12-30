/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): cylindrical/sphere map background DrawObj.
 */
#include "panorama_sphere_map_bg_obj.h"

#include <gxm.h>
#include <graphics/color.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_arl_frontend.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_framebuffer_copy.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_vertex_array.h>

using namespace paf;
using namespace paf::graph;
using namespace paf::graph::arl;

const char SphereMapBgObj::m_drawobj_type[] = "SphereMapBgObj";
VertexArray *SphereMapBgObj::s_quad = NULL;

struct PanoramaFullQuadVertex {
	float pos[4];
	float uv[4];
};

static const float kSphereFovX = 1.0471976f; /* 60 deg */
static const float kSphereFovY = 0.593412f; /* 34 deg */

SphereMapBgObj::SphereMapBgObj(const DrawStyle &style)
	: Effect2dObj(style),
	  m_zoom(1.0f)
{
	if (s_quad == NULL) {
		static const PanoramaFullQuadVertex kVerts[4] = {
			{ { -1.0f,  1.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } },
			{ { -1.0f, -1.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f, 1.0f } },
			{ {  1.0f,  1.0f, 0.0f, 1.0f }, { 1.0f, 0.0f, 0.0f, 1.0f } },
			{ {  1.0f, -1.0f, 0.0f, 1.0f }, { 1.0f, 1.0f, 0.0f, 1.0f } }
		};
		ArlInstance *gl = Gl();
		common::SharedPtr<VertexArraySpec> spec(
			new VertexArraySpec(SCE_GXM_INDEX_SOURCE_INDEX_16BIT));
		spec->attribInfo(VertexArraySpec::ATTRIB0_F4_ATTRIB3_F4, 0);
		s_quad = new VertexArray(gl->m_default_allocator, spec, kVerts, 4);
	}

	ArlInstance *gl = Gl();
	common::SharedPtr<VertexArraySpec> spec = s_quad->m_spec;
	common::SharedPtr<VertexArraySpec> emptySpec;

	m_vertShader.m_object.init(*gl, gl->m_patcher, spec, emptySpec, emptySpec, emptySpec);
	m_fragShader.m_object.init(*gl, gl->m_patcher);
}

SphereMapBgObj::~SphereMapBgObj()
{
	UpdateShaderTexture();
}

bool SphereMapBgObj::IsInherit(const char *type) const
{
	if (m_drawobj_type == type)
		return true;
	return Effect2dObj::IsInherit(type);
}

const char *SphereMapBgObj::GetDrawObjType() const
{
	return m_drawobj_type;
}

void SphereMapBgObj::Draw(const math::matrix &world, uint32_t color, float alpha)
{
	(void)world;
	(void)color;
	(void)alpha;

	intrusive_ptr<Surface> tex;
	GetTexture(tex, 0);
	if (tex.get() == NULL)
		return;

	ArlInstance *gl = Gl();
	BindDrawStyle();

	m_vertShader.m_interface.m_mvp.Set(m_mvp);
	m_vertShader.m_interface.m_fov.Set(math::v2(kSphereFovX * m_zoom, kSphereFovY * m_zoom));

	tex->Texturize(0, 0.0f, 0.0f, 1.0f, 1.0f);
	m_fragShader.m_interface.m_texture.Set(tex);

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

void SphereMapBgObj::UpdateShaderTexture()
{
	m_fragShader.m_interface.m_texture.Set(TextureSource());
}
