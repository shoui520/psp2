/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * InitServiceTask implementation.
 */
#include <stddef.h>
#include <scetypes.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

class InitServiceTask : public GcdTask {
public:
	InitServiceTask() {}
	virtual ~InitServiceTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_INIT; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_INIT_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		SceInt32 ret = GetApp()->GetServiceClient().Initialize();
		if (gcd_core::CheckMessagesDbCorrupt())
			GetApp()->GetDataMgr()->SetDbCorrupt(true);
		return ret;
	}
};

} /* anonymous namespace */

SceInt32 EnqueueInitServiceTask()
{
	InitServiceTask *task = new InitServiceTask();
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<GcdTask>(task));
	return 0;
}

} /* namespace gcd_dlg */
