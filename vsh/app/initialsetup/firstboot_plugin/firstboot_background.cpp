/*
 * The first-boot plugin's background: the plane its pages fade over.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <plugin.h>
#include <timer/timer.h>
#include <widget/core/animlistener.h>
#include <widget/core/widget.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include "../initialsetup_plugin/initialsetup_plugin.h"
#include "firstboot_internal.h"

using namespace paf;

namespace {

void onBackgroundAnimFinished(Timer *timer, ui::AnimListener *listener, void *target,
			      void *userdata, void *extra);

} /* namespace */

FirstBootBackground::FirstBootBackground()
	: m_callback(NULL), m_userdata(NULL), m_bg(NULL)
{
}

FirstBootBackground::~FirstBootBackground()
{
}

void FirstBootBackground::Create(ui::Scene *scene)
{
	Plugin::Find("firstboot_plugin");
	math::v4 size = *scene->GetSize(0);
	m_bg = new ui::Plane(scene, NULL);
	m_bg->m_name.SetID("bg");
	m_bg->SetSize(size);
	m_bg->SetColor(math::v4(0.0f, 0.0f, 0.0f, 1.0f));
	m_bg->SetParent(m_bg->m_parent, NULL, 5);
	m_bg->m_hit_detect_mode = 3;
	m_bg->m_hit_detect_b_mode = 3;
	m_bg->SetMetaAlpha(0.0f);
}

void FirstBootBackground::SetAlpha(float alpha)
{
	m_bg->SetMetaAlpha(alpha);
}

void FirstBootBackground::Show(int32_t event, float alpha, float delay, float duration,
			       float finishDuration)
{
	m_bg->m_user_data[0] = reinterpret_cast<void *>(static_cast<intptr_t>(event));
	m_bg->SetMetaAlpha(alpha, new Timer(duration), ui::Widget::ANIM_META_ALPHA, 0, delay,
			   NULL, NULL);
	m_bg->SetMetaAlpha(alpha, new Timer(finishDuration), ui::Widget::ANIM_META_ALPHA, 0,
			   0.0f, onBackgroundAnimFinished, this);
}

void FirstBootBackground::Restore(int32_t event, float duration)
{
	float previous = m_bg->m_meta_alpha;
	m_bg->m_user_data[0] = reinterpret_cast<void *>(static_cast<intptr_t>(event));
	m_bg->SetMetaAlpha(previous, new Timer(duration), ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
			   onBackgroundAnimFinished, this);
}

namespace {

void onBackgroundAnimFinished(Timer *timer, ui::AnimListener *listener, void *target,
			      void *userdata, void *extra)
{
	(void)timer;
	(void)listener;
	(void)extra;
	ui::Widget *widget = static_cast<ui::Widget *>(target);
	FirstBootBackground *background = static_cast<FirstBootBackground *>(userdata);
	string name(widget->m_name.GetID());

	if (name == "bg" && background->m_callback != NULL) {
		int32_t event = static_cast<int32_t>(
			reinterpret_cast<intptr_t>(widget->m_user_data[0]));
		background->m_callback(event, background->m_userdata);
	}
}

} /* namespace */
