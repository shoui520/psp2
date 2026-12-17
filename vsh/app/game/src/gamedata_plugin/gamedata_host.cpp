/*
 * gamedata_host.cpp: Host/MTP mode initialization, dispatchers, and disconnect
 * handling for SceGameDataPlugin (0x81008488..0x81008d80).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <plugin.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <src/livespace_db/lsdb_keys.h>

#include "gamedata_plugin.h"
#include <allocator/heap_allocator.h>

using namespace paf;

class MtpStatusObserver {
public:
	MtpStatusObserver();
	virtual ~MtpStatusObserver();
	virtual void onEvent(const void *msg);

	void *m_client;
	uint8_t m_connected;
	int32_t m_prevState;
	int32_t m_nextId;
};

extern "C" {
void *scePafMallocWithContext(void *context, SceSize len);
void scePafFreeWithContext(void *context, void *ptr);
int32_t SceMtpClient_CF20935D(MtpStatusObserver *obs, int32_t client);
int32_t SceMtpClient_55E889EB(MtpStatusObserver *obs, void (*onDisconnect)(bool),
			      void (*onProgress)(void));
int32_t SceMtpClient_33DE3302(MtpStatusObserver *obs, int32_t status);
int32_t SceMtpClient_DD5400FF(MtpStatusObserver *obs);
}

/* Cross-TU helpers */
void gamedataSetHostPageHeader(const paf::wstring &title);
void gamedataMtpSetPkgRingBuf(void *buf);
void gamedataMtpClearPkgRingBuf(void);
int32_t gamedataMtpInit(void);
int32_t gamedataMtpTerm(void);
void *gamedataMtpGetClient(void);
int32_t gamedataMtpRegisterObserver(void *info);
int32_t gamedataMtpGetHostVersion(void *info);
int32_t gamedataVmcInit(void);
int32_t gamedataVmcTerm(void);
int32_t gamedataEmuListRemoveFiles(void);
void gamedataOpenHostCategoryMenu(int32_t subMode);
void gamedataRefreshAllHostViews(void);
void gamedataCloseActiveExportViews(void);
void gamedataOpenDeleteCategory(int32_t mcMgrType);

class HostExportView { public: void RequestClose(); };
class HostImportView { public: void RequestClose(); };
class VmcSlotView { public: void RequestClose(); };
extern HostExportView *g_hostExportView;
extern HostImportView *g_hostImportView;
extern VmcSlotView *g_vmcSlotView;

struct HostDeviceInfo {
	uint32_t size;
	int32_t deviceType;
	uint8_t details[80];
	char versionStr[16];
};

struct HostDeviceExtInfo {
	uint32_t size;
	char modelName[32];
};

namespace {

enum {
	MSG_HASH_EXPORT_PC    = 0xD1B68A06u,
	MSG_HASH_EXPORT_NASNE = 0x99118D6Fu,
	MSG_HASH_EXPORT_PS3   = 0x3AB23104u,

	MSG_HASH_IMPORT_PC    = 0x0AD0C22Fu,
	MSG_HASH_IMPORT_NASNE = 0x7D7F3541u,
	MSG_HASH_IMPORT_PS3   = 0x4BD8435Au,
};

static int32_t s_hostDirection = 0;
static bool s_isPcHost = true;
static int32_t s_hostDeviceType = 1;
static MtpStatusObserver *s_mtpObserver = NULL;
static void *s_mtpBuffer = NULL;
static char s_hostVersionStr[12];
static bool s_disconnected = false;

static void onMtpProgress(void);
static void onMtpDisconnect(bool connected);

} /* namespace */

/* 0x81008488 */
int32_t gamedataGetHostDirection(void)
{
	return s_hostDirection;
}

/* 0x81008494 */
bool gamedataIsHostTransferMode(void)
{
	return s_isPcHost;
}

/* 0x810084a0 */
bool gamedataIsHostUsbMode(void)
{
	return s_hostDeviceType == 11;
}

