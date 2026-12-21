/*
 * tel_sms_manager_registory_attribute.cpp: Registry-backed attribute store
 * with WWAN/debug overrides for telephony_plugin
 * (3.650.011-CEX: 0x8124FDF4..0x81250583, 0x81515560).
 */
#include <stddef.h>
#include <scetypes.h>

namespace telephony {
void *telMalloc(SceSize size);
void telFree(void *ptr);
}
#define PAF_NODE_ALLOC(size)		telephony::telMalloc(size)
#define PAF_NODE_FREE(ptr)		telephony::telFree(ptr)
#define PAF_NODE_REPORT_FAILURE()

#include "tel_internal.h"

extern "C" int vshSysconHasWWAN(void);

namespace telephony {

static TelSmsManagerRegistoryAttribute *g_registoryAttribute = NULL;

/* 0x81515560 (26 entries) */
static const TelAttributeEntry kRegistoryAttributes[26] = {
	{ "/CONFIG/SYSTEM", TEL_ATTR_FLIGHT_MODE,             "flight_mode",             TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_USE_DEBUG_SETTINGS,      "use_debug_settings",      TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_IS_COM_EXIST,            "is_com_exist",            TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_ENABLE_WWAN,             "enable_wwan",             TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_IMSI,                    "imsi",                    TEL_ATTR_STORE_STRING, 16  },
	{ "/CONFIG/TEL",    TEL_ATTR_APN_NAME,                "apn_name",                TEL_ATTR_STORE_STRING, 101 },
	{ "/CONFIG/TEL",    TEL_ATTR_APN_USER_ID,             "apn_user_id",             TEL_ATTR_STORE_STRING, 128 },
	{ "/CONFIG/TEL",    TEL_ATTR_APN_PASSWORD,            "apn_password",            TEL_ATTR_STORE_STRING, 128 },
	{ "/CONFIG/TEL",    TEL_ATTR_IS_APN_INIT,             "is_apn_init",             TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_MCC,                     "mcc",                     TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_MNC,                     "mnc",                     TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_NETWORK_SELECTION,       "network_selection",       TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_ENABLE_DATA_ROAMING,     "enable_data_roaming",     TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_COM_OPERATION_MODE,      "com_operation_mode",      TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_PRODUCT_TARGET_OPERATOR, "product_target_operator", TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_RAT,                     "rat",                     TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_MAX_TEMP,                "max_temp",                TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_RECOVER_TEMP,            "recover_temp",            TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_ANTENNA_DISP_TYPE,       "antenna_disp_type",       TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_USB_SETTING,             "usb_setting",             TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_DBG_LOG_TEL,             "dbg_log_tel",             TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_DBG_LOG_BBMC,            "dbg_log_bbmc",            TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_DBG_LOG_NET,             "dbg_log_net",             TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_SIM_UNIQUE_ID,           "sim_unique_id",           TEL_ATTR_STORE_STRING, 21  },
	{ "/CONFIG/TEL",    TEL_ATTR_BILLING_PLAN,            "billing_plan",            TEL_ATTR_STORE_INT,    0   },
	{ "/CONFIG/TEL",    TEL_ATTR_FORBIDDEN_PHONE,         "forbidden_phone0",        TEL_ATTR_STORE_INT,    0   }
};

/* 0x8124FDF4 */
TelSmsManagerRegistoryAttribute::TelSmsManagerRegistoryAttribute()
	: m_cacheMutex("SceTelExcludedRegistryAttr", 0)
{
	g_registoryAttribute = this;
}

/* 0x8124FE54 */
TelSmsManagerRegistoryAttribute::~TelSmsManagerRegistoryAttribute()
{
	g_registoryAttribute = NULL;
}

/* 0x8124FECC */
const TelAttributeEntry *TelSmsManagerRegistoryAttribute::FindEntry(int attrId) const
{
	for (SceSize i = 0; i < 26; ++i) {
		if (kRegistoryAttributes[i].attributeId == attrId)
			return &kRegistoryAttributes[i];
	}
	return NULL;
}

/* 0x8124FEF8 */
TelephonyResult TelSmsManagerRegistoryAttribute::SetAttribute(const TelAttributeValue &attr)
{
	return TelRegistoryAttributeBase::SetAttribute(attr);
}

/* 0x8124FF42 */
TelephonyResult TelSmsManagerRegistoryAttribute::ReadWithOverride(TelAttributeValue *outAttr)
{
	TelephonyResult res(TEL_OK);
	m_cacheMutex.Lock();

	paf::map<int, TelAttributeValue>::iterator it = m_cache.find(outAttr->attributeId);
	if (it != m_cache.end()) {
		*outAttr = it->second;
		m_cacheMutex.Unlock();
		return res;
	}

	int attrId = outAttr->attributeId;
	if (attrId == TEL_ATTR_IS_COM_EXIST) {
		int useDebug = 0;
		TelRegistoryAttributeBase::GetInt(TEL_ATTR_USE_DEBUG_SETTINGS, &useDebug);
		if (useDebug != 0) {
			res = TelRegistoryAttributeBase::GetAttribute(outAttr);
		} else {
			outAttr->SetInt(vshSysconHasWWAN() != 0 ? 1 : 0);
			paf::pair<paf::map<int, TelAttributeValue>::iterator, bool> ins =
				m_cache.insert(paf::pair<int, TelAttributeValue>(outAttr->attributeId, *outAttr));
			if (!ins.second)
				res = TelephonyResult(TEL_ERR_ATTR_INSERT_FAILED);
		}
	} else if (attrId == TEL_ATTR_ANTENNA_DISP_TYPE ||
		   attrId == TEL_ATTR_PRODUCT_TARGET_OPERATOR) {
		int useDebug = 0;
		TelRegistoryAttributeBase::GetInt(TEL_ATTR_USE_DEBUG_SETTINGS, &useDebug);
		if (useDebug != 0)
			res = TelRegistoryAttributeBase::GetAttribute(outAttr);
		else
			res = TelephonyResult(TEL_ERR_ATTR_NOT_SUPPORTED);
	} else {
		res = TelRegistoryAttributeBase::GetAttribute(outAttr);
	}

	m_cacheMutex.Unlock();
	return res;
}

/* 0x812501E8 */
TelephonyResult TelSmsManagerRegistoryAttribute::GetAttribute(TelAttributeValue *outAttr)
{
	return ReadWithOverride(outAttr);
}

/* 0x81250232 */
TelephonyResult TelSmsManagerRegistoryAttribute::SetInt(int attrId, int value)
{
	return TelRegistoryAttributeBase::SetInt(attrId, value);
}

/* 0x81250282 */
TelephonyResult TelSmsManagerRegistoryAttribute::GetInt(int attrId, int *outValue)
{
	TelAttributeValue attr(attrId);
	TelephonyResult res = ReadWithOverride(&attr);
	*outValue = attr.intValue;
	return res;
}

/* 0x8125032A */
TelephonyResult TelSmsManagerRegistoryAttribute::SetFloat(int attrId, float value)
{
	return TelRegistoryAttributeBase::SetFloat(attrId, value);
}

/* 0x81250384 */
TelephonyResult TelSmsManagerRegistoryAttribute::GetFloat(int attrId, float *outValue)
{
	TelAttributeValue attr(attrId);
	TelephonyResult res = ReadWithOverride(&attr);
	*outValue = attr.floatValue;
	return res;
}

/* 0x8125042E */
TelephonyResult TelSmsManagerRegistoryAttribute::SetString(int attrId, const paf::string &value)
{
	return TelRegistoryAttributeBase::SetString(attrId, value);
}

/* 0x8125047E */
TelephonyResult TelSmsManagerRegistoryAttribute::GetString(int attrId, paf::string *outValue)
{
	TelAttributeValue attr(attrId);
	TelephonyResult res = ReadWithOverride(&attr);
	outValue->append(attr.stringValue.c_str());
	return res;
}

} /* namespace telephony */
