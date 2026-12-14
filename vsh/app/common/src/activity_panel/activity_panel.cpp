/*
 * ActivityPanel GXM shader pipeline (app/common/src/activity_panel/).
 * Shared by np_message_dialog_impl, libcdlg_game_custom_data_impl, and
 * libcdlg_invitation_impl.
 */
#include "activity_panel.h"

#include <gxm.h>
#include <std/string.h>
#include <vectormath.h>
#include <framework.h>
#include <vsh/paf/src/graphics/arl/arl_defines.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_arl_frontend.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_framebuffer_copy.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_shader.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_texture.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_vertex_array.h>
#include <graphics/color.h>
#include <graphics/surface/surface.h>
#include <math/using_vectormath/matrix.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>

using paf::common::SharedPtr;
using paf::graph::PlaneObj;
using paf::graph::PlaneObjDrawParams;
using paf::graph::Shader;
using paf::graph::Surface;
using paf::graph::arl::ArlInstance;
using paf::graph::arl::FragShaderObject;
using paf::graph::arl::ProgramState;
using paf::graph::arl::ShaderInstance;
using paf::graph::arl::ShaderInterfaceBase;
using paf::graph::arl::ShaderParameter;
using paf::graph::arl::ShaderParameterBase;
using paf::graph::arl::ShaderState;
using paf::graph::arl::TextureSource;
using paf::graph::arl::VertShaderObject;
using paf::graph::arl::VertexArray;
using paf::graph::arl::VertexArraySpec;
using sce::Vectormath::Simd::Aos::Vector2;
using sce::Vectormath::Simd::Aos::Vector4;

extern "C" {
extern const uint8_t g_activityPanelVpGxp[];
extern const uint32_t g_activityPanelVpGxp_size;
extern const uint8_t g_activityPanelFpGxp[];
extern const uint32_t g_activityPanelFpGxp_size;
extern const uint8_t g_activityUserPanelFpGxp[];
extern const uint32_t g_activityUserPanelFpGxp_size;
}

class ActivityPanelVertInterface : public ShaderInterfaceBase {
public:
	ActivityPanelVertInterface()
		: m_mvp(m_setup), m_region0(m_setup), m_region1(m_setup)
	{
	}

	virtual void Init()
	{
		m_mvp.init("MVP", ShaderParameterBase::UNIFORM, 0);
		m_region0.init("Region0", ShaderParameterBase::UNIFORM, 0);
		m_region1.init("Region1", ShaderParameterBase::UNIFORM, 0);
	}

	virtual void Apply()
	{
		m_mvp.Apply();
		m_region0.Apply();
		m_region1.Apply();
	}

	virtual void Unused() {}

	virtual const char *GetName()
	{
		return "app/common/src/activity_panel/cg/activity_panel.vp";
	}

	virtual const uint8_t *GetBinary()
	{
		return g_activityPanelVpGxp;
	}

	virtual uint32_t GetBinarySize()
	{
		return g_activityPanelVpGxp_size;
	}

	__attribute__((noinline)) void SetMvp(const paf::math::matrix &v)
	{
		m_mvp.Set(v);
	}

	__attribute__((noinline)) void SetRegion0(const paf::math::v4 &v)
	{
		m_region0.Set(v);
	}

	__attribute__((noinline)) void SetRegion1(const paf::math::v4 &v)
	{
		m_region1.Set(v);
	}

	ShaderParameter<paf::math::matrix> m_mvp;
	ShaderParameter<paf::math::v4> m_region0;
	ShaderParameter<paf::math::v4> m_region1;
};

class ActivityPanelFragInterface : public ShaderInterfaceBase {
public:
	ActivityPanelFragInterface()
		: m_color(m_setup),
		  m_maskUVBoarder(m_setup),
		  m_maskUVScale(m_setup),
		  m_tex0(m_setup),
		  m_tex1(m_setup),
		  m_tex2(m_setup)
	{
	}

