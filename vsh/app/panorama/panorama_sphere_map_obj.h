/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): equirectangular sphere map preview DrawObj.
 */
#ifndef PANORAMA_SPHERE_MAP_OBJ_H
#define PANORAMA_SPHERE_MAP_OBJ_H

#include <math/using_vectormath/matrix.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v3.h>
#include "panorama_effect_obj.h"
#include "panorama_shader.h"

class SphereMapObj : public Effect2dObj {
public:
	SphereMapObj(const paf::graph::DrawStyle &style);
	virtual ~SphereMapObj();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetDrawObjType() const;
	virtual void Draw(const paf::math::matrix &world, uint32_t color, float alpha);
	virtual void UpdateShaderTexture();

	void Reset();
	void UpdateAspect();
	void SetBaseParam(const paf::math::v2 &baseTex, const paf::math::v2 &baseUV);
	float GetZoom() const;
	void SetZoom(float zoom);
	void SetMatrices(const paf::math::matrix &prevMat, const paf::math::matrix &modelMat);
	void SetCurrentMat(const paf::math::matrix &currentMat)
	{
		m_currentMat = currentMat;
	}
	void SetEulerDelta(const paf::math::v3 &delta)
	{
		m_eulerDelta = delta;
	}
	paf::math::v3 GetEulerDelta() const
	{
		return m_eulerDelta;
	}

	static const char m_drawobj_type[];
	static paf::graph::arl::VertexArray *s_quad;

private:
	paf::graph::arl::ShaderInstance<PanoramaSphereMapVertShader,
					  paf::graph::arl::VertShaderObject> m_vertShader;
	paf::graph::arl::ShaderInstance<PanoramaSphereMapFragShader,
					  paf::graph::arl::FragShaderObject> m_fragShader;
	paf::math::v2 m_baseTex;
	paf::math::v2 m_baseUV;
	paf::math::v2 m_aspectPad;
	paf::math::v2 m_aspectRate;
	float m_zoom;
	paf::math::matrix m_currentMat;
	paf::math::v3 m_eulerDelta;
	paf::math::matrix m_modelMat;
	paf::math::matrix m_prevMat;
};

#endif /* PANORAMA_SPHERE_MAP_OBJ_H */
