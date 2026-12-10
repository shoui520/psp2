/*
 * The AAC decoder's properties.
 */
#include "be_codec_property.h"

BeAacAdecProperty::~BeAacAdecProperty()
{
	Clear();
}

BeAacAdecProperty::BeAacAdecProperty()
{
	BePropertyValue value;

	m_name = "adec";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = BE_DECODER_ID_AACDEC;
	BeProperty::Set("adec", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAacAdtsFlagProperty::~BeAacAdtsFlagProperty()
{
	Clear();
}

BeAacAdtsFlagProperty::BeAacAdtsFlagProperty()
{
	m_name = "aac-adts-flag";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAacAdtsFlagProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 1;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 0;
	return BeProperty::Set("aac-adts-flag", BE_PROPERTY_KIND_LIST, values, 2);
}

bool BeAacAdtsFlagProperty::Set(uint32_t flag)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = flag;
	return BeProperty::Set("aac-adts-flag", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAacInitWithSbrFlagProperty::~BeAacInitWithSbrFlagProperty()
{
	Clear();
}

BeAacInitWithSbrFlagProperty::BeAacInitWithSbrFlagProperty()
{
	m_name = "aac-initwith-sbrflag";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAacInitWithSbrFlagProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT8;
	values[0].value.uint8Value = 1;
	values[1].type = BE_PROPERTY_TYPE_UINT8;
	values[1].value.uint8Value = 0;
	return BeProperty::Set("aac-initwith-sbrflag", BE_PROPERTY_KIND_LIST, values, 2);
}

bool BeAacInitWithSbrFlagProperty::Set(uint8_t flag)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT8;
	value.value.uint8Value = flag;
	return BeProperty::Set("aac-initwith-sbrflag", BE_PROPERTY_KIND_VALUE, &value, 1);
}
