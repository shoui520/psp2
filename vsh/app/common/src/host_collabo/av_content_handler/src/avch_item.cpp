/*
 * SceAvContentHandler: the property value helpers the handler fills its lists with (Sony's code
 * for them starts at 0x810127EA, after the item serialization). The file, class and method names
 * are ours.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/stdlib.h>
#include <std/algorithm>
#include "avch_internal.h"

SceUInt32 HostAvchItemRecord::Serialize(HostAvchSerialBuffer *buffer, SceUInt32 offset) const
{
	SceUInt32 size = buffer->capacity() + m_tempPath.length() + 16;

	if (buffer->capacity() < size)
		buffer->reserve(size);
	buffer->resize(size);
	sce_paf_memcpy(&buffer->at(offset), &m_saved[0], sizeof(m_saved[0]));
	sce_paf_memcpy(&buffer->at(offset + 4), &m_saved[1], sizeof(m_saved[1]));
	sce_paf_memcpy(&buffer->at(offset + 8), &m_saved[2], sizeof(m_saved[2]));
	size = m_tempPath.length();
	sce_paf_memcpy(&buffer->at(offset + 12), &size, sizeof(size));
	offset += 16;
	if (size != 0) {
		sce_paf_memcpy(&buffer->at(offset), m_tempPath.c_str(), size);
		offset += size;
	}
	return offset;
}

SceUInt32 HostAvchItemRecord::Deserialize(const HostAvchSerialBuffer &buffer, SceUInt32 offset)
{
	SceUInt32 length = 0;

	sce_paf_memcpy(&m_saved[0], &buffer.at(offset), sizeof(m_saved[0]));
	sce_paf_memcpy(&m_saved[1], &buffer.at(offset + 4), sizeof(m_saved[1]));
	sce_paf_memcpy(&m_saved[2], &buffer.at(offset + 8), sizeof(m_saved[2]));
	sce_paf_memcpy(&length, &buffer.at(offset + 12), sizeof(length));
	offset += 16;
	if (length != 0) {
		m_tempPath.assign((const char *)&buffer.at(offset), length);
		offset += length;
	}
	return offset;
}

SceUInt32 HostAvchSerialProperty::Serialize(HostAvchSerialBuffer *buffer, SceUInt32 offset) const
{
	SceUInt32 size = buffer->capacity() + m_value.m_string.length() + m_value.m_binary.size() + 44;

	if (buffer->capacity() < size)
		buffer->reserve(size);
	buffer->resize(size);
	sce_paf_memcpy(&buffer->at(offset), &m_value.m_int64, sizeof(m_value.m_int64));
	sce_paf_memcpy(&buffer->at(offset + 8), &m_value.m_dateTime.m_year,
		       sizeof(m_value.m_dateTime.m_year));
	sce_paf_memcpy(&buffer->at(offset + 10), &m_value.m_dateTime.m_month,
		       sizeof(m_value.m_dateTime.m_month));
	sce_paf_memcpy(&buffer->at(offset + 12), &m_value.m_dateTime.m_day,
		       sizeof(m_value.m_dateTime.m_day));
	sce_paf_memcpy(&buffer->at(offset + 14), &m_value.m_dateTime.m_hour,
		       sizeof(m_value.m_dateTime.m_hour));
	sce_paf_memcpy(&buffer->at(offset + 16), &m_value.m_dateTime.m_minute,
		       sizeof(m_value.m_dateTime.m_minute));
	sce_paf_memcpy(&buffer->at(offset + 18), &m_value.m_dateTime.m_second,
		       sizeof(m_value.m_dateTime.m_second));
	sce_paf_memcpy(&buffer->at(offset + 20), &m_value.m_dateTime.m_microsecond,
		       sizeof(m_value.m_dateTime.m_microsecond));
	sce_paf_memcpy(&buffer->at(offset + 24), &m_value.m_dateTime.m_tz_offset,
		       sizeof(m_value.m_dateTime.m_tz_offset));
	size = m_value.m_string.length();
	sce_paf_memcpy(&buffer->at(offset + 28), &size, sizeof(size));
	offset += 32;
	if (size != 0) {
		sce_paf_memcpy(&buffer->at(offset), m_value.m_string.c_str(), size);
		offset += size;
	}
	size = m_value.m_binary.size();
	sce_paf_memcpy(&buffer->at(offset), &size, sizeof(size));
	offset += 4;
	if (size != 0) {
		sce_paf_memcpy(&buffer->at(offset), &m_value.m_binary.at(0), size);
		offset += size;
	}
	sce_paf_memcpy(&buffer->at(offset), &m_value.m_id, sizeof(m_value.m_id));
	sce_paf_memcpy(&buffer->at(offset + 4), &m_value.m_type, sizeof(m_value.m_type));
	return offset + 8;
}

SceUInt32 HostAvchSerialProperty::Deserialize(const HostAvchSerialBuffer &buffer, SceUInt32 offset)
{
	SceUInt32 length = 0;

	sce_paf_memcpy(&m_value.m_int64, &buffer.at(offset), sizeof(m_value.m_int64));
	sce_paf_memcpy(&m_value.m_dateTime.m_year, &buffer.at(offset + 8),
		       sizeof(m_value.m_dateTime.m_year));
	sce_paf_memcpy(&m_value.m_dateTime.m_month, &buffer.at(offset + 10),
		       sizeof(m_value.m_dateTime.m_month));
	sce_paf_memcpy(&m_value.m_dateTime.m_day, &buffer.at(offset + 12),
		       sizeof(m_value.m_dateTime.m_day));
	sce_paf_memcpy(&m_value.m_dateTime.m_hour, &buffer.at(offset + 14),
		       sizeof(m_value.m_dateTime.m_hour));
	sce_paf_memcpy(&m_value.m_dateTime.m_minute, &buffer.at(offset + 16),
		       sizeof(m_value.m_dateTime.m_minute));
	sce_paf_memcpy(&m_value.m_dateTime.m_second, &buffer.at(offset + 18),
		       sizeof(m_value.m_dateTime.m_second));
	sce_paf_memcpy(&m_value.m_dateTime.m_microsecond, &buffer.at(offset + 20),
		       sizeof(m_value.m_dateTime.m_microsecond));
	sce_paf_memcpy(&m_value.m_dateTime.m_tz_offset, &buffer.at(offset + 24),
		       sizeof(m_value.m_dateTime.m_tz_offset));
	sce_paf_memcpy(&length, &buffer.at(offset + 28), sizeof(length));
	offset += 32;
	if (length != 0) {
		m_value.m_string.assign((const char *)&buffer.at(offset), length);
		offset += length;
	}
	sce_paf_memcpy(&length, &buffer.at(offset), sizeof(length));
	offset += 4;
	if (length != 0) {
		if (m_value.m_binary.capacity() < length)
			m_value.m_binary.reserve(length);
		m_value.m_binary.resize(length);
		sce_paf_memcpy(&m_value.m_binary.at(0), &buffer.at(offset), length);
		offset += length;
	}
	sce_paf_memcpy(&m_value.m_id, &buffer.at(offset), sizeof(m_value.m_id));
	sce_paf_memcpy(&m_value.m_type, &buffer.at(offset + 4), sizeof(m_value.m_type));
	return offset + 8;
}

SceUInt32 HostAvchItem::Serialize(HostAvchSerialBuffer *buffer, SceUInt32 offset) const
{
	SceUInt32 size = buffer->capacity() + m_path.length() + 49;

	if (buffer->capacity() < size)
		buffer->reserve(size);
	buffer->resize(size);
	sce_paf_memcpy(&buffer->at(offset), &m_type, sizeof(m_type));
	size = m_path.length();
	sce_paf_memcpy(&buffer->at(offset + 4), &size, sizeof(size));
	offset += 8;
	if (size != 0) {
		sce_paf_memcpy(&buffer->at(offset), m_path.c_str(), size);
		offset += size;
	}
	offset = m_statusMgr->Serialize(buffer, offset);
	sce_paf_memcpy(&buffer->at(offset), &m_conflictResult, sizeof(m_conflictResult));
	sce_paf_memcpy(&buffer->at(offset + 4), &m_conflictOption, sizeof(m_conflictOption));
	sce_paf_memcpy(&buffer->at(offset + 8), &m_size, sizeof(m_size));
	size = m_properties.m_values.size();
	sce_paf_memcpy(&buffer->at(offset + 16), &size, sizeof(size));
	offset += 20;
	for (SceUInt32 i = 0; i < size; i++) {
		HostAvchSerialProperty property(m_properties.m_values.at(i));

		offset = property.Serialize(buffer, offset);
	}
	sce_paf_memcpy(&buffer->at(offset), &m_state, sizeof(m_state));
	sce_paf_memcpy(&buffer->at(offset + 4), &m_error, sizeof(m_error));

	SceUInt8 present = 0;

	if (m_record.get() != NULL) {
		present = 1;
		sce_paf_memcpy(&buffer->at(offset + 8), &present, sizeof(present));
		offset = m_record->Serialize(buffer, offset + 9);
	} else {
		sce_paf_memcpy(&buffer->at(offset + 8), &present, sizeof(present));
		offset += 9;
	}

	SceUInt32 next = offset + 4;

	sce_paf_memcpy(&buffer->at(offset), &m_storageIndex, sizeof(m_storageIndex));
	sce_paf_memcpy(&buffer->at(next), &m_parentOhfi, sizeof(m_parentOhfi));
	return next + 8;
}

SceUInt32 HostAvchItem::Deserialize(const HostAvchSerialBuffer &buffer, SceUInt32 offset)
{
	SceUInt32 length = 0;

	sce_paf_memcpy(&m_type, &buffer.at(offset), sizeof(m_type));
	length = m_path.length();
	sce_paf_memcpy(&length, &buffer.at(offset + 4), sizeof(length));
	offset += 8;
	if (length != 0) {
		m_path.assign((const char *)&buffer.at(offset), length);
		offset += length;
	}
	offset = m_statusMgr->Deserialize(buffer, offset);
	sce_paf_memcpy(&m_conflictResult, &buffer.at(offset), sizeof(m_conflictResult));
	sce_paf_memcpy(&m_conflictOption, &buffer.at(offset + 4), sizeof(m_conflictOption));
	sce_paf_memcpy(&m_size, &buffer.at(offset + 8), sizeof(m_size));
	sce_paf_memcpy(&length, &buffer.at(offset + 16), sizeof(length));
	offset += 20;
	if (m_properties.m_values.capacity() < length)
		m_properties.m_values.reserve(length);
	m_properties.m_values.resize(length, HostAvchPropertyValue());
	for (SceUInt32 i = 0; i < length; i++) {
		HostAvchSerialProperty property;

		offset = property.Deserialize(buffer, offset);
		paf::swap(m_properties.m_values.at(i), property.m_value);
	}
	sce_paf_memcpy(&m_state, &buffer.at(offset), sizeof(m_state));
	sce_paf_memcpy(&m_error, &buffer.at(offset + 4), sizeof(m_error));

	SceUInt8 present = 0;

	sce_paf_memcpy(&present, &buffer.at(offset + 8), sizeof(present));
	offset += 9;
	if (present) {
		m_record.reset(new HostAvchItemRecord());
		offset = m_record->Deserialize(buffer, offset);
	}
	sce_paf_memcpy(&m_storageIndex, &buffer.at(offset), sizeof(m_storageIndex));
	sce_paf_memcpy(&m_parentOhfi, &buffer.at(offset + 4), sizeof(m_parentOhfi));
	return offset + 12;
}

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

SceUInt64 avchHandleToOhfi(SceUInt32 handle)
{
	switch (handle) {
	case 1:
	case 2:
	case 3:
		return AVCH_ROOT_OHFI;
	default:
		return handle;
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
