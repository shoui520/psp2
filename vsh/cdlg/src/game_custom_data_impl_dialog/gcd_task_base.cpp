/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * GcdTask base class implementation.
 */
#include <stddef.h>
#include <scetypes.h>
#include "gcd_common.h"

namespace gcd_dlg {

__attribute__((noinline)) GcdTask::GcdTask()
	: m_taskId(-1),
	  m_canceled(false)
{
}

__attribute__((noinline)) GcdTask::~GcdTask()
{
}

void GcdTask::Cancel()
{
	m_canceled = true;
	IntrusivePtr<RefObj> self(this);
	GetApp()->GetEventMgr().PostSub(EV_TASK_CANCEL, 0, 0, self);
}

bool GcdTask::PruneQueueAndCurrent(paf::list<IntrusivePtr<GcdTask> > &queue,
				   const IntrusivePtr<GcdTask> &current)
{
	for (paf::list<IntrusivePtr<GcdTask> >::iterator it = queue.begin();
	     it != queue.end(); ) {
		IntrusivePtr<GcdTask> queued = *it;
		if (MatchesTask(queued))
			it = queue.erase(it);
		else
			++it;
	}

	if (MatchesTask(current))
		current->Cancel();

	return false;
}

bool GcdTask::MatchesTask(const IntrusivePtr<GcdTask> &other)
{
	SceInt32 otherType = 0;
	if (other.Get() != NULL)
		otherType = other->GetTypeBit();
	return otherType == GetTypeBit();
}

} /* namespace gcd_dlg */
