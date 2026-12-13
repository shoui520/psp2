/*
 * tel_reg_gui_page_base.cpp: TelRegGuiPageBase (3.650.011-CEX: 0x81001C2C..0x81003153).
 */
#include <stddef.h>
#include <framework.h>
#include <graphics/drawobj/effect_path.h>
#include <plugin.h>
#include <inputdevice/inputlistener.h>
#include <widget/core/environment.h>
#include <widget/core/uiinputlistener.h>
#include <job/job.h>
#include <timer/timer.h>
#include <widget/w_busyindicator.h>
#include <widget/w_scene.h>
#include "../common/tel_reg_job_queue.h"
#include "tel_reg_gui_page_base.h"
#include "tel_reg_gui_page_transition.h"

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the busy indicator over the top page, the template it opens from and where it sits */
const uint32_t kBusyIndicatorId = 0xBE848C5F;
const uint32_t kBusyIndicatorTemplateId = 0xB4E28291;
const float kBusyIndicatorX = 410.0f;
const float kBusyIndicatorY = 200.0f;

/* the draw priority the pages open at, and how long a page fades in outside the initial setup */
const int32_t kPageDrawPriority = 119;
const float kPageFadeTime = 200.0f;

/* AddJob's and CancelJob's errors */
const int32_t kErrorJobExists = -2136014816;	/* 0x80AF0020 */
const int32_t kErrorJobNotAdded = -2136014814;	/* 0x80AF0022 */
const int32_t kErrorJobNotFound = -2136014811;	/* 0x80AF0025 */

} /* namespace */

/* a page's job, run on the plugin's job queue under the page's job lock (Sony's name, misspelt) */
class IntenralDelegateJobItem : public paf::job::JobItem {
public:
	IntenralDelegateJobItem(TelRegGuiPageBase *page, uint32_t jobId)
		: paf::job::JobItem("IntenralDelegateJobItem", NULL), m_page(page), m_jobId(jobId)
	{
	}

	virtual ~IntenralDelegateJobItem()
	{
	}

	virtual int Run()
	{
		TelRegGuiPageBase *page = m_page;
		paf::thread::Mutex *mutex = &page->m_jobMutex;
		uint32_t jobId = m_jobId;
		int ret;

		mutex->Lock();
		ret = page->RunJob(jobId);
		mutex->Unlock();
		return ret;
	}

	virtual void Finish(int result)
	{
		m_page->FinishJob(result, m_jobId);
	}

	TelRegGuiPageBase *m_page;
	uint32_t m_jobId;
};

/* hands the analog sticks' input to the open pages that take it (name ours) */
class TelRegGuiInputListener : public paf::ui::UIInputGestureListener {
public:
	TelRegGuiInputListener(paf::ui::Environment *env) : paf::ui::UIInputGestureListener(env)
	{
		m_type = paf::inputdevice::DEVICE_TYPE_ANALOG;
	}

	virtual ~TelRegGuiInputListener()
	{
	}

	virtual void OnUpdate(const paf::inputdevice::Data *data);
};

/* 0x81001C2C */
void TelRegGuiInputListener::OnUpdate(const paf::inputdevice::Data *data)
{
	paf::vector<TelRegGuiPageBase::PageEntry> &pages = TelRegGuiPageBase::s_pages;

	for (paf::vector<TelRegGuiPageBase::PageEntry>::iterator it = pages.begin();
	     it != pages.end(); ++it) {
		if (it->m_page->m_analogInput)
			it->m_page->OnAnalogInput(data);
	}
}

/* 0x81001C7E */
TelRegGuiPageBase::TelRegGuiPageBase()
	: m_jobMutex("SceTelRegGuiPageBaseJobMutex", 0), m_analogInput(false)
{
}

/* 0x81001CDA */
paf::Plugin *TelRegGuiPageBase::GetPlugin()
{
	return s_plugin;
}

paf::Plugin *TelRegGuiPageBase::s_plugin = NULL;
paf::vector<TelRegGuiPageBase::PageEntry> TelRegGuiPageBase::s_pages(
	(paf::allocator<TelRegGuiPageBase::PageEntry>()));
TelRegGuiPageTransition TelRegGuiPageBase::s_transition;
bool TelRegGuiPageBase::s_stopped;
paf::common::SharedPtr<paf::inputdevice::InputListener> TelRegGuiPageBase::s_inputListener;

/* 0x81001CE6 */
TelephonyResult TelRegGuiPageBase::Prepare(paf::Plugin *plugin)
{
	s_plugin = plugin;
	s_stopped = false;
	return s_transition.Prepare(plugin);
}

/* 0x81001D0E: only while the buttons move the focus */
void TelRegGuiPageBase::CreateInputListener()
{
	paf::Framework *framework = paf::Framework::Instance();

	if (framework == NULL)
		return;

	paf::ui::Environment *env = framework->GetEnvironmentInstance();

	if (env == NULL || !env->m_focus_enabled || s_inputListener.get() != NULL)
		return;

	TelRegGuiInputListener *listener =
		new TelRegGuiInputListener(framework->GetEnvironmentInstance());

	if (listener != NULL)
		s_inputListener = paf::common::SharedPtr<paf::inputdevice::InputListener>(listener);
}

