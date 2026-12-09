/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * SiTask base class (0x8102733e..0x810276d0).
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

SiTask::SiTask()
	: m_taskId(-1),
	  m_canceled(false)
{
}

SiTask::~SiTask()
{
}

void SiTask::Cancel()
{
	m_canceled = true;
	IntrusivePtr<RefObj> self(this);
	GetApp()->GetEventMgr().PostSub(EV_TASK_CANCEL, 0, 0, self);
}

bool SiTask::PruneQueueAndCurrent(paf::list<IntrusivePtr<SiTask> > &queue,
				  const IntrusivePtr<SiTask> &current)
{
	for (paf::list<IntrusivePtr<SiTask> >::iterator it = queue.begin();
	     it != queue.end(); ) {
		IntrusivePtr<SiTask> queued = *it;
		if (MatchesTask(queued))
			it = queue.erase(it);
		else
			++it;
	}

	if (MatchesTask(current))
		current->Cancel();

	return false;
}

bool SiTask::MatchesTask(const IntrusivePtr<SiTask> &other)
{
	SceInt32 otherType = 0;
	if (other.Get() != NULL)
		otherType = other->GetTypeBit();
	return otherType == GetTypeBit();
}

} /* namespace si_dlg */
