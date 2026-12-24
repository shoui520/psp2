/* What the session's video is drawn with when it is not the size of its screen. */
#include <gxm.h>
#include <std/string.h>
#include <std/vector>
#include <common/shared_ptr.h>
#include <graphics/color.h>
#include <graphics/surface/surface.h>
#include <math/using_vectormath/matrix.h>
#include <math/using_vectormath/v2.h>
#include <vsh/paf/src/graphics/arl/arl_defines.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_arl_frontend.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_framebuffer_copy.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_shader.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_vertex_array.h>
#include "remoteplay_shader.h"

using namespace paf;
using namespace paf::graph;
using namespace paf::graph::arl;

extern "C" {
extern const uint8_t g_resizeVpGxp[312];
extern const uint8_t g_resizeFpGxp[264];
extern const uint8_t g_linearFpGxp[504];
extern const uint8_t g_lanczos2FpGxp[1196];
}

#define LANCZOS_WEIGHT_NUM	5

/* no one fills these in: the filter is not used */
static float s_lanczosWeight[LANCZOS_WEIGHT_NUM];

namespace paf {
namespace graph {
namespace arl {

template<>
inline void ShaderParameter<vector<float> >::Apply()
{
	if (m_param == NULL)
		m_missing++;
	else if (m_value.size() != 0 && &m_value[0] != NULL)
		sceGxmSetUniformDataF(m_setup->m_uniform_buffer, m_param, 0, m_offset,
				      &m_value[0]);
}

template<>
template<>
inline void ShaderParameter<vector<float> >::Set(const vector<float> &value)
{
	if (m_param == NULL)
		return;
	vector<float>(value).swap(m_value);
	if (m_setup->m_object != NULL && !m_setup->m_object->SetupUniforms())
		Apply();
}

}
}
}

class ResizeVertShader : public ShaderInterfaceBase {
public:
	ResizeVertShader() : m_mvp(m_setup)
	{
	}

	virtual ~ResizeVertShader()
	{
	}

	virtual void Init()
	{
		m_mvp.init("MVP", ShaderParameterBase::UNIFORM, 0);
	}

	virtual void Apply()
	{
		m_mvp.Apply();
	}

	virtual void Unused()
	{
	}

	virtual const char *GetName()
	{
		return "app/remoteplay/cg/resize.vp";
	}

	virtual const uint8_t *GetBinary()
	{
		return g_resizeVpGxp;
	}

	virtual uint32_t GetBinarySize()
	{
		return sizeof(g_resizeVpGxp);
	}

	ShaderParameter<math::matrix> m_mvp;
};

class ResizeFragShader : public ShaderInterfaceBase {
public:
	ResizeFragShader() : m_texture0(m_setup)
	{
	}

	virtual ~ResizeFragShader()
	{
	}

	virtual void Init()
	{
		m_texture0.init("texture0", 0, 0);
	}

	virtual void Apply()
	{
		m_texture0.Apply();
	}

	virtual void Unused()
	{
	}

	virtual const char *GetName()
	{
		return "app/remoteplay/cg/resize.fp";
	}

	virtual const uint8_t *GetBinary()
	{
		return g_resizeFpGxp;
	}

	virtual uint32_t GetBinarySize()
	{
		return sizeof(g_resizeFpGxp);
	}

	ShaderParameter<TextureSource> m_texture0;
};

class LinearFragShader : public ShaderInterfaceBase {
public:
	LinearFragShader() : m_texture0(m_setup), m_texSize(m_setup)
	{
	}

	virtual ~LinearFragShader()
	{
	}

	virtual void Init()
	{
		m_texture0.init("texture0", 0, 0);
		m_texSize.init("texSize", ShaderParameterBase::UNIFORM, 0);
	}

	virtual void Apply()
	{
		m_texture0.Apply();
		m_texSize.Apply();
	}

	virtual void Unused()
	{
	}

	virtual const char *GetName()
	{
		return "app/remoteplay/cg/linear.fp";
	}

	virtual const uint8_t *GetBinary()
	{
		return g_linearFpGxp;
	}

	virtual uint32_t GetBinarySize()
	{
		return sizeof(g_linearFpGxp);
	}

	ShaderParameter<TextureSource> m_texture0;
	ShaderParameter<math::v2> m_texSize;
};

class LanczosFragShader : public ShaderInterfaceBase {
public:
	LanczosFragShader() : m_texture0(m_setup), m_texSize(m_setup), m_weight(m_setup)
	{
	}

	virtual ~LanczosFragShader()
	{
	}

	virtual void Init()
	{
		m_texture0.init("texture0", 0, 0);
		m_texSize.init("texSize", ShaderParameterBase::UNIFORM, 0);
		m_weight.init("weight", ShaderParameterBase::UNIFORM, LANCZOS_WEIGHT_NUM);
	}

	virtual void Apply()
	{
		m_texture0.Apply();
		m_texSize.Apply();
		m_weight.Apply();
	}

	virtual void Unused()
	{
	}

	virtual const char *GetName()
	{
		return "app/remoteplay/cg/lanczos2.fp";
	}