	virtual void Init()
	{
		m_color.init("Color", ShaderParameterBase::UNIFORM, 0);
		m_maskUVBoarder.init("maskUVBoarder", ShaderParameterBase::UNIFORM, 0);
		m_maskUVScale.init("maskUVScale", ShaderParameterBase::UNIFORM, 0);
		m_tex0.init("Texture0", 0, 0);
		m_tex1.init("Texture1", 1, 0);
		m_tex2.init("Texture2", 2, 0);
	}

	virtual void Apply()
	{
		m_color.Apply();
		m_maskUVBoarder.Apply();
		m_maskUVScale.Apply();
		m_tex0.Apply();
		m_tex1.Apply();
		m_tex2.Apply();
	}

	virtual void Unused() {}

	virtual const char *GetName()
	{
		return "app/common/src/activity_panel/cg/activity_panel.fp";
	}

	virtual const uint8_t *GetBinary()
	{
		return g_activityPanelFpGxp;
	}

	virtual uint32_t GetBinarySize()
	{
		return g_activityPanelFpGxp_size;
	}

	__attribute__((noinline)) void SetMaskUVBoarder(const paf::math::v4 &v)
	{
		m_maskUVBoarder.Set(v);
	}

	__attribute__((noinline)) void SetMaskUVScale(const paf::math::v4 &v)
	{
		m_maskUVScale.Set(v);
	}

	ShaderParameter<paf::math::v4> m_color;
	ShaderParameter<paf::math::v4> m_maskUVBoarder;
	ShaderParameter<paf::math::v4> m_maskUVScale;
	ShaderParameter<TextureSource> m_tex0;
	ShaderParameter<TextureSource> m_tex1;
	ShaderParameter<TextureSource> m_tex2;
};

class ActivityUserPanelFragInterface : public ShaderInterfaceBase {
public:
	ActivityUserPanelFragInterface()
		: m_color(m_setup), m_tex0(m_setup), m_tex1(m_setup), m_tex2(m_setup)
	{
	}

	virtual void Init()
	{
		m_color.init("Color", ShaderParameterBase::UNIFORM, 0);
		m_tex0.init("Texture0", 0, 0);
		m_tex1.init("Texture1", 1, 0);
		m_tex2.init("Texture2", 2, 0);
	}

	virtual void Apply()
	{
		m_color.Apply();
		m_tex0.Apply();
		m_tex1.Apply();
		m_tex2.Apply();
	}

	virtual void Unused() {}

	virtual const char *GetName()
	{
		return "app/common/src/activity_panel/cg/activity_user_panel.fp";
	}

	virtual const uint8_t *GetBinary()
	{
		return g_activityUserPanelFpGxp;
	}

	virtual uint32_t GetBinarySize()
	{
		return g_activityUserPanelFpGxp_size;
	}

	ShaderParameter<paf::math::v4> m_color;
	ShaderParameter<TextureSource> m_tex0;
	ShaderParameter<TextureSource> m_tex1;
	ShaderParameter<TextureSource> m_tex2;
};

typedef ShaderInstance<ActivityPanelVertInterface, VertShaderObject> PanelVertInst;
typedef ShaderInstance<ActivityPanelFragInterface, FragShaderObject> PanelFragInst;
typedef ShaderInstance<ActivityUserPanelFragInterface, FragShaderObject> UserPanelFragInst;

static SharedPtr<PanelVertInst> s_panelVert;
static SharedPtr<PanelFragInst> s_panelFrag;
static SharedPtr<UserPanelFragInst> s_userPanelFrag;
static SharedPtr<Shader> s_panelShader;
static SharedPtr<Shader> s_userPanelShader;
static int32_t s_initRefCount = 0;
static paf::intrusive_ptr<Surface> s_fallbackSurface;

static inline __attribute__((always_inline)) paf::math::v4 MakeSurfaceRegion(const Surface *surface)
{
	return paf::math::v4(Vector4(Vector2(0.0f, 0.0f), surface->GetFactor().getImpl()));
}

