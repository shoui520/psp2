/*
 * The closed-caption decoder's id property.
 */
#include "be_codec_property.h"

BeClosedCaptionProperty::~BeClosedCaptionProperty()
{
	Clear();
}

BeClosedCaptionProperty::BeClosedCaptionProperty()
{
	BePropertyValue value;

	m_name = "closed-caption";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = BE_DECODER_ID_CCDATA;
	BeProperty::Set("closed-caption", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeClosedCaptionProperty::SetSupported()
{
	return true;
}

bool BeClosedCaptionProperty::Set()
{
	return true;
}
