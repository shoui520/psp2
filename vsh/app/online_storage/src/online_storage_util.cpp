/*
 * online_storage_util.cpp: Shared helper functions for SceOnlineStoragePlugin
 * (0x810002C8..0x81000998).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <libkernel/libkernel.h>
#include <plugin.h>
#include <thread/thread.h>
#include <file/localfile.h>
#include <common/char_encoding.h>
#include <common/shared_ptr.h>
#include <std/map>
#include <src/livespace_db/livespace_db.h>
#include <src/livespace_db/lsdb_keys.h>
#include <src/livespace_db/lsdb_value.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "plugins.h"

#include "online_storage_types.h"
#include "plus_local_backup.h"

#define ONLINE_STORAGE_ERR_INVALID_PARAM	((int)0x80108102)
#define ONLINE_STORAGE_ERR_NOT_FOUND		((int)0x8010810D)
#define TOPMENU_PLUGIN_FUNC_NOTIFY_START	52
#define TOPMENU_PLUGIN_FUNC_NOTIFY_END		53

extern "C" {
int vshAppMgrSaveDataNotifyBackupFinished(const char *titleId, int result);
int vshAppMgrSaveDataLocalBackupTargetRemoveItem(const char *titleId, int flags);
int SceLsdb_A6D8772C(void *client);
int SceLsdb_E90B81CD(void *client);
int SceLsdb_D239031A(void *client, const paf::string *titleId, void *outInfoPtr);
int SceLsdb_E2101B03(void *client);
}

void shellSizeText(paf::wstring *text, SceUInt64 size);

static bool s_unloadRequested = false;

/* 0x810002C8 */
void onlineStorageRequestUnload(void)
{
	if (!s_unloadRequested) {
		s_unloadRequested = true;
		paf::Plugin::UnloadAsync("online_storage_plugin", NULL, NULL);
	}
}

/* 0x810002F4 */
void onlineStorageReplaceNewlines(paf::string &str)
{
	if (str.empty())
		return;
	char *buf = (char *)str.c_str();
	for (size_t i = 0; buf[i] != '\0'; ++i) {
		if (buf[i] == '\n')
			buf[i] = ' ';
	}
}

/* 0x81000326 */
paf::wstring onlineStorageFormatTitleWithSize(const paf::string &title, SceInt64 size, bool multiline)
{
	paf::wstring result;
	paf::wstring wtitle;
	paf::common::Utf8ToUtf16(title, &wtitle, 8);
	result = wtitle;
	if (size > 0) {
		if (multiline)
			result.append(L"\n");
		else
			result.append(L"  ");
		paf::wstring sizeStr;
		shellSizeText(&sizeStr, (SceUInt64)size);
		result.append(sizeStr);
	}
	return result;
}

/* 0x81000464 */
void onlineStorageNotifyTopmenuStart(const char *titleId)
{
	paf::Plugin *topmenu = paf::Plugin::Find("topmenu_plugin");
	if (topmenu != NULL) {
		ShellPluginInterface *topIf = (ShellPluginInterface *)topmenu->GetInterface(1);
		if (topIf != NULL) {
			typedef void (*NotifyStartFn)(const char *, int, int, int, int);
			((NotifyStartFn)topIf->func[TOPMENU_PLUGIN_FUNC_NOTIFY_START])(titleId, 40, 1, 0, 0);
		}
	}
}

/* 0x8100049C */
void onlineStorageNotifyTopmenuEnd(const char *titleId)
{
	paf::Plugin *topmenu = paf::Plugin::Find("topmenu_plugin");
	if (topmenu != NULL) {
		ShellPluginInterface *topIf = (ShellPluginInterface *)topmenu->GetInterface(1);
		if (topIf != NULL) {
			typedef void (*NotifyEndFn)(const char *, int);
			((NotifyEndFn)topIf->func[TOPMENU_PLUGIN_FUNC_NOTIFY_END])(titleId, 230);
		}
	}
}

/* 0x810004C8 */
paf::ui::Widget *onlineStorageGetDialogWidget(int dialogId, int partIndex)
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(dialogId, partIndex);
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return w;
}

/* 0x810004F2 */
int onlineStorageRenameFileIfExists(const char *srcPath, const char *dstPath)
{
	paf::LocalFileStat st;
	int ret = paf::LocalFile::Getstat(srcPath, &st);
	if (ret < 0)
		return ret;
	int ren = paf::LocalFile::RenameFile(srcPath, dstPath);
	return (ren >= 0) ? 0 : ren;
}

/* 0x810005B2 */
int onlineStorageGetParentTitleId(const char *titleId, paf::string *outParentId)
{
	char client[4];
	SceLsdb_A6D8772C(client);
	int ret = SceLsdb_E90B81CD(client);
	if (ret < 0) {
		SceLsdb_E2101B03(client);
		return ret;
	}

	paf::common::SharedPtr<paf::map<SceUInt32, LsdbValue> > infoMap(new paf::map<SceUInt32, LsdbValue>());
	if (infoMap.get() == NULL) {
		SceLsdb_E2101B03(client);
		return ret;
	}

	paf::string key((titleId != NULL) ? titleId : "");
	ret = SceLsdb_D239031A(client, &key, &infoMap);
	if (ret < 0) {
		SceLsdb_E2101B03(client);
		return ret;
	}

	paf::map<SceUInt32, LsdbValue>::iterator it = infoMap->find(0x10954174u);
	if (it == infoMap->end()) {
		SceLsdb_E2101B03(client);
		return ONLINE_STORAGE_ERR_NOT_FOUND;
	}

	if (outParentId != NULL) {
		const char *val = (it->second.type == LSDB_VALUE_TEXT && it->second.text != NULL)
			? it->second.text->c_str() : "";
		*outParentId = val;
	}
	SceLsdb_E2101B03(client);
	return 0;
}

/* 0x8100080E */
int onlineStorageLockSaveData(const char *titleId)
{
	if (titleId == NULL)
		return ONLINE_STORAGE_ERR_INVALID_PARAM;

	paf::string parentId;
	int ret = onlineStorageGetParentTitleId(titleId, &parentId);
	if (ret < 0)
		return ret;

	char shortId[16];
	sceClibMemset(shortId, 0, sizeof(shortId));
	sceClibStrncpy(shortId, parentId.c_str(), 9);
	vshAppMgrSaveDataNotifyBackupFinished(shortId, 0);
	return 0;
}

/* 0x8100089E */
int onlineStorageUnlockAndCleanBackup(const char *titleId)
{
	paf::string parentId;
	int ret = onlineStorageGetParentTitleId(titleId, &parentId);
	if (ret < 0)
		return ret;

	char shortId[16];
	sceClibMemset(shortId, 0, sizeof(shortId));
	sceClibStrncpy(shortId, parentId.c_str(), 9);
	vshAppMgrSaveDataLocalBackupTargetRemoveItem(shortId, 0);
	plusLocalBackupDelete(parentId);
	return 0;
}
