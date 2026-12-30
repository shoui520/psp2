/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): base effect DrawObj classes.
 */
#ifndef PANORAMA_EFFECT_OBJ_H
#define PANORAMA_EFFECT_OBJ_H

#include <stdint.h>
#include <graphics/drawobj/plane_obj.h>
#include <graphics/surface/surface.h>
#include <math/using_vectormath/matrix.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <std/memory>

namespace paf {
namespace graph {
namespace arl {
class VertexArray;
}
}
}

class EffectObj : public paf::graph::PlaneObj {
public:
	EffectObj(const paf::graph::DrawStyle &style);
	virtual ~EffectObj();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetDrawObjType() const;
	virtual void OnDraw(const paf::math::matrix &parent, uint32_t color, float alpha,
			    paf::graph::DrawInfo &info);
	virtual void Draw(const paf::math::matrix &world, uint32_t color, float alpha);
	void SetSurface(const paf::intrusive_ptr<paf::graph::Surface> &texture,
			uint32_t index = 0);
	virtual void UpdateShaderTexture();
	paf::math::v2 CalcAspectScale(int width, int height);

	static void DrawCallback(const DrawCallbackArg &arg);
	static const char m_drawobj_type[];

	paf::intrusive_ptr<paf::graph::Surface> m_effectSurface[4];
	paf::math::v4 m_effectPos;
	paf::math::v4 m_effectSize;
	paf::math::v4 m_effectPos2;
	paf::math::v4 m_effectSize2;
	paf::math::v2 m_effectOffset;
	uint32_t m_effectAlign[2];
	paf::math::matrix m_worldMat;
};

class Effect2dObj : public EffectObj {
public:
	Effect2dObj(const paf::graph::DrawStyle &style);
	virtual ~Effect2dObj();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetDrawObjType() const;
	virtual void OnDraw(const paf::math::matrix &parent, uint32_t color, float alpha,
			    paf::graph::DrawInfo &info);
	virtual void Draw(const paf::math::matrix &world, uint32_t color, float alpha);

	static void DrawCallback(const DrawCallbackArg &arg);
	static const char m_drawobj_type[];

	static paf::graph::arl::VertexArray *s_quad;
	static int32_t s_refCount;

	paf::math::matrix m_worldMat2;
};

#endif /* PANORAMA_EFFECT_OBJ_H */
