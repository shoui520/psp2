/*
 * PmlEvent: the event passed to party member list observers.
 */
#include "party_member_list_internal.h"

using namespace paf::common;

/* ---- PmlEvent ---- */

PmlEvent::PmlEvent(SceInt32 eventId, SceInt32 errorCode, SceInt32 extra)
	: m_hasPayload(0), m_eventId(eventId), m_errorCode(errorCode), m_extra(extra)
{
}

PmlEvent::~PmlEvent()
{
}

SharedPtr<PmlCloneable> PmlEvent::Clone() const
{
	return SharedPtr<PmlCloneable>((PmlCloneable *)new PmlEvent(*this));
}

bool PmlEvent::IsValid() const
{
	return true;
}

SceInt32 PmlEvent::GetEventId() const
{
	return m_eventId;
}

SceInt32 PmlEvent::GetErrorCode() const
{
	return m_errorCode;
}

void PmlEvent::SetHasPayload(SceInt32 hasPayload)
{
	m_hasPayload = hasPayload;
}
