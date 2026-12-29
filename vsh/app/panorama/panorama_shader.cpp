/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): GXM shader parameter wrappers.
 */
#include <stdint.h>
#include <gxm.h>
#include "panorama_shader.h"

using namespace paf;
using namespace paf::graph;
using namespace paf::graph::arl;

extern "C" {
extern const uint8_t g_panorama_basic_vp_gxp[];
extern const uint8_t g_panorama_basic_fp_gxp[];
extern const uint8_t g_panorama_cylinder_map_vp_gxp[];
extern const uint8_t g_panorama_cylinder_map_fp_gxp[];
extern const uint8_t g_panorama_sphere_map_vp_gxp[];
extern const uint8_t g_panorama_sphere_map_fp_gxp[];
}

struct PanoramaGxpHeader {
	uint32_t magic;
	uint32_t version;
	uint32_t size;
};

static uint32_t GxpSize(const uint8_t *gxp)
{
	return ((const PanoramaGxpHeader *)gxp)->size;
}

/* PanoramaBasicVertShader */

PanoramaBasicVertShader::~PanoramaBasicVertShader()
{
}

void PanoramaBasicVertShader::Init()
{
	m_mvp.init("MVP", ShaderParameterBase::UNIFORM, 0);
}

void PanoramaBasicVertShader::Apply()
{
	m_mvp.Apply();
}

void PanoramaBasicVertShader::Unused()
{
}

const char *PanoramaBasicVertShader::GetName()
{
	return "app/panorama/plugin/panorama_plugin/cg/basic.vp";
}

const uint8_t *PanoramaBasicVertShader::GetBinary()
{
	return g_panorama_basic_vp_gxp;
}

uint32_t PanoramaBasicVertShader::GetBinarySize()
{
	return GxpSize(g_panorama_basic_vp_gxp);
}

/* PanoramaBasicFragShader */

PanoramaBasicFragShader::~PanoramaBasicFragShader()
{
}

void PanoramaBasicFragShader::Init()
{
	m_tex0.init("Tex0", 0, 0);
	m_color.init("Color", ShaderParameterBase::UNIFORM, 0);
}

void PanoramaBasicFragShader::Apply()
{
	m_tex0.Apply();
	m_color.Apply();
}

void PanoramaBasicFragShader::Unused()
{
}

const char *PanoramaBasicFragShader::GetName()
{
	return "app/panorama/plugin/panorama_plugin/cg/basic.fp";
}

const uint8_t *PanoramaBasicFragShader::GetBinary()
{
	return g_panorama_basic_fp_gxp;
}

uint32_t PanoramaBasicFragShader::GetBinarySize()
{
	return GxpSize(g_panorama_basic_fp_gxp);
}

/* PanoramaCylinderMapVertShader */

PanoramaCylinderMapVertShader::~PanoramaCylinderMapVertShader()
{
}

void PanoramaCylinderMapVertShader::Init()
{
	m_mvp.init("uMVP", ShaderParameterBase::UNIFORM, 0);
	m_fov.init("uFov", ShaderParameterBase::UNIFORM, 0);
}

void PanoramaCylinderMapVertShader::Apply()
{
	m_mvp.Apply();
	m_fov.Apply();
}

void PanoramaCylinderMapVertShader::Unused()
{
}

const char *PanoramaCylinderMapVertShader::GetName()
{
	return "app/panorama/plugin/panorama_plugin/cg/cylinder_map.vp";
}

const uint8_t *PanoramaCylinderMapVertShader::GetBinary()
{
	return g_panorama_cylinder_map_vp_gxp;
}

uint32_t PanoramaCylinderMapVertShader::GetBinarySize()
{
	return GxpSize(g_panorama_cylinder_map_vp_gxp);
}

/* PanoramaCylinderMapFragShader */

PanoramaCylinderMapFragShader::~PanoramaCylinderMapFragShader()
{
}

void PanoramaCylinderMapFragShader::Init()
{
	m_texture.init("uTexture", 0, 0);
}

void PanoramaCylinderMapFragShader::Apply()
{
	m_texture.Apply();
}

void PanoramaCylinderMapFragShader::Unused()
{
}

const char *PanoramaCylinderMapFragShader::GetName()
{
	return "app/panorama/plugin/panorama_plugin/cg/cylinder_map.fp";
}

const uint8_t *PanoramaCylinderMapFragShader::GetBinary()
{
	return g_panorama_cylinder_map_fp_gxp;
}

uint32_t PanoramaCylinderMapFragShader::GetBinarySize()
{
	return GxpSize(g_panorama_cylinder_map_fp_gxp);
}

/* PanoramaSphereMapVertShader */

PanoramaSphereMapVertShader::~PanoramaSphereMapVertShader()
{
}

void PanoramaSphereMapVertShader::Init()
{
	m_mvp.init("uMVP", ShaderParameterBase::UNIFORM, 0);
	m_fov.init("uFov", ShaderParameterBase::UNIFORM, 0);
}

void PanoramaSphereMapVertShader::Apply()
{
	m_mvp.Apply();
	m_fov.Apply();
}

void PanoramaSphereMapVertShader::Unused()
{
}

const char *PanoramaSphereMapVertShader::GetName()
{
	return "app/panorama/plugin/panorama_plugin/cg/sphere_map.vp";
}

const uint8_t *PanoramaSphereMapVertShader::GetBinary()
{
	return g_panorama_sphere_map_vp_gxp;
}

uint32_t PanoramaSphereMapVertShader::GetBinarySize()
{
	return GxpSize(g_panorama_sphere_map_vp_gxp);
}

/* PanoramaSphereMapFragShader */

PanoramaSphereMapFragShader::~PanoramaSphereMapFragShader()
{
}

void PanoramaSphereMapFragShader::Init()
{
	m_baseUV.init("uBaseUV", ShaderParameterBase::UNIFORM, 0);
	m_baseTex.init("uBaseTex", ShaderParameterBase::UNIFORM, 0);
	m_aspectRate.init("uAspectRate", ShaderParameterBase::UNIFORM, 0);
	m_texture.init("uTexture", 0, 0);
	m_factorUV.init("uFactorUV", ShaderParameterBase::UNIFORM, 0);
}

void PanoramaSphereMapFragShader::Apply()
{
	m_baseUV.Apply();
	m_baseTex.Apply();
	m_aspectRate.Apply();
	m_texture.Apply();
	m_factorUV.Apply();
}

void PanoramaSphereMapFragShader::Unused()
{
}

const char *PanoramaSphereMapFragShader::GetName()
{
	return "app/panorama/plugin/panorama_plugin/cg/sphere_map.fp";
}

const uint8_t *PanoramaSphereMapFragShader::GetBinary()
{
	return g_panorama_sphere_map_fp_gxp;
}

uint32_t PanoramaSphereMapFragShader::GetBinarySize()
{
	return GxpSize(g_panorama_sphere_map_fp_gxp);
}
