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
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = BE_DECODER_ID_MPEG2TS;
	BeProperty::Set("sdec", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeTsdecRbufPacketSizeProperty::~BeTsdecRbufPacketSizeProperty()
{
	Clear();
}

BeTsdecRbufPacketSizeProperty::BeTsdecRbufPacketSizeProperty()
{
	m_name = "tsdec-rbufpktsize";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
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
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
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
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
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