	virtual const uint8_t *GetBinary()
	{
		return g_lanczos2FpGxp;
	}

	virtual uint32_t GetBinarySize()
	{
		return sizeof(g_lanczos2FpGxp);
	}

	ShaderParameter<TextureSource> m_texture0;
	ShaderParameter<math::v2> m_texSize;
	ShaderParameter<vector<float> > m_weight;
};

/* the plane's vertex program with a filter's */
template<class Fragment>
struct ScreenProgram {
	void Init(ArlInstance *gl, common::SharedPtr<VertexArraySpec> spec)
	{
		ProgramState *vertState = gl;

		m_vert.m_object.init(*gl, vertState->m_patcher, spec,
				     common::SharedPtr<VertexArraySpec>(),
				     common::SharedPtr<VertexArraySpec>(),
				     common::SharedPtr<VertexArraySpec>());

		ProgramState *fragState = gl;

		m_frag.m_object.init(*gl, fragState->m_patcher);
	}

	ShaderInstance<ResizeVertShader, VertShaderObject> m_vert;
	ShaderInstance<Fragment, FragShaderObject> m_frag;
};

ScreenShader::ScreenShader(int filter)
	: m_resize(NULL), m_linear(NULL), m_lanczos(NULL), m_filter(filter)
{
}

ScreenShader::~ScreenShader()
{
	delete m_resize;
	delete m_linear;
	delete m_lanczos;
}

static void DrawPlane(ArlInstance *gl, PlaneObjDrawParams &params, VertShaderObject &vert,
		      FragShaderObject &frag)
{
	params.m_textures[0]->Texturize();
	vert.begin();
	frag.begin();

	for (uint32_t i = 0; i < params.m_instances; i++) {
		VertexArray &vertices = params.m_vertices[i];
		ShaderState *vertState = gl;
		vertState->m_dirty_vertex |= vertices.m_spec->m_kinds;
		ShaderState *fragState = gl;
		fragState->m_dirty_fragment |= 1;

		sceGxmSetVertexStream(gl->m_context, 0, vertices.m_buffer->m_memory->m_addr);
		VertexArray::DrawArrays(*gl, TRIANGLE_STRIP, 0, params.m_count);

		ShaderState *drawnVertState = gl;
		drawnVertState->m_dirty_vertex = 0;
		ShaderState *drawnFragState = gl;
		drawnFragState->m_dirty_fragment = 0;
	}

	frag.end();
	vert.end();
}

int32_t ScreenShader::Draw(PlaneObjDrawParams &params)
{
	ArlInstance *gl = Gl();

	switch (m_filter) {
	default:
		if (m_resize == NULL) {
			m_resize = new ScreenProgram<ResizeFragShader>();
			if (m_resize != NULL)
				m_resize->Init(gl, params.m_vertices->m_spec);
		}
		if (m_resize != NULL) {
			m_resize->m_vert.m_interface.m_mvp.Set(gl->GetModelViewProjection());
			{
				TextureSource source;

				source.m_surface = params.m_textures[0];
				m_resize->m_frag.m_interface.m_texture0.Set(source);
			}
			DrawPlane(gl, params, m_resize->m_vert.m_object, m_resize->m_frag.m_object);
		}
		break;
	case FILTER_LINEAR:
		if (m_linear == NULL) {
			m_linear = new ScreenProgram<LinearFragShader>();
			if (m_linear != NULL)
				m_linear->Init(gl, params.m_vertices->m_spec);
		}
		if (m_linear != NULL) {
			m_linear->m_vert.m_interface.m_mvp.Set(gl->GetModelViewProjection());
			{
				TextureSource source;

				source.m_surface = params.m_textures[0];
				m_linear->m_frag.m_interface.m_texture0.Set(source);
			}
			m_linear->m_frag.m_interface.m_texSize.Set(math::v2(960.0f, 544.0f));
			DrawPlane(gl, params, m_linear->m_vert.m_object, m_linear->m_frag.m_object);
		}
		break;
	case FILTER_LANCZOS:
		if (m_lanczos == NULL) {
			m_lanczos = new ScreenProgram<LanczosFragShader>();
			if (m_lanczos != NULL)
				m_lanczos->Init(gl, params.m_vertices->m_spec);
		}
		if (m_lanczos != NULL) {
			m_lanczos->m_vert.m_interface.m_mvp.Set(gl->GetModelViewProjection());
			{
				TextureSource source;

				source.m_surface = params.m_textures[0];
				m_lanczos->m_frag.m_interface.m_texture0.Set(source);
			}
			m_lanczos->m_frag.m_interface.m_texSize.Set(math::v2(960.0f, 544.0f));
			{
				vector<float> weight;

				weight.resize(LANCZOS_WEIGHT_NUM, 0.0f);
				sce_paf_memcpy(&weight[0], s_lanczosWeight, sizeof(s_lanczosWeight));
				m_lanczos->m_frag.m_interface.m_weight.Set(weight);
			}
			DrawPlane(gl, params, m_lanczos->m_vert.m_object,
				  m_lanczos->m_frag.m_object);
		}
		break;
	}
	return 0;
}
