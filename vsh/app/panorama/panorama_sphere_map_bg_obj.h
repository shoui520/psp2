/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): cylindrical/sphere map background DrawObj.
 */
#ifndef PANORAMA_SPHERE_MAP_BG_OBJ_H
#define PANORAMA_SPHERE_MAP_BG_OBJ_H

#include "panorama_effect_obj.h"
#include "panorama_shader.h"

class SphereMapBgObj : public Effect2dObj {
public:
	SphereMapBgObj(const paf::graph::DrawStyle &style);
	virtual ~SphereMapBgObj();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetDrawObjType() const;
	virtual void Draw(const paf::math::matrix &world, uint32_t color, float alpha);
	virtual void UpdateShaderTexture();

	void SetMvp(const paf::math::matrix &mvp)
	{
		m_mvp = mvp;
	}

	void SetZoom(float zoom)
	{
		m_zoom = zoom;
	}

	static const char m_drawobj_type[];
	static paf::graph::arl::VertexArray *s_quad;

private:
	paf::graph::arl::ShaderInstance<PanoramaCylinderMapVertShader,
					  paf::graph::arl::VertShaderObject> m_vertShader;
	paf::graph::arl::ShaderInstance<PanoramaCylinderMapFragShader,
					  paf::graph::arl::FragShaderObject> m_fragShader;
	paf::math::matrix m_mvp;
	float m_zoom;
};

#endif /* PANORAMA_SPHERE_MAP_BG_OBJ_H */
