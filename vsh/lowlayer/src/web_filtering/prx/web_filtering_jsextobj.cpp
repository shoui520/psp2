#include "web_filtering_internal.h"

namespace SceWebCore {

static VitaJSExtMethodDesc g_webFilteringMethods[6] = {
	{ 1, "getDeviceID",         11, 0, 0 },
	{ 2, "getTMService",        12, 0, 0 },
	{ 3, "setTMService",        12, 0, 1 },
	{ 4, "getTMSubStatus",      14, 0, 0 },
	{ 5, "setTMSubStatus",      14, 0, 2 },
	{ 6, "getTMFirstAccessURL", 19, 0, 0 },
};

WebFilteringJSExtObject::WebFilteringJSExtObject()
	: VitaJSExtObject()
{
}

WebFilteringJSExtObject::~WebFilteringJSExtObject()
{
}

void WebFilteringJSExtObject::OnInitialize(void)
{
}

uint32_t WebFilteringJSExtObject::GetPropertyCount(void)
{
	return 0;
}

VitaJSExtPropertyDesc *WebFilteringJSExtObject::GetPropertyDesc(uint32_t index)
{
	(void)index;
	return NULL;
}

uint32_t WebFilteringJSExtObject::GetMethodCount(void)
{
	return 6;
}

VitaJSExtMethodDesc *WebFilteringJSExtObject::GetMethodDesc(uint32_t index)
{
	if (index < 6)
		return &g_webFilteringMethods[index];
	return NULL;
}

int32_t WebFilteringJSExtObject::GetProperty(int32_t propId, void *outValue,
                                             int32_t *outType)
{
	(void)propId;
	(void)outValue;
	(void)outType;
	return CE_E_ACCESSDENIED;
}

int32_t WebFilteringJSExtObject::SetProperty(int32_t propId, const void *value,
                                             int32_t type, void *context)
{
	(void)propId;
	(void)value;
	(void)type;
	(void)context;
	return CE_E_ACCESSDENIED;
}

int32_t WebFilteringJSExtObject::InvokeMethod(int32_t methodId, const void *args,
                                              uint32_t argCount, void *outResult,
                                              int32_t *outType)
{
	ICEJSVariant *const *argList = static_cast<ICEJSVariant *const *>(args);
	CERefPtr<ICEJSValueSink> sink(static_cast<ICEJSValueSink *>(outResult));
	void *token = static_cast<void *>(outType);
	int32_t ret;

	switch (methodId) {
	case 1: {
		char deviceId[36];
		uint16_t utf16Buf[36];

		tm_memset(deviceId, 0, 33);
		if (tm_get_device_id(deviceId) != 0) {
			ret = sink ? sink->SetNull(token) : CE_E_POINTER;
		} else {
			size_t len = Utf8ToUtf16(utf16Buf, 66, deviceId);
			ret = sink ? sink->SetString(utf16Buf, len, token) : CE_E_POINTER;
		}
		break;
	}
	case 2: {
		int32_t service = wrs_get_tm_service();
		if (service < 0)
			ret = sink ? sink->SetInt32(-3, token) : CE_E_POINTER;
		else
			ret = sink ? sink->SetInt32(service, token) : CE_E_POINTER;
		break;
	}
	case 3: {
		if (argCount == 0) {
			ret = sink ? sink->SetUndefined(token) : CE_E_POINTER;
		} else {
			CERefPtr<ICEJSVariant> argVal(argList[0]);
			int32_t serviceVal = 0;

			if (!argVal || argVal->GetInt32(&serviceVal) != 0) {
				ret = sink ? sink->SetInt32(-1, token) : CE_E_POINTER;
			} else {
				int32_t setRet = wrs_set_tm_service(serviceVal);
				if (setRet == 0) {
					wrs_cache_clear();
					wrs_set_service_mode(serviceVal);
				}
				int32_t outVal = (setRet == 0) ? serviceVal : -4;
				ret = sink ? sink->SetInt32(outVal, token) : CE_E_POINTER;
			}
		}
		break;
	}
	case 4: {
		int32_t subStatus = wrs_get_tm_sub_status();
		if (subStatus < 0)
			ret = sink ? sink->SetInt32(-1, token) : CE_E_POINTER;
		else
			ret = sink ? sink->SetInt32(subStatus, token) : CE_E_POINTER;
		break;
	}
	case 5: {
		if (argCount < 2) {
			ret = sink ? sink->SetUndefined(token) : CE_E_POINTER;
		} else {
			CERefPtr<ICEJSVariant> maskArg(argList[0]);
			CERefPtr<ICEJSVariant> bitsArg(argList[1]);
			int32_t maskVal;
			int32_t bitsVal;
			int32_t maskRet = maskArg ? maskArg->GetInt32(&maskVal) : CE_E_POINTER;
			int32_t bitsRet = bitsArg ? bitsArg->GetInt32(&bitsVal) : CE_E_POINTER;

			if ((maskRet | bitsRet) != 0) {
				ret = sink ? sink->SetInt32(-1, token) : CE_E_POINTER;
			} else {
				int32_t curStatus = wrs_get_tm_sub_status();
				if (curStatus < 0) {
					ret = sink ? sink->SetInt32(-3, token) : CE_E_POINTER;
				} else {
					int32_t newStatus = (curStatus & ~maskVal) | bitsVal;
					int32_t setRet = wrs_set_tm_sub_status(newStatus);
					int32_t outVal = (setRet == 0) ? newStatus : -4;
					ret = sink ? sink->SetInt32(outVal, token) : CE_E_POINTER;
				}
			}
		}
		break;
	}
	case 6: {
		uint16_t urlUtf16[8192];
		const char *firstUrl = wrs_get_first_access_url();

		if (firstUrl[0] != '\0') {
			size_t len = Utf8ToUtf16(urlUtf16, sizeof(urlUtf16), firstUrl);
			ret = sink ? sink->SetString(urlUtf16, len, token) : CE_E_POINTER;
		} else {
			ret = sink ? sink->SetNull(token) : CE_E_POINTER;
		}
		break;
	}
	default:
		ret = CE_E_ACCESSDENIED;
		break;
	}

	return ret;
}

} /* namespace SceWebCore */
