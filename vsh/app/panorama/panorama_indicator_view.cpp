/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): panorama preview indicator widget (indicator_view).
 */
#include "panorama_indicator_view.h"

#include <graphics/color.h>
#include <graphics/surface/surface.h>
#include <math/rect.h>
#include <math/using_vectormath/v4.h>
#include <std/memory>
#include <vsh/paf/src/graphics/arl/gxm/gxm_arl_frontend.h>
#include "panorama_stitch_imports.h"

using namespace paf;
using namespace paf::graph;
using namespace paf::ui;

const char IndicatorView::m_widget_type[] = "indicator_view";

static float s_indPosX = -384.0f;
static float s_indPosY = -128.0f;
static float s_indClipW = 96.0f;
static float s_indClipH = 64.0f;
static float s_indSizeW = 192.0f;
static float s_indSizeH = 96.0f;

const char *IndicatorView::WidgetType()
{
	return m_widget_type;
}

IndicatorView::IndicatorView(Widget *parent, CreateParam *param)
	: Plane(parent, param),
	  m_unused0(0),
	  m_unused1(0),
	  m_unused2(0),
	  m_layoutMode(0)
{
}

IndicatorView::~IndicatorView()
{
}

bool IndicatorView::IsInherit(const char *type) const
{
	if (m_widget_type == type)
		return true;
	return Plane::IsInherit(type);
}

char *IndicatorView::GetTypeName() const
{
	return (char *)m_widget_type;
}

void IndicatorView::DestroyWidget()
{
	m_unused1 = 0;
	m_unused0 = 0;
	Widget::DestroyWidget();
}

void IndicatorView::SetLayoutMode(int mode)
{
	m_layoutMode = mode;
}

void IndicatorView::Update()
{
	Plane::Update();
	ScePafGraphics_E7B32741(arl::Gl());

	int ret = 0;
	uint32_t w = 0;
	uint32_t h = 0;
	void *base = NULL;
	SceStitcherCoreAdapter_004BF1EE(&ret, &w, &h, &base);
	if (ret == 0) {
		intrusive_ptr<Surface> surf(new Surface(
			(int)w, (int)h, ImageMode_RGBA8888, ImageOrder_Linear,
			1, base, 0, 1, false));
		SetTexture(surf, 0, 0);
	}
}

int32_t IndicatorView::OnDraw(DrawInfo &info)
{
	switch (m_layoutMode) {
	case LAYOUT_HORIZONTAL:
		s_indPosX = -337.0f;
		s_indPosY = -128.0f;
		s_indClipW = 960.0f;
		s_indClipH = 32.0f;
		s_indSizeW = 224.0f;
		s_indSizeH = 112.0f;
		break;
	case LAYOUT_VERTICAL:
		s_indPosX = -416.0f;
		s_indPosY = -80.0f;
		s_indClipW = 32.0f;
		s_indClipH = 544.0f;
		s_indSizeW = 256.0f;
		s_indSizeH = 128.0f;
		break;
	case LAYOUT_SQUARE:
		s_indPosX = -384.0f;
		s_indPosY = -96.0f;
		s_indClipW = 128.0f;
		s_indClipH = 64.0f;
		s_indSizeW = 224.0f;
		s_indSizeH = 112.0f;
		break;
	case LAYOUT_FULL_360:
	case LAYOUT_WIDE_360:
		s_indPosX = -351.0f;
		s_indPosY = -80.0f;
		s_indClipW = 960.0f;
		s_indClipH = 544.0f;
		s_indSizeW = 256.0f;
		s_indSizeH = 128.0f;
		break;
	default:
		break;
	}

	m_clip_children = true;
	SetPos(math::v4(s_indPosX, s_indPosY, 0.0f, 1.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);

	math::rect clipRect(s_indPosX, s_indPosY, s_indClipW, s_indClipH);
	if (m_layout_rect == NULL)
		m_layout_rect = new math::rect();
	*m_layout_rect = clipRect;

	SetSize(math::v4(s_indSizeW, s_indSizeH, 0.0f, 1.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
	return Widget::OnDraw(info);
}
