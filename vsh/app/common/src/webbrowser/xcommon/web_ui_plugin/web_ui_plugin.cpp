/*
 * SceWebUIPlugin (vs0:sys/external/web_ui_plugin.suprx):
 * Module entrypoints, PhotoImportDialog wrapper, and exported manager API.
 */
#include "web_ui_plugin_internal.h"

using namespace paf;

/* Sysmodule tables checked before creating each UI manager */
static const uint32_t s_bgdlInternalModules[1] = { 0x8000000CU };
static const uint32_t s_bgdlSysmodules[2] = { 0x0001U, 0x003DU };
static const uint32_t s_directInternalModules[1] = { 0x8000000AU };
static const uint32_t s_uploadInternalModules[1] = { 0x8000000CU };
static const uint32_t s_uploadSysmodules[2] = { 0x0001U, 0x003DU };

static WebPhotoImportDialog *s_photoImportDialog = NULL;
static int32_t s_photoImportState = 0;
static WebPhotoImportFileData s_photoImportFileData;

static WebBgdlDownloadManager *s_bgdlManager = NULL;
static WebUploadUiManager *s_uploadManager = NULL;
static WebSelectUiManager *s_selectManager = NULL;
static WebDownloadManager *s_downloadManager = NULL;

WebMimeExtensionFilter g_webUiMimeFilter;

/* ========================================================================= */
/* Module entrypoints                                                        */
/* ========================================================================= */

extern "C" int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	webUiCallInitArray();
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	webUiCallFiniArray();
	return 0;
}

/* ========================================================================= */
/* WebPhotoImportDialog                                                      */
/* ========================================================================= */

static int InitPhotoImportParam(WebPhotoImportDialogParam *param,
				WebPhotoImportDialogExtra *extra)
{
	sceClibMemset(param, 0, sizeof(*param));
	param->selfPtr = (void *)((uintptr_t)param + 0xC0D1A10DU);
	param->sdkVersion = 0xFFFFFFFFU;
	sceClibMemset(extra, 0, sizeof(*extra));
	extra->size = 120;
	return 120;
}

WebPhotoImportDialog::WebPhotoImportDialog()
{
}

WebPhotoImportDialog::~WebPhotoImportDialog()
{
}

void WebPhotoImportDialog::NotifyDialog(int32_t event, void *arg)
{
	Notify(event, arg);
}

int WebPhotoImportDialog::Init()
{
	return 0;
}

int WebPhotoImportDialog::Open(int32_t mode, const float *dimmerRgba)
{
	SceUInt8 dimmer[4];
	WebPhotoImportDialogExtra extra;
	WebPhotoImportDialogParam param;

	InitPhotoImportParam(&param, &extra);
	dimmer[0] = (SceUInt8)(uint32_t)(dimmerRgba[0] * 255.0f);
	dimmer[1] = (SceUInt8)(uint32_t)(dimmerRgba[1] * 255.0f);
	dimmer[2] = (SceUInt8)(uint32_t)(dimmerRgba[2] * 255.0f);
	dimmer[3] = (SceUInt8)(uint32_t)(dimmerRgba[3] * 255.0f);
	param.dimmerColor = dimmer;
	param.mode = 0;
	param.fileData = &s_photoImportFileData;

	if (mode == 0)
		param.visibleCategory = 7;
	else if (mode == 1)
		param.visibleCategory = 2;
	else if (mode == 2)
		param.visibleCategory = 4;
	else
		return 2;

	param.itemCount = 1;
	int ret = SceCommonDialog_452DA757(&param, &extra);
	if (ret == 0) {
		s_photoImportDialog = this;
		s_photoImportState = 1;
	}
	return ret;
}

int WebPhotoImportDialog::Abort()
{
	if (s_photoImportState == 1) {
		int ret = scePhotoImportDialogAbort();
		s_photoImportState = 2;
		return ret;
	}
	s_photoImportState = 4;
	return 0;
}

int WebPhotoImportDialog::Term()
{
	return 0;
}

void WebPhotoImportDialog::ResetResult(void *outArg)
{
	*((uint32_t *)outArg + 1) = 0;
}

/* ========================================================================= */
/* Sysmodule availability checks                                             */
/* ========================================================================= */

static bool CheckInternalModulesLoaded(const uint32_t *ids)
{
	Framework *fw = Framework::Instance();
	fw->GetMode();

	for (int32_t i = 0; i < 1; ++i) {
		if (sceSysmoduleIsLoadedInternal(ids[i]) < 0)
			return false;
	}
	return true;
}

