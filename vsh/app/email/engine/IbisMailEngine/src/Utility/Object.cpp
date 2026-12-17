#include "Object.h"

IbisObject::IbisObject() : m_enabled(true), m_state(0)
{
}

IbisObject::~IbisObject()
{
}

bool IbisObject::Equals(const IbisObject *other) const
{
	return other && this == other;
}
