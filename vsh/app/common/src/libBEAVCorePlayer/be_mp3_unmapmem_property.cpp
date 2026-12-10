/*
 * The MP3 decoder's unmapped-memory property.
 */
#include "be_mp3_unmapmem_property.h"

BeMp3InitWithUnmapMemProperty::~BeMp3InitWithUnmapMemProperty()
{
	Clear();
}

BeMp3InitWithUnmapMemProperty::BeMp3InitWithUnmapMemProperty()
{
	m_name = "mp3-initwith-unmapmem";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeMp3InitWithUnmapMemProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT8;
	values[0].value.uint8Value = 1;
	values[1].type = BE_PROPERTY_TYPE_UINT8;
	values[1].value.uint8Value = 0;
	return BeProperty::Set("mp3-initwith-unmapmem", BE_PROPERTY_KIND_LIST, values, 2);
}

bool BeMp3InitWithUnmapMemProperty::Set(uint8_t flag)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT8;
	value.value.uint8Value = flag;
	return BeProperty::Set("mp3-initwith-unmapmem", BE_PROPERTY_KIND_VALUE, &value, 1);
}
