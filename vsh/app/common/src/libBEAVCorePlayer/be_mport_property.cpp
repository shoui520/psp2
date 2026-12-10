/*
 * The media-port properties every component's ports carry: "avdataid", "mportno", "mportkind"
 * and "mportdatacap".
 */
#include "be_property.h"
#include "be_mport_property.h"

BeAvDataIdProperty::~BeAvDataIdProperty()
{
	Clear();
}

BeAvDataIdProperty::BeAvDataIdProperty()
{
	m_name = "avdataid";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

/* A stream id matches itself, and the raw-data id matches any stream. */
bool BeAvDataIdProperty::Accepts(BeProperty *other)
{
	if (!other->IsSameName(this))
		return false;
	if (!IsValid() || !other->IsValid())
		return false;
	if (m_kind != BE_PROPERTY_KIND_VALUE || other->GetKind() != BE_PROPERTY_KIND_VALUE)
		return false;
	if (m_values.Get(0)->type != BE_PROPERTY_TYPE_UINT64)
		return false;
	if (m_values.Get(0)->type != other->GetValue(0)->type)
		return false;
	if (m_values.Get(0)->value.uint64Value == other->GetValue(0)->value.uint64Value)
		return true;
	return m_values.Get(0)->value.uint64Value == BE_AVDATAID_RAWDATA;
}

bool BeAvDataIdProperty::Set(uint64_t id)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = id;
	return BeProperty::Set("avdataid", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeMportNoProperty::~BeMportNoProperty()
{
	Clear();
}

BeMportNoProperty::BeMportNoProperty()
{
	m_name = "mportno";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeMportNoProperty::Set(uint32_t number)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = number;
	return BeProperty::Set("mportno", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeMportNoProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 0;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 0xFFFFFFFF;
	return BeProperty::Set("mportno", BE_PROPERTY_KIND_RANGE, values, 2);
}

BeMportKindProperty::~BeMportKindProperty()
{
	Clear();
}

BeMportKindProperty::BeMportKindProperty()
{
	m_name = "mportkind";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeMportKindProperty::Set(uint32_t kind)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = kind;
	if (kind != BE_MPORT_KIND_INPUT && kind != BE_MPORT_KIND_OUTPUT)
		return false;
	return BeProperty::Set("mportkind", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeMportKindProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = BE_MPORT_KIND_INPUT;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = BE_MPORT_KIND_OUTPUT;
	return BeProperty::Set("mportkind", BE_PROPERTY_KIND_LIST, values, 2);
}

BeMportDataCapProperty::~BeMportDataCapProperty()
{
	Clear();
}

BeMportDataCapProperty::BeMportDataCapProperty()
{
	m_name = "mportdatacap";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeMportDataCapProperty::Set(uint32_t capability)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = capability;
	if (capability != 0 && capability != 1)
		return false;
	return BeProperty::Set("mportdatacap", BE_PROPERTY_KIND_VALUE, &value, 1);
}
