/*
 * The first-boot plugin's system language selection page.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <framework.h>
#include <plugin.h>
#include <inputdevice/pad.h>
#include <job/job.h>
#include <common/shared_ptr.h>
#include <timer/timer.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include "../initialsetup_plugin/initialsetup_plugin.h"
#include "firstboot_internal.h"

using namespace paf;

#define FIRSTBOOT_FIND_CHILD_OF_TYPE(parent, hash, type)                                   \
	((parent)->FindChild(paf::IDParam(hash), 0) != NULL &&                             \
	 (parent)->FindChild(paf::IDParam(hash), 0)->IsInherit(type::TypeName()) ?         \
		 static_cast<type *>((parent)->FindChild(paf::IDParam(hash), 0)) :         \
		 NULL)

namespace {

void onDecide(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata);
void onPageClosed(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata);

} /* namespace */

FirstBootSystemLanguage::FirstBootSystemLanguage()
	: FirstBootPageBase("systemlang"),
	  m_callback(NULL),
	  m_userdata(NULL),
	  m_scene(NULL),
	  m_view(new SystemLanguageView(this)),
	  m_model(new SystemLanguageModel()),
	  m_selected(-1)
{
}

/*
 * Sony emits the deleting destructor as a copy of the complete one, which SNC only does
 * when the destructor body fits its caller inline budget.
 */
#pragma control %push autoinlinesize=40
FirstBootSystemLanguage::~FirstBootSystemLanguage()
{
	if (m_view != NULL)
		delete m_view;
	if (m_model != NULL)
		delete m_model;
}
#pragma control %pop autoinlinesize

class SceFirstBootSystemLanguageJob : public job::JobItem {
public:
	SceFirstBootSystemLanguageJob(FirstBootSystemLanguage *owner, int32_t state)
		: JobItem("SceFirstBootSystemLanguageJob", NULL), m_owner(owner), m_state(state)
	{
	}
	virtual ~SceFirstBootSystemLanguageJob();
	virtual int Run();
	virtual void Finish(int result);

	FirstBootSystemLanguage *m_owner;
	int32_t m_state;
};

void FirstBootSystemLanguage::OpenPage()
{
	Plugin *plugin = Plugin::Find("firstboot_plugin");
	Plugin::PageOpenParam openParam;
	openParam.option = Plugin::PageOption_Create;
	openParam.fade = true;
	openParam.fade_time_ms = 200.0f;
	openParam.transition_type = Plugin::TransitionType_None;
	m_scene = plugin->PageOpen(IDParam("SystemLanguage"), openParam);
	plugin->TemplateOpen(m_scene, IDParam(0xA37E6A3Cu), Plugin::TemplateOpenParam());
	ui::Plane *listPlane = FIRSTBOOT_FIND_CHILD_OF_TYPE(m_scene, 0xBE11B28Cu, ui::Plane);
	m_view->m_darkTheme = false;
	int32_t count = m_model->GetCount();
	float height = m_model->GetHeight();
	m_view->Build(listPlane, count, 0, height);
	ui::Plane *guidePlane = FIRSTBOOT_FIND_CHILD_OF_TYPE(m_scene, 0x4CE6F885u, ui::Plane);
	if (ScePafMisc_9CB5D72E() != 0) {
		guidePlane->SetTexture(plugin->GetTexture(IDParam(0x227E56EDu)));
	} else {
		guidePlane->SetTexture(plugin->GetTexture(IDParam(0x9FC19CE1u)));
	}
	ui::Button *decideButton =
		FIRSTBOOT_FIND_CHILD_OF_TYPE(m_scene, 0x709C87BEu, ui::Button);
	decideButton->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				       new ui::EventCBListener(onDecide, this), false);
	m_scene->AddEventListener(ui::Handler::CB_STATE_TERM,
				  new ui::EventCBListener(onPageClosed, this), false);
	common::SharedPtr<job::JobItem> item(new SceFirstBootSystemLanguageJob(this, 0));
	job::JobQueue::default_queue->Enqueue(item);
}