static inline __attribute__((always_inline)) void BindVertexStream(ArlInstance *gl, const VertexArray *vertices)
{
	ShaderState *shaderState = gl;
	shaderState->m_dirty_vertex |= vertices->m_spec->m_kinds;
	shaderState->m_dirty_fragment |= 1U;
	sceGxmSetVertexStream(gl->GetRawContext(), 0, vertices->m_buffer->m_memory->m_addr);
}

static inline __attribute__((always_inline)) void ClearVertexStreamState(ArlInstance *gl)
{
	ShaderState *shaderState = gl;
	shaderState->m_dirty_vertex = 0;
	shaderState->m_dirty_fragment = 0;
}

static inline __attribute__((always_inline)) void ResolveTextures(const PlaneObjDrawParams &params,
				   paf::intrusive_ptr<Surface> *outSurfaces, uint32_t count)
{
	for (uint32_t i = 0; i < count; ++i)
		outSurfaces[i] = s_fallbackSurface;

	if (params.m_textures == NULL)
		return;

	for (uint32_t i = 0; i < count && i < params.m_num_textures; ++i) {
		if (params.m_textures[i].get() != NULL) {
			params.m_textures[i]->Texturize();
			outSurfaces[i] = params.m_textures[i];
		}
	}
}

class ActivityPanelShader : public Shader {
public:
	ActivityPanelShader();
	virtual ~ActivityPanelShader();

	virtual int32_t Draw(PlaneObjDrawParams &params);

private:
	SharedPtr<PanelVertInst> m_vert;
	SharedPtr<PanelFragInst> m_frag;
};

ActivityPanelShader::ActivityPanelShader()
	: m_vert(s_panelVert), m_frag(s_panelFrag)
{
}

ActivityPanelShader::~ActivityPanelShader()
{
}

int32_t ActivityPanelShader::Draw(PlaneObjDrawParams &params)
{
	ArlInstance *gl = paf::graph::arl::Gl();
	if (m_vert.get() == NULL || m_frag.get() == NULL)
		return 0;

	paf::intrusive_ptr<Surface> surfaces[3] = {
		s_fallbackSurface, s_fallbackSurface, s_fallbackSurface
	};
	if (params.m_textures != NULL) {
		for (uint32_t i = 0; i < 3 && i < params.m_num_textures; ++i) {
			if (params.m_textures[i].get() != NULL) {
				params.m_textures[i]->Texturize();
				surfaces[i] = params.m_textures[i];
			}
		}
	}

	m_vert->m_interface.SetMvp(gl->GetModelViewProjection());
	m_vert->m_interface.SetRegion0(MakeSurfaceRegion(surfaces[0].get()));

	if (params.m_tex_region != NULL) {
		sce::Vectormath::Simd::Aos::Vector4 colX =
			gl->m_model.Top().m_matrix.getImpl().getCol0();
		sce::Vectormath::Simd::Aos::Vector4 colY =
			gl->m_model.Top().m_matrix.getImpl().getCol1();
		float scaleX = static_cast<float>(sce::Vectormath::Simd::Aos::length(colX));
		float scaleY = static_cast<float>(sce::Vectormath::Simd::Aos::length(colY));

		const paf::math::v4 &reg = *params.m_tex_region;
		float regZ = reg.extract_z();
		float regW = reg.extract_w();
		float ratioX = (regZ != 0.0f) ? (scaleX / regZ) : 1.0f;
		float ratioY = (regW != 0.0f) ? (scaleY / regW) : 1.0f;
		m_vert->m_interface.SetRegion1(
			paf::math::v4(1.0f - ratioX, 0.0f, ratioX, ratioY));

		float borderX = 0.0f;
		float borderY = 0.0f;
		if (regZ != 0.0f) {
			float texW = static_cast<float>(surfaces[1]->GetWidth());
			borderX = 0.5f - ((reg.extract_x() * texW) / regZ);
		}
		if (regW != 0.0f) {
			float texH = static_cast<float>(surfaces[1]->GetHeight());
			borderY = 0.5f - ((reg.extract_y() * texH) / regW);
		}
		m_frag->m_interface.SetMaskUVBoarder(
			paf::math::v4(borderX, borderY, 0.0f, 0.0f));

		float innerScaleX =
			(borderX != 0.0f) ? ((0.5f - reg.extract_x()) / borderX) : 0.0f;
		float innerScaleY =
			(borderY != 0.0f) ? ((0.5f - reg.extract_y()) / borderY) : 0.0f;
		float outerScaleX =
			(0.5f - borderX != 0.0f) ? (reg.extract_x() / (0.5f - borderX)) : 0.0f;
		float outerScaleY =
			(0.5f - borderY != 0.0f) ? (reg.extract_y() / (0.5f - borderY)) : 0.0f;
		m_frag->m_interface.SetMaskUVScale(
			paf::math::v4(innerScaleX, innerScaleY, outerScaleX, outerScaleY));
	} else {
		m_vert->m_interface.SetRegion1(paf::math::v4(1.0f, 1.0f, 0.0f, 0.0f));
		m_frag->m_interface.SetMaskUVBoarder(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		m_frag->m_interface.SetMaskUVScale(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));
	}

	m_frag->m_interface.m_color.Set(gl->m_color);
	m_frag->m_interface.m_tex0.Set(TextureSource(surfaces[0]));
	m_frag->m_interface.m_tex1.Set(TextureSource(surfaces[1]));
	m_frag->m_interface.m_tex2.Set(TextureSource(surfaces[2]));

	BindVertexStream(gl, params.m_vertices);
	m_vert->m_object.begin();
	m_frag->m_object.begin();
	if (params.m_indices != NULL)
		params.m_indices->draw(*gl, paf::graph::arl::TRIANGLES, params.m_count);
	else
		VertexArray::DrawArrays(*gl, paf::graph::arl::TRIANGLES, 0, params.m_count);
	m_frag->m_object.end();
	m_vert->m_object.end();
	ClearVertexStreamState(gl);
	return 0;
}

