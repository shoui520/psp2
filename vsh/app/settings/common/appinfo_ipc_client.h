/*
 * SceShellSvc AppInfoDB async IPC client helpers (0x811886d0..0x81188a94 CEX/TOOL):
 * Used by notification_settings_plugin and psn_settings_plugin to update
 * tbl_appinfo and tbl_config entries via SceShellSvc IPMI.
 */
#ifndef SETTINGS_COMMON_APPINFO_IPC_CLIENT_H
#define SETTINGS_COMMON_APPINFO_IPC_CLIENT_H

#include <scetypes.h>
#include <std/string>
#include <vsh/app/shell/src/livespace_db/lsdb_value.h>

__attribute__((noinline)) int32_t appInfoIpcSetAppInfoValueEx(
	const paf::string *titleId, uint32_t key, const LsdbValue *value,
	SceInt64 mask, int32_t flags);
int32_t appInfoIpcSetAppInfoValue(const paf::string *titleId, uint32_t key,
				  const LsdbValue *value, SceInt64 mask);
int32_t appInfoIpcUpdateConfigBits(int32_t key, SceInt64 bits, SceInt64 mask);

#endif /* SETTINGS_COMMON_APPINFO_IPC_CLIENT_H */
