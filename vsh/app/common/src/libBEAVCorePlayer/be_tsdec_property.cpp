/*
 * The transport-stream demultiplexer's properties.
 */
#include "be_codec_property.h"
#include "be_stream_kind.h"

BeTsSdecProperty::~BeTsSdecProperty()
{
	Clear();
}

BeTsSdecProperty::BeTsSdecProperty()
{
	BePropertyValue value;

	m_name = "sdec";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = BE_DECODER_ID_MPEG2TS;
	BeProperty::Set("sdec", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeTsdecOptProperty::~BeTsdecOptProperty()
{
	Clear();
}

BeTsdecOptProperty::BeTsdecOptProperty()
{
	m_name = "tsdecopt";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeTsdecOptProperty::Accepts(BeProperty *other)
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
	return m_values.Get(0)->value.binary.size == other->GetValue(0)->value.binary.size &&
	       other->GetValue(0)->value.binary.data != 0;
}

bool BeTsdecOptProperty::SetSupported()
{
	BeTsdecOption option;
	BePropertyValue value;

	option.userData = 0;
	option.extraHeaderSize = 0;
	option.extraHeaderBeforeSync = false;
	option.streamInfo = 0;
	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = sizeof(option);
	value.value.binary.data = &option;
	return BeProperty::Set("tsdecopt", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeTsdecOptProperty::Set(BeTsdecOption *option)
{
	BeTsdecOption defaults;
	BePropertyValue value;

	defaults.userData = 0;
	defaults.extraHeaderSize = 0;
	defaults.extraHeaderBeforeSync = false;
	defaults.streamInfo = 0;
	if (option == 0)
		option = &defaults;
	if (option->extraHeaderSize < 0)
		return false;
	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = sizeof(*option);
	value.value.binary.data = option;
	return BeProperty::Set("tsdecopt", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeTsdecRbufPacketSizeProperty::~BeTsdecRbufPacketSizeProperty()
{
	Clear();
}

BeTsdecRbufPacketSizeProperty::BeTsdecRbufPacketSizeProperty()
{
	m_name = "tsdec-rbufpktsize";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeTsdecRbufPacketSizeProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 256;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 4096;
	return BeProperty::Set("tsdec-rbufpktsize", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeTsdecRbufPacketSizeProperty::Set(uint32_t size)
{
	BePropertyValue value;

	if (size < 256 || size > 4096)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = size;
	return BeProperty::Set("tsdec-rbufpktsize", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeTsdecOutportPidProperty::BeTsdecOutportPidProperty()
{
	m_name = "tsdec-outport-pid";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeTsdecOutportPidProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT16;
	values[0].value.uint16Value = 0x11;
	values[1].type = BE_PROPERTY_TYPE_UINT16;
	values[1].value.uint16Value = 0x1FFE;
	return BeProperty::Set("tsdec-outport-pid", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeTsdecOutportPidProperty::Set(uint16_t pid)
{
	BePropertyValue value;

	if (pid < 0x11 || pid > 0x1FFE)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT16;
	value.value.uint16Value = pid;
	return BeProperty::Set("tsdec-outport-pid", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeTsdecOutportStreamKindProperty::BeTsdecOutportStreamKindProperty()
{
	m_name = "tsdec-outport-streamkind";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeTsdecOutportStreamKindProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = 0;
	return BeProperty::Set("tsdec-outport-streamkind", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BeTsdecOutportStreamKindProperty::Set(int32_t kind)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = kind;
	if (!beIsValidStreamKind(kind))
		return false;
	return BeProperty::Set("tsdec-outport-streamkind", BE_PROPERTY_KIND_VALUE, &value, 1);
}
