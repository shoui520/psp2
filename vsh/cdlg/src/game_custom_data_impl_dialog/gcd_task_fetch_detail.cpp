/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * FetchDetailTask implementation.
 */
#include <stddef.h>
#include <scetypes.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

class FetchDetailTask : public GcdTask {
public:
	__attribute__((noinline)) explicit FetchDetailTask(IntrusivePtr<GcdItemEntry> entry)
	{
		m_entry = entry;
	}
	virtual ~FetchDetailTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_DETAIL; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_DETAIL_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		if (m_entry.Get() == NULL || m_entry->GetItem() == NULL)
			return -1;
		return GetApp()->GetServiceClient().FetchItemDetail(
			m_entry->GetItem()->GetItemId());
	}
};

} /* anonymous namespace */

IntrusivePtr<GcdTask> EnqueueFetchDetailTask(IntrusivePtr<GcdItemEntry> entry)
{
	FetchDetailTask *task = new FetchDetailTask(entry);
	if (task == NULL)
		return IntrusivePtr<GcdTask>();
	return GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<GcdTask>(task));
}

} /* namespace gcd_dlg */
