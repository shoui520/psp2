/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): capture target guide frame widget (guide_view).
 */
#include "panorama_guide_view.h"

#include <string.h>
#include <graphics/color.h>
#include <math/using_vectormath/matrix.h>
#include <math/using_vectormath/v3.h>
#include "panorama_basic_obj.h"
#include "panorama_stitch_imports.h"

using namespace paf;
using namespace paf::graph;
using namespace paf::ui;

const char GuideView::m_widget_type[] = "guide_view";
static const uint32_t kGuideObjCount = 42;

const char *GuideView::WidgetType()
{
	return m_widget_type;
}

GuideView::GuideView(Widget *parent, CreateParam *param)
	: Plane(parent, param)
{
	for (uint32_t i = 0; i < kGuideObjCount; i++)
		m_objs.push_back(new BasicObj(DrawStyle(0x31)));
}

GuideView::~GuideView()
{
}

bool GuideView::IsInherit(const char *type) const
{
	if (m_widget_type == type)
		return true;
	return Plane::IsInherit(type);
}

char *GuideView::GetTypeName() const
{
	return (char *)m_widget_type;
}

void GuideView::DestroyWidget()
{
	for (uint32_t i = 0; i < kGuideObjCount; i++) {
		if (m_objs[i] != NULL)
			delete m_objs[i];
	}
	m_objs.clear();
	Widget::DestroyWidget();
}

void GuideView::SetTextures(intrusive_ptr<Surface> normalTex,
			    intrusive_ptr<Surface> activeTex)
{
	m_normalTex = normalTex;
	m_activeTex = activeTex;
}

void GuideView::Update()
{
	Plane::Update();
}

int32_t GuideView::OnDraw(DrawInfo &info)
{
	int ret = 0;
	int guideCount = 0;
	SceStitcherCoreAdapter_8DBE8E7B(&ret, &guideCount);

	for (int i = 0; i < guideCount; i++) {
		StitchGuideTransformOut guide;
		memset(&guide, 0, sizeof(guide));
		SceStitcherCoreAdapter_C910E308(&ret, (unsigned int)i, &guide);
		if ((guide.m_flags & 2u) != 0) {
			intrusive_ptr<Surface> tex = m_normalTex;
			if ((guide.m_flags & 8u) != 0)
				tex = m_activeTex;

			m_color_alpha = 1.0f;
			m_color = 0xffffffffu;
			float finalAlpha = m_color_alpha * m_show_a_sum;

			math::matrix mvp;
			memcpy(&mvp, guide.m_mvp, sizeof(mvp));

			BasicObj *obj = m_objs[i];
			obj->SetSurface(tex, 0);
			obj->SetSize(math::v3(640.0f, 480.0f, 0.0f));
			obj->OnDraw(mvp, m_color, finalAlpha, info);
			break;
		}
	}
	return 0;
}