/* 0x81001FC6 */
TelephonyResult TelRegGuiPageBase::Initialize()
{
	TelephonyResult ret;

	CreateInputListener();
	return s_transition.Initialize();
}

/* 0x8100200A: Sony's build keeps it out of line */
__attribute__((noinline)) void TelRegGuiPageBase::DestroyInputListener()
{
	if (s_inputListener.get() != NULL)
		paf::inputdevice::DelInputListener(s_inputListener);
	s_inputListener.reset();
}

/* 0x8100209E */
TelephonyResult TelRegGuiPageBase::Terminate()
{
	TelephonyResult ret;

	DestroyInputListener();
	s_stopped = true;
	s_transition.Terminate();
	s_pages.clear();
	return ret;
}

/* 0x8100210A */
void TelRegGuiPageBase::ShowBusyIndicator()
{
	if (s_pages.size() == 0)
		return;

	paf::ui::Widget *scene = s_pages[s_pages.size() - 1].m_page->m_scene;

	if (scene == NULL)
		return;
	paf::thread::RMutex::main_thread_mutex.Lock();

	paf::ui::BusyIndicator *busy = TEL_REG_FIND_CHILD(paf::ui::BusyIndicator, scene,
		kBusyIndicatorId);

	if (busy == NULL) {
		int32_t err = s_plugin->TemplateOpen(scene, paf::IDParam(kBusyIndicatorTemplateId),
			paf::Plugin::TemplateOpenParam());

		if (err == SCE_OK)
			busy = TEL_REG_FIND_CHILD(paf::ui::BusyIndicator, scene, kBusyIndicatorId);
	}
	if (busy != NULL) {
		busy->SetPos(paf::math::v4(kBusyIndicatorX, kBusyIndicatorY, 0.0f, 0.0f));
		busy->Start();
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x81002528 */
void TelRegGuiPageBase::HideBusyIndicator()
{
	if (s_pages.size() == 0)
		return;

	paf::ui::Widget *scene = s_pages[s_pages.size() - 1].m_page->m_scene;

	if (scene == NULL)
		return;
	paf::thread::RMutex::main_thread_mutex.Lock();

	paf::ui::BusyIndicator *busy = TEL_REG_FIND_CHILD(paf::ui::BusyIndicator, scene,
		kBusyIndicatorId);

	if (busy != NULL)
		busy->Stop();
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x810026D8 */
paf::ui::Widget *TelRegGuiPageBase::OpenPage()
{
	paf::IDParam pageId = GetPageId();
	PageEntry entry = { pageId.GetIDHash(), this };

	s_pages.push_back(entry);

	paf::InitEventFunctionEntry initEvents[] = {
		{ pageId, OnInitEventCallback },
		{ paf::IDParam(paf::s_empty_name, 0), NULL }
	};

	s_plugin->SetInitEventHandler(initEvents);

	paf::Plugin::PageOpenParam openParam;

	openParam.event_handler_table = NULL;
	openParam.overwrite_draw_priority = kPageDrawPriority;
	m_scene = s_plugin->PageOpen(pageId, openParam);
	if (s_transition.GetExecMode() == 0) {
		m_scene->SetMetaAlpha(0.0f);
		m_scene->SetMetaAlpha(1.0f, new paf::Timer(kPageFadeTime));
	}
	s_transition.ShowBackground();
	return m_scene;
}

/* 0x810028E4 */
void TelRegGuiPageBase::ClosePage()
{
	paf::IDParam pageId = GetPageId();

	for (paf::vector<PageEntry>::iterator it = s_pages.begin(); it != s_pages.end(); ++it) {
		if (it->m_sceneId == pageId.GetIDHash()) {
			s_pages.erase(it);
			break;
		}
	}
	if (s_plugin != NULL)
		s_plugin->PageClose(GetPageId(), paf::Plugin::PageCloseParam());
}

/* 0x810029BE */
void TelRegGuiPageBase::OnInitEventCallback(int32_t type, paf::ui::Handler *self,
					    paf::ui::Event *event, void *userdata)
{
	uint32_t sceneId = static_cast<paf::ui::Widget *>(self)->m_name.GetIDHash();

	for (paf::vector<PageEntry>::iterator it = s_pages.begin(); it != s_pages.end(); ++it) {
		if (it->m_sceneId == sceneId)
			it->m_page->OnInitEvent(type, self, event, userdata);
	}
}

/* 0x81002A30 */
void TelRegGuiPageBase::OnCancelEventCallback(int32_t type, paf::ui::Handler *self,
						paf::ui::Event *event, void *userdata)
{
	uint32_t sceneId = static_cast<paf::ui::Widget *>(self)->m_name.GetIDHash();

	for (paf::vector<PageEntry>::iterator it = s_pages.begin(); it != s_pages.end(); ++it) {
		if (it->m_sceneId == sceneId)
			it->m_page->OnCancelEvent(type, self, event, userdata);
	}
}

/* 0x81002AA2 */
void TelRegGuiPageBase::OnWidgetEventCallback(int32_t type, paf::ui::Handler *self,
					      paf::ui::Event *event, void *userdata)
{
	uint32_t sceneId = static_cast<paf::ui::Widget *>(self)->m_scene->m_name.GetIDHash();

	for (paf::vector<PageEntry>::iterator it = s_pages.begin(); it != s_pages.end(); ++it) {
		if (it->m_sceneId == sceneId) {
			it->m_page->OnWidgetEvent(type, self, event, userdata);
			return;
		}
	}
}

/* 0x81002AF0 */
void TelRegGuiPageBase::OnActivateEventCallback(int32_t type, paf::ui::Handler *self,
					     paf::ui::Event *event, void *userdata)
{
	uint32_t sceneId = static_cast<paf::ui::Widget *>(self)->m_name.GetIDHash();

	for (paf::vector<PageEntry>::iterator it = s_pages.begin(); it != s_pages.end(); ++it) {
		if (it->m_sceneId == sceneId)
			it->m_page->OnActivateEvent(type, self, event, userdata);
	}
}

/* 0x81002B62 */
void TelRegGuiPageBase::OnInitEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
				    void *userdata)
{
	OnInit(type, self, event, userdata);
}

/* 0x81002B74 */
void TelRegGuiPageBase::OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
			       void *userdata)
{
}

/* 0x81002B76 */
void TelRegGuiPageBase::OnCancelEvent(int32_t type, paf::ui::Handler *self,
					paf::ui::Event *event, void *userdata)
{
}

/* 0x81002B78 */
void TelRegGuiPageBase::OnActivateEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
				     void *userdata)
{
}

