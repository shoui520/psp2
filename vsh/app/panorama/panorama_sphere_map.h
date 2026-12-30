/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): interactive sphere map preview widget (sphere_map).
 */
#ifndef PANORAMA_SPHERE_MAP_H
#define PANORAMA_SPHERE_MAP_H

#include <stdint.h>
#include <graphics/surface/surface.h>
#include <math/using_vectormath/matrix.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v3.h>
#include <std/memory>
#include <timer/timer.h>
#include <widget/w_plane.h>

class SphereMapObj;
class SphereMapBgObj;

class SphereMapWidget : public paf::ui::Plane {
public:
	SphereMapWidget(paf::ui::Widget *parent, paf::ui::Widget::CreateParam *param);
	virtual ~SphereMapWidget();

	virtual bool IsInherit(const char *type) const;
	virtual char *GetTypeName() const;
	virtual void DestroyWidget();
	virtual void Update();
	virtual int32_t OnDraw(paf::graph::DrawInfo &info);
	virtual int32_t SetTexture(const paf::intrusive_ptr<paf::graph::Surface> &texture,
				   int32_t obj, uint32_t index);
	using Plane::SetTexture;
	virtual int32_t SetTexture(const paf::intrusive_ptr<paf::graph::Surface> &texture);

	void UpdateAspect();
	void SetBaseParam(const paf::math::v2 &baseTex, const paf::math::v2 &baseUV);
	void SetZoom(float zoom);
	float GetZoom() const;
	void SetEulerDelta(const paf::math::v3 &delta);
	paf::math::v3 GetEulerDelta() const;
	void SetMatrices(const paf::math::matrix &prevMat, const paf::math::matrix &modelMat);
	void Reset();
	void StartResetAnim(const paf::math::v3 &targetEuler, float durationMs, float zoomDelta);

	static const char *WidgetType();
	static const char m_widget_type[];

private:
	SphereMapObj *m_sphereObj;
	SphereMapBgObj *m_bgObj;
	paf::Timer m_animTimer;
	paf::math::v3 m_animPrevEuler;
	paf::math::v3 m_animTargetEuler;
	float m_animStartZoom;
	float m_animZoomDelta;
};

#endif /* PANORAMA_SPHERE_MAP_H */
