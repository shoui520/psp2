/*
 * SceTwLoginDialogPlugin / SceTwitterDialogPlugin: LxVariant and global empty sentinels.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include "tw_lx.h"

using namespace paf;

LxString g_lxEmptyStringObj;
static list<LxVariant> s_lxEmptyListObj;
static map<LxString, LxVariant> s_lxEmptyMapObj;
LxVariant g_lxEmptyVariantObj;

/* LxVariant */
LxVariant::LxVariant()
	: m_type(TYPE_NULL)
{
}

LxVariant::LxVariant(const LxVariant &other)
	: m_type(TYPE_NULL)
{
	CopyFrom(other);
}

LxVariant::~LxVariant()
{
	SetType(TYPE_NULL);
}

void LxVariant::SetType(int type)
{
	if (m_type == type)
		return;
	if (m_type == TYPE_STRING) {
		delete m_value.strVal;
	} else if (m_type == TYPE_LIST) {
		if (m_value.listVal != NULL) {
			m_value.listVal->~list<LxVariant>();
			LxFree(m_value.listVal);
		}
	} else if (m_type == TYPE_MAP) {
		if (m_value.mapVal != NULL) {
			m_value.mapVal->~map<LxString, LxVariant>();
			LxFree(m_value.mapVal);
		}
	}
	m_type = type;
	m_value.uintVal = 0;
	switch (type) {
	case TYPE_BOOL:
		m_value.boolVal = false;
		break;
	case TYPE_INT64:
	case TYPE_UINT64:
	case TYPE_DOUBLE:
		m_value.uintVal = 0;
		break;
	case TYPE_STRING:
		m_value.strVal = new LxString();
		break;
	case TYPE_LIST: {
		void *mem = LxMalloc(sizeof(list<LxVariant>));

		m_value.listVal = (mem != NULL) ? new (mem) list<LxVariant>() : NULL;
		break;
	}
	case TYPE_MAP: {
		void *mem = LxMalloc(sizeof(map<LxString, LxVariant>));

		m_value.mapVal = (mem != NULL) ? new (mem) map<LxString, LxVariant>() : NULL;
		break;
	}
	default:
		break;
	}
}

void LxVariant::SetString(const LxString &value)
{
	SetType(TYPE_STRING);
	*m_value.strVal = value;
}

void LxVariant::SetInt(int64_t value)
{
	SetType(TYPE_INT64);
	m_value.intVal = value;
}

void LxVariant::CopyFrom(const LxVariant &other)
{
	switch (other.m_type) {
	case TYPE_NULL:
		SetType(TYPE_NULL);
		break;
	case TYPE_BOOL:
		SetType(TYPE_BOOL);
		m_value.boolVal = other.m_value.boolVal;
		break;
	case TYPE_INT64:
		SetType(TYPE_INT64);
		m_value.intVal = other.m_value.intVal;
		break;
	case TYPE_UINT64:
		SetType(TYPE_UINT64);
		m_value.uintVal = other.m_value.uintVal;
		break;
	case TYPE_DOUBLE:
		SetType(TYPE_DOUBLE);
		m_value.doubleVal = other.m_value.doubleVal;
		break;
	case TYPE_STRING:
		SetType(TYPE_STRING);
		if (m_value.strVal != NULL && other.m_value.strVal != NULL)
			*m_value.strVal = *other.m_value.strVal;
		break;
	case TYPE_LIST:
		SetType(TYPE_NULL);
		m_type = TYPE_LIST;
		if (other.m_value.listVal != NULL)
			m_value.listVal = new list<LxVariant>(*other.m_value.listVal);
		else
			m_value.listVal = new list<LxVariant>();
		break;
	case TYPE_MAP:
		SetType(TYPE_MAP);
		if (m_value.mapVal != NULL && other.m_value.mapVal != NULL)
			*m_value.mapVal = *other.m_value.mapVal;
		break;
	default:
		break;
	}
}
