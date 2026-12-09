/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * FetchListTask (0x81023a18..0x81023b20).
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

namespace {

class FetchListTask : public SiTask {
public:
	FetchListTask() {}
	virtual ~FetchListTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_LIST; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_LIST_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		return GetApp()->GetServiceClient()->FetchInvitationList();
	}
};

} /* anonymous namespace */

SceInt32 EnqueueFetchListTask()
{
	FetchListTask *task = new FetchListTask();
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
	return 0;
}

} /* namespace si_dlg */
