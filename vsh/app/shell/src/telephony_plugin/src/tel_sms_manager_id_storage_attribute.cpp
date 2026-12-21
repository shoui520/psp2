/*
 * tel_sms_manager_id_storage_attribute.cpp: IdStorage-backed cached attribute
 * store for telephony_plugin (3.650.011-CEX: 0x8124F5D8..0x8124FD37).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>

namespace telephony {
void *telMalloc(SceSize size);
void telFree(void *ptr);
}
#define PAF_NODE_ALLOC(size)		telephony::telMalloc(size)
#define PAF_NODE_FREE(ptr)		telephony::telFree(ptr)
#define PAF_NODE_REPORT_FAILURE()

#include "tel_internal.h"

extern "C" int vshIdStorageReadLeaf(SceSize leaf, void *buf);
extern "C" int sceRegMgrSrvGetRegion(void);

namespace telephony {

static TelSmsManagerIdStorageAttribute *g_idStorageAttribute = NULL;

enum TelIdStorageLeaf {
	TEL_IDSTORAGE_LEAF_HW_INFO = 0x113,
	TEL_IDSTORAGE_LEAF_TARGET_OP = 0x115,
	TEL_IDSTORAGE_LEAF_SIZE = 0x200
};

enum TelIdStorageOffset {
	TEL_LEAF113_MODEM_ID_OFFSET = 0x00,
	TEL_LEAF113_MODEM_ID_LEN = 0x20,
	TEL_LEAF113_ANTENNA_DISP_OFFSET = 0x34,
	TEL_LEAF113_TARGET_OP_OFFSET = 0x88,
	TEL_LEAF115_TARGET_OP_OFFSET = 0x0F
};

/* 0x8124F5D8 */
TelSmsManagerIdStorageAttribute::TelSmsManagerIdStorageAttribute()
	: m_mutex("SceTelIdStorageRegistryAttr", 0)
{
	g_idStorageAttribute = this;
}

/* 0x8124F638 */
TelSmsManagerIdStorageAttribute::~TelSmsManagerIdStorageAttribute()
{
	g_idStorageAttribute = NULL;
}

/* 0x8124F696 */
TelephonyResult TelSmsManagerIdStorageAttribute::ReadAndCacheAttribute(
	TelAttributeValue *outAttr)
{
	TelephonyResult res;
	m_mutex.Lock();

	paf::map<int, TelAttributeValue>::iterator it = m_cache.find(outAttr->attributeId);
	if (it != m_cache.end()) {
		*outAttr = it->second;
		m_mutex.Unlock();
		return res;
	}

	int attrId = outAttr->attributeId;
	if (attrId == TEL_ATTR_IDSTORAGE_MODEM_ID) {
		char leafBuf[TEL_IDSTORAGE_LEAF_SIZE];
		int ret = vshIdStorageReadLeaf(TEL_IDSTORAGE_LEAF_HW_INFO, leafBuf);
		if (ret != 0) {
			res = TelephonyResult(ret);
		} else {
			char modemId[TEL_LEAF113_MODEM_ID_LEN + 1];
			sce_paf_memset(modemId, 0, sizeof(modemId));
			sce_paf_strncpy(modemId, leafBuf + TEL_LEAF113_MODEM_ID_OFFSET,
					TEL_LEAF113_MODEM_ID_LEN);
			outAttr->SetString(paf::string(modemId));
		}
	} else if (attrId == TEL_ATTR_ANTENNA_DISP_TYPE) {
		uint8_t leafBuf[TEL_IDSTORAGE_LEAF_SIZE];
		int dispType = 0;
		if (vshIdStorageReadLeaf(TEL_IDSTORAGE_LEAF_HW_INFO, leafBuf) == 0) {
			int raw = 0;
			sce_paf_memcpy(&raw, leafBuf + TEL_LEAF113_ANTENNA_DISP_OFFSET, sizeof(raw));
			if (raw >= 0 && raw < 6)
				dispType = raw;
		}
		outAttr->SetInt(dispType);
	} else if (attrId == TEL_ATTR_PRODUCT_TARGET_OPERATOR) {
		outAttr->SetInt(0);

		uint8_t opLeaf[TEL_IDSTORAGE_LEAF_SIZE];
		bool resolved = false;
		if (vshIdStorageReadLeaf(TEL_IDSTORAGE_LEAF_TARGET_OP, opLeaf) == 0) {
			uint8_t ch = opLeaf[TEL_LEAF115_TARGET_OP_OFFSET];
			if (ch >= '1' && ch <= '9') {
				outAttr->SetInt((int)(ch - '0'));
				resolved = true;
			}
		}

		if (!resolved) {
			int op = 0;
			uint8_t hwLeaf[TEL_IDSTORAGE_LEAF_SIZE];
			if (vshIdStorageReadLeaf(TEL_IDSTORAGE_LEAF_HW_INFO, hwLeaf) == 0) {
				int raw = 0;
				sce_paf_memcpy(&raw, hwLeaf + TEL_LEAF113_TARGET_OP_OFFSET, sizeof(raw));
				if (raw == 1)
					op = 1;
				else if (raw == 2)
					op = 2;
			}
			if (op == 0) {
				switch (sceRegMgrSrvGetRegion()) {
				case 2:
					op = 5;
					break;
				case 3:
				case 4:
				case 5:
				case 9:
					op = 3;
					break;
				case 6:
				case 7:
				case 8:
					op = 4;
					break;
				case 10:
					op = 6;
					break;
				default:
					op = 3;
					break;
				}
			}
			outAttr->SetInt(op);
		}
	} else {
		res = TelephonyResult(TEL_ERR_ATTR_NOT_SUPPORTED);
	}

	if (res.GetCode() == TEL_OK) {
		paf::pair<paf::map<int, TelAttributeValue>::iterator, bool> ins =
			m_cache.insert(paf::pair<int, TelAttributeValue>(outAttr->attributeId, *outAttr));
		if (!ins.second)
			res = TelephonyResult(TEL_ERR_ATTR_INSERT_FAILED);
	}

	m_mutex.Unlock();
	return res;
}

/* 0x8124FA96 */
TelephonyResult TelSmsManagerIdStorageAttribute::GetAttribute(TelAttributeValue *outAttr)
{
	TelephonyResult res;
	res = ReadAndCacheAttribute(outAttr);
	return res;
}

/* 0x8124FAE0 */
TelephonyResult TelSmsManagerIdStorageAttribute::GetInt(int attrId, int *outValue)
{
	TelephonyResult res;
	TelAttributeValue attr(attrId);
	res = ReadAndCacheAttribute(&attr);
	if (res.GetCode() == TEL_OK)
		*outValue = attr.intValue;
	return res;
}

/* 0x8124FB8A */
TelephonyResult TelSmsManagerIdStorageAttribute::GetFloat(int attrId, float *outValue)
{
	TelephonyResult res;
	TelAttributeValue attr(attrId);
	res = ReadAndCacheAttribute(&attr);
	if (res.GetCode() == TEL_OK)
		*outValue = attr.floatValue;
	return res;
}

/* 0x8124FC38 */
TelephonyResult TelSmsManagerIdStorageAttribute::GetString(int attrId, paf::string *outValue)
{
	TelephonyResult res;
	TelAttributeValue attr(attrId);
	res = ReadAndCacheAttribute(&attr);
	if (res.GetCode() == TEL_OK)
		outValue->append(attr.stringValue.c_str());
	return res;
}

} /* namespace telephony */
