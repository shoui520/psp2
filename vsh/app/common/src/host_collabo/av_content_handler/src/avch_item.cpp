/*
 * SceAvContentHandler: the property value helpers the handler fills its lists with (Sony's code
 * for them starts at 0x810127EA, after the item serialization). The file, class and method names
 * are ours.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/stdlib.h>
#include "avch_internal.h"

void HostAvchPropertyVar::Clear()
{
	m_value.Clear();
}

HostAvchPropertyVar::HostAvchPropertyVar()
{
	m_value.Clear();
}

void HostAvchPropertyVar::SetInt(int id, SceInt32 value)
{
	m_value.m_int = value;
	m_value.m_id = id;
	m_value.m_type = HOST_AVCH_PROPERTY_TYPE_INT;
}

void HostAvchPropertyVar::SetInt64(int id, SceInt64 value)
{
	m_value.m_int64 = value;
	m_value.m_id = id;
	m_value.m_type = HOST_AVCH_PROPERTY_TYPE_INT64;
}

void HostAvchPropertyVar::SetString(int id, const paf::string &value)
{
	m_value.m_string = value;
	m_value.m_id = id;
	m_value.m_type = HOST_AVCH_PROPERTY_TYPE_STRING;
}

void HostAvchPropertyVar::SetBool(int id, bool value)
{
	m_value.m_bool = value;
	m_value.m_id = id;
	m_value.m_type = HOST_AVCH_PROPERTY_TYPE_BOOL;
}

void HostAvchPropertyVar::SetDateTime(int id, const paf::datetime::DateTime &value)
{
	m_value.m_dateTime = value;
	m_value.m_id = id;
	m_value.m_type = HOST_AVCH_PROPERTY_TYPE_DATETIME;
}

void HostAvchPropertyVar::SetOhfi(int id, SceUInt64 value)
{
	m_value.m_int64 = value;
	m_value.m_id = id;
	m_value.m_type = HOST_AVCH_PROPERTY_TYPE_OHFI;
}

void HostAvchPropertyVar::SetUInt64(int id, SceUInt64 value)
{
	m_value.m_int64 = value;
	m_value.m_id = id;
	m_value.m_type = HOST_AVCH_PROPERTY_TYPE_UINT64;
}

HostAvchPropertySetter::HostAvchPropertySetter(HostAvchPropertyValue *value) : m_value(value)
{
	value->Clear();
}

void HostAvchPropertySetter::SetString(int id, const char *value)
{
	m_value->m_string.assign(value, value != NULL ? sce_paf_strlen(value) : 0);
	m_value->m_id = id;
	m_value->m_type = HOST_AVCH_PROPERTY_TYPE_STRING;
}

void HostAvchPropertySetter::SetInt(int id, SceInt32 value)
{
	m_value->m_int = value;
	m_value->m_type = HOST_AVCH_PROPERTY_TYPE_INT;
	m_value->m_id = id;
}

void HostAvchPropertySetter::SetInt64(int id, SceInt64 value)
{
	m_value->m_int64 = value;
	m_value->m_type = HOST_AVCH_PROPERTY_TYPE_INT64;
	m_value->m_id = id;
}

void HostAvchMetadataObject::Clear()
{
	m_ohfi = (SceUInt64)-1;
	m_kind = 0;
	m_ohfiParent = (SceUInt64)-1;
	m_isNew = true;
	m_status = 0;
	m_title.clear();
	m_path.clear();
	m_properties.m_values.clear();
	m_type = 0;
}

HostAvchHostConfig::HostAvchHostConfig()
{
	m_powerMode = 0;
	m_powerSubMode = 0;
	m_minBatteryLevel = 35;
	m_timeoutMode = 0;
	m_timeout = 15000;
	m_notifyMode = 0;
	m_notifyLevel = 0;
	m_retryMode = 0;
	m_retryTimeout = 15000;
	m_reservedSize = 0;
	m_option = 0;
	m_reservedLimit = 0;
}

HostAvchHostParam::HostAvchHostParam(int type, int id, int index, int value)
{
	m_value = 0;
	m_id = 0;
	m_index = 0;
	if (type == AVCH_HOST_PARAM_TYPE_SET) {
		m_id = id;
		m_index = index;
		m_value = value;
	}
}

int avchGetOhfiStorage(SceUInt64 ohfi)
{
	SceUInt32 flags = (SceUInt32)(ohfi >> 32);

	for (int i = 1; i <= 4; i++) {
		if ((flags & (1ULL << i)) != 0)
			return i;
	}
	return 0;
}

int avchGetOhfiGroup(SceUInt64 ohfi)
{
	int group = 0;

	if (ohfi != (SceUInt64)-1) {
		if ((ohfi & HOST_AVCH_OHFI_GROUP_1) != 0)
			group = 1;
		else if ((ohfi & HOST_AVCH_OHFI_GROUP_2) != 0)
			group = 2;
		else if ((ohfi & HOST_AVCH_OHFI_GROUP_3) != 0)
			group = 3;
	}
	return group;
}

bool avchHasOhfiGroup(SceUInt64 ohfi)
{
	bool grouped = false;

	if (ohfi != (SceUInt64)-1) {
		if ((ohfi & HOST_AVCH_OHFI_GROUP_1) != 0 || (ohfi & HOST_AVCH_OHFI_GROUP_2) != 0 ||
		    (ohfi & HOST_AVCH_OHFI_GROUP_3) != 0)
			grouped = true;
	}
	return grouped;
}

bool avchIsThumbnailPropertyId(int id)
{
	bool thumbnail = false;

	switch (id) {
	case 1:
	case HOST_AVCH_PROPERTY_THUMBNAIL_SOURCE_TYPE:
	case HOST_AVCH_PROPERTY_THUMBNAIL_ORIENTATION:
	case HOST_AVCH_PROPERTY_THUMBNAIL_WIDTH:
	case HOST_AVCH_PROPERTY_THUMBNAIL_HEIGHT:
	case HOST_AVCH_PROPERTY_THUMBNAIL_CODEC:
	case HOST_AVCH_PROPERTY_THUMBNAIL_ASPECT_RATIO:
		thumbnail = true;
		break;
	}
	return thumbnail;
}

bool avchIsValidPropertyId(int id)
{
	if (id < 0)
		return false;
	if (id > 77)
		return false;
	return true;
}
