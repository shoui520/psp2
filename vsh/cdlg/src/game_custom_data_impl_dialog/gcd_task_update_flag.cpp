/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * UpdateFlagTask implementation.
 */
#include <stddef.h>
#include <scetypes.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

class UpdateFlagTask : public GcdTask {
public:
	__attribute__((noinline)) UpdateFlagTask(IntrusivePtr<GcdItemEntry> entry, SceInt32 flagKind)
		: m_flagKind(flagKind)
	{
		m_entry = entry;
	}
	virtual ~UpdateFlagTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_UPDATE_FLAG; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_UPDATE_FLAG_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		if (m_entry.Get() == NULL || m_entry->GetItem() == NULL)
			return -1;
		if (m_entry->GetItem()->IsSeen())
			return 0;
		if ((m_flagKind & 1) != 0 && m_entry->GetItem()->IsDataUsed())
			return 0;
		return GetApp()->GetServiceClient().UpdateItemFlag(
			m_entry->GetItem()->GetItemId(), m_flagKind);
	}

private:
	SceInt32 m_flagKind;
};

} /* anonymous namespace */

SceInt32 EnqueueUpdateFlagTask(IntrusivePtr<GcdItemEntry> entry, SceInt32 flagKind)
{
	UpdateFlagTask *task = new UpdateFlagTask(entry, flagKind);
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<GcdTask>(task));
	return 0;
}

} /* namespace gcd_dlg */
