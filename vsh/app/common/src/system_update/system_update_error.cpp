/*
 * system_update_error.cpp: SystemUpdateResult -> RCO message ID & error code mapping.
 * Covers 0x810dfe00..0x810e0204 (CEX).
 */
#include <stdint.h>
#include <std/string>
#include <system_update/system_update_error.h>

#define RCO_MSG_ERROR_OCCURRED			0xC51AA4A4u
#define RCO_MSG_ERROR_CARD_ACCESS		0x97F5C722u
#define RCO_MSG_ERROR_NO_CARD			0x45CEF25Cu
#define RCO_MSG_ERROR_CARD_REMOVED		0x96F41016u
#define RCO_MSG_ERROR_FILE_CORRUPTED		0xC8FAD0B6u
#define RCO_MSG_UPDATE_LATEST_VER		0xDCD66B66u
#define RCO_MSG_ERROR_WRONG_REGION		0x5E4B250Au
#define RCO_MSG_CONNECT_PS3_USB			0x8D1AFF06u
#define RCO_MSG_CONNECT_PC_USB			0xF596DFBCu
#define RCO_MSG_ERROR_CONNECT_PS3		0xA1EB3F2Fu
#define RCO_MSG_ERROR_CONNECT_PC_CMA		0xB28EEB5Du
#define RCO_MSG_CONNECT_PS3_INTERNET		0xBBBB4C20u
#define RCO_MSG_CONNECT_PC_INTERNET		0x599658E5u
#define RCO_MSG_ERROR_CONNECT_SERVER		0x59D5975Fu
#define RCO_MSG_ERROR_SERVER_TIMEOUT		0xADAF0EBAu
#define RCO_MSG_ERROR_SERVER_MAINTENANCE	0xCFA85A67u
#define RCO_MSG_ERROR_FILE_NOT_FOUND		0x435B898Bu
#define RCO_MSG_ERROR_INVALID_SETTINGS		0xCBCC509Cu
#define RCO_MSG_TOOL_SELECT_DEV_MODE		0x8C0A9557u
#define RCO_MSG_WIFI_REQUIRED			0x43A87C3Cu
#define RCO_MSG_ERROR_INTERNET_CONN		0x929BA9CEu

void systemUpdateGetErrorMessageId(SystemUpdateResult res, uint32_t *outMsgHash,
				   bool *outUseSystemError)
{
	paf::wstring unused(L"");
	(void)unused;

	*outUseSystemError = false;
	*outMsgHash = RCO_MSG_ERROR_OCCURRED;

	switch (res.error) {
	case (int)0x80182461:
		*outMsgHash = RCO_MSG_ERROR_CARD_ACCESS;
		break;
	case (int)0x80182480:
		*outMsgHash = RCO_MSG_ERROR_NO_CARD;
		break;
	case (int)0x80182481:
		*outMsgHash = RCO_MSG_ERROR_CARD_REMOVED;
		break;
	case (int)0x80182402:
	case (int)0x80182403:
	case (int)0x80182422:
	case (int)0x80182408:
	case (int)0x80182409:
	case (int)0x8018240E:
	case (int)0x8018240F:
	case (int)0x8018240B:
	case (int)0x8018240A:
	case (int)0x8018240D:
	case (int)0x8018240C:
	case (int)0x80182411:
	case (int)0x80182410:
	case (int)0x80182412:
	case (int)0x80182413:
	case (int)0x801825FA:
		*outMsgHash = RCO_MSG_ERROR_FILE_CORRUPTED;
		break;
	case (int)0x80182441:
	case (int)0x80182440:
	case (int)0x80182460:
		break;
	case (int)0x80182420:
		*outMsgHash = RCO_MSG_UPDATE_LATEST_VER;
		break;
	case (int)0x80182421:
		*outMsgHash = RCO_MSG_ERROR_WRONG_REGION;
		break;
	case (int)0x801824E1:
		*outMsgHash = RCO_MSG_CONNECT_PS3_USB;
		break;
	case (int)0x801824E2:
		*outMsgHash = RCO_MSG_CONNECT_PC_USB;
		break;
	case (int)0x801824E8:
		*outMsgHash = RCO_MSG_ERROR_CONNECT_PS3;
		break;
	case (int)0x801824E9:
		*outMsgHash = RCO_MSG_ERROR_CONNECT_PC_CMA;
		break;
	case (int)0x801824E3:
		*outMsgHash = RCO_MSG_CONNECT_PS3_INTERNET;
		break;
	case (int)0x801824E4:
		*outMsgHash = RCO_MSG_CONNECT_PC_INTERNET;
		break;
	case (int)0x801824E5:
		*outMsgHash = RCO_MSG_ERROR_CONNECT_SERVER;
		break;
	case (int)0x801824E6:
		*outMsgHash = RCO_MSG_ERROR_SERVER_TIMEOUT;
		break;
	case (int)0x801824C1:
	case (int)0x801824E7:
		*outMsgHash = RCO_MSG_ERROR_SERVER_MAINTENANCE;
		break;
	case (int)0x801824E0:
		*outUseSystemError = true;
		break;
	case (int)0x80182400:
		*outMsgHash = RCO_MSG_ERROR_FILE_NOT_FOUND;
		break;
	case (int)0x801825FE:
		break;
	case (int)0x801825FC:
	case (int)0x801825FB:
		*outMsgHash = RCO_MSG_ERROR_OCCURRED;
		break;
	case (int)0x801824A2:
		*outMsgHash = RCO_MSG_ERROR_INVALID_SETTINGS;
		break;
	case (int)0x801824A1:
		*outMsgHash = RCO_MSG_TOOL_SELECT_DEV_MODE;
		break;
	case (int)0x801824C0:
		if (res.detail == (int)0x804101A1 || res.detail == (int)0x801824C3)
			*outMsgHash = RCO_MSG_WIFI_REQUIRED;
		else if (res.detail == (int)0x80431084)
			*outMsgHash = RCO_MSG_ERROR_INTERNET_CONN;
		else
			*outUseSystemError = true;
		break;
	default:
		if (res.error == (int)0x801825FF && res.detail == (int)0x80182209)
			*outUseSystemError = true;
		break;
	}
}

int systemUpdateSetDialogErrorCode(SystemUpdateResult res, CommonGuiMessageDialogParam *param)
{
	if (res.error == (int)0x801825FF) {
		if (res.detail == 0)
			param->type = (int)0x801825FF;
	} else {
		if (res.detail == 0)
			param->type = res.error;
	}
	return res.detail;
}
