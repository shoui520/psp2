#include <stddef.h>
#include <std/vector>
#include <widget/w_busyindicator.h>
#include <widget/core/event.h>
#include <math/using_vectormath/v4.h>
#include "tel_handler_base.h"
#include "../common/tel_set_job_queue.h"

namespace telephony {
namespace settings {

namespace {

static paf::map<paf::string, TelHandlerBase *> s_handlerMap;
static paf::vector<TelHandlerBase *> s_handlerStack;
static paf::Plugin *s_plugin = NULL;
static int s_reserved = 0;

class IntenralDelegateJobItem : public paf::job::JobItem {
public:
	IntenralDelegateJobItem(TelHandlerBase *handler, unsigned int jobId)
		: paf::job::JobItem("IntenralDelegateJobItem", NULL),
		  m_handler(handler), m_jobId(jobId)
	{
	}
	virtual ~IntenralDelegateJobItem() {}
	virtual int Run()
	{
		if (m_handler != NULL)
			m_handler->OnDelegateJobRun(m_jobId);
		return 0;
	}
	virtual void Finish(int result)
	{
		(void)result;
		if (m_handler != NULL)
			m_handler->OnInternalDelegateJobFinished(this, m_jobId);
	}

private:
	TelHandlerBase *m_handler;
	unsigned int m_jobId;
};

} /* namespace */

/* 0x810ECC50 */
void TelHandlerBase::RegisterHandler(TelHandlerBase *handler)
{
	paf::string key(handler->GetPageId());

	s_handlerMap.insert(paf::pair<paf::string, TelHandlerBase *>(key, handler));
}

/* 0x810ECCFA */
void TelHandlerBase::UnregisterHandler(TelHandlerBase *handler)
{
	paf::string key(handler->GetPageId());

	s_handlerMap.erase(key);
}

/* 0x810ECD6A */
int TelHandlerBase::SetPlugin(paf::Plugin *plugin)
{
	s_plugin = plugin;
	return 0;
}

/* 0x810ECD78 */
int TelHandlerBase::ClearHandlers()
{
	s_handlerMap.clear();
	s_handlerStack.clear();
	s_plugin = NULL;
	s_reserved = 0;
	return 0;
}

/* 0x810ECDBE */
paf::Plugin *TelHandlerBase::GetPlugin()
{
	return s_plugin;
}

/* 0x810ECDCA */
void TelHandlerBase::StartBusyIndicator()
{
	if (s_handlerStack.empty())
		return;
	paf::ui::Widget *page = s_handlerStack.back()->m_page;
	if (page == NULL)
		return;

	paf::ui::BusyIndicator *busy = NULL;
	paf::IDParam busyId(0x1332D6FCu); /* "busyindicator" */

	if (page->FindChild(busyId, 0) != NULL &&
	    page->FindChild(busyId, 0)->IsInherit(paf::ui::BusyIndicator::TypeName())) {
		busy = static_cast<paf::ui::BusyIndicator *>(page->FindChild(busyId, 0));
	}

	if (busy == NULL) {
		paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
		if (mainPlugin != NULL) {
			paf::Plugin::TemplateOpenParam param;
			paf::IDParam tmplId(0x07DF6605u); /* "template_busyindicator" */

			if (mainPlugin->TemplateOpen(page, tmplId, param) == 0) {
				if (page->FindChild(busyId, 0) != NULL &&
				    page->FindChild(busyId, 0)->IsInherit(
					    paf::ui::BusyIndicator::TypeName())) {
					busy = static_cast<paf::ui::BusyIndicator *>(
						page->FindChild(busyId, 0));
				}
			}
		}
	}

	if (busy != NULL) {
		paf::math::v4 pos(410.0f, 200.0f, 0.0f, 0.0f);

		busy->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		busy->Start();
	}
}

/* 0x810ED1AC */
void TelHandlerBase::StopBusyIndicator()
{
	paf::ui::Widget *page = s_handlerStack.back()->m_page;
	if (page == NULL)
		return;

	paf::ui::BusyIndicator *busy = NULL;
	paf::IDParam busyId(0x1332D6FCu); /* "busyindicator" */

	if (page->FindChild(busyId, 0) != NULL &&
	    page->FindChild(busyId, 0)->IsInherit(paf::ui::BusyIndicator::TypeName())) {
		busy = static_cast<paf::ui::BusyIndicator *>(page->FindChild(busyId, 0));
	}

	if (busy != NULL)
		busy->Stop();
}

/* 0x810ED338 */
void TelHandlerBase::OnStartPageTransitionStatic(const char *pageId, SceInt32 type,
						 paf::ui::Scene *page)
{
	paf::string key(pageId);
	paf::map<paf::string, TelHandlerBase *>::iterator it = s_handlerMap.find(key);

	if (it == s_handlerMap.end())
		return;

	if (type != 0) {
		TelHandlerBase *top = s_handlerStack.back();

		s_handlerStack.pop_back();
		top->OnPageClose();
		if (!s_handlerStack.empty())
			s_handlerStack.back()->OnPageOpen();
	} else {
		if (!s_handlerStack.empty())
			s_handlerStack.back()->OnPageClose();
		s_handlerStack.push_back(it->second);
		s_handlerStack.back()->m_page = page;
		s_handlerStack.back()->OnPageOpen();
	}
}

/* 0x810ED4C4 */
void TelHandlerBase::OnPageActivateStatic(const char *pageId, SceInt32 type,
					  paf::ui::Scene *page)
{
	if (!s_handlerStack.empty())
		s_handlerStack.back()->OnPageActivate(pageId, type, page);
}

/* 0x810ED4F2 */
void TelHandlerBase::OnPageDeactivateStatic(const char *pageId, SceInt32 type,
					    paf::ui::Scene *page)
{
	if (!s_handlerStack.empty())
		s_handlerStack.back()->OnPageDeactivate(pageId, type, page);
}

/* 0x810ED520 */
SceInt32 TelHandlerBase::OnCheckVisibleStatic(const char *elementId, bool *outVisible)
{
	*outVisible = true;
	if (!s_handlerStack.empty())
		return s_handlerStack.back()->OnCheckVisible(elementId, outVisible);
	return 0;
}

/* 0x810ED554 */
SceInt32 TelHandlerBase::OnPreCreateStatic(const char *elementId, Element *element)
{
	if (!s_handlerStack.empty())
		return s_handlerStack.back()->OnPreCreate(elementId, element);
	return 0;
}

/* 0x810ED582 */
SceInt32 TelHandlerBase::OnPostCreateStatic(const char *elementId, paf::ui::Widget *widget)
{
	if (!s_handlerStack.empty())
		return s_handlerStack.back()->OnPostCreate(elementId, widget);
	return 0;
}

/* 0x810ED5B0 */
SceInt32 TelHandlerBase::OnPressStatic(const char *elementId, const char *newValue,
				       paf::ui::Widget *widget)
{
	if (!s_handlerStack.empty())
		return s_handlerStack.back()->OnPress(elementId, newValue, widget);
	return 0;
}

/* 0x810ED5E2 */
void TelHandlerBase::OnEventCallbackStatic(int type, paf::ui::Handler *handler,
					   paf::ui::Event *event, void *userData)
{
	if (!s_handlerStack.empty())
		s_handlerStack.back()->OnEventCallback(type, handler, event, userData);
}

/* 0x810ED624 */
int TelHandlerBase::AddEventCallback(paf::ui::Widget *widget, int type, void *userData)
{
	paf::ui::EventCBListener *listener =
		new paf::ui::EventCBListener(OnEventCallbackStatic, userData);

	return widget->AddEventListener(type, listener, false);
}

/* 0x810ED676 */
int TelHandlerBase::DeleteEventCallback(paf::ui::Widget *widget, int type)
{
	return widget->DeleteEventCallback(type, OnEventCallbackStatic, NULL);
}

/* 0x810ED68E */
int TelHandlerBase::StartDelegateJob(unsigned int jobId)
{
	if (m_jobs.find(jobId) != m_jobs.end())
		return ERROR_ALREADY_EXISTS;

	paf::common::SharedPtr<paf::job::JobItem> job(new IntenralDelegateJobItem(this, jobId));
	paf::pair<paf::map<unsigned int, paf::common::SharedPtr<paf::job::JobItem> >::iterator, bool>
		inserted = m_jobs.insert(
			paf::pair<unsigned int, paf::common::SharedPtr<paf::job::JobItem> >(
				jobId, job));

	if (!inserted.second)
		return ERROR_NO_MEMORY;

	TelSetJobQueue::Enqueue(inserted.first->second);
	return 0;
}

/* 0x810ED846 */
int TelHandlerBase::CancelDelegateJob(unsigned int jobId)
{
	paf::map<unsigned int, paf::common::SharedPtr<paf::job::JobItem> >::iterator it =
		m_jobs.find(jobId);

	if (it == m_jobs.end())
		return ERROR_NOT_FOUND;

	it->second->Cancel();
	m_jobs.erase(it);
	return 0;
}

/* 0x810ED8C0 */
bool TelHandlerBase::IsDelegateJobCanceled(unsigned int jobId)
{
	paf::map<unsigned int, paf::common::SharedPtr<paf::job::JobItem> >::iterator it =
		m_jobs.find(jobId);

	if (it == m_jobs.end())
		return false;

	return it->second->IsCanceled();
}

/* 0x810ED904 */
void TelHandlerBase::OnInternalDelegateJobFinished(paf::job::JobItem *item, unsigned int jobId)
{
	(void)item;
	OnDelegateJobFinish(jobId);
	paf::map<unsigned int, paf::common::SharedPtr<paf::job::JobItem> >::iterator it =
		m_jobs.find(jobId);

	if (it != m_jobs.end())
		m_jobs.erase(it);
}

} /* namespace settings */
} /* namespace telephony */
