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

HostAvchPropertyVar::HostAvchPropertyVar()
{
	m_value.Clear();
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
