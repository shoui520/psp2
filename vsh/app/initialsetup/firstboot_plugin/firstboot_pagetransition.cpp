/*
 * FirstBootPageTransition: the PS Vita first-boot corner peel transition and animated touch
 * guide arrows.
 */
#define PAF_ARL_NO_TILE_SIZE
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <graphics/drawobj/plane_obj.h>
#include <plugin.h>
#include <timer/timer.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_pageturn.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_supplier.h>
#include "../initialsetup_plugin/initialsetup_plugin.h"

using namespace paf;

#define FIRSTBOOT_CHILD_PLANE(parent, idx)                                                 \
	((parent)->GetChild(idx) != NULL &&                                                \
	 (parent)->GetChild(idx)->IsInherit(ui::Plane::TypeName()) ?                       \
		 static_cast<ui::Plane *>((parent)->GetChild(idx)) :                       \
		 NULL)

namespace {

void onPageTurnEvent(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata);
void onHintTimer(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata);

} /* namespace */

FirstBootPageTransition::FirstBootPageTransition()
	: m_callback(NULL),
	  m_userdata(NULL),
	  m_scene(NULL),
	  m_pageTurn(NULL),
	  m_arrow(NULL)
{
}

FirstBootPageTransition::~FirstBootPageTransition()
{
}

void FirstBootPageTransition::CreateArrowGuide(ui::Scene *scene)
{
	Plugin *plugin = Plugin::Find("firstboot_plugin");
	math::v4 sceneSize = *scene->GetSize(0);

	ui::Widget *arrow = new ui::Widget(scene, NULL);
	m_arrow = arrow;
	math::v4 halfSize = sceneSize * 0.5f - math::v4(166.0f, 174.0f, 0.0f, 0.0f);
	arrow->SetPos(math::v4(halfSize.extract_x(), halfSize.extract_y(), 0.0f, 0.0f));
	const float kArrowAngle = -2.3247786f; /* 0xC014C92C */
	arrow->SetRot(math::v4(0.0f, 0.0f, kArrowAngle, 0.0f), 0, NULL, ui::Widget::ANIM_ROT,
		      0, 0.0f, NULL, NULL);

	ui::Plane *icon = new ui::Plane(arrow, NULL);
	icon->SetRot(math::v4(0.0f, 0.0f, -kArrowAngle, 0.0f), 0, NULL, ui::Widget::ANIM_ROT,
		     0, 0.0f, NULL, NULL);
	icon->m_hit_detect_mode = 2;
	icon->m_hit_detect_b_mode = 2;
	icon->SetTexture(plugin->GetTexture(IDParam(0x0CD96B8Du)));
	icon->SetMetaAlpha(0.0f);
	icon->SetPos(math::v4(-60.0f, 100.0f, 0.0f, 0.0f));

	intrusive_ptr<graph::Surface> chevronTex = plugin->GetTexture(IDParam(0xFD6371BEu));
	ui::Widget *parent = arrow;
	for (int32_t i = 0; i < 4; i++) {
		ui::Plane *chevron = new ui::Plane(parent, NULL);
		chevron->m_hit_detect_mode = 2;
		chevron->m_hit_detect_b_mode = 2;
		chevron->SetTexture(chevronTex);
		chevron->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f));
		chevron->SetAdjust(2, 2, 0);
		static_cast<graph::PlaneObj *>(chevron->GetDrawObj(0))->SetScaleMode(
			static_cast<graph::PlaneObj::ScaleMode>(1),
			static_cast<graph::PlaneObj::ScaleMode>(1));
		if (i == 0)
			parent = chevron;
	}
	m_arrow->SetParent(m_arrow->m_parent, NULL, 5);
}

