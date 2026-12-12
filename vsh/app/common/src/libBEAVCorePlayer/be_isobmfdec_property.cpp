/*
 * The MP4 demultiplexer's properties.
 */
#include "be_codec_property.h"
#include "be_stream_kind.h"

BeIsobmfSdecProperty::~BeIsobmfSdecProperty()
{
	Clear();
}

BeIsobmfSdecProperty::BeIsobmfSdecProperty()
{
	BePropertyValue value;

	m_name = "sdec";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = BE_DECODER_ID_ISOBMF;
	BeProperty::Set("sdec", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeIsobmfPageSizeProperty::~BeIsobmfPageSizeProperty()
{
	Clear();
}

BeIsobmfPageSizeProperty::BeIsobmfPageSizeProperty()
{
	m_name = "isobmf-pagesize";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeIsobmfPageSizeProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = 1024;
	return BeProperty::Set("isobmf-pagesize", BE_PROPERTY_KIND_MAX, &value, 1);
}

bool BeIsobmfPageSizeProperty::Set(uint32_t size)
{
	BePropertyValue value;

	if (size > 1024)
		return false;
	value.value.uint32Value = size;
	value.type = BE_PROPERTY_TYPE_UINT32;
	return BeProperty::Set("isobmf-pagesize", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeIsobmfdecDmuxOrderProperty::~BeIsobmfdecDmuxOrderProperty()
{
	Clear();
}

BeIsobmfdecDmuxOrderProperty::BeIsobmfdecDmuxOrderProperty()
{
	m_name = "isobmfdec-dmux-order";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeIsobmfdecDmuxOrderProperty::SetSupported()
{
	BePropertyValue values[3];

	values[0].type = BE_PROPERTY_TYPE_UINT8;
	values[0].value.uint8Value = 0;
	values[1].type = BE_PROPERTY_TYPE_UINT8;
	values[1].value.uint8Value = 1;
	values[2].type = BE_PROPERTY_TYPE_UINT8;
	values[2].value.uint8Value = 2;
	return BeProperty::Set("isobmfdec-dmux-order", BE_PROPERTY_KIND_LIST, values, 3);
}

bool BeIsobmfdecDmuxOrderProperty::Set(uint8_t order)
{
	BePropertyValue value;

	value.value.uint8Value = order;
	value.type = BE_PROPERTY_TYPE_UINT8;
	return BeProperty::Set("isobmfdec-dmux-order", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeIsobmfdecAutoRewindProperty::~BeIsobmfdecAutoRewindProperty()
{
	Clear();
}

BeIsobmfdecAutoRewindProperty::BeIsobmfdecAutoRewindProperty()
{
	m_name = "isobmfdec-auto-rewind";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeIsobmfdecAutoRewindProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT8;
	values[0].value.uint8Value = 0;
	values[1].type = BE_PROPERTY_TYPE_UINT8;
	values[1].value.uint8Value = 1;
	return BeProperty::Set("isobmfdec-auto-rewind", BE_PROPERTY_KIND_LIST, values, 2);
}

bool BeIsobmfdecAutoRewindProperty::Set(uint8_t flag)
{
	BePropertyValue value;

	value.value.uint8Value = flag;
	value.type = BE_PROPERTY_TYPE_UINT8;
	return BeProperty::Set("isobmfdec-auto-rewind", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeIsobmfdecStartTimeoutProperty::~BeIsobmfdecStartTimeoutProperty()
{
	Clear();
}

BeIsobmfdecStartTimeoutProperty::BeIsobmfdecStartTimeoutProperty()
{
	m_name = "isobmfdec-start-timeout";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeIsobmfdecStartTimeoutProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_INT32;
	values[0].value.int32Value = 0;
	values[1].type = BE_PROPERTY_TYPE_INT32;
	values[1].value.int32Value = 300000;
	return BeProperty::Set("isobmfdec-start-timeout", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeIsobmfdecStartTimeoutProperty::Set(int32_t timeout)
{
	BePropertyValue value;

	value.value.int32Value = timeout;
	value.type = BE_PROPERTY_TYPE_INT32;
	return BeProperty::Set("isobmfdec-start-timeout", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeIsobmfdecOutportTrackIdxProperty::BeIsobmfdecOutportTrackIdxProperty()
{
	m_name = "isobmfdec-outport-trackidx";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeIsobmfdecOutportTrackIdxProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT16;
	value.value.uint16Value = 0;
	return BeProperty::Set("isobmfdec-outport-trackidx", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BeIsobmfdecOutportTrackIdxProperty::Set(uint16_t index)
{
	BePropertyValue value;

	value.value.uint16Value = index;
	value.type = BE_PROPERTY_TYPE_UINT16;
	return BeProperty::Set("isobmfdec-outport-trackidx", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeIsobmfdecOutportStreamKindProperty::BeIsobmfdecOutportStreamKindProperty()
{
	m_name = "isobmfdec-outport-streamkind";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeIsobmfdecOutportStreamKindProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = 0;
	return BeProperty::Set("isobmfdec-outport-streamkind", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BeIsobmfdecOutportStreamKindProperty::Set(int32_t kind)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = kind;
	if (!beIsValidStreamKind(kind))
		return false;
	return BeProperty::Set("isobmfdec-outport-streamkind", BE_PROPERTY_KIND_VALUE, &value, 1);
}
