/*
 * The access-unit buffer's properties.
 */
#include "be_aubuf_property.h"
#include "be_stream_kind.h"

BeAubufProperty::~BeAubufProperty()
{
	Clear();
}

BeAubufProperty::BeAubufProperty()
{
	m_name = "aubuf";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAubufProperty::SetSupported()
{
	BePropertyValue values[3];

	values[0].type = BE_PROPERTY_TYPE_UINT64;
	values[0].value.uint64Value = BE_AVDATAID_USEBOUND;
	values[1].type = BE_PROPERTY_TYPE_UINT64;
	values[1].value.uint64Value = BE_AVDATAID_IGNBOUND;
	values[2].type = BE_PROPERTY_TYPE_UINT64;
	values[2].value.uint64Value = BE_AVDATAID_MP4MDAT;
	return BeProperty::Set("aubuf", BE_PROPERTY_KIND_LIST, values, 3);
}

bool BeAubufProperty::Set(uint64_t id)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = id;
	return BeProperty::Set("aubuf", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAubufElemTypeProperty::~BeAubufElemTypeProperty()
{
	Clear();
}

BeAubufElemTypeProperty::BeAubufElemTypeProperty()
{
	m_name = "aubuf-elemtype";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAubufElemTypeProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = 0;
	return BeProperty::Set("aubuf-elemtype", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BeAubufElemTypeProperty::Set(int32_t type)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = type;
	switch (type) {
	/* the stream kinds built into the player */
	case 1:
	case 2:
		break;
	case 3:
	case 4:
		break;
	case 10001:
	case 10002:
		break;
	case 10003:
	case 10004:
		break;
	case 10005:
	case 10006:
		break;
	case 10007:
	case 10008:
		break;
	case 10009:
	case 10010:
		break;
	case 10011:
		break;
	case 20000:
	case 20001:
	case 20002:
		break;
	case 30000:
	case 30001:
		break;
	default:
		if (g_beIsKnownStreamKind == 0 || !g_beIsKnownStreamKind(type))
			return false;
		break;
	}
	return BeProperty::Set("aubuf-elemtype", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAubufSizeProperty::~BeAubufSizeProperty()
{
	Clear();
}

BeAubufSizeProperty::BeAubufSizeProperty()
{
	m_name = "aubuf-size";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAubufSizeProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 0x20000;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 0x2000000;
	return BeProperty::Set("aubuf-size", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeAubufSizeProperty::Set(uint32_t size)
{
	BePropertyValue value;

	if (size < 0x20000 || size > 0x2000000)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = size;
	return BeProperty::Set("aubuf-size", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAubufAlignProperty::~BeAubufAlignProperty()
{
	Clear();
}

BeAubufAlignProperty::BeAubufAlignProperty()
{
	m_name = "aubuf-align";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAubufAlignProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 0;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 0x100000;
	return BeProperty::Set("aubuf-align", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeAubufAlignProperty::Set(uint32_t align)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = align;
	return BeProperty::Set("aubuf-align", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAubufExtBufProperty::~BeAubufExtBufProperty()
{
	Clear();
}

BeAubufExtBufProperty::BeAubufExtBufProperty()
{
	m_name = "aubuf-extbuf";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAubufExtBufProperty::Accepts(BeProperty *other)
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
	if (m_values.Get(0)->value.binary.size != 0)
		return false;
	return m_values.Get(0)->value.binary.size == other->GetValue(0)->value.binary.size;
}

bool BeAubufExtBufProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = 0;
	value.value.binary.data = 0;
	return BeProperty::Set("aubuf-extbuf", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeAubufExtBufProperty::Set(void *buffer)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = 0;
	value.value.binary.data = buffer;
	return BeProperty::Set("aubuf-extbuf", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAubufProcAuMaxRecurProperty::~BeAubufProcAuMaxRecurProperty()
{
	Clear();
}

BeAubufProcAuMaxRecurProperty::BeAubufProcAuMaxRecurProperty()
{
	m_name = "aubuf-procau-maxrecur";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAubufProcAuMaxRecurProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = 0;
	return BeProperty::Set("aubuf-procau-maxrecur", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BeAubufProcAuMaxRecurProperty::Set(uint32_t depth)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = depth;
	return BeProperty::Set("aubuf-procau-maxrecur", BE_PROPERTY_KIND_VALUE, &value, 1);
}