void FirstBootPageTransition::SetScene(ui::Scene *scene)
{
	m_scene = scene;
	Plugin *plugin = Plugin::Find("firstboot_plugin");
	math::v4 sceneSize = *scene->GetSize(0);

	ui::Plane *cover = new ui::Plane(scene, NULL);
	cover->m_name.SetID("cover");
	cover->SetSize(math::v4(sceneSize.extract_x(), sceneSize.extract_y(), 0.0f, 0.0f));
	cover->SetColor(math::v4(0.0f, 0.0f, 0.0f, 1.0f));
	cover->SetParent(cover->m_parent, NULL, 5);

	CreateArrowGuide(scene);

	m_pageTurn = new ui::PageTurn(scene, NULL);
	m_pageTurn->m_name.SetID("pt");
	m_pageTurn->ScePafWidget_F378C87D(0.3f, 0.93f);
	m_pageTurn->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	m_pageTurn->SetSize(
		math::v4(sceneSize.extract_x(), sceneSize.extract_y(), 0.0f, 0.0f));
	m_pageTurn->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f));
	static_cast<ui::Widget *>(m_pageTurn)->SetTexture(
		plugin->GetTexture(IDParam(0x0F579D0Cu)));
	m_pageTurn->m_user_data[0] = cover;
	m_pageTurn->SetParent(m_pageTurn->m_parent, NULL, 5);

	if (m_pageTurn->m_turn_obj != NULL)
		m_pageTurn->m_turn_obj->m_param->m_renderer_param = math::v2(0.08f, 0.08f);
	if (m_pageTurn->m_turn_obj != NULL) {
		m_pageTurn->m_turn_obj->m_margin = math::v2(38.0f, 38.0f);
		if (m_pageTurn->m_plane != NULL)
			m_pageTurn->m_plane->SetVisible(true);
	}
	ScePafWidget_21125870(m_pageTurn, 32);
}

void FirstBootPageTransition::Run()
{
	ui::Supplier *supplier = new ui::Supplier(m_scene, NULL);
	math::v4 ptSize = *m_pageTurn->GetSize(0);
	supplier->ScePafWidget_2EBD646E(m_pageTurn, true);
	math::v4 area(192.0f, 180.0f, 0.0f, 0.0f);
	supplier->m_follow_pos = true;
	supplier->m_pos_offset = ptSize * 0.5f - area * 0.5f;
	supplier->SetSize(area);
	supplier->SetMetaAlpha(0.0f);
	supplier->SetParent(supplier->m_parent, NULL, 6);
	m_pageTurn->m_user_data[1] = supplier;

	m_pageTurn->AddEventListener(0x10000001,
				     new ui::EventCBListener(onPageTurnEvent, this), false);
	m_pageTurn->AddEventListener(0x10000003,
				     new ui::EventCBListener(onPageTurnEvent, this), false);
	m_pageTurn->AddEventListener(0x1000B,
				     new ui::EventCBListener(onPageTurnEvent, this), false);
	m_pageTurn->AddEventListener(0x1000E,
				     new ui::EventCBListener(onPageTurnEvent, this), false);
	m_pageTurn->AddEventListener(0x1000C,
				     new ui::EventCBListener(onPageTurnEvent, this), false);

	ui::Widget *cover = static_cast<ui::Widget *>(m_pageTurn->m_user_data[0]);
	cover->SetMetaAlpha(0.0f, new Timer(700.0f), ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
			    NULL, NULL);
	ScePafWidget_5A9793B0(cover, 700.0f);

	if (m_pageTurn != NULL) {
		m_pageTurn->SetTimerListener(0x1000000, 2500.0f,
					     new ui::EventCBListener(onHintTimer, this));
	}
}

void FirstBootPageTransition::StopHintAnim()
{
	if (m_pageTurn == NULL)
		return;

	m_pageTurn->KillTimer(0x1000000);
	m_pageTurn->ScePafWidget_AD9098A3(math::v4(0.0f, 0.0f, 0.0f, 0.0f),
					  new Timer(1200.0f, 33),
					  ui::PageTurn::ANIM_TURN_OFFSET, 0.0f, 2, NULL,
					  NULL);

	ui::Widget *icon = m_arrow->GetChild(0);
	icon->SetMetaAlpha(0.0f, new Timer(100.0f), ui::Widget::ANIM_META_ALPHA, 2, 0.0f,
			   NULL, NULL);

	ui::Widget *chevronRoot = m_arrow->GetChild(1);
	chevronRoot->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(100.0f),
			      ui::Widget::ANIM_COLOR, 2, 0.0f, NULL, NULL);
	for (int32_t i = 0; i < static_cast<int32_t>(chevronRoot->m_children.size()); i++) {
		ui::Widget *child = chevronRoot->GetChild(i);
		if (child != NULL) {
			child->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(100.0f),
					ui::Widget::ANIM_COLOR, 2, 0.0f, NULL, NULL);
		}
	}
}