/* 0x810084b4 */
bool gamedataIsMiniSettingsMode(void)
{
	return g_mode == GAMEDATA_MODE_BACKUP_RESTORE;
}

/* 0x810084c8 */
int32_t gamedataGetHostDeviceType(void)
{
	return s_hostDeviceType;
}

/* 0x810084d4 */
static __attribute__((noinline)) int32_t parseHostVersion(const char *verStr)
{
	if (sce_paf_strlen(verStr) < sce_paf_strlen("0.00"))
		return 0;

	if (verStr[0] >= '0' && verStr[0] <= '9' &&
	    verStr[1] == '.' &&
	    verStr[2] >= '0' && verStr[2] <= '9' &&
	    verStr[3] >= '0' && verStr[3] <= '9') {
		return (verStr[0] - '0') * 100 + (verStr[2] - '0') * 10 + (verStr[3] - '0');
	}
	return 0;
}

/* 0x81008538 */
bool gamedataIsHostVersionSupported(void)
{
	int32_t ver = parseHostVersion(s_hostVersionStr);
	return (ver == 0 || ver >= 422);
}

/* 0x81008558 */
void gamedataHostInit(void)
{
	if (g_plugin != NULL) {
		paf::memory::HeapAllocator *heap = g_plugin->m_private_heap;
		if (heap != NULL) {
			s_mtpBuffer = heap->sce_paf_malloc(0x100000u);
			if (s_mtpBuffer != NULL)
				gamedataMtpSetPkgRingBuf(s_mtpBuffer);
		}
	}

	if (gamedataMtpInit() >= 0) {
		void *client = gamedataMtpGetClient();
		if (s_mtpObserver == NULL) {
			s_mtpObserver = new MtpStatusObserver();
			if (s_mtpObserver != NULL &&
			    SceMtpClient_CF20935D(s_mtpObserver, reinterpret_cast<int32_t>(client)) < 0) {
				delete s_mtpObserver;
				s_mtpObserver = NULL;
			}
		}
	}

	HostDeviceInfo devInfo;
	sce_paf_memset(&devInfo, 0, sizeof(devInfo));
	gamedataMtpRegisterObserver(&devInfo);

	s_isPcHost = (devInfo.deviceType == 1 || devInfo.deviceType == 10);
	s_hostDeviceType = devInfo.deviceType;
	sce_paf_strncpy(s_hostVersionStr, devInfo.versionStr, 8);

	int32_t extRet = 0;
	bool isNasne = false;
	if (s_hostDeviceType == 9) {
		HostDeviceExtInfo extInfo;
		sce_paf_memset(&extInfo, 0, sizeof(extInfo));
		extRet = gamedataMtpGetHostVersion(&extInfo);
		if (extRet >= 0)
			isNasne = (sce_paf_strncmp(extInfo.modelName, "nasne", 16) == 0);
	}
	if (extRet == 0 && isNasne)
		s_hostDeviceType = 11;

	gamedataVmcInit();
	gamedataEmuListRemoveFiles();
}

/* 0x810086a0 */
void gamedataStartHostExport(void)
{
	s_hostDirection = 0;
	if (s_mtpObserver != NULL)
		SceMtpClient_55E889EB(s_mtpObserver, onMtpDisconnect, onMtpProgress);

	if (s_isPcHost) {
		wstring title(g_plugin->GetString(IDParam(MSG_HASH_EXPORT_PC)));
		gamedataSetHostPageHeader(title);
	} else if (s_hostDeviceType == 11) {
		wstring title(g_plugin->GetString(IDParam(MSG_HASH_EXPORT_NASNE)));
		gamedataSetHostPageHeader(title);
	} else {
		wstring title(g_plugin->GetString(IDParam(MSG_HASH_EXPORT_PS3)));
		gamedataSetHostPageHeader(title);
	}
	gamedataOpenHostCategoryMenu(1);
}

