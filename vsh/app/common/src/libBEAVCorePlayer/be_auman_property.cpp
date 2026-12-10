/*
 * The access-unit manager's properties.
 */
#include "be_auman_property.h"
#include "be_stream_kind.h"

BeAumanPolicyAuAccumulateProperty::BeAumanPolicyAuAccumulateProperty()
{
	m_name = "auman-policy-au-accumulate";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAumanPolicyAuAccumulateProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 0;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 1;
	return BeProperty::Set("auman-policy-au-accumulate", BE_PROPERTY_KIND_LIST, values, 2);
}

bool BeAumanPolicyAuAccumulateProperty::Set(uint32_t accumulate)
{
	BePropertyValue value;

	if (accumulate > 1)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = accumulate;
	return BeProperty::Set("auman-policy-au-accumulate", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAumanPolicyAuAccumulateTimeGapProperty::BeAumanPolicyAuAccumulateTimeGapProperty()
{
	m_name = "auman-policy-au-accumulate-time-gap";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAumanPolicyAuAccumulateTimeGapProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = 1;
	return BeProperty::Set("auman-policy-au-accumulate-time-gap", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BeAumanPolicyAuAccumulateTimeGapProperty::Set(uint32_t gap)
{
	BePropertyValue value;

	if (gap == 0)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = gap;
	return BeProperty::Set("auman-policy-au-accumulate-time-gap", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAumanPolicyAuBufferingProperty::BeAumanPolicyAuBufferingProperty()
{
	m_name = "auman-policy-au-buffering";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAumanPolicyAuBufferingProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 1;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 0;
	return BeProperty::Set("auman-policy-au-buffering", BE_PROPERTY_KIND_LIST, values, 2);
}

bool BeAumanPolicyAuBufferingProperty::Set(uint32_t buffering)
{
	BePropertyValue value;

	if (buffering != 0 && buffering > 1)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = buffering;
	return BeProperty::Set("auman-policy-au-buffering", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAumanPolicyAuBufferingValProperty::BeAumanPolicyAuBufferingValProperty()
{
	m_name = "auman-policy-au-buffering-val";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAumanPolicyAuBufferingValProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = 0;
	return BeProperty::Set("auman-policy-au-buffering-val", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BeAumanPolicyAuBufferingValProperty::Set(uint32_t buffering)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = buffering;
	return BeProperty::Set("auman-policy-au-buffering-val", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAumanOutportIdProperty::BeAumanOutportIdProperty()
{
	m_name = "auman-outport-id";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAumanOutportIdProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = 0;
	return BeProperty::Set("auman-outport-id", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BeAumanOutportIdProperty::Set(uint32_t id)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = id;
	return BeProperty::Set("auman-outport-id", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAumanOutportStreamKindProperty::BeAumanOutportStreamKindProperty()
{
	m_name = "auman-outport-streamkind";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAumanOutportStreamKindProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = 0;
	return BeProperty::Set("auman-outport-streamkind", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BeAumanOutportStreamKindProperty::Set(int32_t kind)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = kind;
	if (!beIsValidStreamKind(kind))
		return false;
	return BeProperty::Set("auman-outport-streamkind", BE_PROPERTY_KIND_VALUE, &value, 1);
}
