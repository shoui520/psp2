/*
 * SceGriefReportDialogApp (vs0:app/NPXS10065/eboot.bin): internal types,
 * error codes, and module declarations.
 */
#ifndef VSH_APP_GRIEF_REPORT_DIALOG_BG_H
#define VSH_APP_GRIEF_REPORT_DIALOG_BG_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

enum {
	GRIEF_BG_ERR_INVALID_PARAM = (int)0x80106601,
	GRIEF_BG_ERR_BUSY = (int)0x80106602,
	GRIEF_BG_ERR_NO_MEMORY = (int)0x80106603,
	GRIEF_BG_ERR_NOT_READY = (int)0x80106631,
	GRIEF_BG_ERR_TEMP_SIZE_MISMATCH = (int)0x80106672,
	GRIEF_BG_ERR_TEMP_TOO_LARGE = (int)0x80106673,
	GRIEF_BG_ERR_TEMP_EMPTY = (int)0x80106674,
	GRIEF_BG_ERR_MOUNT_FAILED = (int)0x80106675,

	GRIEF_DATA_SIZE_GROUP_MESSAGE = 16280,
	GRIEF_DATA_SIZE_ACTIVITY = 17576,
	GRIEF_DATA_SIZE_GENERAL = 4408,
	GRIEF_DATA_SIZE_USER_PROFILE = 9072,
	GRIEF_DATA_SIZE_GAME_ALERT = 9000,

	GRIEF_REPORT_TYPE_GROUP_MESSAGE = 1,
	GRIEF_REPORT_TYPE_ACTIVITY = 2,
	GRIEF_REPORT_TYPE_GENERAL = 3,
	GRIEF_REPORT_TYPE_USER_PROFILE = 4,
	GRIEF_REPORT_TYPE_GAME_ALERT = 5
};

typedef int (*GriefReportCompleteFn)(void);
typedef void (*BgErrorCallback)(int eventType, int errCode, void *ctx);

struct BgPluginInterface {
	int (*showError)(int type, int errCode, GriefReportCompleteFn cb);
};

struct GriefNetInitConfig {
	void *netMemory;
	int netMemSize;
	int netFlags;
	SceSize sslMemSize;
	SceSize httpMemSize;
};

extern "C" {
void SceGriefReportDialog_4747BB9E(void);
void SceGriefReportDialog_439CCBC9(void);
int SceGriefReportDialog_1FC01F49(const void *data, GriefReportCompleteFn cb, void *arg);
int SceGriefReportDialog_69FC8188(const void *data, GriefReportCompleteFn cb, void *arg);
int SceGriefReportDialog_DF1C6A13(const void *data, GriefReportCompleteFn cb, void *arg);
int SceGriefReportDialog_CBF4F0CB(const void *data, GriefReportCompleteFn cb, void *arg);
int SceGriefReportDialog_01AF3028(const void *data, GriefReportCompleteFn cb, void *arg);
}

/* bg_plugin.cpp */
void bgPluginSetParam(paf::Plugin::InitParam2 *param);
void bgPluginInit(paf::Plugin *plugin);
void bgPluginStart(paf::Plugin *plugin);
void bgPluginStop(paf::Plugin *plugin);
void bgPluginExit(paf::Plugin *plugin);

/* grief_report_temp_file.cpp */
int griefReadGroupMessageTempFile(const char *path, int expectedSize, void *outBuf);
int griefReadUserProfileTempFile(const char *path, int expectedSize, void *outBuf);
int griefReadGameAlertTempFile(const char *path, int expectedSize, void *outBuf);
int griefReadActivityTempFile(const char *path, int expectedSize, void *outBuf);
int griefReadGeneralTempFile(const char *path, int expectedSize, void *outBuf);

/* grief_report_net.cpp */
void griefNetSetParam(const GriefNetInitConfig *cfg);
int griefNetHttpInit(void);
int griefNetNpTerm(void);
int griefNetCommerceInit(void);
void griefNetCommerceTerm(void);
int griefNetIsCommerceInitialized(void);
int griefNetCheckCallback(void);

/* bg_dialog_mgr.cpp */
class BgDialogManager {
public:
	static void Create(paf::Plugin *plugin);
	static void Destroy();
	static BgDialogManager *GetInstance();
	static bool IsInitialized();

	void Close();
	void ShowError(CommonGuiDialogHandler *handler, uint32_t msgId, int errCode);

private:
	paf::Plugin *m_plugin;
	int m_dialogId;
	int m_reserved;
	bool m_open;
};

#endif