/* 0x81002B7A */
void TelRegGuiPageBase::OnWidgetEvent(int32_t type, paf::ui::Handler *self,
				      paf::ui::Event *event, void *userdata)
{
}

/* 0x81002B7C */
void TelRegGuiPageBase::AddEventListener(paf::ui::Widget *parent, paf::IDParam id,
					 int32_t eventType, void *userdata)
{
	paf::ui::Widget *widget = parent->FindChild(id, 0);

	if (widget != NULL)
		widget->AddEventListener(eventType,
			new paf::ui::EventCBListener(OnWidgetEventCallback, userdata), 0);
}

/* 0x81002BDC */
void TelRegGuiPageBase::DeleteEventListener(paf::ui::Widget *parent, paf::IDParam id,
					    int32_t eventType)
{
	paf::ui::Widget *widget = parent->FindChild(id, 0);

	if (widget != NULL)
		widget->DeleteEventCallback(eventType, OnWidgetEventCallback, 0);
}

/* 0x81002C00 */
int32_t TelRegGuiPageBase::AddJob(uint32_t jobId)
{
	if (m_jobs.find(jobId) != m_jobs.end())
		return kErrorJobExists;

	paf::pair<paf::map<uint32_t, paf::common::SharedPtr<paf::job::JobItem> >::iterator, bool>
		inserted = m_jobs.insert(paf::pair<uint32_t, paf::common::SharedPtr<paf::job::JobItem> >(
			jobId, paf::common::SharedPtr<paf::job::JobItem>(
				       new IntenralDelegateJobItem(this, jobId))));

	if (!inserted.second)
		return kErrorJobNotAdded;
	TelRegJobQueue::Enqueue(inserted.first->second);
	return 0;
}

/* 0x81002DC2 */
int32_t TelRegGuiPageBase::CancelJob(uint32_t jobId)
{
	TelRegJobQueue::CancelAll();
	m_jobMutex.Lock();

	paf::map<uint32_t, paf::common::SharedPtr<paf::job::JobItem> >::iterator it =
		m_jobs.find(jobId);

	if (it == m_jobs.end()) {
		m_jobMutex.Unlock();
		return kErrorJobNotFound;
	}
	it->second->Cancel();
	m_jobs.erase(it);
	m_jobMutex.Unlock();
	return 0;
}

/* 0x81002E74 */
bool TelRegGuiPageBase::IsJobCanceled(uint32_t jobId)
{
	paf::map<uint32_t, paf::common::SharedPtr<paf::job::JobItem> >::iterator it =
		m_jobs.find(jobId);

	if (it == m_jobs.end())
		return false;
	return it->second->IsCanceled();
}

/* 0x81002EBA */
void TelRegGuiPageBase::FinishJob(int32_t result, uint32_t jobId)
{
	OnJobFinished(result, jobId);

	paf::map<uint32_t, paf::common::SharedPtr<paf::job::JobItem> >::iterator it =
		m_jobs.find(jobId);

	if (it != m_jobs.end())
		m_jobs.erase(it);
}

/* 0x81002F2C */
void TelRegGuiPageBase::OnAnalogInput(const paf::inputdevice::Data *data)
{
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
