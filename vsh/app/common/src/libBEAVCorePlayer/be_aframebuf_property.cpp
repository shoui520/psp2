/*
 * The audio frame buffer's properties.
 */
#include "be_aframebuf_property.h"

BeFramebufProperty::~BeFramebufProperty()
{
	Clear();
}

BeFramebufProperty::BeFramebufProperty()
{
	BePropertyValue value;

	m_name = "framebuf";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = BE_AVDATAID_AFRMBUF;
	BeProperty::Set("framebuf", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAframebufCountProperty::~BeAframebufCountProperty()
{
	Clear();
}

BeAframebufCountProperty::BeAframebufCountProperty()
{
	m_name = "aframebuf-count";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAframebufCountProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 24;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 188;
	return BeProperty::Set("aframebuf-count", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeAframebufCountProperty::Set(uint32_t count)
{
	BePropertyValue value;

	if (count < 24 || count > 188)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = count;
	return BeProperty::Set("aframebuf-count", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAframebufHoldCountProperty::~BeAframebufHoldCountProperty()
{
	Clear();
}

BeAframebufHoldCountProperty::BeAframebufHoldCountProperty()
{
	m_name = "aframebuf-hold-cnt";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAframebufHoldCountProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 1;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 186;
	return BeProperty::Set("aframebuf-hold-cnt", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeAframebufHoldCountProperty::Set(uint32_t count)
{
	BePropertyValue value;

	if (count < 1 || count > 186)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = count;
	return BeProperty::Set("aframebuf-hold-cnt", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAframebufSizeProperty::~BeAframebufSizeProperty()
{
	Clear();
}

BeAframebufSizeProperty::BeAframebufSizeProperty()
{
	m_name = "aframebuf-size";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAframebufSizeProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 0x200;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 0x100000;
	return BeProperty::Set("aframebuf-size", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeAframebufSizeProperty::Set(uint32_t size)
{
	BePropertyValue value;

	if (size < 0x200 || size > 0x100000)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = size;
	return BeProperty::Set("aframebuf-size", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAframebufAlignProperty::~BeAframebufAlignProperty()
{
	Clear();
}

BeAframebufAlignProperty::BeAframebufAlignProperty()
{
	m_name = "aframebuf-align";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAframebufAlignProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 0;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 0x100000;
	return BeProperty::Set("aframebuf-align", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeAframebufAlignProperty::Set(uint32_t align)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = align;
	return BeProperty::Set("aframebuf-align", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAframebufExtBufProperty::~BeAframebufExtBufProperty()
{
	Clear();
}

BeAframebufExtBufProperty::BeAframebufExtBufProperty()
{
	m_name = "aframebuf-extbuf";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAframebufExtBufProperty::Accepts(BeProperty *other)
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

bool BeAframebufExtBufProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = 0;
	value.value.binary.data = 0;
	return BeProperty::Set("aframebuf-extbuf", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeAframebufExtBufProperty::Set(void *buffer)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = 0;
	value.value.binary.data = buffer;
	return BeProperty::Set("aframebuf-extbuf", BE_PROPERTY_KIND_VALUE, &value, 1);
}
