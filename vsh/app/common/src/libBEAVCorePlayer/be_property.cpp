/*
 * BECore's properties and property sets.
 */
#include "be_property.h"

BeProperty::BeProperty()
{
	m_name = "";
	m_kind = BE_PROPERTY_KIND_NONE;
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	m_values.Init(BE_ARRAY_DEFAULT_GROWTH, FreeValue);
}

void BeProperty::Clear()
{
	m_values.Term(true);
}

BeProperty::~BeProperty()
{
	m_values.Term(true);
}

void BeProperty::FreeValue(BePropertyValue *value)
{
	if (value == 0)
		return;
	switch (value->type) {
	case BE_PROPERTY_TYPE_OBJECT:
		if (value->value.object != 0) {
			delete value->value.object;
			value->value.object = 0;
		}
		break;
	case BE_PROPERTY_TYPE_BINARY:
		if (value->value.binary.size != 0 && value->value.binary.data != 0) {
			beFree(value->value.binary.data);
			value->value.binary.data = 0;
		}
		break;
	case BE_PROPERTY_TYPE_STRING:
		if (value->value.string != 0) {
			beFree(value->value.string);
			value->value.string = 0;
		}
		break;
	default:
		break;
	}
	beFree(value);
}

bool BeProperty::CopyValue(BePropertyValue *destination, const BePropertyValue *source)
{
	bool result = true;

	switch (source->type) {
	case BE_PROPERTY_TYPE_UINT8:
		destination->value.uint8Value = source->value.uint8Value;
		break;
	case BE_PROPERTY_TYPE_INT8:
		destination->value.int8Value = source->value.int8Value;
		break;
	case BE_PROPERTY_TYPE_UINT16:
		destination->value.uint16Value = source->value.uint16Value;
		break;
	case BE_PROPERTY_TYPE_INT16:
		destination->value.int16Value = source->value.int16Value;
		break;
	case BE_PROPERTY_TYPE_UINT32:
		destination->value.uint32Value = source->value.uint32Value;
		break;
	case BE_PROPERTY_TYPE_INT32:
		destination->value.int32Value = source->value.int32Value;
		break;
	case BE_PROPERTY_TYPE_UINT64:
		destination->value.uint64Value = source->value.uint64Value;
		break;
	case BE_PROPERTY_TYPE_INT64:
		destination->value.int64Value = source->value.int64Value;
		break;
	case BE_PROPERTY_TYPE_FLOAT:
		destination->value.floatValue = source->value.floatValue;
		break;
	case BE_PROPERTY_TYPE_DOUBLE:
		destination->value.doubleValue = source->value.doubleValue;
		break;
	case BE_PROPERTY_TYPE_STRING:
		if (source->value.string != 0) {
			destination->value.string = (char *)beMalloc(g_beOsClib.strlen(source->value.string) + 1);
			if (destination->value.string != 0)
				g_beOsClib.strncpy(destination->value.string, source->value.string,
					g_beOsClib.strlen(source->value.string) + 1);
			else
				result = false;
		} else {
			destination->value.string = 0;
		}
		break;
	case BE_PROPERTY_TYPE_NONE:
		break;
	case BE_PROPERTY_TYPE_BINARY:
		if (source->value.binary.size != 0) {
			destination->value.binary.data = beMalloc(source->value.binary.size);
			if (destination->value.binary.data != 0) {
				g_beOsClib.memcpy(destination->value.binary.data, source->value.binary.data,
					source->value.binary.size);
				destination->value.binary.size = source->value.binary.size;
			} else {
				result = false;
			}
		} else {
			destination->value.binary.size = 0;
			destination->value.binary.data = source->value.binary.data;
		}
		break;
	case BE_PROPERTY_TYPE_OBJECT:
		destination->value.object = source->value.object->Create();
		if (destination->value.object != 0) {
			result = destination->value.object->Copy(source->value.object);
			if (!result && destination->value.object != 0) {
				delete destination->value.object;
				destination->value.object = 0;
			}
		}
		break;
	default:
		result = false;
		break;
	}
	if (result)
		destination->type = source->type;
	return result;
}

bool BeProperty::AddValue(BePropertyValue value)
{
	BePropertyValue *copy;

	if (!m_values.IsInitialized() || m_kind != BE_PROPERTY_KIND_LIST)
		return false;
	switch (value.type) {
	case BE_PROPERTY_TYPE_UINT8:
	case BE_PROPERTY_TYPE_INT8:
	case BE_PROPERTY_TYPE_UINT16:
	case BE_PROPERTY_TYPE_INT16:
	case BE_PROPERTY_TYPE_UINT32:
	case BE_PROPERTY_TYPE_INT32:
	case BE_PROPERTY_TYPE_UINT64:
	case BE_PROPERTY_TYPE_INT64:
	case BE_PROPERTY_TYPE_FLOAT:
	case BE_PROPERTY_TYPE_DOUBLE:
	case BE_PROPERTY_TYPE_STRING:
	case BE_PROPERTY_TYPE_NONE:
	case BE_PROPERTY_TYPE_BINARY:
	case BE_PROPERTY_TYPE_OBJECT:
		break;
	default:
		return false;
	}
	copy = (BePropertyValue *)beMalloc(sizeof(*copy));
	if (copy == 0)
		return false;
	if (!CopyValue(copy, &value)) {
		FreeValue(copy);
		return false;
	}
	if (!m_values.Add(copy)) {
		FreeValue(copy);
		return false;
	}
	return true;
}

BePropertyValue *BeProperty::GetValue(int index)
{
	if (index < 0 || index >= m_values.Count())
		return 0;
	return m_values.Get(index);
}

