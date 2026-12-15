/*
 * tel_init_gui_page_base.cpp: TelInitGuiPageBase
 * (3.650.011-CEX: 0x81005914..0x81005b07).
 */
#include <stddef.h>
#include <stdint.h>
#include "src/tel_init_gui.h"

using namespace telephony;
using namespace telephony::initial_check;

paf::Plugin *TelInitGuiPageBase::s_plugin = NULL;
paf::vector<TelInitGuiPageBase::PageEntry> TelInitGuiPageBase::s_pages;

TelephonyResult TelInitGuiPageBase::Prepare(paf::Plugin *plugin)
{
	TelephonyResult ret;

	s_plugin = plugin;
	return ret;
}

TelephonyResult TelInitGuiPageBase::Terminate()
{
	TelephonyResult ret;

	s_pages.clear();
	s_plugin = NULL;
	return ret;
}

paf::Plugin *TelInitGuiPageBase::GetPlugin()
{
	return s_plugin;
}

void TelInitGuiPageBase::OnInitEvent(int32_t type, paf::ui::Handler *self,
				     paf::ui::Event *event, void *userdata)
{
	OnInit(type, self, event, userdata);
}

void TelInitGuiPageBase::OnInit(int32_t type, paf::ui::Handler *self,
				paf::ui::Event *event, void *userdata)
{
	(void)type;
	(void)self;
	(void)event;
	(void)userdata;
}

void TelInitGuiPageBase::OnCancelEvent(int32_t type, paf::ui::Handler *self,
				       paf::ui::Event *event, void *userdata)
{
	(void)type;
	(void)self;
	(void)event;
	(void)userdata;
}

void TelInitGuiPageBase::OnActivateEvent(int32_t type, paf::ui::Handler *self,
					 paf::ui::Event *event, void *userdata)
{
	(void)type;
	(void)self;
	(void)event;
	(void)userdata;
}

void TelInitGuiPageBase::OnWidgetEvent(int32_t type, paf::ui::Handler *self,
				       paf::ui::Event *event, void *userdata)
{
	(void)type;
	(void)self;
	(void)event;
	(void)userdata;
}

void TelInitGuiPageBase::AddEventListener(paf::ui::Widget *parent, paf::IDParam id,
					  int32_t eventType, void *userdata)
{
	if (parent != NULL) {
		paf::ui::Widget *child = parent->FindChild(id, 0);

		if (child != NULL)
			child->AddEventCallback(eventType, OnWidgetEventCallback, userdata);
	}
}

void TelInitGuiPageBase::DeleteEventListener(paf::ui::Widget *parent, paf::IDParam id,
					     int32_t eventType)
{
	if (parent != NULL) {
		paf::ui::Widget *child = parent->FindChild(id, 0);

		if (child != NULL)
			child->DeleteEventCallback(eventType, OnWidgetEventCallback, NULL);
	}
}

void TelInitGuiPageBase::OnInitEventCallback(int32_t type, paf::ui::Handler *self,
					     paf::ui::Event *event, void *userdata)
{
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	uint32_t sceneId = w->m_scene->m_name.GetIDHash();

	for (paf::vector<PageEntry>::iterator it = s_pages.begin(); it != s_pages.end(); ++it) {
		if (it->m_sceneId == sceneId) {
			it->m_page->OnInitEvent(type, self, event, userdata);
			return;
		}
	}
}

void TelInitGuiPageBase::OnCancelEventCallback(int32_t type, paf::ui::Handler *self,
					       paf::ui::Event *event, void *userdata)
{
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	uint32_t sceneId = w->m_scene->m_name.GetIDHash();

	for (paf::vector<PageEntry>::iterator it = s_pages.begin(); it != s_pages.end(); ++it) {
		if (it->m_sceneId == sceneId) {
			it->m_page->OnCancelEvent(type, self, event, userdata);
			return;
		}
	}
}

void TelInitGuiPageBase::OnWidgetEventCallback(int32_t type, paf::ui::Handler *self,
					       paf::ui::Event *event, void *userdata)
{
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	uint32_t sceneId = w->m_scene->m_name.GetIDHash();

	for (paf::vector<PageEntry>::iterator it = s_pages.begin(); it != s_pages.end(); ++it) {
		if (it->m_sceneId == sceneId) {
			it->m_page->OnWidgetEvent(type, self, event, userdata);
			return;
		}
	}
}
