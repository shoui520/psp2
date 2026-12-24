/*
 * TimeView (time_view.h).
 */
#include <stddef.h>
#include <std/new>
#include <widget/w_plane.h>
#include "time_view.h"

using namespace paf;

#define ID_TEMPLATE		0xF20736FE
#define ID_BASE			0x1A43359D
#define ID_PANEL		0x44E2097A
#define ID_SETTING		0x613325B9
#define ID_MSG_TITLE		0xD13E80E5	/* "Play Duration" */

TimeView::TimeView(Plugin *plugin) : AppView(plugin), m_reserved(), m_plane(NULL)
{
}

TimeView::~TimeView()
{
}

void TimeView::Create(ui::Widget *root)
{
	if (root == NULL)
		return;
	AppView::Create(root);
	if (m_base == NULL) {
		m_plugin->TemplateOpen(root, IDParam((uint32_t)ID_TEMPLATE),
				       Plugin::TemplateOpenParam());
		m_base = APP_FIND_CHILD(root, ui::Plane, ID_BASE);
		if (m_base != NULL)
			m_base->FindChild(IDParam((uint32_t)APP_ID_CLIPPER), 0)->m_clip_children = true;
		m_panel = root->FindChild(IDParam((uint32_t)ID_PANEL), 0);
	} else {
		m_plane->Show(0xff, NULL, NULL, 0.0f);
	}
	if (m_base != NULL)
		ScePafWidget_42C5A4D4(m_base, 0, 0);

	TimeSettingParam param;

	param.plugin = m_plugin;
	param.time = SettingTime(0, 0);
	param.parent = m_base->FindChild(IDParam((uint32_t)ID_SETTING), 0);
	m_setting = common::SharedPtr<TimeSettingView>(new TimeSettingView());
	m_setting->Build(param);
	CreateHeader(m_base, IDParam((uint32_t)ID_MSG_TITLE));
	CreateFooter(m_base);
}

void TimeView::Destroy()
{
	if (m_setting.get() != NULL) {
		m_setting->Cancel();
		m_setting.reset();
	}
	AppView::Destroy();
}

void TimeView::OnCancel()
{
	Notify(APP_VIEW_EVENT_CANCEL, NULL);
}

void TimeView::OnOk()
{
	SettingTime time;

	m_setting->GetTime(&time);

	TimeViewResult result = { time.hour, time.minute };

	Notify(APP_VIEW_EVENT_OK, &result);
}

void TimeView::SetTime(int16_t hours, int16_t minutes)
{
	if (m_setting.get() != NULL)
		m_setting->SetTime(SettingTime(hours, minutes));
}
