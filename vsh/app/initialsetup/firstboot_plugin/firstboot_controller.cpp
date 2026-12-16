/*
 * SceFirstBootController: waits for an active controller on PS TV (Dolce) while cycling
 * through localized controller pairing guide texts.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/stdio.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <plugin.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include "../initialsetup_plugin/initialsetup_plugin.h"

using namespace paf;

extern "C" {
int vshCtrlGetActiveControllerPort(void);
}

namespace {

struct ControllerGuideEntry {
	int32_t language;
	uint32_t textHash;
};

const ControllerGuideEntry kControllerGuideTable[20] = {
	{ 0x0E, 0x9266843Bu },
	{ 0x04, 0xE95465FEu },
	{ 0x12, 0x170DD1CBu },
	{ 0x01, 0xF7B83340u },
	{ 0x03, 0xF7F7B3F2u },
	{ 0x02, 0x49FF0B5Fu },
	{ 0x05, 0xD52DCE59u },
	{ 0x06, 0x7D5E7399u },
	{ 0x0F, 0xA33E9D48u },
	{ 0x10, 0x6B0857B6u },
	{ 0x11, 0x144EFD6Du },
	{ 0x07, 0xC7CBC6FCu },
	{ 0x08, 0x7983C341u },
	{ 0x0C, 0x6FCC2B23u },
	{ 0x0D, 0xBAEFB896u },
	{ 0x13, 0x53FEF4C8u },
	{ 0x00, 0xE2D82094u },
	{ 0x09, 0xA4C8E278u },
	{ 0x0B, 0x8D81A833u },
	{ 0x0A, 0x4F23B1B8u },
};

void onGuideTimer(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata);
void onControllerEnding(void *userdata);
void onPageClosed(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata);
void onControllerCancel(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata);

} /* namespace */

class FirstBootControllerJob : public job::JobItem {
public:
	explicit FirstBootControllerJob(SceFirstBootController *owner)
		: JobItem("SceFirstBootControllerJob", NULL), m_owner(owner)
	{
	}
	virtual ~FirstBootControllerJob();
	virtual int Run();
	virtual void Finish(int result);

private:
	SceFirstBootController *m_owner;
};

FirstBootControllerJob::~FirstBootControllerJob()
{
}

int FirstBootControllerJob::Run()
{
	thread::Sleep(1000);
	do {
		if (IsCanceled())
			break;
		thread::Sleep(100);
	} while (vshCtrlGetActiveControllerPort() == 0);
	return 0;
}

void FirstBootControllerJob::Finish(int result)
{
	(void)result;
	if (!IsCanceled())
		m_owner->OnEvent(1);
}

namespace {

void onGuideTimer(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	(void)type;
	(void)handler;
	(void)event;
	static_cast<SceFirstBootController *>(userdata)->SwitchGuide();
}

void onControllerEnding(void *userdata)
{
	static_cast<SceFirstBootController *>(userdata)->OnEvent(2);
}

void onPageClosed(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	(void)type;
	(void)handler;
	(void)event;
	static_cast<SceFirstBootController *>(userdata)->OnEvent(2);
}

void onControllerCancel(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	(void)type;
	(void)handler;
	(void)event;
	SceFirstBootController *controller = static_cast<SceFirstBootController *>(userdata);
	controller->m_queue->CancelAllItems();
	controller->OnEvent(1);
}

} /* namespace */

SceFirstBootController::SceFirstBootController()
	: m_callback(NULL),
	  m_userdata(NULL),
	  m_scene(NULL),
	  m_currentGuide(-1)
{
	job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = 0x10000104;
	opt.stackSize = 0x4000;
	m_queue = new job::JobQueue("SceFirstBootController", &opt);
}

SceFirstBootController::~SceFirstBootController()
{
	if (m_queue != NULL)
		delete m_queue;
}

void SceFirstBootController::SwitchGuide()
{
	if (m_currentGuide != -1) {
		ui::Widget *prev = m_guides.at(static_cast<uint32_t>(m_currentGuide));
		prev->SetMetaAlpha(0.0f, new Timer(400.0f), ui::Widget::ANIM_META_ALPHA, 0,
				   0.0f, NULL, NULL);
	}
	m_currentGuide++;
	if (static_cast<uint32_t>(m_currentGuide) >= m_guides.size())
		m_currentGuide = 0;
	ui::Widget *next = m_guides.at(static_cast<uint32_t>(m_currentGuide));
	next->SetMetaAlpha(1.0f, new Timer(400.0f), ui::Widget::ANIM_META_ALPHA, 0,
			   100.0f, NULL, NULL);
}

