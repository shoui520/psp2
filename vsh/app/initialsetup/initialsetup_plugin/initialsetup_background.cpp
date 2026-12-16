/*
 * initialsetup_background: animated 3D Earth background widget for initialsetup_plugin
 * (0x810218b8..0x810226e4).
 */
#include "initialsetup_plugin.h"

#include <common/main_thread_call_list.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/drawobj/earth_obj.h>
#include <graphics/drawobj/effect_path.h>
#include <timer/timer.h>
#include <widget/core/widget.h>
#include <widget/w_plane.h>

InitialSetupBackground::InitialSetupBackground()
	: m_widget(NULL), m_rotSpeed(0.0f), m_rotTimer(NULL), m_yDir(1.0f), m_yTimer(NULL),
	  m_zDir(1.0f), m_zTimer(NULL), m_xSpeed(0.0f), m_xTimer(NULL), m_yOffset(0.0f),
	  m_yAccel(0.0f)
{
}

InitialSetupBackground::~InitialSetupBackground()
{
	delete m_rotTimer;
	delete m_yTimer;
	delete m_zTimer;
	delete m_xTimer;
}

void InitialSetupBackground::AttachPlane(paf::ui::Plane *plane)
{
	m_widget = new paf::ui::Widget(plane, NULL);

	paf::common::SharedPtr<paf::graph::EarthObj> earth(
		new paf::graph::EarthObj(paf::graph::EarthObj::s_default_style));
	m_widget->AddDrawObj(paf::ui::Widget::DrawObjEntry(earth, 7), false);

	paf::graph::EarthObj::SetMode(1, 0.0f);

	m_widget->SetPos(paf::math::v4(300.0f, 56.0f, -10.0f, 0.0f));
	m_widget->SetSize(paf::math::v4(432.0f, 432.0f, 432.0f, 0.0f));

	m_yTimer = new paf::Timer(4000.0f, paf::Timer::FUNC_CUBIC_INOUT, paf::Timer::REPEAT_LOOP);
	m_zTimer = new paf::Timer(6000.0f, paf::Timer::FUNC_CUBIC_INOUT, paf::Timer::REPEAT_LOOP);

	paf::common::MainThreadCallList::Register(OnTickCallback, this);
}

void InitialSetupBackground::Stop()
{
	paf::common::MainThreadCallList::Unregister(OnTickCallback, this);
	m_widget->DestroyWidget();
	m_widget = NULL;
}

void InitialSetupBackground::StartMoveBack()
{
	delete m_rotTimer;
	m_rotSpeed = 3.1415927f;
	m_rotTimer = new paf::Timer(1200.0f, paf::Timer::FUNC_EXPO_OUT);

	delete m_xTimer;
	if (m_widget->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x() < 300.0f) {
		m_xSpeed = ((((300.0f - m_widget->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x()) *
			      0.3f) /
			     1200.0f) *
			    1000.0f) *
			   2.0f;
		m_xTimer = new paf::Timer(1200.0f, paf::Timer::FUNC_QUAD_OUT);
	} else {
		m_xSpeed = 0.0f;
		m_xTimer = NULL;
	}
	m_yAccel = 16.666668f;
}

void InitialSetupBackground::StartMoveForward()
{
	delete m_rotTimer;
	m_rotSpeed = -3.1415927f;
	m_rotTimer = new paf::Timer(1800.0f, paf::Timer::FUNC_EXPO_OUT);

	delete m_xTimer;
	m_xSpeed = (((m_widget->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x() * -0.5f) /
		     1800.0f) *
		    1000.0f) *
		   2.0f;
	m_xTimer = new paf::Timer(1800.0f, paf::Timer::FUNC_QUAD_OUT);
	m_yAccel = -11.111112f;
}

void InitialSetupBackground::SetDirection(int32_t direction)
{
	if (m_widget == NULL)
		return;

	switch (direction) {
	case 1:
		StartMoveForward();
		break;
	case 2:
		StartMoveBack();
		break;
	default:
		break;
	}
}

void InitialSetupBackground::UpdateZ()
{
	if (m_zTimer == NULL)
		return;

	float t = m_zTimer->DoTick();
	if (m_zDir < 0.0f) {
		t = 1.0f - t;
		if (t < 0.0f)
			t = 0.0f;
	}

	paf::math::v4 pos = m_widget->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	pos.set_z((t - 0.5f) * 20.0f + -10.0f);
	m_widget->SetPos(pos);

	if (m_zTimer->IsFinished())
		m_zDir = -m_zDir;
}

void InitialSetupBackground::UpdateY()
{
	if (m_yTimer == NULL)
		return;

	float t = m_yTimer->DoTick();
	if (m_yDir < 0.0f) {
		t = 1.0f - t;
		if (t < 0.0f)
			t = 0.0f;
	}

	paf::math::v4 pos = m_widget->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	pos.set_y(((t - 0.5f) * 10.0f + 56.0f) + m_yOffset);
	m_widget->SetPos(pos);

	if (m_yTimer->IsFinished())
		m_yDir = -m_yDir;
}

void InitialSetupBackground::UpdateX()
{
	float x = m_widget->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x();
	float speed = 0.0f;
	float factor = 0.0f;

	if (m_xTimer != NULL) {
		float t = m_xTimer->DoTick();
		factor = 1.0f - t;
		if (factor < 0.0f)
			factor = 0.0f;
		speed = m_xSpeed * factor;
		if (m_xTimer->IsFinished()) {
			delete m_xTimer;
			m_xSpeed = 0.0f;
			m_xTimer = NULL;
		}
	}

	if (speed >= 0.0f) {
		float nextX = x + (speed + 20.0f) * paf::Timer::s_tick_unit;
		if (x < 300.0f) {
			paf::math::v4 pos = m_widget->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_x(nextX);
			m_widget->SetPos(pos);
		}
	} else {
		paf::math::v4 pos = m_widget->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(x + paf::Timer::s_tick_unit * speed);
		m_widget->SetPos(pos);
	}

	float ySpeed = m_yAccel * factor;
	if (ySpeed != 0.0f) {
		m_yOffset += paf::Timer::s_tick_unit * ySpeed;
	} else if (m_yOffset < 0.0f) {
		m_yOffset += paf::Timer::s_tick_unit * 2.5f;
	} else if (m_yOffset > 0.0f) {
		m_yOffset -= paf::Timer::s_tick_unit * 2.5f;
	}
}

void InitialSetupBackground::UpdateRot()
{
	float rotY = m_widget->GetRot(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), 0).extract_y();
	float speed = 0.0f;

	if (m_rotTimer != NULL) {
		float t = m_rotTimer->DoTick();
		float factor = 1.0f - t;
		if (factor < 0.0f)
			factor = 0.0f;
		speed = m_rotSpeed * factor;
		if (m_rotTimer->IsFinished()) {
			delete m_rotTimer;
			m_rotSpeed = 0.0f;
			m_rotTimer = NULL;
		}
	}

	float delta = (speed >= 0.0f) ? (speed + 0.10471976f) * paf::Timer::s_tick_unit
				      : speed * paf::Timer::s_tick_unit;
	m_widget->SetRot(paf::math::v4(0.0f, rotY + delta, 0.0f, 0.0f), 0, NULL, 0x10006, 0, 0.0f,
			 NULL, NULL);
}

void InitialSetupBackground::OnTickCallback(void *userdata)
{
	InitialSetupBackground *self = static_cast<InitialSetupBackground *>(userdata);
	self->UpdateRot();
	self->UpdateX();
	self->UpdateY();
	self->UpdateZ();
}
