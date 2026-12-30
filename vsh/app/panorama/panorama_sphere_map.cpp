/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): interactive sphere map preview widget (sphere_map).
 */
#include "panorama_sphere_map.h"

#include <graphics/color.h>
#include <math/using_vectormath/quaternion.h>
#include "panorama_sphere_map_bg_obj.h"
#include "panorama_sphere_map_obj.h"
#include "panorama_stitch_imports.h"

using namespace paf;
using namespace paf::graph;
using namespace paf::ui;

const char SphereMapWidget::m_widget_type[] = "sphere_map";

const char *SphereMapWidget::WidgetType()
{
	return m_widget_type;
}

SphereMapWidget::SphereMapWidget(Widget *parent, CreateParam *param)
	: Plane(parent, param),
	  m_sphereObj(NULL),
	  m_bgObj(NULL),
	  m_animPrevEuler(0.0f, 0.0f, 0.0f),
	  m_animTargetEuler(0.0f, 0.0f, 0.0f),
	  m_animStartZoom(0.0f),
	  m_animTargetZoom(0.0f)
{
	m_animTimer.InitTimer(0.0f, 0, 0, -1, NULL);
	m_event_enable |= 0x1000;
	m_hit_find_mode = 0;
	m_hit_detect_mode = 0;
	m_hit_detect_b_mode = 0;
	m_sphereObj = new SphereMapObj(DrawStyle(0x21));
	m_bgObj = new SphereMapBgObj(DrawStyle(0x21));
}

SphereMapWidget::~SphereMapWidget()
{
	if (m_sphereObj != NULL) {
		delete m_sphereObj;
		m_sphereObj = NULL;
	}
}

bool SphereMapWidget::IsInherit(const char *type) const
{
	if (m_widget_type == type)
		return true;
	return Plane::IsInherit(type);
}

char *SphereMapWidget::GetTypeName() const
{
	return (char *)m_widget_type;
}

void SphereMapWidget::DestroyWidget()
{
	if (m_sphereObj != NULL)
		m_sphereObj->UpdateShaderTexture();
	Widget::DestroyWidget();
}

int32_t SphereMapWidget::SetTexture(const intrusive_ptr<Surface> &texture)
{
	if (m_sphereObj != NULL) {
		m_sphereObj->UpdateShaderTexture();
		m_sphereObj->SetTexture(texture, 0);
	}
	return 0;
}

int32_t SphereMapWidget::SetTexture(const intrusive_ptr<Surface> &texture, int32_t obj,
				    uint32_t index)
{
	(void)texture;
	(void)obj;
	(void)index;
	return -1;
}

void SphereMapWidget::Update()
{
	int ret = 0;
	float x = 0.0f, y = 0.0f, z = 0.0f;
	SceStitcherCoreAdapter_50849597(&ret, &x, &y, &z);
	if (ret == 0 && m_sphereObj != NULL) {
		math::quaternion q = math::quaternion::FromEulerAnglesYXZ(math::v3(x, y, z));
		m_sphereObj->SetCurrentMat(q.toMatrix(0.0001f));
	}

	if (!m_animTimer.IsFinished()) {
		m_animTimer.DoTick();
		if (m_sphereObj != NULL) {
			float t = (m_animTimer.m_total != 0.0f) ? m_animTimer.m_mapped_x : 1.0f;
			math::v3 cur = m_animTargetEuler * t;
			math::v3 delta = cur - m_animPrevEuler;
			m_animPrevEuler = cur;
			m_sphereObj->SetEulerDelta(delta);
			m_sphereObj->SetZoom(m_animStartZoom + (m_animTargetZoom - m_animStartZoom) * t);
		}
	}
}

int32_t SphereMapWidget::OnDraw(DrawInfo &info)
{
	if (m_sphereObj != NULL) {
		float alpha = m_show_a_sum * m_color_alpha * m_meta_a_sum;
		m_sphereObj->OnDraw(m_world_matrix, m_color, alpha, info);
	}
	return 0;
}

void SphereMapWidget::UpdateAspect()
{
	if (m_sphereObj != NULL)
		m_sphereObj->UpdateAspect();
}

void SphereMapWidget::SetBaseParam(const math::v2 &baseTex, const math::v2 &baseUV)
{
	if (m_sphereObj != NULL)
		m_sphereObj->SetBaseParam(baseTex, baseUV);
}

void SphereMapWidget::SetZoom(float zoom)
{
	if (m_sphereObj != NULL)
		m_sphereObj->SetZoom(zoom);
}

float SphereMapWidget::GetZoom() const
{
	if (m_sphereObj != NULL)
		return m_sphereObj->GetZoom();
	return 1.0f;
}

void SphereMapWidget::SetEulerDelta(const math::v3 &delta)
{
	if (m_sphereObj != NULL)
		m_sphereObj->SetEulerDelta(delta);
}

math::v3 SphereMapWidget::GetEulerDelta() const
{
	if (m_sphereObj != NULL)
		return m_sphereObj->GetEulerDelta();
	return math::v3(0.0f, 0.0f, 0.0f);
}

void SphereMapWidget::SetMatrices(const math::matrix &prevMat, const math::matrix &modelMat)
{
	if (m_sphereObj != NULL)
		m_sphereObj->SetMatrices(prevMat, modelMat);
}

void SphereMapWidget::Reset()
{
	if (m_sphereObj != NULL)
		m_sphereObj->Reset();
}

void SphereMapWidget::StartResetAnim(const math::v3 &targetEuler, float targetZoom)
{
	m_animTimer.InitTimer(0.0f, 0, 0, -1, NULL);
	if (m_sphereObj != NULL) {
		m_animPrevEuler = math::v3(0.0f, 0.0f, 0.0f);
		m_animStartZoom = m_sphereObj->GetZoom();
	}
	m_animTargetZoom = targetZoom;
	m_animTargetEuler = targetEuler;
}
