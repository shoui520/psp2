/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * SendItemTask implementation.
 */
#include <stddef.h>
#include <scetypes.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

class SendItemTask : public GcdTask {
public:
	SendItemTask() {}
	virtual ~SendItemTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_SEND; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_SEND_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		return GetApp()->GetServiceClient().SendItem();
	}
};

} /* anonymous namespace */

SceInt32 EnqueueSendItemTask()
{
	SendItemTask *task = new SendItemTask();
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<GcdTask>(task));
	return 0;
}

} /* namespace gcd_dlg */