bool BeProperty::Copy(BeProperty *source)
{
	int index;

	if (source == 0 || !source->IsValid())
		return false;
	if (!IsSameName(source))
		return false;
	m_values.Term(true);
	m_values.Init(BE_ARRAY_DEFAULT_GROWTH, FreeValue);
	for (index = 0; index < source->m_values.Count(); index++) {
		BePropertyValue *value = (BePropertyValue *)beMalloc(sizeof(*value));

		if (value == 0) {
			m_values.Empty();
			return false;
		}
		g_beOsClib.memset(value, 0, sizeof(*value));
		if (!CopyValue(value, source->m_values.Get(index)) || !m_values.Add(value)) {
			FreeValue(value);
			m_values.Empty();
			return false;
		}
	}
	m_kind = source->m_kind;
	return true;
}

bool BeProperty::Set(const char *name, uint8_t kind, const BePropertyValue *values, int count)
{
	int required;
	int index;

	if (name == 0 || g_beOsClib.strlen(name) == 0)
		return false;
	if (g_beOsClib.strlen(name) != g_beOsClib.strlen(m_name))
		return false;
	if (g_beOsClib.strncmp(name, m_name, g_beOsClib.strlen(name)) != 0)
		return false;
	switch (kind) {
	case BE_PROPERTY_KIND_VALUE:
	case BE_PROPERTY_KIND_MAX:
	case BE_PROPERTY_KIND_MIN:
	case BE_PROPERTY_KIND_RANGE:
	case BE_PROPERTY_KIND_RANGE_REVERSED:
	case BE_PROPERTY_KIND_LIST:
		break;
	default:
		return false;
	}
	if (values == 0 || count <= 0)
		return false;
	if (m_values.Count() != 0 || !m_values.IsInitialized())
		return false;
	switch (kind) {
	case BE_PROPERTY_KIND_VALUE:
	case BE_PROPERTY_KIND_MAX:
	case BE_PROPERTY_KIND_MIN:
		required = 1;
		break;
	case BE_PROPERTY_KIND_RANGE:
	case BE_PROPERTY_KIND_RANGE_REVERSED:
		required = 2;
		break;
	case BE_PROPERTY_KIND_LIST:
		required = 0;
		break;
	default:
		required = -1;
		break;
	}
	if (required != 0 && required != count)
		return false;
	for (index = 0; index < count; index++) {
		BePropertyValue *value = (BePropertyValue *)beMalloc(sizeof(*value));

		if (value == 0) {
			m_values.Empty();
			return false;
		}
		g_beOsClib.memset(value, 0, sizeof(*value));
		if (!CopyValue(value, &values[index]) || !m_values.Add(value)) {
			FreeValue(value);
			m_values.Empty();
			return false;
		}
	}
	m_kind = kind;
	return true;
}

BePropertySet::BePropertySet()
{
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

void BePropertySet::Clear()
{
	m_properties.Term(true);
}

BePropertySet::~BePropertySet()
{
	m_properties.Term(true);
}

bool BePropertySet::Init()
{
	return m_properties.Init(BE_ARRAY_DEFAULT_GROWTH, DeleteProperty);
}

BeProperty *BePropertySet::Find(const char *name)
{
	int index;

	if (!m_properties.IsInitialized())
		return 0;
	for (index = 0; index < m_properties.Count(); index++) {
		SceSize length = g_beOsClib.strlen(name);

		if (m_properties.Get(index) != 0 && m_properties.Get(index)->IsValid() &&
		    g_beOsClib.strncmp(m_properties.Get(index)->GetName(), name, length) == 0 &&
		    g_beOsClib.strlen(m_properties.Get(index)->GetName()) == length)
			return m_properties.Get(index);
	}
	return 0;
}

bool BePropertySet::Add(BeProperty *property)
{
	if (!m_properties.IsInitialized() || property == 0 || Find(property->GetName()) != 0)
		return false;
	return m_properties.Add(property);
}

BeProperty *BePropertySet::Get(int index)
{
	if (!m_properties.IsInitialized())
		return 0;
	return m_properties.Get(index);
}

bool BePropertySet::Accepts(BeProperty *property)
{
	BeProperty *found;

	if (!m_properties.IsInitialized() || property == 0)
		return false;
	found = Find(property->GetName());
	if (found == 0)
		return false;
	return found->Accepts(property);
}

int BePropertySet::Count()
{
	return m_properties.Count();
}

bool BePropertySet::AcceptsAll(BePropertySet *set)
{
	bool result = false;
	int index;

	if (m_properties.IsInitialized() && set != 0) {
		result = true;
		for (index = 0; index < set->m_properties.Count(); index++) {
			if (!Accepts(set->Get(index)))
				return false;
		}
	}
	return result;
}

bool BePropertySet::MatchesNone(BePropertySet *set)
{
	bool result = false;
	int index;

	if (m_properties.IsInitialized() && set != 0) {
		result = true;
		for (index = 0; index < set->m_properties.Count(); index++) {
			BeProperty *property = set->m_properties.Get(index);
			BeProperty *found;

			if (property == 0)
				return false;
			found = Find(property->GetName());
			if (found == 0 || found->Matches(property))
				return false;
		}
	}
	return result;
}

bool BePropertySet::CopyTo(BePropertySet *destination)
{
	int index;

	if (this == 0 || destination == 0)
		return false;
	for (index = 0; index < m_properties.Count(); index++) {
		BeProperty *copy = Get(index)->Create();

		if (copy == 0)
			return false;
		if (!copy->Copy(Get(index)) || !destination->Add(copy)) {
			delete copy;
			return false;
		}
	}
	return true;
}
