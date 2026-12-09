/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * IconEntry and GcdItemEntry implementations.
 */
#include <stddef.h>
#include <scetypes.h>
#include <rtc/rtc.h>
#include "gcd_common.h"

namespace gcd_dlg {

IconEntry::~IconEntry()
{
}

GcdItemEntry::GcdItemEntry(gcd_core::GcdItem *item, bool isDetail)
	: m_item(item),
	  m_isDetail(isDetail),
	  m_reserved(false),
	  m_stale(false)
{
	if (item != NULL) {
		m_sender = GetApp()->GetDataMgr()->GetOrCreateUser(
			item->GetFromOnlineId());
	}
}

GcdItemEntry::~GcdItemEntry()
{
}

bool GcdItemEntry::IsExpired() const
{
	if (m_item.Get() == NULL)
		return false;
	const gcd_core::GcdGameDataDetail *gd = m_item->GetGameDataDetail();
	if (gd == NULL)
		return false;
	SceUInt64 expireTick = gd->GetExpiredDateTick();
	if (expireTick == 0)
		return false;
	SceUInt64 nowTick = 0;
	paf::rtc::GetCurrentTick(&nowTick);
	return nowTick > expireTick;
}

bool GcdItemEntry::HasVitaPlatform() const
{
	if (m_item.Get() == NULL)
		return false;
	const gcd_core::GcdGameDataDetail *gd = m_item->GetGameDataDetail();
	if (gd == NULL)
		return false;
	return (gd->GetPlatformMask() & gcd_core::PLATFORM_PSVITA) != 0;
}

bool GcdItemEntry::IsVitaSupported() const
{
	return HasVitaPlatform() && !IsExpired();
}

bool GcdItemEntry::HasPs4Platform() const
{
	if (m_item.Get() == NULL)
		return false;
	const gcd_core::GcdGameDataDetail *gd = m_item->GetGameDataDetail();
	if (gd == NULL)
		return false;
	return (gd->GetPlatformMask() & gcd_core::PLATFORM_PS4) != 0;
}

} /* namespace gcd_dlg */
