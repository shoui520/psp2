/*
 * The pass-through element properties.
 */
#include "be_passthrough_property.h"
#include "be_stream_kind.h"

BePassThroughProperty::BePassThroughProperty()
{
	BePropertyValue value;

	m_name = "pass-through";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = BE_PASSTHROUGH_ID;
	BeProperty::Set("pass-through", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BePassThroughElemIdProperty::BePassThroughElemIdProperty()
{
	m_name = "passthrough-elemid";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BePassThroughElemIdProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = 0;
	return BeProperty::Set("passthrough-elemid", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BePassThroughElemIdProperty::Set(int id)
{
	BePropertyValue value;

	value.value.int32Value = id;
	value.type = BE_PROPERTY_TYPE_INT32;
	return BeProperty::Set("passthrough-elemid", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BePassThroughElemKindProperty::BePassThroughElemKindProperty()
{
	m_name = "passthrough-elemkind";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BePassThroughElemKindProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = 0;
	return BeProperty::Set("passthrough-elemkind", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BePassThroughElemKindProperty::Set(int kind)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = kind;
	switch (kind) {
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
		if (g_beIsKnownStreamKind == 0 || !g_beIsKnownStreamKind(kind))
			return false;
		break;
	}
	return BeProperty::Set("passthrough-elemkind", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BePassThroughRChunkSizeProperty::BePassThroughRChunkSizeProperty()
{
	m_name = "passthrough-rchunksize";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BePassThroughRChunkSizeProperty::SetSupported()
{
	BePropertyValue values[2];

	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = BE_PASSTHROUGH_RCHUNKSIZE_MIN;
	values[1].value.uint32Value = BE_PASSTHROUGH_RCHUNKSIZE_MAX;
	return BeProperty::Set("passthrough-rchunksize", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BePassThroughRChunkSizeProperty::Set(uint32_t size)
{
	BePropertyValue value;

	if (size < BE_PASSTHROUGH_RCHUNKSIZE_MIN || size > BE_PASSTHROUGH_RCHUNKSIZE_MAX)
		return false;
	value.value.uint32Value = size;
	value.type = BE_PROPERTY_TYPE_UINT32;
	return BeProperty::Set("passthrough-rchunksize", BE_PROPERTY_KIND_VALUE, &value, 1);
}
