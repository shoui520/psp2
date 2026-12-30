/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): basic textured quad DrawObj.
 */
#ifndef PANORAMA_BASIC_OBJ_H
#define PANORAMA_BASIC_OBJ_H

#include "panorama_effect_obj.h"
#include "panorama_shader.h"

class BasicObj : public Effect2dObj {
public:
	BasicObj(const paf::graph::DrawStyle &style);
	virtual ~BasicObj();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetDrawObjType() const;
	virtual void Draw(const paf::math::matrix &world, uint32_t color, float alpha);
	virtual void UpdateShaderTexture();

	static const char m_drawobj_type[];

private:
	paf::graph::arl::ShaderInstance<PanoramaBasicVertShader,
					  paf::graph::arl::VertShaderObject> m_vertShader;
	paf::graph::arl::ShaderInstance<PanoramaBasicFragShader,
					  paf::graph::arl::FragShaderObject> m_fragShader;
};

#endif /* PANORAMA_BASIC_OBJ_H */
