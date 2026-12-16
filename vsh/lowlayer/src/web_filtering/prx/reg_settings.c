#include "web_filtering_internal.h"

int32_t wf_reg_get_int(int32_t key, int32_t *outVal)
{
	int32_t regId;

	switch (key) {
	case WF_REG_KEY_TM_SERVICE:
		regId = WF_REG_ID_TM_SERVICE;
		break;
	case WF_REG_KEY_EC_TTL:
		regId = WF_REG_ID_EC_TTL;
		break;
	case WF_REG_KEY_TM_SUB_STATUS:
		regId = WF_REG_ID_TM_SUB_STATUS;
		break;
	case WF_REG_KEY_SYS_LANG:
		regId = WF_REG_ID_SYS_LANG;
		break;
	case WF_REG_KEY_FILTER_ENABLE:
		regId = WF_REG_ID_FILTER_ENABLE;
		break;
	case WF_REG_KEY_EC_TIMESTAMP:
		regId = WF_REG_ID_EC_TIMESTAMP;
		break;
	default:
		return -1;
	}

	int32_t ret = sceRegMgrSystemParamGetInt(regId, outVal);
	if (ret == 0)
		return 0;
	return ret;
}

int32_t wf_reg_set_int(int32_t key, int32_t val)
{
	int32_t regId;

	switch (key) {
	case WF_REG_KEY_TM_SERVICE:
		regId = WF_REG_ID_TM_SERVICE;
		break;
	case WF_REG_KEY_EC_TTL:
		regId = WF_REG_ID_EC_TTL;
		break;
	case WF_REG_KEY_TM_SUB_STATUS:
		regId = WF_REG_ID_TM_SUB_STATUS;
		break;
	case WF_REG_KEY_SYS_LANG:
		regId = WF_REG_ID_SYS_LANG;
		break;
	case WF_REG_KEY_FILTER_ENABLE:
		regId = WF_REG_ID_FILTER_ENABLE;
		break;
	case WF_REG_KEY_EC_TIMESTAMP:
		regId = WF_REG_ID_EC_TIMESTAMP;
		break;
	default:
		return -1;
	}

	int32_t ret = sceRegMgrSystemParamSetInt(regId, val);
	if (ret == 0)
		return 0;
	return ret;
}

int32_t wf_reg_get_bin(int32_t key, void *buf, uint32_t size)
{
	int32_t regId;

	switch (key) {
	case WF_REG_KEY_TM_SERVICE:
		regId = WF_REG_ID_TM_SERVICE;
		break;
	case WF_REG_KEY_EC_TTL:
		regId = WF_REG_ID_EC_TTL;
		break;
	case WF_REG_KEY_TM_SUB_STATUS:
		regId = WF_REG_ID_TM_SUB_STATUS;
		break;
	case WF_REG_KEY_SYS_LANG:
		regId = WF_REG_ID_SYS_LANG;
		break;
	case WF_REG_KEY_FILTER_ENABLE:
		regId = WF_REG_ID_FILTER_ENABLE;
		break;
	case WF_REG_KEY_EC_TIMESTAMP:
		regId = WF_REG_ID_EC_TIMESTAMP;
		break;
	default:
		return -1;
	}

	int32_t ret = sceRegMgrSystemParamGetBin(regId, buf, size);
	if (ret == 0)
		return 0;
	return ret;
}

int32_t wf_reg_set_bin(int32_t key, const void *buf, uint32_t size)
{
	int32_t regId;

	switch (key) {
	case WF_REG_KEY_TM_SERVICE:
		regId = WF_REG_ID_TM_SERVICE;
		break;
	case WF_REG_KEY_EC_TTL:
		regId = WF_REG_ID_EC_TTL;
		break;
	case WF_REG_KEY_TM_SUB_STATUS:
		regId = WF_REG_ID_TM_SUB_STATUS;
		break;
	case WF_REG_KEY_SYS_LANG:
		regId = WF_REG_ID_SYS_LANG;
		break;
	case WF_REG_KEY_FILTER_ENABLE:
		regId = WF_REG_ID_FILTER_ENABLE;
		break;
	case WF_REG_KEY_EC_TIMESTAMP:
		regId = WF_REG_ID_EC_TIMESTAMP;
		break;
	default:
		return -1;
	}

	int32_t ret = sceRegMgrSystemParamSetBin(regId, buf, size);
	if (ret == 0)
		return 0;
	return ret;
}
