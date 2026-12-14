/*
 * SceComboPlay (vs0:app/NPXS10078/eboot.bin): Cross-Controller / ComboPlay
 * local network discovery, asset fetch, and background download client.
 */
#ifndef VSH_APP_COMBOPLAY_H
#define VSH_APP_COMBOPLAY_H

#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/memory>
#include <plugin.h>
#include <graphics/surface/surface.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <page_wizard/page_wizard.h>

/* ComboPlay and BGDL error codes */
enum {
	COMBOPLAY_ERR_NEED_SYSTEM_UPDATE = (int)0x80107404,
	COMBOPLAY_ERR_PEER_UNAVAILABLE   = (int)0x80107406,
	COMBOPLAY_ERR_HTTP_BAD_STATUS    = (int)0x80AF3F25,
	COMBOPLAY_ERR_HTTP_TOO_LARGE     = (int)0x80AF3F84,
	COMBOPLAY_ERR_BGDL_NOT_FOUND     = (int)0x80103A14,
	COMBOPLAY_ERR_BGDL_NO_SPACE      = (int)0x80103A01,
	COMBOPLAY_ERR_BGDL_NO_MEMCARD    = (int)0x80103A02,
	COMBOPLAY_ERR_BGDL_QUEUE_FULL    = (int)0x80103A19,
	COMBOPLAY_ERR_APPMGR_NO_MEMCARD  = (int)0x80101005,
	COMBOPLAY_ERR_NET_TRY_AGAIN      = (int)0x80410123
};

struct SceNetSockaddr;

/* UDP LAN discovery client (port 9294, "SRC3" / "FIN3" protocol) */
class ComboPlayDiscovery {
public:
	ComboPlayDiscovery() {}
	~ComboPlayDiscovery() {}

	int Open();
	int Close();
	int SendSearch();
	int ParseResponse(const SceNetSockaddr *from, const uint8_t *payload, int payloadLen);
	int ReceiveResponse();

	int m_socket;
	paf::string m_sigUrl;
	paf::string m_iconUrl;
	paf::string m_pkgUrl;
	paf::string m_titleName;
	paf::string m_titleId;
};

/* Background download IPMI client ("SceDownload") */
struct ComboPlayBgdlConnectParam {
	SceUInt32 reserved[4];
	int budgetMode;
};

/* the bgdl library's task record (the shell reads it back as BgdlTaskDetail); comboplay sets
   the type, the package and icon paths, the title and the signature path, the rest stays zero */
struct ComboPlayBgdlRequest {
	SceUInt32 type;
	SceUInt32 flags;
	SceUInt32 attributes[6];
	SceInt64 offset;
	SceInt64 size;
	SceInt64 times[8];
	char url[2048];
	char iconPath[256];
	char titleName[257];
	char fileName[193];
	char dir[256];
	char contentType[13];
	char options[107];
	char sigPath[128];
	char trailer[150];
};

typedef char ComboPlayBgdlRequestSize[sizeof(ComboPlayBgdlRequest) == 3520 ? 1 : -1];

struct ComboPlayBgdlContentInfo {
	uint8_t header[40];
	SceUInt64 requiredFreeSpace;
	SceUInt64 reserved;
	SceUInt64 totalSize;
	uint8_t tail[672];
};

typedef char ComboPlayBgdlContentInfoSize[sizeof(ComboPlayBgdlContentInfo) == 736 ? 1 : -1];

struct ComboPlayBgdlProgress {
	SceUInt32 taskId;
	SceUInt64 totalBytes;
	SceUInt64 downloadedBytes;
	SceUInt64 filesTotal;
	SceUInt64 filesCurrent;
	SceUInt16 fileCount;
	SceUInt16 fileNumber;
	SceInt32 remainingSec;
	SceInt32 filesRemainingSec;
};

typedef char ComboPlayBgdlProgressSize[sizeof(ComboPlayBgdlProgress) == 56 ? 1 : -1];

int ComboPlayBgdlInit(const ComboPlayBgdlConnectParam *param);
int ComboPlayBgdlTerm();
int ComboPlayBgdlGetProgress(SceInt32 taskId, ComboPlayBgdlProgress *outProgress);
int ComboPlayBgdlRequestDownload(const ComboPlayBgdlRequest *req,
				 ComboPlayBgdlContentInfo *outInfo, SceInt32 *outTaskId);

int ComboPlayServiceInit();
int ComboPlayServiceTerm();
int ComboPlayHttpInit();
int ComboPlayHttpTerm();
int ComboPlayNetInit();
int ComboPlayNetTerm();

/* Main ComboPlay application controller (128 bytes) */
class ComboPlayApp {
public:
	enum JobStep {
		JOB_STEP_CHECK_INSTALLED = 0,
		JOB_STEP_FETCH_SIG       = 1,
		JOB_STEP_POLL_PROGRESS   = 2,
		JOB_STEP_CHECK_DONE      = 3,
		JOB_STEP_BOOT_DONE       = 4,
		JOB_STEP_INSTALL_DONE    = 5,
		JOB_STEP_FETCH_ICON      = 6,
		JOB_STEP_START_BGDL      = 7,
		JOB_STEP_DECODE_DONE     = 8,
		JOB_STEP_BGDL_STARTED    = 9,
		JOB_STEP_PROGRESS_STEP   = 10
	};

	ComboPlayApp(paf::Plugin *plugin)
		: m_plugin(plugin), m_wizard(NULL), m_bgdlTaskId(-1)
	{
	}

	virtual ~ComboPlayApp() {}

	virtual int OnLoad(paf::Plugin *plugin);
	virtual void OnStart(paf::Plugin *plugin);
	virtual void OnStop(paf::Plugin *plugin);
	virtual int OnExit(paf::Plugin *plugin);
	virtual void OnMainThreadUpdate();
	virtual void OnPageInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnPageTerm(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnSearchTimer(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnScrollViewFocus(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnScrollViewUnfocus(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnButtonInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnButtonDecide(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnProgressInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnProgressTimer(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnFadeToggle(paf::ui::Widget *widget);
	virtual void OnJobComplete(int32_t step, int32_t result);
	virtual void OnErrorDialogButton(int32_t dialogId, int32_t button);

	paf::InitEventFunctionEntry2 *BuildInitCallbacks();
	static void EnqueueJob(paf::job::JobItem *job);

	ComboPlayDiscovery m_discovery;
	paf::Plugin *m_plugin;
	PageWizard *m_wizard;
	paf::InitEventFunctionEntry2 *m_initCallbacks;
	SceUInt64 m_requiredFreeSpace;
	SceUInt64 m_totalSize;
	SceUInt64 m_downloadedSize;
	SceInt32 m_bgdlTaskId;
	paf::intrusive_ptr<paf::graph::Surface> m_iconSurface;
	paf::string m_iconPath;
};

typedef char ComboPlayAppSize[sizeof(ComboPlayApp) == 128 ? 1 : -1];

#endif
