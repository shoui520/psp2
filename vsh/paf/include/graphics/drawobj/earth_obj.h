/*
 * paf::graph::EarthObj: 3D globe draw object for initialsetup's animated background
 * (0x81033c74..0x810349d0).
 */
#ifndef PAF_GRAPHICS_DRAWOBJ_EARTH_OBJ_H
#define PAF_GRAPHICS_DRAWOBJ_EARTH_OBJ_H

#include <stdint.h>
#include <graphics/drawobj/draw_obj.h>

namespace paf {
namespace graph {

class EarthObj : public DrawObj {
public:
	explicit EarthObj(const DrawStyle &style);
	virtual ~EarthObj();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetDrawObjType() const;
	virtual void OnDraw(const math::matrix &parent, uint32_t color, float alpha,
			    DrawInfo &info);
	virtual void SetPos(math::v3 pos);
	virtual void SetSize(math::v3 size);
	virtual void SetColor(math::v4 color);
	virtual void SetRot(math::v3 rot);
	virtual void CalcWorldMatrix(math::matrix &world_mat, const math::matrix &parent,
				     bool unscaled);

	static void SetMode(int32_t mode, float time);

	static const char m_drawobj_type[];
	static const DrawStyle s_default_style;
};

void UpdateEarthLayers();
void FlushEarthLayers();

}
}

#endif
