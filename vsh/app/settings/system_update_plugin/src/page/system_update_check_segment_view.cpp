/*
 * system_update_check_segment_view.cpp: page_checking_segment view
 * Covers 0x810cd990..0x810cddc4 (CEX).
 */
#include "system_update_check_segment_view.h"

#define RCO_ID_BUSY_CHECKING_SEGMENT	0xD64804C1u

using namespace paf;
using namespace paf::ui;
using namespace paf::job;
using namespace paf::common;

SystemUpdateCheckSegmentView::SystemUpdateCheckSegmentView(
	Plugin *plugin, const IDParam &pageId, const Plugin::PageOpenParam &openParam)
	: WizardPage(plugin, pageId, openParam),
	  m_job(),
	  m_busy(NULL),
	  m_busyStarted(false)
{
}

SystemUpdateCheckSegmentView::~SystemUpdateCheckSegmentView()
{
}

void SystemUpdateCheckSegmentView::OnInit(int32_t eventCode, Handler *handler, Event *event)
{
	(void)eventCode;
	(void)handler;
	(void)event;
	Widget *w = FindChild(IDParam(RCO_ID_BUSY_CHECKING_SEGMENT), 0);
	m_busy = (w != NULL && w->IsInherit(BusyIndicator::TypeName()))
		? static_cast<BusyIndicator *>(w) : NULL;
	if (m_busy != NULL)
		m_busy->Start();
	m_busyStarted = true;
}

int SystemUpdateCheckSegmentView::Close()
{
	if (m_busyStarted && m_busy != NULL)
		m_busy->Stop();
	m_busyStarted = false;
	m_busy = NULL;
	return PageBase::Close();
}

void SystemUpdateCheckSegmentView::SetDeferredJob(
	JobSlots *slots, SceUInt32 slotIndex, JobItem *job, JobQueue *queue)
{
	SharedPtr<JobItem> ptr(job);
	m_job = ptr;
	WizardPage::SetDeferredJob(slots, slotIndex, ptr, queue);
}
