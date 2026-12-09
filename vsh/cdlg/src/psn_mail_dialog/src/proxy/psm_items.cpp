/*
 * DialogEvent data model for SceNpMessageDlgImplPlugin.
 */
#include <stddef.h>
#include <scetypes.h>
#include "psm_proxy_common.h"

namespace psm_proxy {

DialogEvent::DialogEvent(SceInt32 id, SceInt64 valueA, SceInt64 valueB,
			 const msg_api::IntrusivePtr<msg_api::RefObj> &obj)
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

} /* namespace psm_proxy */
