/*
 * The AV source's properties.
 */
#include "be_avsrc_property.h"

BeAvsrcProperty::~BeAvsrcProperty()
{
	Clear();
}

BeAvsrcProperty::BeAvsrcProperty()
{
	BePropertyValue value;

	m_name = "avsrc";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = BE_AVDATAID_ISTREAM;
	BeProperty::Set("avsrc", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeIstreamUrlProperty::~BeIstreamUrlProperty()
{
	Clear();
}

BeIstreamUrlProperty::BeIstreamUrlProperty()
{
	m_name = "istreamurl";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeIstreamUrlProperty::Accepts(BeProperty *other)
{
	if (!other->IsSameName(this))
		return false;
	if (!IsValid() || !other->IsValid())
		return false;
	if (m_kind != BE_PROPERTY_KIND_VALUE || other->GetKind() != BE_PROPERTY_KIND_VALUE)
		return false;
	if (m_values.Get(0)->type != BE_PROPERTY_TYPE_STRING)
		return false;
	if (m_values.Get(0)->type != other->GetValue(0)->type)
		return false;
	return m_values.Get(0)->value.string == 0;
}

bool BeIstreamUrlProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_STRING;
	value.value.string = 0;
	return BeProperty::Set("istreamurl", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeIstreamUrlProperty::Set(const char *url)
{
	BePropertyValue value;

	if (url == 0)
		return false;
	value.type = BE_PROPERTY_TYPE_STRING;
	value.value.string = (char *)url;
	return BeProperty::Set("istreamurl", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeIstreamPermProperty::~BeIstreamPermProperty()
{
	Clear();
}

BeIstreamPermProperty::BeIstreamPermProperty()
{
	m_name = "istreamperm";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeIstreamPermProperty::Accepts(BeProperty *other)
{
	if (!other->IsSameName(this))
		return false;
	if (!IsValid() || !other->IsValid())
		return false;
	if (m_kind != BE_PROPERTY_KIND_VALUE || other->GetKind() != BE_PROPERTY_KIND_VALUE)
		return false;
	if (m_values.Get(0)->type != BE_PROPERTY_TYPE_UINT32)
		return false;
	if (m_values.Get(0)->type != other->GetValue(0)->type)
		return false;
	return m_values.Get(0)->value.uint32Value == 0 && other->GetValue(0)->value.uint32Value != 0;
}

bool BeIstreamPermProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = 0;
	return BeProperty::Set("istreamperm", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeIstreamPermProperty::Set(uint32_t permission)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = permission;
	return BeProperty::Set("istreamperm", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeIstreamOptionProperty::~BeIstreamOptionProperty()
{
	Clear();
}

BeIstreamOptionProperty::BeIstreamOptionProperty()
{
	m_name = "istreamoption";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeIstreamOptionProperty::Accepts(BeProperty *other)
{
	if (!other->IsSameName(this))
		return false;
	if (!IsValid() || !other->IsValid())
		return false;
	if (m_kind != BE_PROPERTY_KIND_VALUE || other->GetKind() != BE_PROPERTY_KIND_VALUE)
		return false;
	if (m_values.Get(0)->type != BE_PROPERTY_TYPE_BINARY)
		return false;
	if (m_values.Get(0)->type != other->GetValue(0)->type)
		return false;
	return m_values.Get(0)->value.binary.data == 0 && other->GetValue(0)->value.binary.data != 0;
}

bool BeIstreamOptionProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = 0;
	value.value.binary.data = 0;
	return BeProperty::Set("istreamoption", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeIstreamOptionProperty::Set(void *option, SceSize size)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = size;
	value.value.binary.data = option;
	return BeProperty::Set("istreamoption", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeIstreamInstanceProperty::~BeIstreamInstanceProperty()
{
	Clear();
}

BeIstreamInstanceProperty::BeIstreamInstanceProperty()
{
	m_name = "istreaminstance";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeIstreamInstanceProperty::Accepts(BeProperty *other)
{
	if (!other->IsSameName(this))
		return false;
	if (!IsValid() || !other->IsValid())
		return false;
	if (m_kind != BE_PROPERTY_KIND_VALUE || other->GetKind() != BE_PROPERTY_KIND_VALUE)
		return false;
	if (m_values.Get(0)->type != BE_PROPERTY_TYPE_BINARY)
		return false;
	if (m_values.Get(0)->type != other->GetValue(0)->type)
		return false;
	return m_values.Get(0)->value.binary.data == 0;
}

bool BeIstreamInstanceProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = 0;
	value.value.binary.data = 0;
	return BeProperty::Set("istreaminstance", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeIstreamInstanceProperty::Set(void *instance)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = 0;
	value.value.binary.data = instance;
	return BeProperty::Set("istreaminstance", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeIstreamCloseOptProperty::~BeIstreamCloseOptProperty()
{
	Clear();
}

BeIstreamCloseOptProperty::BeIstreamCloseOptProperty()
{
	m_name = "istreamcloseopt";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeIstreamCloseOptProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT8;
	values[0].value.uint8Value = 0;
	values[1].type = BE_PROPERTY_TYPE_UINT8;
	values[1].value.uint8Value = 1;
	return BeProperty::Set("istreamcloseopt", BE_PROPERTY_KIND_LIST, values, 2);
}

bool BeIstreamCloseOptProperty::Set(uint8_t close)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT8;
	value.value.uint32Value = close;
	return BeProperty::Set("istreamcloseopt", BE_PROPERTY_KIND_VALUE, &value, 1);
}
