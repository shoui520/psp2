/*
 * tel_registory_attribute_base.cpp: Registry-backed attribute store base
 * (3.650.011-CEX: 0x813E284C..0x813E36AF).
 */
#include <stddef.h>
#include <scetypes.h>
#include "../tel_common.h"

namespace telephony {

/* 0x813E284C */
TelRegistoryAttributeBase::TelRegistoryAttributeBase()
	: m_mutex("SceTelCmnRegistryAttribute", 0)
{
}

/* 0x813E287C */
TelephonyResult TelRegistoryAttributeBase::Initialize()
{
	return m_accessor.TelRegistoryAccessor::Initialize();
}

/* 0x813E2886 */
TelephonyResult TelRegistoryAttributeBase::Terminate()
{
	TelephonyResult res;
	res = m_accessor.TelRegistoryAccessor::Terminate();
	return res;
}

/* 0x813E28C4 */
TelephonyResult TelRegistoryAttributeBase::SetAttribute(const TelAttributeValue &attr)
{
	const TelAttributeEntry *entry = FindEntry(attr.attributeId);
	if (entry == NULL)
		return TelephonyResult(TEL_ERR_NOT_FOUND);

	m_mutex.Lock();
	TelephonyResult res = m_accessor.Open(paf::string(entry->categoryOrPath));
	if (res.GetCode() != TEL_OK) {
		m_mutex.Unlock();
		return res;
	}

	paf::string keyName(entry->keyName);
	if (entry->storageType == TEL_ATTR_STORE_INT)
		res = m_accessor.SetInt(keyName, attr.intValue);
	else if (entry->storageType == TEL_ATTR_STORE_FLOAT)
		res = m_accessor.SetFloat(keyName, attr.floatValue);
	else if (entry->storageType == TEL_ATTR_STORE_STRING)
		res = m_accessor.SetString(keyName, attr.stringValue, entry->maxStringSize);
	else
		res = TelephonyResult(TEL_ERR_IO_FAILED);

	if (res.GetCode() != TEL_OK)
		m_accessor.Close();
	else
		res = m_accessor.Close();

	m_mutex.Unlock();
	return res;
}

/* 0x813E2B52 */
TelephonyResult TelRegistoryAttributeBase::GetAttribute(TelAttributeValue *outAttr)
{
	const TelAttributeEntry *entry = FindEntry(outAttr->attributeId);
	if (entry == NULL)
		return TelephonyResult(TEL_ERR_NOT_FOUND);

	m_mutex.Lock();
	TelephonyResult res = m_accessor.Open(paf::string(entry->categoryOrPath));
	if (res.GetCode() != TEL_OK) {
		m_mutex.Unlock();
		return res;
	}

	paf::string keyName(entry->keyName);
	if (entry->storageType == TEL_ATTR_STORE_INT) {
		int value = 0;
		res = m_accessor.GetInt(keyName, &value);
		outAttr->SetInt(value);
	} else if (entry->storageType == TEL_ATTR_STORE_FLOAT) {
		float value = 0.0f;
		res = m_accessor.GetFloat(keyName, &value);
		outAttr->SetFloat(value);
	} else if (entry->storageType == TEL_ATTR_STORE_STRING) {
		paf::string value;
		res = m_accessor.GetString(keyName, &value);
		outAttr->SetString(value);
	} else {
		res = TelephonyResult(TEL_ERR_IO_FAILED);
	}

	if (res.GetCode() != TEL_OK)
		m_accessor.Close();
	else
		res = m_accessor.Close();

	m_mutex.Unlock();
	return res;
}

/* 0x813E2E80 */
TelephonyResult TelRegistoryAttributeBase::SetInt(int attrId, int value)
{
	TelephonyResult res;
	const TelAttributeEntry *entry = FindEntry(attrId);
	if (entry == NULL) {
		res.SetCode(TEL_ERR_NOT_FOUND);
		return res;
	}

	m_mutex.Lock();
	res = m_accessor.Open(paf::string(entry->categoryOrPath));
	if (res.GetCode() == TEL_OK) {
		res = m_accessor.SetInt(paf::string(entry->keyName), value);
		if (res.GetCode() != TEL_OK)
			m_accessor.Close();
		else
			res = m_accessor.Close();
	}
	m_mutex.Unlock();
	return res;
}

/* 0x813E2FE2 */
TelephonyResult TelRegistoryAttributeBase::GetInt(int attrId, int *outValue)
{
	TelephonyResult res;
	const TelAttributeEntry *entry = FindEntry(attrId);
	if (entry == NULL) {
		res.SetCode(TEL_ERR_NOT_FOUND);
		return res;
	}

	m_mutex.Lock();
	res = m_accessor.Open(paf::string(entry->categoryOrPath));
	if (res.GetCode() == TEL_OK) {
		res = m_accessor.GetInt(paf::string(entry->keyName), outValue);
		if (res.GetCode() != TEL_OK)
			m_accessor.Close();
		else
			res = m_accessor.Close();
	}
	m_mutex.Unlock();
	return res;
}

/* 0x813E313A */
TelephonyResult TelRegistoryAttributeBase::SetFloat(int attrId, float value)
{
	TelephonyResult res;
	const TelAttributeEntry *entry = FindEntry(attrId);
	if (entry == NULL) {
		res.SetCode(TEL_ERR_NOT_FOUND);
		return res;
	}

	m_mutex.Lock();
	res = m_accessor.Open(paf::string(entry->categoryOrPath));
	if (res.GetCode() == TEL_OK) {
		res = m_accessor.SetFloat(paf::string(entry->keyName), value);
		if (res.GetCode() != TEL_OK)
			m_accessor.Close();
		else
			res = m_accessor.Close();
	}
	m_mutex.Unlock();
	return res;
}

/* 0x813E329C */
TelephonyResult TelRegistoryAttributeBase::GetFloat(int attrId, float *outValue)
{
	TelephonyResult res;
	const TelAttributeEntry *entry = FindEntry(attrId);
	if (entry == NULL) {
		res.SetCode(TEL_ERR_NOT_FOUND);
		return res;
	}

	m_mutex.Lock();
	res = m_accessor.Open(paf::string(entry->categoryOrPath));
	if (res.GetCode() == TEL_OK) {
		res = m_accessor.GetFloat(paf::string(entry->keyName), outValue);
		if (res.GetCode() != TEL_OK)
			m_accessor.Close();
		else
			res = m_accessor.Close();
	}
	m_mutex.Unlock();
	return res;
}

/* 0x813E33F4 */
TelephonyResult TelRegistoryAttributeBase::SetString(int attrId, const paf::string &value)
{
	TelephonyResult res;
	const TelAttributeEntry *entry = FindEntry(attrId);
	if (entry == NULL) {
		res.SetCode(TEL_ERR_NOT_FOUND);
		return res;
	}

	m_mutex.Lock();
	res = m_accessor.Open(paf::string(entry->categoryOrPath));
	if (res.GetCode() == TEL_OK) {
		res = m_accessor.SetString(paf::string(entry->keyName), value,
					   entry->maxStringSize);
		if (res.GetCode() != TEL_OK)
			m_accessor.Close();
		else
			res = m_accessor.Close();
	}
	m_mutex.Unlock();
	return res;
}

/* 0x813E3558 */
TelephonyResult TelRegistoryAttributeBase::GetString(int attrId, paf::string *outValue)
{
	TelephonyResult res;
	const TelAttributeEntry *entry = FindEntry(attrId);
	if (entry == NULL) {
		res.SetCode(TEL_ERR_NOT_FOUND);
		return res;
	}

	m_mutex.Lock();
	res = m_accessor.Open(paf::string(entry->categoryOrPath));
	if (res.GetCode() == TEL_OK) {
		res = m_accessor.GetString(paf::string(entry->keyName), outValue);
		if (res.GetCode() != TEL_OK)
			m_accessor.Close();
		else
			res = m_accessor.Close();
	}
	m_mutex.Unlock();
	return res;
}

} /* namespace telephony */
