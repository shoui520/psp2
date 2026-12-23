#include <stddef.h>
#include <kernel/regmgr.h>
#include "tel_set_operator_profile.h"
#include "tel_set_shell_service_client_wrapper.h"

namespace telephony {
namespace settings {

namespace {

static const char *kOperatorProfileIniPath =
	"vs0:app/NPXS10015/telephony/tel_set_operator_profile.ini";
static int s_useDebugSettings = -1;

} /* namespace */

/* 0x8110C1F8 */
bool IsOperatorAtt(TelSetShellServiceClientInterface *client)
{
	bool matched = false;
	if (client->CheckImsiForOperatorCode(1, &matched) != 0)
		return false;
	return matched;
}

/* 0x8110C238 */
bool IsUseDebugSettings()
{
	if (s_useDebugSettings == -1) {
		if (sceRegMgrGetKeyInt("/CONFIG/TEL", "use_debug_settings", &s_useDebugSettings) != 0)
			s_useDebugSettings = 0;
	}
	return s_useDebugSettings > 0;
}

/* 0x8110C284 */
TelSetOperatorProfile::TelSetOperatorProfile()
{
}

/* 0x8110C284 / 0x8110C292 */
TelSetOperatorProfile::~TelSetOperatorProfile()
{
}

/* 0x8110C2A8 */
bool TelSetOperatorProfile::IsShowApnWhenSimLocked(int operatorCode, bool isSimLocked)
{
	bool show = false;
	TelIniFileAccessor ini;
	TelephonyResult ret = ini.Initialize();

	if (ret.GetCode() == TEL_OK) {
		paf::string path(kOperatorProfileIniPath);

		ret = ini.Open(path, false);
		if (ret.GetCode() == TEL_OK) {
			int value = 0;
			paf::string key;
			const char *state = isSimLocked ? "LOCKED" : "UNLOCKED";

			key = telFormatString("TEL_SET_OPCO%d_SHOW_APN_WHEN_SIM_%s",
					      operatorCode, state);
			ret = ini.GetInt(key, &value);
			if (ret.GetCode() == TEL_OK && value == 1)
				show = true;
		}
	}
	ini.Close();
	ini.Terminate();
	return show;
}

/* 0x8110C450 */
bool TelSetOperatorProfile::IsPermitSimCardLock(int operatorCode,
						const TelPhoneNumber &phoneNumber)
{
	TelephonyResult ret;
	bool permit = true;
	TelIniFileAccessor ini;

	ret = ini.Initialize();
	if (ret.GetCode() == TEL_OK) {
		paf::string path(kOperatorProfileIniPath);

		ret = ini.Open(path, false);
		if (ret.GetCode() == TEL_OK) {
			int value = 0;
			const char *notStr = phoneNumber.IsEmpty() ? "NOT_" : "";
			paf::string key = telFormatString(
				"TEL_SET_OPCO%d_PERMIT_SIM_CARD_LOCK_IF_%sOBTAINED_MSISDN",
				operatorCode, notStr);

			ret = ini.GetInt(key, &value);
			if (ret.GetCode() == TEL_OK)
				permit = (value != 0);
		}
	}
	ini.Close();
	ini.Terminate();
	return permit;
}

} /* namespace settings */
} /* namespace telephony */
