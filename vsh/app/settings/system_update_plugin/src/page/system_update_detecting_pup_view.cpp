/*
 * system_update_detecting_pup_view.cpp: page_checking_pup view
 * Covers 0x810ce630..0x810ce890 (CEX).
 */
#include "system_update_detecting_pup_view.h"

#define RCO_ID_BUSY_DETECTING_PUP	0x27779BD6u

using namespace paf;
using namespace paf::ui;
using namespace paf::job;
using namespace paf::common;

SystemUpdateDetectingPupView::SystemUpdateDetectingPupView(
	Plugin *plugin, const IDParam &pageId, const Plugin::PageOpenParam &openParam)
	: WizardPage(plugin, pageId, openParam),
	  m_job(),
	  m_busy(NULL),
	  m_busyStarted(false)
{
}

SystemUpdateDetectingPupView::~SystemUpdateDetectingPupView()
{
}

void SystemUpdateDetectingPupView::OnInit(int32_t eventCode, Handler *handler, Event *event)
{
	(void)eventCode;
	(void)handler;
	(void)event;
	Widget *w = FindChild(IDParam(RCO_ID_BUSY_DETECTING_PUP), 0);
	m_busy = (w != NULL && w->IsInherit(BusyIndicator::TypeName()))
		? static_cast<BusyIndicator *>(w) : NULL;
	if (m_busy != NULL)
		m_busy->Start();
	m_busyStarted = true;
}

int SystemUpdateDetectingPupView::Close()
{
	if (m_busyStarted && m_busy != NULL)
		m_busy->Stop();
	m_busyStarted = false;
	m_busy = NULL;
	return PageBase::Close();
}

void SystemUpdateDetectingPupView::SetDeferredJob(
	JobSlots *slots, SceUInt32 slotIndex, JobItem *job, JobQueue *queue)
{
	SharedPtr<JobItem> ptr(job);
	m_job = ptr;
	WizardPage::SetDeferredJob(slots, slotIndex, ptr, queue);
}
