/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): guide arrow widget (guide_arrow_view).
 */
#include "panorama_guide_arrow_view.h"

#include <arm_neon.h>
#include <std/math.h>
#include <string.h>
#include <graphics/color.h>
#include <graphics/surface/surface.h>
#include <math/using_vectormath/matrix.h>
#include <math/using_vectormath/quaternion.h>
#include <math/using_vectormath/v3.h>
#include <versatileparam/idparam.h>
#include <std/memory>
#include "panorama_stitch_imports.h"

using namespace paf;
using namespace paf::graph;
using namespace paf::ui;

const char GuideArrowView::m_widget_type[] = "guide_arrow_view";

static const float kPi = 3.14159265f;
static const float kArrowRadius = 150.0f;

const char *GuideArrowView::WidgetType()
{
	return m_widget_type;
}

GuideArrowView::GuideArrowView(Widget *parent, CreateParam *param)
	: Plane(parent, param),
	  m_arrowPlane(new Plane(this, NULL))
{
	if (m_arrowPlane != NULL) {
		IDParam id("GuideArrowWidget");
		m_arrowPlane->m_name = id;
		m_arrowPlane->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, 0x10001, 0, 0.0f,
				       NULL, NULL);
		m_arrowPlane->Show(0xff, NULL, NULL, 0.0f);
	}
}

GuideArrowView::~GuideArrowView()
{
}

bool GuideArrowView::IsInherit(const char *type) const
{
	if (m_widget_type == type)
		return true;
	return Plane::IsInherit(type);
}

char *GuideArrowView::GetTypeName() const
{
	return (char *)m_widget_type;
}

void GuideArrowView::DestroyWidget()
{
	if (m_arrowPlane != NULL) {
		intrusive_ptr<Surface> tex;
		m_arrowPlane->GetTexture(tex, 0, 0);
	}
	Widget::DestroyWidget();
}

void GuideArrowView::SetArrowTexture(const intrusive_ptr<Surface> &tex)
{
	if (m_arrowPlane != NULL)
		m_arrowPlane->SetTexture(tex, 0, 0);
}

void GuideArrowView::SetArrowSize(const math::v4 &size)
{
	if (m_arrowPlane != NULL)
		m_arrowPlane->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
}

void GuideArrowView::Update()
{
	int ret = 0;
	int guideCount = 0;
	StitchGuideTransformOut guide;
	memset(&guide, 0, sizeof(guide));

	SceStitcherCoreAdapter_8DBE8E7B(&ret, &guideCount);
	for (int i = 0; i < guideCount; i++) {
		SceStitcherCoreAdapter_C910E308(&ret, (unsigned int)i, &guide);
		if ((guide.m_flags & 2u) != 0)
			break;
	}

	float devX = 0.0f, devY = 0.0f, devZ = 0.0f;
	SceStitcherCoreAdapter_50849597(&ret, &devX, &devY, &devZ);

	math::quaternion guideQ = math::quaternion::FromEulerAnglesZXY(
		math::v3(guide.m_euler[0], guide.m_euler[1], guide.m_euler[2]));
	math::quaternion devQ = math::quaternion::FromEulerAnglesZXY(
		math::v3(devX, devY, devZ));

	math::matrix guideMat = guideQ.toMatrix(0.0001f);
	math::matrix devMat = devQ.toMatrix(0.0001f);
	math::matrix relMat = devMat.inverse() * guideMat;

	math::v4 dir(relMat.Transform(math::v4(0.0f, 0.0f, 1.0f, 0.0f).getImpl()));
	float dotFwd = dir.extract_z();
	float angleDeg = sce_paf_acosf(dotFwd) * 180.0f / kPi;

	math::v4 dirXY = math::v4(dir.extract_x(), dir.extract_y(), 0.0f, 0.0f);
	float lenSq = dirXY.extract_x() * dirXY.extract_x() +
		      dirXY.extract_y() * dirXY.extract_y();
	if (lenSq > 0.0f) {
		float32x2_t x = vdup_n_f32(lenSq);
		float32x2_t est = vrsqrte_f32(x);
		est = vmul_f32(est, vrsqrts_f32(vmul_f32(est, est), x));
		est = vmul_f32(est, vrsqrts_f32(vmul_f32(est, est), x));
		float invLen = vget_lane_f32(est, 0);
		dirXY.set_x(dirXY.extract_x() * invLen);
		dirXY.set_y(dirXY.extract_y() * invLen);
	}
	float rotZ = sce_paf_acosf(dirXY.extract_y());
	if (m_arrowPlane != NULL) {
		if (dirXY.extract_x() >= 0.0f) {
			m_arrowPlane->SetRot(math::v4(0.0f, 0.0f, -rotZ + kPi, 1.0f), 0, NULL,
					     0x10006, 0, 0.0f, NULL, NULL);
		} else {
			m_arrowPlane->SetRot(math::v4(0.0f, 0.0f, rotZ - kPi, 1.0f), 0, NULL,
					     0x10006, 0, 0.0f, NULL, NULL);
		}
	}

	math::v4 curRot = m_arrowPlane->GetRot(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f), 0);
	float s = sce_paf_sinf(curRot.extract_z());
	float c = sce_paf_cosf(curRot.extract_z());
	math::v4 pos(s * kArrowRadius, -c * kArrowRadius, 0.0f, 1.0f);

	float clampedAlpha = (angleDeg < 25.0f) ? angleDeg : 25.0f;
	float alpha = 1.0f - ((15.0f - (clampedAlpha - 10.0f)) / 15.0f);
	float clampedPos = (angleDeg < 35.0f) ? angleDeg : 35.0f;
	float posScale = 1.0f - ((25.0f - (clampedPos - 10.0f)) / 25.0f);

	if (m_arrowPlane != NULL) {
		m_arrowPlane->SetPos(pos * posScale, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		m_arrowPlane->SetColor(math::v4(1.0f, 1.0f, 1.0f, alpha), NULL, 0x10001, 0, 0.0f,
				       NULL, NULL);
		m_arrowPlane->SetScale(math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, 0x10005, 0, 0.0f,
				       NULL, NULL);
	}

	Plane::Update();
}

int32_t GuideArrowView::OnDraw(DrawInfo &info)
{
	(void)info;
	return 0;
}