static bool CheckSysmodulesLoaded(const uint32_t *ids)
{
	Framework *fw = Framework::Instance();
	fw->GetMode();

	for (int32_t i = 0; i < 1; ++i) {
		if (sceSysmoduleIsLoaded((uint16_t)ids[i]) < 0)
			return false;
	}
	return true;
}

static __attribute__((noinline)) int CheckUrlExtensionBlocked(const string &url, int32_t mode)
{
	int32_t category = 0;
	if (mode == 1)
		return g_webUiMimeFilter.CheckExtension(url, &category);
	return 0;
}

/* ========================================================================= */
/* Exported SceWebUIPlugin C API                                             */
/* ========================================================================= */

extern "C" {

void SceWebUIPlugin_07F112B1(Plugin *plugin)
{
	WebJobManagerOption opt(1, string("SceWebUIPlugin"));
	WebJobManagerInit(opt);

	if (CheckInternalModulesLoaded(s_bgdlInternalModules) &&
	    CheckSysmodulesLoaded(s_bgdlSysmodules)) {
		s_bgdlManager = new WebBgdlDownloadManager(plugin);
		if (s_bgdlManager != NULL)
			s_bgdlManager->OnInit(plugin);
	}

	if (CheckInternalModulesLoaded(s_directInternalModules)) {
		s_downloadManager = new WebDownloadManager(plugin);
		if (s_downloadManager != NULL)
			s_downloadManager->OnInit(plugin);
	}

	if (CheckInternalModulesLoaded(s_uploadInternalModules) &&
	    CheckSysmodulesLoaded(s_uploadSysmodules)) {
		s_uploadManager = new WebUploadUiManager();
		if (s_uploadManager != NULL)
			s_uploadManager->OnInit(plugin);
	}

	s_selectManager = new WebSelectUiManager(plugin);
	if (s_selectManager != NULL)
		s_selectManager->OnInit(plugin);
}

int SceWebUIPlugin_9CD848A2(Plugin *plugin)
{
	if (s_bgdlManager != NULL)
		s_bgdlManager->OnSuspend(plugin);
	if (s_downloadManager != NULL)
		s_downloadManager->OnSuspend(plugin);
	if (s_uploadManager != NULL)
		s_uploadManager->OnSuspend(plugin);
	if (s_selectManager != NULL)
		return s_selectManager->OnSuspend(plugin);
	return 0;
}

int SceWebUIPlugin_D480614B(Plugin *plugin)
{
	if (s_bgdlManager != NULL)
		s_bgdlManager->OnResume(plugin);
	if (s_downloadManager != NULL)
		s_downloadManager->OnResume(plugin);
	if (s_uploadManager != NULL)
		s_uploadManager->OnResume(plugin);
	if (s_selectManager != NULL)
		return s_selectManager->OnResume(plugin);
	return 0;
}

int SceWebUIPlugin_12EDFFFD(Plugin *plugin)
{
	if (s_bgdlManager != NULL) {
		s_bgdlManager->OnTerm(plugin);
		delete s_bgdlManager;
		s_bgdlManager = NULL;
	}
	if (s_downloadManager != NULL) {
		s_downloadManager->OnTerm(plugin);
		delete s_downloadManager;
		s_downloadManager = NULL;
	}
	if (s_uploadManager != NULL) {
		s_uploadManager->OnTerm(plugin);
		delete s_uploadManager;
		s_uploadManager = NULL;
	}
	if (s_selectManager != NULL) {
		s_selectManager->OnTerm(plugin);
		delete s_selectManager;
		s_selectManager = NULL;
	}
	return WebJobManagerTerm();
}

int SceWebUIPlugin_A5D37F3B(const string &url, int32_t unusedA, int32_t unusedB,
			    int32_t unusedC, int32_t unusedD, int32_t mode)
{
	(void)unusedA;
	(void)unusedB;
	(void)unusedC;
	(void)unusedD;
	if (CheckUrlExtensionBlocked(url, mode) == 0 && s_bgdlManager != NULL) {
		string emptyUser("");
		string emptyPass("");
		s_bgdlManager->m_requestInfo.authUser = emptyUser;
		s_bgdlManager->m_requestInfo.authPass = emptyPass;
		if (s_bgdlManager != NULL)
			s_bgdlManager->StartDownloadRequest(url, mode);
	}
	return WEB_UI_ERR_GENERIC;
}

int SceWebUIPlugin_CC288B0C(const string &url, int32_t unusedA, int32_t unusedB,
			    int32_t unusedC, int32_t unusedD, const string &authUser,
			    const string &authPass, int32_t mode)
{
	(void)unusedA;
	(void)unusedB;
	(void)unusedC;
	(void)unusedD;
	int32_t category = 0;
	if ((mode != 1 || g_webUiMimeFilter.CheckExtension(url, &category) == 0) &&
	    s_bgdlManager != NULL) {
		s_bgdlManager->m_requestInfo.authUser = authUser;
		s_bgdlManager->m_requestInfo.authPass = authPass;
		if (s_bgdlManager != NULL)
			s_bgdlManager->StartDownloadRequest(url, mode);
	}
	return WEB_UI_ERR_GENERIC;
}

int SceWebUIPlugin_C329EB86(void)
{
	if (s_bgdlManager != NULL)
		return s_bgdlManager->CloseAll();
	return WEB_UI_ERR_GENERIC;
}

int SceWebUIPlugin_C59CB476(int32_t kind, void *webMapView)
{
	if (s_uploadManager != NULL)
		return s_uploadManager->OpenDialog(kind, webMapView);
	return WEB_UI_ERR_GENERIC;
}

int SceWebUIPlugin_185749DD(void)
{
	if (s_uploadManager != NULL)
		return s_uploadManager->CloseAll(0);
	return WEB_UI_ERR_GENERIC;
}

int SceWebUIPlugin_732FD74D(void *webMapView, const WebMapViewSelectParam *param)
{
	if (s_selectManager != NULL)
		s_selectManager->OpenSelect(1, param, webMapView);
	return WEB_UI_ERR_GENERIC;
}

int SceWebUIPlugin_0CC680F9(void)
{
	if (s_selectManager != NULL)
		return s_selectManager->CloseAll();
	return WEB_UI_ERR_GENERIC;
}

int SceWebUIPlugin_9DE97660(const string &url, int32_t sizeLow, int32_t sizeHigh,
			    int32_t mode, const string &mimeType, int32_t imgType,
			    void *webMapView)
{
	if (s_downloadManager != NULL && webMapView != NULL)
		return s_downloadManager->StartDirectDownload(url, sizeLow, sizeHigh,
							      mode, mimeType, imgType,
							      webMapView);
	return WEB_UI_ERR_GENERIC;
}

int SceWebUIPlugin_4B574C0E(const string &header, int64_t contentLen,
			    const string &mimeType)
{
	if (s_downloadManager != NULL)
		return s_downloadManager->OnDownloadResponse(header, contentLen, mimeType);
	return WEB_UI_ERR_GENERIC;
}

int SceWebUIPlugin_E6A8A5BC(const void *data, SceSize size)
{
	if (s_downloadManager != NULL)
		return s_downloadManager->OnReceiveChunk(0, data, size);
	return WEB_UI_ERR_GENERIC;
}

int SceWebUIPlugin_B888A5A6(int32_t status)
{
	if (s_downloadManager != NULL)
		return s_downloadManager->OnDownloadFinish(status);
	return WEB_UI_ERR_GENERIC;
}

int SceWebUIPlugin_C4DEF65E(void)
{
	if (s_downloadManager != NULL)
		return s_downloadManager->CloseAll();
	return WEB_UI_ERR_GENERIC;
}

int SceWebUIPlugin_1839F91E(int32_t keepWait)
{
	if (s_bgdlManager != NULL)
		s_bgdlManager->CloseAll();
	if (s_downloadManager != NULL && keepWait == 0) {
		s_downloadManager->MarkCanceled();
		s_downloadManager->CloseAll();
	}
	if (s_uploadManager != NULL)
		s_uploadManager->CloseAll(keepWait);
	if (s_selectManager != NULL)
		s_selectManager->CloseAll();
	return 0;
}

int SceWebUIPlugin_D4A3FD30(void)
{
	if (s_bgdlManager != NULL)
		return s_bgdlManager->IsActive();
	return WEB_UI_ERR_GENERIC;
}

int SceWebUIPlugin_4BE50934(int32_t unused, int32_t action, int32_t value)
{
	(void)unused;
	if (s_uploadManager != NULL)
		return s_uploadManager->UpdateProgress(action, value);
	return WEB_UI_ERR_GENERIC;
}

int SceWebUIPlugin_B7E01B26(WebUiNotifyCallback cb, void *userdata)
{
	int ret = WEB_UI_ERR_GENERIC;
	if (s_bgdlManager != NULL) {
		s_bgdlManager->SetCloseCallback(cb, userdata);
		ret = 0;
	}
	if (s_downloadManager != NULL) {
		s_downloadManager->SetCloseCallback(cb, userdata);
		return 0;
	}
	return ret;
}

} /* extern "C" */