void FirstBootPageTransition::OnEvent(int32_t event)
{
	switch (event) {
	case 1:
		StopHintAnim();
		break;
	case 3:
		if (m_pageTurn != NULL) {
			m_pageTurn->KillTimer(0x1000000);
			m_pageTurn->SetTimerListener(
				0x1000000, 4000.0f,
				new ui::EventCBListener(onHintTimer, this));
		}
		break;
	case 4: {
		StopHintAnim();
		float time = ScePafWidget_F1176ACC(m_pageTurn,
						   static_cast<common::transition::Type>(255),
						   0.0f, false, false);
		ui::Widget *supplier =
			static_cast<ui::Widget *>(m_pageTurn->m_user_data[1]);
		if (supplier != NULL)
			supplier->DestroyWidget();
		ScePafWidget_5A9793B0(m_pageTurn, time);
		m_pageTurn = NULL;
		if (m_arrow != NULL) {
			ScePafWidget_5A9793B0(m_arrow, 100.0f);
			m_arrow = NULL;
		}
		if (m_callback != NULL)
			m_callback(22, m_userdata);
		break;
	}
	default:
		break;
	}
}

void FirstBootPageTransition::PlayHintAnim()
{
	if (m_arrow == NULL || m_pageTurn == NULL)
		return;

	m_pageTurn->ScePafWidget_AD9098A3(math::v4(-15.0f, -15.0f, 0.0f, 0.0f),
					  new Timer(300.0f),
					  ui::PageTurn::ANIM_TURN_OFFSET, 0.0f, 2, NULL,
					  NULL);
	m_pageTurn->ScePafWidget_AD9098A3(math::v4(-100.0f, -110.0f, 0.0f, 0.0f),
					  new Timer(300.0f),
					  ui::PageTurn::ANIM_TURN_OFFSET, 400.0f, 0, NULL,
					  NULL);
	m_pageTurn->ScePafWidget_AD9098A3(math::v4(0.0f, 0.0f, 0.0f, 0.0f),
					  new Timer(2000.0f, 33),
					  ui::PageTurn::ANIM_TURN_OFFSET, 0.0f, 0, NULL,
					  NULL);

	ui::Plane *icon = FIRSTBOOT_CHILD_PLANE(m_arrow, 0);
	icon->SetMetaAlpha(0.0f);
	icon->SetMetaAlpha(1.0f, new Timer(300.0f), ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
			   NULL, NULL);
	icon->SetMetaAlpha(1.0f, new Timer(400.0f), ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
			   NULL, NULL);
	icon->SetMetaAlpha(1.0f, new Timer(300.0f), ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
			   NULL, NULL);
	icon->SetMetaAlpha(0.0f, new Timer(100.0f), ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
			   NULL, NULL);

	icon->SetSize(math::v4(90.0f, 105.0f, 0.0f, 0.0f));
	icon->SetSize(math::v4(182.0f, 210.0f, 0.0f, 0.0f), new Timer(300.0f, 21),
		      ui::Widget::ANIM_SIZE, 2, 0.0f, NULL, NULL);
	icon->SetSize(math::v4(90.0f, 105.0f, 0.0f, 0.0f), new Timer(100.0f, 21),
		      ui::Widget::ANIM_SIZE, 0, 700.0f, NULL, NULL);

	icon->SetPos(math::v4(-60.0f, 100.0f, 0.0f, 0.0f));
	icon->SetPos(math::v4(0.0f, 100.0f, 0.0f, 0.0f), new Timer(300.0f, 21),
		     ui::Widget::ANIM_MOVE, 2, 0.0f, NULL, NULL);
	icon->SetPos(math::v4(130.0f, 100.0f, 0.0f, 0.0f), new Timer(300.0f),
		     ui::Widget::ANIM_MOVE, 0, 400.0f, NULL, NULL);
	icon->SetPos(math::v4(200.0f, 100.0f, 0.0f, 0.0f), new Timer(100.0f, 7),
		     ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	ui::Plane *chevron0 = FIRSTBOOT_CHILD_PLANE(m_arrow, 1);
	chevron0->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), new Timer(0.0f),
			 ui::Widget::ANIM_MOVE, 2, 0.0f, NULL, NULL);
	chevron0->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), new Timer(400.0f),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	chevron0->SetPos(math::v4(400.0f, 0.0f, 0.0f, 0.0f), new Timer(600.0f, 39),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	chevron0->SetPos(math::v4(400.0f, 0.0f, 0.0f, 0.0f), new Timer(600.0f),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	chevron0->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(0.0f),
			   ui::Widget::ANIM_COLOR, 2, 0.0f, NULL, NULL);
	chevron0->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(400.0f),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	chevron0->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.6f), new Timer(100.0f, 39),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	chevron0->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.6f), new Timer(400.0f),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	chevron0->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(300.0f, 39),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	chevron0->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(400.0f),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);

	ui::Plane *chevron1 = FIRSTBOOT_CHILD_PLANE(chevron0, 0);
	chevron1->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), new Timer(0.0f),
			 ui::Widget::ANIM_MOVE, 2, 0.0f, NULL, NULL);
	chevron1->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), new Timer(450.0f),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	chevron1->SetPos(math::v4(-80.0f, 0.0f, 0.0f, 0.0f), new Timer(200.0f, 39),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	chevron1->SetPos(math::v4(-80.0f, 0.0f, 0.0f, 0.0f), new Timer(200.0f),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	chevron1->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), new Timer(200.0f),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	chevron1->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), new Timer(550.0f),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	chevron1->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(0.0f),
			   ui::Widget::ANIM_COLOR, 2, 0.0f, NULL, NULL);
	chevron1->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(450.0f),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	chevron1->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.45f), new Timer(200.0f, 39),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	chevron1->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.45f), new Timer(200.0f),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	chevron1->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(200.0f, 39),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	chevron1->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(550.0f),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);

	ui::Plane *chevron2 = FIRSTBOOT_CHILD_PLANE(chevron0, 1);
	chevron2->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), new Timer(0.0f),
			 ui::Widget::ANIM_MOVE, 2, 0.0f, NULL, NULL);
	chevron2->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), new Timer(500.0f),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	chevron2->SetPos(math::v4(-160.0f, 0.0f, 0.0f, 0.0f), new Timer(200.0f, 39),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	chevron2->SetPos(math::v4(-160.0f, 0.0f, 0.0f, 0.0f), new Timer(150.0f),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	chevron2->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), new Timer(200.0f),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	chevron2->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), new Timer(550.0f),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	chevron2->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(0.0f),
			   ui::Widget::ANIM_COLOR, 2, 0.0f, NULL, NULL);
	chevron2->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(500.0f),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	chevron2->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.3f), new Timer(200.0f, 39),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	chevron2->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.3f), new Timer(150.0f),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	chevron2->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(200.0f, 39),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	chevron2->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(550.0f),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);

	ui::Plane *chevron3 = FIRSTBOOT_CHILD_PLANE(chevron0, 2);
	chevron3->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), new Timer(0.0f),
			 ui::Widget::ANIM_MOVE, 2, 0.0f, NULL, NULL);
	chevron3->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), new Timer(550.0f),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	chevron3->SetPos(math::v4(-240.0f, 0.0f, 0.0f, 0.0f), new Timer(200.0f, 39),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	chevron3->SetPos(math::v4(-240.0f, 0.0f, 0.0f, 0.0f), new Timer(100.0f),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	chevron3->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), new Timer(200.0f),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	chevron3->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), new Timer(550.0f),
			 ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	chevron3->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(0.0f),
			   ui::Widget::ANIM_COLOR, 2, 0.0f, NULL, NULL);
	chevron3->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(550.0f),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	chevron3->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.15f), new Timer(200.0f, 39),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	chevron3->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.15f), new Timer(100.0f),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	chevron3->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(200.0f, 39),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	chevron3->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), new Timer(550.0f),
			   ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
}

namespace {

void onPageTurnEvent(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	(void)event;
	ui::Widget *widget = static_cast<ui::Widget *>(handler);
	FirstBootPageTransition *transition =
		static_cast<FirstBootPageTransition *>(userdata);
	string name(widget->m_name.GetID());

	if (name == "pt") {
		switch (type) {
		case 0x10000003:
			transition->OnEvent(4);
			break;
		case 0x10000001:
			widget->KillAnim(ui::PageTurn::ANIM_TURN_OFFSET);
			break;
		case 0x1000B:
		case 0x1000E:
			transition->OnEvent(1);
			break;
		case 0x1000C:
			transition->OnEvent(3);
			break;
		default:
			break;
		}
	}
}

void onHintTimer(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	(void)type;
	(void)event;
	FirstBootPageTransition *transition =
		static_cast<FirstBootPageTransition *>(userdata);
	transition->PlayHintAnim();
	handler->SetTimerListener(0x1000000, 2500.0f,
				  new ui::EventCBListener(onHintTimer, transition));
}

} /* namespace */
