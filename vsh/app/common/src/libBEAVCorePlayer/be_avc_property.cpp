/*
 * The properties of an AVC stream and of the memory its decoder is given.
 */
#include "be_codec_property.h"

BeAvcVdecProperty::~BeAvcVdecProperty()
{
	Clear();
}

BeAvcVdecProperty::BeAvcVdecProperty()
{
	BePropertyValue value;

	m_name = "vdec";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = BE_DECODER_ID_AVCDEC;
	BeProperty::Set("vdec", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvcProfileProperty::~BeAvcProfileProperty()
{
	Clear();
}

BeAvcProfileProperty::BeAvcProfileProperty()
{
	m_name = "avc-profile";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAvcProfileProperty::SetSupported()
{
	BePropertyValue values[4];

	values[0].type = BE_PROPERTY_TYPE_UINT16;
	values[0].value.uint16Value = 66;
	values[1].type = BE_PROPERTY_TYPE_UINT16;
	values[1].value.uint16Value = 77;
	values[2].type = BE_PROPERTY_TYPE_UINT16;
	values[2].value.uint16Value = 100;
	values[3].type = BE_PROPERTY_TYPE_UINT16;
	values[3].value.uint16Value = 128;
	return BeProperty::Set("avc-profile", BE_PROPERTY_KIND_LIST, values, 4);
}

bool BeAvcProfileProperty::Set(uint16_t profile)
{
	BePropertyValue value;

	switch (profile) {
	case 66:
	case 77:
	case 100:
	case 128:
		break;
	default:
		return false;
	}
	value.type = BE_PROPERTY_TYPE_UINT16;
	value.value.uint16Value = profile;
	return BeProperty::Set("avc-profile", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvcLevelProperty::~BeAvcLevelProperty()
{
	Clear();
}

BeAvcLevelProperty::BeAvcLevelProperty()
{
	m_name = "avc-level";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAvcLevelProperty::SetSupported()
{
	BePropertyValue values[16];

	values[0].type = BE_PROPERTY_TYPE_UINT16;
	values[0].value.uint16Value = 10;
	values[1].type = BE_PROPERTY_TYPE_UINT16;
	values[1].value.uint16Value = 111;
	values[2].type = BE_PROPERTY_TYPE_UINT16;
	values[2].value.uint16Value = 11;
	values[3].type = BE_PROPERTY_TYPE_UINT16;
	values[3].value.uint16Value = 12;
	values[4].type = BE_PROPERTY_TYPE_UINT16;
	values[4].value.uint16Value = 13;
	values[5].type = BE_PROPERTY_TYPE_UINT16;
	values[5].value.uint16Value = 20;
	values[6].type = BE_PROPERTY_TYPE_UINT16;
	values[6].value.uint16Value = 21;
	values[7].type = BE_PROPERTY_TYPE_UINT16;
	values[7].value.uint16Value = 22;
	values[8].type = BE_PROPERTY_TYPE_UINT16;
	values[8].value.uint16Value = 30;
	values[9].type = BE_PROPERTY_TYPE_UINT16;
	values[9].value.uint16Value = 31;
	values[10].type = BE_PROPERTY_TYPE_UINT16;
	values[10].value.uint16Value = 32;
	values[11].type = BE_PROPERTY_TYPE_UINT16;
	values[11].value.uint16Value = 40;
	values[12].type = BE_PROPERTY_TYPE_UINT16;
	values[12].value.uint16Value = 41;
	values[13].type = BE_PROPERTY_TYPE_UINT16;
	values[13].value.uint16Value = 42;
	values[14].type = BE_PROPERTY_TYPE_UINT16;
	values[14].value.uint16Value = 50;
	values[15].type = BE_PROPERTY_TYPE_UINT16;
	values[15].value.uint16Value = 51;
	return BeProperty::Set("avc-level", BE_PROPERTY_KIND_LIST, values, 16);
}

bool BeAvcLevelProperty::Set(uint16_t level)
{
	BePropertyValue value;

	switch (level) {
	case 10:
	case 111:
	case 11:
	case 12:
	case 13:
	case 20:
	case 21:
	case 22:
	case 30:
	case 31:
	case 32:
	case 40:
	case 41:
	case 42:
	case 50:
	case 51:
		break;
	default:
		return false;
	}
	value.type = BE_PROPERTY_TYPE_UINT16;
	value.value.uint16Value = level;
	return BeProperty::Set("avc-level", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvcRefFramesProperty::~BeAvcRefFramesProperty()
{
	Clear();
}

BeAvcRefFramesProperty::BeAvcRefFramesProperty()
{
	m_name = "avc-refframes";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAvcRefFramesProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 1;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 16;
	return BeProperty::Set("avc-refframes", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeAvcRefFramesProperty::Set(uint32_t count)
{
	BePropertyValue value;

	if (count < 1 || count > 16)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = count;
	return BeProperty::Set("avc-refframes", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvcMaxWidthProperty::~BeAvcMaxWidthProperty()
{
	Clear();
}

BeAvcMaxWidthProperty::BeAvcMaxWidthProperty()
{
	m_name = "avc-max-width";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAvcMaxWidthProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 64;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 1920;
	return BeProperty::Set("avc-max-width", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeAvcMaxWidthProperty::Set(uint32_t width)
{
	BePropertyValue value;

	if (width < 64 || width > 1920)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = width;
	return BeProperty::Set("avc-max-width", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvcMaxHeightProperty::~BeAvcMaxHeightProperty()
{
	Clear();
}

BeAvcMaxHeightProperty::BeAvcMaxHeightProperty()
{
	m_name = "avc-max-height";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAvcMaxHeightProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 64;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 1088;
	return BeProperty::Set("avc-max-height", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeAvcMaxHeightProperty::Set(uint32_t height)
{
	BePropertyValue value;

	if (height < 64 || height > 1088)
		return false;
	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = height;
	return BeProperty::Set("avc-max-height", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvcMemRestrictProperty::~BeAvcMemRestrictProperty()
{
	Clear();
}

BeAvcMemRestrictProperty::BeAvcMemRestrictProperty()
{
	m_name = "avc-mem-restrict";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAvcMemRestrictProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = 0;
	return BeProperty::Set("avc-mem-restrict", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BeAvcMemRestrictProperty::Set(uint32_t restrict)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = restrict;
	return BeProperty::Set("avc-mem-restrict", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvcDmemOffsetProperty::~BeAvcDmemOffsetProperty()
{
	Clear();
}

BeAvcDmemOffsetProperty::BeAvcDmemOffsetProperty()
{
	m_name = "avc-dmem-offset";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAvcDmemOffsetProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT64;
	value.value.int64Value = 0;
	return BeProperty::Set("avc-dmem-offset", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BeAvcDmemOffsetProperty::Set(int64_t offset)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT64;
	value.value.int64Value = offset;
	return BeProperty::Set("avc-dmem-offset", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvcDmemSizeProperty::~BeAvcDmemSizeProperty()
{
	Clear();
}

BeAvcDmemSizeProperty::BeAvcDmemSizeProperty()
{
	m_name = "avc-dmem-size";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAvcDmemSizeProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = 0;
	return BeProperty::Set("avc-dmem-size", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BeAvcDmemSizeProperty::Set(uint64_t size)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = size;
	return BeProperty::Set("avc-dmem-size", BE_PROPERTY_KIND_VALUE, &value, 1);
}
