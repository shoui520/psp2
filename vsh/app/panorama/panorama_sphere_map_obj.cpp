/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): equirectangular sphere map preview DrawObj.
 */
#include "panorama_sphere_map_obj.h"

#include <math.h>
#include <gxm.h>
#include <graphics/color.h>
#include <math/using_vectormath/quaternion.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_arl_frontend.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_framebuffer_copy.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_vertex_array.h>

using namespace paf;
using namespace paf::graph;
using namespace paf::graph::arl;

const char SphereMapObj::m_drawobj_type[] = "SphereMapObj";
VertexArray *SphereMapObj::s_quad = NULL;

struct PanoramaSphereQuadVertex {
	float pos[4];
	float uv[4];
};

static const float kSphereObjFovX = 1.0471976f; /* 60 deg */
static const float kSphereObjFovY = 0.593412f; /* 34 deg */

SphereMapObj::SphereMapObj(const DrawStyle &style)
	: Effect2dObj(style),
	  m_baseTex(1.0f, 1.0f),
	  m_baseUV(0.0f, 0.0f),
	  m_aspectRate(1.0f, 1.0f),
	  m_zoom(0.5f),
	  m_currentMat(math::matrix::Identity()),
	  m_eulerDelta(0.0f, 0.0f, 0.0f),
	  m_modelMat(math::matrix::Identity()),
	  m_prevMat(math::matrix::Identity())
{
	if (s_quad == NULL) {
		static const PanoramaSphereQuadVertex kVerts[4] = {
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

SphereMapObj::~SphereMapObj()
{
	UpdateShaderTexture();
}

bool SphereMapObj::IsInherit(const char *type) const
{
	if (m_drawobj_type == type)
		return true;
	return Effect2dObj::IsInherit(type);
}

const char *SphereMapObj::GetDrawObjType() const
{
	return m_drawobj_type;
}

void SphereMapObj::Reset()
{
	m_baseTex = math::v2(1.0f, 1.0f);
	m_baseUV = math::v2(0.0f, 0.0f);
	m_aspectRate = math::v2(1.0f, 1.0f);
	m_zoom = 0.5f;
	m_currentMat = math::matrix::Identity();
	m_eulerDelta = math::v3(0.0f, 0.0f, 0.0f);
	m_modelMat = math::matrix::Identity();
	m_prevMat = math::matrix::Identity();
}

void SphereMapObj::UpdateAspect()
{
	intrusive_ptr<Surface> tex;
	GetTexture(tex, 0);
	if (tex.get() == NULL)
		return;

	float aspect = (float)tex->GetWidth() / (float)tex->GetHeight();
	if ((aspect < 0.0f ? -aspect : aspect) < 0.0001f)
		aspect = 1.0f;

	math::v2 baseTex;
	if (aspect > 1.0f) {
		if (aspect > 6.5f) {
			baseTex = math::v2(1.0f, 1.0f / (aspect * 0.5f));
		} else if (aspect > 4.0f) {
			baseTex = math::v2(2.0f / 3.0f, (2.0f / 3.0f) / (aspect * 0.5f));
		} else if (aspect > 2.1f) {
			baseTex = math::v2(0.5f, 0.5f / (aspect * 0.5f));
		} else if (aspect < 1.35f) {
			baseTex = math::v2(1.0f / 6.0f, (1.0f / 6.0f) / (aspect * 0.5f));
		} else if (aspect < 1.9f) {
			baseTex = math::v2(1.0f / 3.0f, (1.0f / 3.0f) / (aspect * 0.5f));
		} else {
			baseTex = math::v2(1.0f, 1.0f);
		}
	} else {
		baseTex = math::v2(0.4f / (aspect * 2.0f), 0.4f);
	}

	math::v2 baseUV(0.0f, (1.0f - baseTex.extract_y()) * 0.5f);
	SetBaseParam(baseTex, baseUV);
}

void SphereMapObj::SetBaseParam(const math::v2 &baseTex, const math::v2 &baseUV)
{
	m_baseTex = baseTex;
	m_baseUV = baseUV;
}

float SphereMapObj::GetZoom() const
{
	return m_zoom;
}

void SphereMapObj::SetZoom(float zoom)
{
	m_zoom = zoom;
}

void SphereMapObj::SetMatrices(const math::matrix &prevMat, const math::matrix &modelMat)
{
	m_prevMat = prevMat;
	m_modelMat = modelMat;
}

void SphereMapObj::Draw(const math::matrix &world, uint32_t color, float alpha)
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

	math::quaternion deltaQ = math::quaternion::FromEulerAnglesYXZ(m_eulerDelta);
	m_eulerDelta = math::v3(0.0f, 0.0f, 0.0f);

	math::quaternion prevQ(m_prevMat);
	math::quaternion currQ(m_currentMat);
	math::quaternion relQ = currQ.inverse() * prevQ;
	m_prevMat = m_currentMat;

	math::matrix stepMat = (relQ.inverse() * deltaQ).toMatrix(0.0001f);
	m_modelMat = m_modelMat * stepMat;

	m_vertShader.m_interface.m_mvp.Set(m_modelMat);
	m_vertShader.m_interface.m_fov.Set(
		math::v2(kSphereObjFovX * m_zoom, kSphereObjFovY * m_zoom));

	tex->Texturize(0, 0.0f, 0.0f, 1.0f, 1.0f);
	m_fragShader.m_interface.m_texture.Set(tex);
	m_fragShader.m_interface.m_baseUV.Set(m_baseUV);
	m_fragShader.m_interface.m_baseTex.Set(m_baseTex);
	m_fragShader.m_interface.m_aspectRate.Set(m_aspectRate);
	m_fragShader.m_interface.m_factorUV.Set(tex->GetFactor());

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

void SphereMapObj::UpdateShaderTexture()
{
	m_fragShader.m_interface.m_texture.Set(TextureSource());
}