const wchar_t *FirstBootSystemLanguage::GetLanguageString(int32_t index)
{
	return m_model->GetLanguageString(index);
}

void FirstBootSystemLanguage::UpdateUI()
{
	Plugin *plugin = Plugin::Find("firstboot_plugin");
	Locale locale = m_model->GetLocale(m_selected);
	Plugin::SetLocaleAll(locale);
	Framework::Instance()->SetLocale(locale);
	ui::Text *title = FIRSTBOOT_FIND_CHILD_OF_TYPE(m_scene, 0x30919161u, ui::Text);
	title->SetString(wstring(plugin->GetString(IDParam(0x693724D1u))));
	ui::Button *nextButton =
		FIRSTBOOT_FIND_CHILD_OF_TYPE(m_scene, 0x709C87BEu, ui::Button);
	nextButton->SetString(wstring(plugin->GetString(IDParam(0x1EFC6CBEu))));
	ui::Text *guide = FIRSTBOOT_FIND_CHILD_OF_TYPE(m_scene, 0x9EB3BE0Eu, ui::Text);
	guide->SetString(wstring(plugin->GetString(IDParam(0xB7F752B8u))));
}

void FirstBootSystemLanguage::SelectLanguage(int32_t index)
{
	m_selected = index;
	UpdateUI();
	(void)Plugin::Find("firstboot_plugin");
	ui::Button *decideButton =
		FIRSTBOOT_FIND_CHILD_OF_TYPE(m_scene, 0x709C87BEu, ui::Button);
	decideButton->SetFocus(NULL);
}

void FirstBootSystemLanguage::Finish()
{
	common::SharedPtr<job::JobItem> item(new SceFirstBootSystemLanguageJob(this, 1));
	job::JobQueue::default_queue->Enqueue(item);
	Plugin::PageCloseParam closeParam;
	closeParam.fade = true;
	closeParam.fade_time_ms = 200.0f;
	closeParam.transition_type = Plugin::TransitionType_None;
	Plugin *plugin = Plugin::Find("firstboot_plugin");
	plugin->PageClose(m_scene->m_name, closeParam);
}

void FirstBootSystemLanguage::OnEvent(int32_t event)
{
	switch (event) {
	case 1:
		Finish();
		break;
	case 2:
		if (m_callback != NULL)
			m_callback(91, m_userdata);
		break;
	case 3:
		m_view->Select(m_selected);
		break;
	default:
		break;
	}
}

namespace {

void onDecide(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	(void)type;
	(void)handler;
	(void)event;
	static_cast<FirstBootSystemLanguage *>(userdata)->OnEvent(1);
}

void onPageClosed(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	(void)type;
	(void)handler;
	(void)event;
	static_cast<FirstBootSystemLanguage *>(userdata)->OnEvent(2);
}

} /* namespace */

SceFirstBootSystemLanguageJob::~SceFirstBootSystemLanguageJob()
{
}

int SceFirstBootSystemLanguageJob::Run()
{
	switch (m_state) {
	case 0: {
		FirstBootSystemLanguage *owner = m_owner;
		owner->m_selected = owner->m_model->GetSystemLanguageIndex();
		break;
	}
	case 1: {
		FirstBootSystemLanguage *owner = m_owner;
		owner->m_model->SetLanguage(owner->m_selected);
		owner->m_model->ApplyImeLanguage(owner->m_selected);
		break;
	}
	default:
		break;
	}
	return 0;
}

void SceFirstBootSystemLanguageJob::Finish(int result)
{
	(void)result;
	if (IsCanceled())
		return;
	switch (m_state) {
	case 0:
		m_owner->OnEvent(3);
		break;
	case 1:
		m_owner->OnEvent(4);
		break;
	default:
		break;
	}
}
