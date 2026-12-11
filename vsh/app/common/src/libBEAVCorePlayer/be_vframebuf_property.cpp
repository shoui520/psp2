/*
 * The video frame buffer's properties.
 */
#include "be_vframebuf_property.h"

BeVframebufProperty::~BeVframebufProperty()
{
	Clear();
}

BeVframebufProperty::BeVframebufProperty()
{
	BePropertyValue value;

	m_name = "framebuf";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = BE_AVDATAID_VFRMBUF;
	BeProperty::Set("framebuf", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeVframebufCountProperty::~BeVframebufCountProperty()
{
	Clear();
}

BeVframebufCountProperty::BeVframebufCountProperty()
{
	m_name = "vframebuf-count";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeVframebufCountProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = BE_VFRAMEBUF_COUNT_MIN;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = BE_VFRAMEBUF_COUNT_MAX;
	return BeProperty::Set("vframebuf-count", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeVframebufCountProperty::Set(uint32_t count)
{
	BePropertyValue value;

	if (count < BE_VFRAMEBUF_COUNT_MIN || count > BE_VFRAMEBUF_COUNT_MAX)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = count;
	return BeProperty::Set("vframebuf-count", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeVframebufHoldCountProperty::~BeVframebufHoldCountProperty()
{
	Clear();
}

BeVframebufHoldCountProperty::BeVframebufHoldCountProperty()
{
	m_name = "vframebuf-hold-cnt";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeVframebufHoldCountProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 0;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 8;
	return BeProperty::Set("vframebuf-hold-cnt", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeVframebufHoldCountProperty::Set(uint32_t count)
{
	BePropertyValue value;

	if (count > 8)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = count;
	return BeProperty::Set("vframebuf-hold-cnt", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeVframebufSizeProperty::~BeVframebufSizeProperty()
{
	Clear();
}

BeVframebufSizeProperty::BeVframebufSizeProperty()
{
	m_name = "vframebuf-size";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeVframebufSizeProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 0x1800;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 0xA00000;
	return BeProperty::Set("vframebuf-size", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeVframebufSizeProperty::Set(uint32_t size)
{
	BePropertyValue value;

	if (size < 0x1800 || size > 0xA00000)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = size;
	return BeProperty::Set("vframebuf-size", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeVframebufAlignProperty::~BeVframebufAlignProperty()
{
	Clear();
}

BeVframebufAlignProperty::BeVframebufAlignProperty()
{
	m_name = "vframebuf-align";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeVframebufAlignProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 0;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 0x100000;
	return BeProperty::Set("vframebuf-align", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeVframebufAlignProperty::Set(uint32_t align)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = align;
	return BeProperty::Set("vframebuf-align", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeVframebufExtBufProperty::~BeVframebufExtBufProperty()
{
	Clear();
}

BeVframebufExtBufProperty::BeVframebufExtBufProperty()
{
	m_name = "vframebuf-extbuf";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeVframebufExtBufProperty::Accepts(BeProperty *other)
{
	uint32_t index;

	if (!other->IsSameName(this))
		return false;
	if (!IsValid() || !other->IsValid())
		return false;
	if (m_kind != BE_PROPERTY_KIND_VALUE)
		return false;
	if (m_values.Get(0)->type != BE_PROPERTY_TYPE_BINARY)
		return false;
	if (m_values.Get(0)->value.binary.size != 0)
		return false;
	if (other->GetKind() == BE_PROPERTY_KIND_VALUE) {
		return m_values.Get(0)->type == other->GetValue(0)->type &&
		       other->GetValue(0)->value.binary.size == 0 &&
		       other->GetValue(0)->value.binary.data != 0;
	}
	if (other->GetKind() == BE_PROPERTY_KIND_LIST) {
		/* every frame of the list has to be there */
		for (index = 0; index < (uint32_t)other->GetValueCount(); index++) {
			if (other->GetValue(index)->type != BE_PROPERTY_TYPE_BINARY ||
			    other->GetValue(index)->value.binary.size != 0 ||
			    other->GetValue(index)->value.binary.data == 0)
				return false;
		}
		return true;
	}
	return false;
}

bool BeVframebufExtBufProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = 0;
	value.value.binary.data = 0;
	return BeProperty::Set("vframebuf-extbuf", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeVframebufExtBufProperty::Set(void **buffers, uint32_t count)
{
	uint32_t index;

	if (buffers == 0 || count < BE_VFRAMEBUF_COUNT_MIN || count > BE_VFRAMEBUF_COUNT_MAX)
		return false;
	BePropertyValue values[count];
	for (index = 0; index < count; index++) {
		values[index].type = BE_PROPERTY_TYPE_BINARY;
		values[index].value.binary.size = 0;
		values[index].value.binary.data = buffers[index];
		if (buffers[index] == 0)
			return false;
	}
	return BeProperty::Set("vframebuf-extbuf", BE_PROPERTY_KIND_LIST, values, count);
}