/* 0x81008916 */
void gamedataStartPlusUpload(void)
{
	s_hostDirection = 0;
	gamedataOpenHostCategoryMenu(5);
}

/* 0x8100892c */
void gamedataStartHostImport(void)
{
	s_hostDirection = 1;
	if (s_mtpObserver != NULL)
		SceMtpClient_55E889EB(s_mtpObserver, onMtpDisconnect, onMtpProgress);

	if (s_isPcHost) {
		wstring title(g_plugin->GetString(IDParam(MSG_HASH_IMPORT_PC)));
		gamedataSetHostPageHeader(title);
	} else if (s_hostDeviceType == 11) {
		wstring title(g_plugin->GetString(IDParam(MSG_HASH_IMPORT_NASNE)));
		gamedataSetHostPageHeader(title);
	} else {
		wstring title(g_plugin->GetString(IDParam(MSG_HASH_IMPORT_PS3)));
		gamedataSetHostPageHeader(title);
	}
	gamedataOpenHostCategoryMenu(0);
}

/* 0x81008ba2 */
void gamedataStartPlusDownload(void)
{
	s_hostDirection = 1;
	gamedataOpenHostCategoryMenu(6);
}

/* 0x81008bb8 */
void gamedataNotifyExternalEvent(void)
{
	gamedataRefreshAllHostViews();
}

/* 0x81008bc0 */
void gamedataStartDeleteMode(void)
{
	gamedataOpenHostCategoryMenu(7);
}

/* 0x81008bca */
void gamedataStartPlusAuto(void)
{
	s_hostDirection = 1;
	gamedataOpenHostCategoryMenu(8);
}

/* 0x81008be0 */
void gamedataStopHostMode(void)
{
	if (s_mtpObserver != NULL)
		SceMtpClient_33DE3302(s_mtpObserver, -1);
}

/* 0x81008bf8 */
void gamedataExitHostMode(void)
{
	if (s_mtpObserver != NULL) {
		SceMtpClient_DD5400FF(s_mtpObserver);
		delete s_mtpObserver;
		s_mtpObserver = NULL;
	}

	int32_t closeRet = gamedataMtpTerm();
	gamedataMtpClearPkgRingBuf();

	if (g_plugin != NULL) {
		paf::memory::HeapAllocator *heap = g_plugin->m_private_heap;
		if (heap != NULL) {
			heap->sce_paf_free(s_mtpBuffer);
			s_mtpBuffer = NULL;
		}
	}

	gamedataVmcTerm();
}

/* 0x81008c5a */
void gamedataStopPlusMode(void)
{
	gamedataCloseActiveExportViews();
}

/* 0x81008c62 */
void gamedataExitPlusMode(void)
{
}

/* 0x81008c64 */
void gamedataExitDeleteMode(void)
{
	gamedataCloseActiveExportViews();
}

/* 0x81008c6c */
void gamedataInitBackupRestore(void)
{
	gamedataVmcInit();
}

/* 0x81008c74 */
void gamedataStartBackupRestore(int32_t mcMgrType)
{
	s_hostDirection = 1;
	gamedataOpenDeleteCategory(mcMgrType);
}

/* 0x81008c88 */
void gamedataStopBackupRestore(void)
{
	gamedataVmcTerm();
}

/* 0x81008c90 */
void gamedataExitBackupRestore(void)
{
	gamedataCloseActiveExportViews();
}

namespace {

/* 0x81008c98 */
static void onMtpProgress(void)
{
}

/* 0x81008c9a */
static void onMtpDisconnect(bool connected)
{
	if (!s_disconnected && !connected) {
		s_disconnected = true;
		g_runningMutex.Lock();
		if (g_hostExportView != NULL)
			g_hostExportView->RequestClose();
		else if (g_hostImportView != NULL)
			g_hostImportView->RequestClose();
		else if (g_vmcSlotView != NULL)
			g_vmcSlotView->RequestClose();
		else
			gamedataClosePluginPages();
		g_runningMutex.Unlock();
	}
}

} /* namespace */
