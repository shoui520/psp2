/*
 * SceDbRecoveryPlugin: the notification settings of the shell, as the bits of "#appconf"
 * the applications and the database's configuration keep.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <regmgr/regmgr.h>
#include "../../../shell/src/dbsetup/dbsetup_internal.h"
#include "../../../shell/src/livespace_db/lsdb_keys.h"
#include "dbrecovery_plugin.h"
#include "dbrecovery_promoter.h"

#define DBR_REG_SHELL			"/CONFIG/SHELL"
#define DBR_NOTIFY_KEYS			3

/* "#appconf": the notifications the shell's settings allow */
#define DBR_APPCONF_NOTIFY_MSG		0x2
#define DBR_APPCONF_NOTIFY_SOUND	0x4
#define DBR_APPCONF_NOTIFY_PS_BUTTON	0x8

/* the keys of the database's configuration that keep those bits */
#define DBR_CONFIG_APPCONF_FIRST	256
#define DBR_CONFIG_APPCONF_COUNT	4

/* the bits, once they were read */
static SceInt64 s_appconfBits = -1;

static void updateLaunchedBit(LsdbAppInfoPtr *info, void *arg);

/* the bits of "#appconf" the shell's settings give: all of them when they cannot be read */
SceInt64 dbRecoveryGetAppconfBits(void)
{
	if (s_appconfBits < 0) {
		s_appconfBits = DBR_APPCONF_SHELL_BITS;

		RegMgrKeyInfo keys[DBR_NOTIFY_KEYS] = {
			{ sizeof(RegMgrKeyInfo), "notify_msg", 0, sizeof(int), { 0 } },
			{ sizeof(RegMgrKeyInfo), "notify_sound", 0, sizeof(int), { 0 } },
			{ sizeof(RegMgrKeyInfo), "notify_ps_button", 0, sizeof(int), { 0 } },
		};
		int bits[DBR_NOTIFY_KEYS];

		bits[0] = DBR_APPCONF_NOTIFY_MSG;
		bits[1] = DBR_APPCONF_NOTIFY_SOUND;
		bits[2] = DBR_APPCONF_NOTIFY_PS_BUTTON;
		if (sceRegMgrGetKeys(DBR_REG_SHELL, keys, DBR_NOTIFY_KEYS) >= 0) {
			s_appconfBits = 0;
			for (SceUInt32 i = 0; i < DBR_NOTIFY_KEYS; ++i) {
				if (keys[i].value != 0)
					s_appconfBits |= bits[i];
			}
		}
	}
	return s_appconfBits;
}

/* the bits put into the database's configuration */
int dbRecoveryApplyAppconfBits(AppInfoSClient *client, GamePluginInterface *gamePlugin)
{
	SceInt64 bits = dbRecoveryGetAppconfBits();
	int keys[DBR_CONFIG_APPCONF_COUNT];

	keys[0] = DBR_CONFIG_APPCONF_FIRST;
	keys[1] = DBR_CONFIG_APPCONF_FIRST + 1;
	keys[2] = DBR_CONFIG_APPCONF_FIRST + 2;
	keys[3] = DBR_CONFIG_APPCONF_FIRST + 3;
	for (int i = 0; i < DBR_CONFIG_APPCONF_COUNT; ++i)
		SceLsdb_B332121A(client, keys[i], bits, -1);
	return 0;
}

/* every application's "#appconf" told whether the application was ever started */
int dbRecoveryUpdateLaunchedBits(AppInfoSClient *client, GamePluginInterface *gamePlugin)
{
	int ret = SceLsdb_A6CEEAB3(client, updateLaunchedBit, client);

	if (ret != 0)
		return ret;
	return 0;
}

/* the shell's notification settings all turned on */
int dbRecoveryResetNotifySettings(AppInfoSClient *client, GamePluginInterface *gamePlugin)
{
	RegMgrKeyInfo keys[DBR_NOTIFY_KEYS] = {
		{ sizeof(RegMgrKeyInfo), "notify_msg", 0, sizeof(int), { 1 } },
		{ sizeof(RegMgrKeyInfo), "notify_sound", 0, sizeof(int), { 1 } },
		{ sizeof(RegMgrKeyInfo), "notify_ps_button", 0, sizeof(int), { 1 } },
	};
	int ret = sceRegMgrSetKeys(DBR_REG_SHELL, keys, DBR_NOTIFY_KEYS);
	int result = 0;

	if (ret != 0)
		result = ret;
	return result;
}

static void updateLaunchedBit(LsdbAppInfoPtr *info, void *arg)
{
	AppInfoSClient *client = (AppInfoSClient *)arg;
	LsdbAppInfo::iterator id = (*info)->find(LSDB_KEY_TITLE_ID);

	if (id == (*info)->end())
		return;

	const char *titleId = LsdbValueText(id->second);
	SceInt64 bits = 0;

	if ((*info)->find(LSDB_KEY_LLTIME) != (*info)->end())
		bits = DBR_APPCONF_UPDATED;

	paf::string title(titleId);
	LsdbValue value;

	value.integer = bits;
	SceLsdb_7D7F6809(client, &title, LSDB_KEY_APPCONF, &value, DBR_APPCONF_UPDATED);
}
