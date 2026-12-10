/*
 * The ring buffer's properties.
 */
#include "be_ringbuf_property.h"
#include "be_path.h"

BeRingbufProperty::~BeRingbufProperty()
{
	Clear();
}

BeRingbufProperty::BeRingbufProperty()
{
	BePropertyValue value;

	m_name = "ringbuf";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	value.type = BE_PROPERTY_TYPE_NONE;
	BeProperty::Set("ringbuf", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeRingbufReadChunkSizeProperty::~BeRingbufReadChunkSizeProperty()
{
	Clear();
}

BeRingbufReadChunkSizeProperty::BeRingbufReadChunkSizeProperty()
{
	m_name = "ringbuf-rchunksize";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeRingbufReadChunkSizeProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 0x40;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 0x10000;
	return BeProperty::Set("ringbuf-rchunksize", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeRingbufReadChunkSizeProperty::Set(uint32_t size)
{
	BePropertyValue value;

	if (size < 0x40 || size > 0x10000)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = size;
	return BeProperty::Set("ringbuf-rchunksize", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeRingbufSizeProperty::~BeRingbufSizeProperty()
{
	Clear();
}

BeRingbufSizeProperty::BeRingbufSizeProperty()
{
	m_name = "ringbuf-size";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeRingbufSizeProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 0x20000;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 0x40000000;
	return BeProperty::Set("ringbuf-size", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeRingbufSizeProperty::Set(uint32_t size)
{
	BePropertyValue value;

	if (size < 0x20000 || size > 0x40000000)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = size;
	return BeProperty::Set("ringbuf-size", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeRingbufCenterProperty::~BeRingbufCenterProperty()
{
	Clear();
}

BeRingbufCenterProperty::BeRingbufCenterProperty()
{
	m_name = "ringbuf-center";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeRingbufCenterProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 1;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 50;
	return BeProperty::Set("ringbuf-center", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeRingbufCenterProperty::Set(uint32_t center)
{
	BePropertyValue value;

	if (center < 1 || center > 50)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = center;
	return BeProperty::Set("ringbuf-center", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeRingbufTempPurlProperty::~BeRingbufTempPurlProperty()
{
	Clear();
}

BeRingbufTempPurlProperty::BeRingbufTempPurlProperty()
{
	m_name = "ringbuf-temppurl";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeRingbufTempPurlProperty::Accepts(BeProperty *other)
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
	if (m_values.Get(0)->value.string == 0 && beIsLocalPath(other->GetValue(0)->value.string))
		return true;
	return false;
}

bool BeRingbufTempPurlProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_STRING;
	value.value.string = 0;
	return BeProperty::Set("ringbuf-temppurl", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeRingbufTempPurlProperty::Set(const char *url)
{
	BePropertyValue value;

	if (url == 0)
		return false;
	value.type = BE_PROPERTY_TYPE_STRING;
	value.value.string = (char *)url;
	return BeProperty::Set("ringbuf-temppurl", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeRingbufFlushWaitProperty::~BeRingbufFlushWaitProperty()
{
	Clear();
}

BeRingbufFlushWaitProperty::BeRingbufFlushWaitProperty()
{
	m_name = "ringbuf-flushwait";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeRingbufFlushWaitProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_INT32;
	values[0].value.int32Value = -1;
	values[1].type = BE_PROPERTY_TYPE_INT32;
	values[1].value.int32Value = 0x8000000;
	return BeProperty::Set("ringbuf-flushwait", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeRingbufFlushWaitProperty::Set(int32_t wait)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = wait;
	return BeProperty::Set("ringbuf-flushwait", BE_PROPERTY_KIND_VALUE, &value, 1);
}
