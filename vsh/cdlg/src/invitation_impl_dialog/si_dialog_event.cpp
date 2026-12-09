/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * DialogEvent (0x81026dc0..0x81026e44).
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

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

} /* namespace si_dlg */
