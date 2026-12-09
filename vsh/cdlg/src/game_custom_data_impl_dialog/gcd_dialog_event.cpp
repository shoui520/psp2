/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * DialogEvent implementation.
 */
#include <stddef.h>
#include <scetypes.h>
#include "gcd_common.h"

namespace gcd_dlg {

DialogEvent::DialogEvent(SceInt32 id, SceInt64 valueA, SceInt64 valueB,
			 const IntrusivePtr<RefObj> &obj)
	: m_id(id),
	  m_pad(0),
	  m_valueA(valueA),
	  m_valueB(valueB),
	  m_obj(obj),
	  m_flags(0)
{
}

DialogEvent::~DialogEvent()
{
}

void DialogEvent::Cancel()
{
	m_flags |= 1u;
}

} /* namespace gcd_dlg */