void SceFirstBootController::BuildGuides()
{
	Plugin *plugin = Plugin::Find("firstboot_plugin");
	m_guides.clear();

	ui::Widget *guide = NULL;
	int32_t slot = 0;
	for (uint32_t i = 0; i < m_guideTextIds.size(); i++) {
		if (slot == 0) {
			plugin->TemplateOpen(m_scene, IDParam(0x4F0EE950u),
					     Plugin::TemplateOpenParam());
			guide = m_scene->FindChild(IDParam(0x4956FADDu), 0);
			char nameBuf[16];
			sce_paf_snprintf(nameBuf, sizeof(nameBuf), "guide%d",
					 static_cast<int32_t>(m_guides.size()));
			guide->m_name.SetID(nameBuf);
			guide->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0,
					    0.0f, NULL, NULL);
			m_guides.push_back(guide);
		}
		char textName[16];
		sce_paf_snprintf(textName, sizeof(textName), "guide_text%d", slot);
		ui::Text *text = NULL;
		if (guide->FindChild(IDParam(textName), 0) != NULL &&
		    guide->FindChild(IDParam(textName), 0)->IsInherit(ui::Text::TypeName())) {
			text = static_cast<ui::Text *>(guide->FindChild(IDParam(textName), 0));
		}
		wstring str(plugin->GetString(IDParam(m_guideTextIds.at(i))));
		text->SetString(str);
		slot++;
		if (slot >= 4)
			slot = 0;
	}

	m_currentGuide = -1;
	m_scene->SetTimerListener(0x2000000, 5000.0f,
				  new ui::EventCBListener(onGuideTimer, this));
	SwitchGuide();
}

void SceFirstBootController::BuildGuideTextIds()
{
	m_guideTextIds.clear();
	int32_t defaultLang = getDefaultSystemLanguage();
	for (int32_t i = 0; i < 20; i++) {
		if (kControllerGuideTable[i].language == defaultLang) {
			m_guideTextIds.push_back(kControllerGuideTable[i].textHash);
			break;
		}
	}
	for (int32_t i = 0; i < 20; i++) {
		if (kControllerGuideTable[i].language != defaultLang)
			m_guideTextIds.push_back(kControllerGuideTable[i].textHash);
	}
}

void SceFirstBootController::Start()
{
	if (vshCtrlGetActiveControllerPort() != 0) {
		thread::CallQueue::main_thread_callqueue.Enqueue(
			"SceFirstBootControllerEnding", onControllerEnding, this);
		return;
	}

	BuildGuideTextIds();
	Plugin *plugin = Plugin::Find("firstboot_plugin");
	Plugin::PageOpenParam openParam;
	openParam.option = Plugin::PageOption_Create;
	openParam.fade = true;
	openParam.fade_time_ms = 200.0f;
	openParam.transition_type = Plugin::TransitionType_None;
	m_scene = plugin->PageOpen(IDParam("Controller"), openParam);
	plugin->TemplateOpen(m_scene, IDParam(0x6FF8C7D6u), Plugin::TemplateOpenParam());
	BuildGuides();
	ScePafWidget_21125870(m_scene, 16);
	m_scene->AddEventListener(0x10001, new ui::EventCBListener(onControllerCancel, this),
				  false);
	m_scene->AddEventListener(0x100002, new ui::EventCBListener(onPageClosed, this), false);
	common::SharedPtr<job::JobItem> item(new FirstBootControllerJob(this));
	m_queue->Enqueue(item);
}

void SceFirstBootController::OnEvent(int32_t event)
{
	switch (event) {
	case 1: {
		Plugin::PageCloseParam closeParam;
		closeParam.fade = true;
		closeParam.fade_time_ms = 200.0f;
		closeParam.transition_type = Plugin::TransitionType_None;
		Plugin::Find("firstboot_plugin")->PageClose(m_scene->m_name, closeParam);
		break;
	}
	case 2:
		if (m_callback != NULL)
			m_callback(81, m_userdata);
		break;
	default:
		break;
	}
}
