/*
 * The MP3 decoder's properties.
 */
#include "be_codec_property.h"

BeMp3AdecProperty::~BeMp3AdecProperty()
{
	Clear();
}

BeMp3AdecProperty::BeMp3AdecProperty()
{
	BePropertyValue value;

	m_name = "adec";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = BE_DECODER_ID_MP3DEC;
	BeProperty::Set("adec", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeMp3VersionProperty::~BeMp3VersionProperty()
{
	Clear();
}

BeMp3VersionProperty::BeMp3VersionProperty()
{
	m_name = "mp3-version";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeMp3VersionProperty::SetSupported()
{
	BePropertyValue values[4];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 0;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 1;
	values[2].type = BE_PROPERTY_TYPE_UINT32;
	values[2].value.uint32Value = 2;
	values[3].type = BE_PROPERTY_TYPE_UINT32;
	values[3].value.uint32Value = 3;
	return BeProperty::Set("mp3-version", BE_PROPERTY_KIND_LIST, values, 4);
}

bool BeMp3VersionProperty::Set(uint32_t version)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = version;
	return BeProperty::Set("mp3-version", BE_PROPERTY_KIND_VALUE, &value, 1);
}