class ActivityUserPanelShader : public Shader {
public:
	ActivityUserPanelShader();
	virtual ~ActivityUserPanelShader();

	virtual int32_t Draw(PlaneObjDrawParams &params)
	{
		ArlInstance *gl = paf::graph::arl::Gl();
		if (m_vert.get() == NULL || m_frag.get() == NULL)
			return 0;

		paf::intrusive_ptr<Surface> surfaces[3];
		ResolveTextures(params, surfaces, 3);

		m_vert->m_interface.m_mvp.Set(gl->GetModelViewProjection());
		m_vert->m_interface.m_region0.Set(MakeSurfaceRegion(surfaces[0].get()));
		if (params.m_tex_region != NULL) {
			sce::Vectormath::Simd::Aos::Vector4 colX =
				gl->m_model.Top().m_matrix.getImpl().getCol0();
			sce::Vectormath::Simd::Aos::Vector4 colY =
				gl->m_model.Top().m_matrix.getImpl().getCol1();
			float scaleX = static_cast<float>(sce::Vectormath::Simd::Aos::length(colX));
			float scaleY = static_cast<float>(sce::Vectormath::Simd::Aos::length(colY));
			const paf::math::v4 &reg = *params.m_tex_region;
			float ratioX = (reg.extract_z() != 0.0f) ? (scaleX / reg.extract_z()) : 1.0f;
			float ratioY = (reg.extract_w() != 0.0f) ? (scaleY / reg.extract_w()) : 1.0f;
			m_vert->m_interface.m_region1.Set(
				paf::math::v4(1.0f - ratioX, 0.0f, ratioX, ratioY));
		} else {
			m_vert->m_interface.m_region1.Set(paf::math::v4(1.0f, 1.0f, 0.0f, 0.0f));
		}

		m_frag->m_interface.m_color.Set(gl->m_color);
		m_frag->m_interface.m_tex0.Set(TextureSource(surfaces[0]));
		m_frag->m_interface.m_tex1.Set(TextureSource(surfaces[1]));
		m_frag->m_interface.m_tex2.Set(TextureSource(surfaces[2]));

		BindVertexStream(gl, params.m_vertices);
		m_vert->m_object.begin();
		m_frag->m_object.begin();
		if (params.m_indices != NULL)
			params.m_indices->draw(*gl, paf::graph::arl::TRIANGLES, params.m_count);
		else
			VertexArray::DrawArrays(*gl, paf::graph::arl::TRIANGLES, 0, params.m_count);
		m_frag->m_object.end();
		m_vert->m_object.end();
		ClearVertexStreamState(gl);
		return 0;
	}

private:
	SharedPtr<PanelVertInst> m_vert;
	SharedPtr<UserPanelFragInst> m_frag;
};

