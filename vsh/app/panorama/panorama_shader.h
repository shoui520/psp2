/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): GXM shader parameter wrappers.
 */
#ifndef PANORAMA_SHADER_H
#define PANORAMA_SHADER_H

#include <stdint.h>
#include <math/using_vectormath/matrix.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_framebuffer_copy.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_shader.h>

class PanoramaBasicVertShader : public paf::graph::arl::ShaderInterfaceBase {
public:
	PanoramaBasicVertShader() : m_mvp(m_setup) {}
	virtual ~PanoramaBasicVertShader();

	virtual void Init();
	virtual void Apply();
	virtual void Unused();
	virtual const char *GetName();
	virtual const uint8_t *GetBinary();
	virtual uint32_t GetBinarySize();

	paf::graph::arl::ShaderParameter<paf::math::matrix> m_mvp;
};

class PanoramaBasicFragShader : public paf::graph::arl::ShaderInterfaceBase {
public:
	PanoramaBasicFragShader() : m_tex0(m_setup), m_color(m_setup) {}
	virtual ~PanoramaBasicFragShader();

	virtual void Init();
	virtual void Apply();
	virtual void Unused();
	virtual const char *GetName();
	virtual const uint8_t *GetBinary();
	virtual uint32_t GetBinarySize();

	paf::graph::arl::ShaderParameter<paf::graph::arl::TextureSource> m_tex0;
	paf::graph::arl::ShaderParameter<paf::math::v4> m_color;
};

class PanoramaCylinderMapVertShader : public paf::graph::arl::ShaderInterfaceBase {
public:
	PanoramaCylinderMapVertShader() : m_mvp(m_setup), m_fov(m_setup) {}
	virtual ~PanoramaCylinderMapVertShader();

	virtual void Init();
	virtual void Apply();
	virtual void Unused();
	virtual const char *GetName();
	virtual const uint8_t *GetBinary();
	virtual uint32_t GetBinarySize();

	paf::graph::arl::ShaderParameter<paf::math::matrix> m_mvp;
	paf::graph::arl::ShaderParameter<paf::math::v2> m_fov;
};

class PanoramaCylinderMapFragShader : public paf::graph::arl::ShaderInterfaceBase {
public:
	PanoramaCylinderMapFragShader() : m_texture(m_setup) {}
	virtual ~PanoramaCylinderMapFragShader();

	virtual void Init();
	virtual void Apply();
	virtual void Unused();
	virtual const char *GetName();
	virtual const uint8_t *GetBinary();
	virtual uint32_t GetBinarySize();

	paf::graph::arl::ShaderParameter<paf::graph::arl::TextureSource> m_texture;
};

class PanoramaSphereMapVertShader : public paf::graph::arl::ShaderInterfaceBase {
public:
	PanoramaSphereMapVertShader() : m_mvp(m_setup), m_fov(m_setup) {}
	virtual ~PanoramaSphereMapVertShader();

	virtual void Init();
	virtual void Apply();
	virtual void Unused();
	virtual const char *GetName();
	virtual const uint8_t *GetBinary();
	virtual uint32_t GetBinarySize();

	paf::graph::arl::ShaderParameter<paf::math::matrix> m_mvp;
	paf::graph::arl::ShaderParameter<paf::math::v2> m_fov;
};

class PanoramaSphereMapFragShader : public paf::graph::arl::ShaderInterfaceBase {
public:
	PanoramaSphereMapFragShader()
		: m_baseUV(m_setup), m_baseTex(m_setup), m_aspectRate(m_setup),
		  m_texture(m_setup), m_factorUV(m_setup)
	{
	}
	virtual ~PanoramaSphereMapFragShader();

	virtual void Init();
	virtual void Apply();
	virtual void Unused();
	virtual const char *GetName();
	virtual const uint8_t *GetBinary();
	virtual uint32_t GetBinarySize();

	paf::graph::arl::ShaderParameter<paf::math::v2> m_baseUV;
	paf::graph::arl::ShaderParameter<paf::math::v2> m_baseTex;
	paf::graph::arl::ShaderParameter<paf::math::v2> m_aspectRate;
	paf::graph::arl::ShaderParameter<paf::graph::arl::TextureSource> m_texture;
	paf::graph::arl::ShaderParameter<paf::math::v2> m_factorUV;
};

#endif /* PANORAMA_SHADER_H */
