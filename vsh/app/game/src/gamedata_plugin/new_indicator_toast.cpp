/*
 * SceGameDataPlugin: New-indicator thumbnail toast animation
 * (0x8109294c..0x81093bd4).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/w_plane.h>
#include <graphics/drawobj/plane_obj.h>
#include <graphics/surface/surface.h>
#include <timer/timer.h>
#include <math/math.h>

#include <std/stdio.h>
#include "gamedata_jobs.h"

namespace {

class NewIndicatorAnim {
public:
	explicit NewIndicatorAnim(const GameDataToastParam *param)
		: m_plugin(param->plugin),
		  m_page(NULL),
		  m_drawPriority(param->style),
		  m_icon(param->icon),
		  m_dimmerColor(param->offset),
		  m_callback(param->callback),
		  m_userData(param->userData)
	{
	}

	virtual ~NewIndicatorAnim();

	void StartPhase1();
	void OpenPage();
	void ClosePage();
	void StartPhase2();

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_page;
	int32_t m_drawPriority;
	paf::intrusive_ptr<paf::graph::Surface> m_icon;
	paf::math::v4 m_dimmerColor;
	GameDataToastParam::CompleteCallback m_callback;
	void *m_userData;
};
typedef char NewIndicatorAnimSize[sizeof(NewIndicatorAnim) == 0x30 ? 1 : -1];

static NewIndicatorAnim *s_anim = NULL;

static void onPhase1Finish(paf::Timer *, paf::ui::AnimListener *, void *, void *, void *)
{
	if (s_anim != NULL)
		s_anim->StartPhase2();
}

static void onPhase2Finish(paf::Timer *, paf::ui::AnimListener *, void *, void *, void *)
{
	if (s_anim != NULL) {
		s_anim->ClosePage();
		delete s_anim;
		s_anim = NULL;
	}
}

void NewIndicatorAnim::StartPhase1()
{
	if (m_plugin == NULL || m_page == NULL)
		return;

	paf::ui::Widget *thumb = m_page->FindChild(paf::IDParam("plane_thumbnail"), 0);
	thumb->SetPos(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
	thumb->SetSize(paf::math::v4(200.0f, 200.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
	thumb->Hide(0xFF, NULL, NULL, 0.0f);

	float timer2dParam[2] = { 0.2f, -0.2f };
	paf::Timer2D *posTimer = new paf::Timer2D(600.0f, 0, 59, 0, -1, NULL, timer2dParam);
	thumb->SetPos(paf::math::v4(380.0f, 128.0f, 0.0f, 0.0f), posTimer, 0x10000, 2, 450.0f,
		      onPhase1Finish, this);

	paf::Timer *sizeTimer = new paf::Timer(600.0f, 0, 0, -1, NULL);
	thumb->SetSize(paf::math::v4(70.0f, 70.0f, 0.0f, 0.0f), sizeTimer, 0x10004, 2, 450.0f,
		       NULL, NULL);

	paf::Timer *showTimer = new paf::Timer(200.0f, 0, 0, -1, NULL);
	thumb->Show(0xFF, showTimer, NULL, 0.0f);

	paf::Timer *alphaTimer = new paf::Timer(180.0f, 7, 0, -1, NULL);
	thumb->SetMetaAlpha(0.0f, alphaTimer, 0x10003, 2, 870.0f, NULL, NULL);

	paf::ui::Widget *indicator = m_page->FindChild(paf::IDParam("plane_new_indicator"), 0);
	paf::math::v4 indPos = paf::math::v4(0.0f, -32.0f, 0.0f, 0.0f) +
			       paf::math::v4(10.0f, 5.0f, 0.0f, 0.0f);
	indicator->SetPos(indPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	indicator->SetScale(paf::math::v4(0.95f, 0.95f, 0.0f, 0.0f), NULL, 0x10005, 0, 0.0f,
			    NULL, NULL);
	indicator->Hide(0xFF, NULL, NULL, 0.0f);

	paf::Timer *indShowTimer = new paf::Timer(200.0f, 0, 0, -1, NULL);
	indicator->Show(0xFF, indShowTimer, NULL, 0.0f);

	float bounceParam[4] = { 6.0f, 0.0f, 0.0f, 0.0f };
	paf::Timer *bounceTimer = new paf::Timer(800.0f, 68, 0, 0, bounceParam);
	indicator->SetScale(paf::math::v4(1.1f, 1.1f, 0.0f, 0.0f), bounceTimer, 0x10005, 2, 0.0f,
			    NULL, NULL);

	paf::Timer *scaleTimer = new paf::Timer(350.0f, 32, 0, -1, NULL);
	indicator->SetScale(paf::math::v4(1.4f, 1.4f, 0.0f, 0.0f), scaleTimer, 0x10005, 0, 0.0f,
			    NULL, NULL);
}

void NewIndicatorAnim::OpenPage()
{
	if (m_plugin == NULL || m_page != NULL)
		return;

	paf::Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = m_drawPriority;
	m_page = m_plugin->PageOpen(paf::IDParam("page_new_indicator_anim"), openParam);
	if (m_page == NULL)
		sce_paf_printf_dummy();

	ScePafWidget_42C5A4D4(m_page, 0, 0);

	paf::ui::Widget *dimmer = m_page->FindChild(paf::IDParam("plane_dimmer"), 0);
	if (dimmer != NULL) {
		dimmer->SetColor(m_dimmerColor, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		dimmer->Hide(0xFF, NULL, NULL, 0.0f);
		paf::Timer *dimTimer = new paf::Timer(240.0f, 7, 0, -1, NULL);
		dimmer->Show(0xFF, dimTimer, NULL, 0.0f);
	}

	paf::ui::Widget *thumb = m_page->FindChild(paf::IDParam("plane_thumbnail"), 0);
	if (thumb != NULL) {
		thumb->SetTexture(m_icon);
		if (thumb->GetDrawObj(0) != NULL &&
		    thumb->GetDrawObj(0)->IsInherit(paf::graph::PlaneObj::DrawObjType())) {
			paf::graph::PlaneObj *planeObj =
				static_cast<paf::graph::PlaneObj *>(thumb->GetDrawObj(0));
			if (planeObj != NULL)
				planeObj->SetScaleMode(
					static_cast<paf::graph::PlaneObj::ScaleMode>(6),
					static_cast<paf::graph::PlaneObj::ScaleMode>(6));
		}
		thumb->Hide(0xFF, NULL, NULL, 0.0f);
	}

	paf::ui::Widget *indicator = m_page->FindChild(paf::IDParam("plane_new_indicator"), 0);
	if (indicator != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> surf;
		indicator->GetTexture(surf);
		uint32_t w = (uint32_t)(surf->GetWidth() - surf->GetMarginLeft() -
					surf->GetMarginRight());
		uint32_t h = (uint32_t)(surf->GetHeight() - surf->GetMarginTop() -
					surf->GetMarginBottom());
		indicator->Hide(0xFF, NULL, NULL, 0.0f);
		indicator->SetSize(paf::math::v4((float)w, (float)h, 0.0f, 0.0f),
				   NULL, 0x10004, 0, 0.0f, NULL, NULL);
	}
}

void NewIndicatorAnim::ClosePage()
{
	if (m_plugin != NULL && m_page != NULL) {
		m_plugin->PageClose(paf::IDParam("page_new_indicator_anim"),
				    paf::Plugin::PageCloseParam());
		m_page = NULL;
		if (m_callback != NULL)
			m_callback(m_userData);
	}
}

NewIndicatorAnim::~NewIndicatorAnim()
{
	m_plugin = NULL;
	m_page = NULL;
	m_drawPriority = -1;
	m_icon = NULL;
	m_callback = NULL;
	m_userData = NULL;
	m_dimmerColor = paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f);
}

void NewIndicatorAnim::StartPhase2()
{
	if (m_plugin == NULL || m_page == NULL)
		return;

	paf::ui::Widget *dimmer = m_page->FindChild(paf::IDParam("plane_dimmer"), 0);
	paf::Timer *dimHideTimer = new paf::Timer(800.0f, 0, 0, -1, NULL);
	dimmer->Hide(0xFF, dimHideTimer, onPhase2Finish, 700.0f);

	paf::ui::Widget *thumb = m_page->FindChild(paf::IDParam("plane_thumbnail"), 0);
	paf::ui::Widget *indicator = m_page->FindChild(paf::IDParam("plane_new_indicator"), 0);
	thumb->SetParent(indicator, NULL, 0);
	thumb->SetPos(paf::math::v4(2.0f, 2.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
	thumb->SetSize(paf::math::v4(20.0f, 20.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
	thumb->SetMetaAlpha(0.2f, NULL, 0x10003, 0, 0.0f, NULL, NULL);

	paf::Timer *alphaTimer = new paf::Timer(200.0f, 21, 0, -1, NULL);
	thumb->SetMetaAlpha(0.8f, alphaTimer, 0x10004, 2, 0.0f, NULL, NULL);

	paf::Timer *sizeTimer = new paf::Timer(200.0f, 32, 0, -1, NULL);
	thumb->SetSize(paf::math::v4(57.0f, 57.0f, 0.0f, 0.0f), sizeTimer, 0x10004, 2, 0.0f,
		       NULL, NULL);

	paf::Timer *scaleTimer = new paf::Timer(200.0f, 7, 0, -1, NULL);
	indicator->SetScale(paf::math::v4(0.6f, 0.6f, 0.0f, 0.0f), scaleTimer, 0x10005, 0, 500.0f,
			    NULL, NULL);

	paf::Timer *indHideTimer = new paf::Timer(140.0f, 0, 0, -1, NULL);
	indicator->Hide(0xFF, indHideTimer, NULL, 800.0f);
}

} /* namespace */

void gamedataShowToastNotification(GameDataToastParam *param)
{
	if (s_anim != NULL) {
		sce_paf_printf_dummy();
		return;
	}
	s_anim = new NewIndicatorAnim(param);
	s_anim->OpenPage();
	s_anim->StartPhase1();
}