ActivityUserPanelShader::ActivityUserPanelShader()
	: m_vert(s_panelVert), m_frag(s_userPanelFrag)
{
}

ActivityUserPanelShader::~ActivityUserPanelShader()
{
}

void ActivityPanelInit(void)
{
	if (s_initRefCount == 0) {
		ArlInstance *gl = paf::graph::arl::Gl();
		ProgramState *progState = gl;

		s_panelVert = SharedPtr<PanelVertInst>(new PanelVertInst());
		if (s_panelVert.get() != NULL) {
			SharedPtr<VertexArraySpec> spec = ScePafGraphics_4D1E289A(
				gl, VertexArraySpec::ATTRIB0_F3_ATTRIB3_F2,
				SCE_GXM_INDEX_SOURCE_INDEX_16BIT);
			s_panelVert->m_object.init(*gl, progState->m_patcher, spec,
						   SharedPtr<VertexArraySpec>(),
						   SharedPtr<VertexArraySpec>(),
						   SharedPtr<VertexArraySpec>());
		}

		s_panelFrag = SharedPtr<PanelFragInst>(new PanelFragInst());
		if (s_panelFrag.get() != NULL)
			s_panelFrag->m_object.init(*gl, progState->m_patcher);

		s_userPanelFrag = SharedPtr<UserPanelFragInst>(new UserPanelFragInst());
		if (s_userPanelFrag.get() != NULL)
			s_userPanelFrag->m_object.init(*gl, progState->m_patcher);

		s_panelShader = SharedPtr<Shader>(new ActivityPanelShader());
		s_userPanelShader = SharedPtr<Shader>(new ActivityUserPanelShader());

		paf::Framework *fw = paf::Framework::Instance();
		s_fallbackSurface = paf::intrusive_ptr<Surface>(
			new Surface(fw->GetSurfacePool(), 8, 8, ImageMode_RGBA8888,
				    ImageOrder_Linear, 1, 1, false));
		if (s_fallbackSurface.get() != NULL) {
			void *pixels = s_fallbackSurface->Lock(0);
			if (pixels != NULL)
				sce_paf_memset(pixels, 0, 8 * 8 * 4);
			s_fallbackSurface->Unlock();
			s_fallbackSurface->Texturize();
		}
	}
	++s_initRefCount;
}

void ActivityPanelTerm(void)
{
	if (s_initRefCount <= 0)
		return;
	if (--s_initRefCount != 0)
		return;

	s_panelVert.reset();
	s_panelFrag.reset();
	s_userPanelFrag.reset();
	s_panelShader.reset();
	s_userPanelShader.reset();
	s_fallbackSurface.clear();
}

void ActivityPanelApplyUserPanel(PlaneObj *plane)
{
	if (plane == NULL)
		return;
	plane->SetShader(s_userPanelShader);
	paf::math::v4 region(0.0f, 0.0f, 400.0f, 80.0f);
	plane->SetTexRegion(region);
}

SharedPtr<Shader> ActivityPanelGetShader(void)
{
	return s_panelShader;
}

SharedPtr<Shader> ActivityPanelGetUserPanelShader(void)
{
	return s_userPanelShader;
}
