/*
 * The audio/video synchroniser and its properties.
 */
#include "be_avsync_property.h"
#include "be_stream_kind.h"

BeAvsyncProperty::BeAvsyncProperty()
{
	BePropertyValue value;

	m_name = "sync";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = BE_AVSYNC_ID;
	BeProperty::Set("sync", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvsyncRtcProperty::BeAvsyncRtcProperty()
{
	m_name = "sync-rtc";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

/* A clock is passed by pointer alone: the value carries no bytes, only the pointer. */
bool BeAvsyncRtcProperty::Accepts(BeProperty *other)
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

bool BeAvsyncRtcProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = 0;
	value.value.binary.data = 0;
	return BeProperty::Set("sync-rtc", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeAvsyncRtcProperty::Set(BeRtc *rtc)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = 0;
	value.value.binary.data = rtc;
	return BeProperty::Set("sync-rtc", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvsyncElemIdProperty::BeAvsyncElemIdProperty()
{
	m_name = "sync-elemid";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAvsyncElemIdProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = 0;
	return BeProperty::Set("sync-elemid", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BeAvsyncElemIdProperty::Set(int id)
{
	BePropertyValue value;

	value.value.int32Value = id;
	value.type = BE_PROPERTY_TYPE_INT32;
	return BeProperty::Set("sync-elemid", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvsyncElemKindProperty::BeAvsyncElemKindProperty()
{
	m_name = "sync-elemkind";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAvsyncElemKindProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = 0;
	return BeProperty::Set("sync-elemkind", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BeAvsyncElemKindProperty::Set(int kind)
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
	return BeProperty::Set("sync-elemkind", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvsyncInportPtrProperty::BeAvsyncInportPtrProperty()
{
	m_name = "sync-inportptr";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

/* A port is passed by pointer alone, as the clock is. */
bool BeAvsyncInportPtrProperty::Accepts(BeProperty *other)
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

bool BeAvsyncInportPtrProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = 0;
	value.value.binary.data = 0;
	return BeProperty::Set("sync-inportptr", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeAvsyncInportPtrProperty::Set(BeMport *port)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = 0;
	value.value.binary.data = port;
	return BeProperty::Set("sync-inportptr", BE_PROPERTY_KIND_VALUE, &value, 1);
}
