/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * FetchListTask implementation.
 */
#include <stddef.h>
#include <scetypes.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

class FetchListTask : public GcdTask {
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
		return GetApp()->GetServiceClient().FetchItemList();
	}
};

} /* anonymous namespace */

SceInt32 EnqueueFetchListTask()
{
	FetchListTask *task = new FetchListTask();
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<GcdTask>(task));
	return 0;
}

} /* namespace gcd_dlg */
