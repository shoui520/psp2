/*
 * SceWebUIPlugin: UploadUiManager, NetCtl helper, DownloadContext (file I/O,
 * storage query, Photo/Music/Video export, LiveArea notification), MultiSelectModel,
 * DownloadAnimPage, DownloadServiceController/Client, custom CommonGuiDialog builders,
 * and UploadFileSizeFilter.
 */
#include "web_ui_plugin_internal.h"
#include <libScePhotoExport/photo_export.h>
#include <libSceMusicExport/music_export.h>
#include <libSceVideoExport/video_export.h>
#include <arm_neon.h>

using namespace paf;
using namespace paf::common;
using namespace paf::graph;
using namespace paf::job;
using namespace paf::math;
using namespace paf::ui;

/* ========================================================================= */
/* WebUploadUiManager (0x81005134..0x8100595b)                               */
/* ========================================================================= */

WebUploadUiManager::WebUploadUiManager()
	: m_alertDialog(), m_errorDialog(), m_waitDialog(), m_cancelWaitDialog(),
	  m_progressDialog(), m_photoImportDialog(), m_sizeFilter(),
	  m_webMapView(NULL), m_onOpenCb(NULL), m_onOpenArg(NULL),
	  m_onCloseCb(NULL), m_onCloseArg(NULL)
{
}

WebUploadUiManager::~WebUploadUiManager()
{
}

int WebUploadUiManager::OnInit(Plugin *plugin)
{
	(void)plugin;
	int ret = m_photoImportDialog.Init();
	m_alertDialog.AddListener(this);
	m_errorDialog.AddListener(this);
	m_waitDialog.AddListener(this);
	m_cancelWaitDialog.AddListener(this);
	m_progressDialog.AddListener(this);
	m_photoImportDialog.AddListener(this);
	return ret;
}

int WebUploadUiManager::OnSuspend(Plugin *plugin)
{
	(void)plugin;
	return 0;
}

int WebUploadUiManager::OnResume(Plugin *plugin)
{
	(void)plugin;
	return 0;
}

int WebUploadUiManager::CloseAll(int32_t keepWait)
{
	m_photoImportDialog.Abort();
	if (m_plugin != NULL)
		m_plugin->PageClose(IDParam(WEB_RCO_PAGE_UPLOAD_DIM), Plugin::PageCloseParam());
	m_errorDialog.Close();
	if (keepWait != 1) {
		m_waitDialog.Close();
		m_progressDialog.Close();
	}
	if (m_onCloseCb != NULL)
		m_onCloseCb(0, m_onCloseArg, 0);
	return 0;
}

int WebUploadUiManager::OnTerm(Plugin *plugin)
{
	(void)plugin;
	CloseAll(0);
	m_alertDialog.RemoveListener(this);
	m_errorDialog.RemoveListener(this);
	m_waitDialog.RemoveListener(this);
	m_cancelWaitDialog.RemoveListener(this);
	m_progressDialog.RemoveListener(this);
	m_photoImportDialog.RemoveListener(this);
	return m_photoImportDialog.Term();
}

int WebUploadUiManager::OpenDialog(int32_t kind, void *webMapView)
{
	int ret = 0;

	m_webMapView = webMapView;
	switch (kind) {
	case 0: {
		if (m_onOpenCb != NULL)
			m_onOpenCb(0, m_onOpenArg, 0);
		if (m_plugin != NULL)
			m_plugin->PageOpen(IDParam(WEB_RCO_PAGE_UPLOAD_DIM),
					   Plugin::PageOpenParam());
		float dimmer[4] = { 0.141f, 0.219f, 0.344f, 0.95f };
		ret = m_photoImportDialog.Open(0, dimmer);
		break;
	}
	case 1:
	case 3: {
		WebGuiDialogParam param(m_plugin, IDParam(WEB_RCO_MSG_PLEASE_WAIT));
		m_waitDialog.Open(param);
		break;
	}
	case 2: {
		WebGuiDialogParam param(m_plugin, IDParam(WEB_RCO_MSG_PLEASE_WAIT));
		m_progressDialog.Open(param);
		break;
	}
	case 4: {
		WebGuiDialogParam param(m_plugin, IDParam(WEB_RCO_MSG_PLEASE_WAIT));
		m_cancelWaitDialog.Open(param);
		break;
	}
	default:
		break;
	}
	return ret;
}

int WebUploadUiManager::UpdateProgress(int32_t action, int32_t value)
{
	Widget *bar = m_progressDialog.GetProgressBar();
	if (bar == NULL)
		return WEB_UI_ERR_GENERIC;

	if (action == 0) {
		((ProgressBar *)bar)->SetMaxValue((float)value);
		return 0;
	} else if (action == 1) {
		((ProgressBar *)bar)->SetMinValue((float)value);
		return 0;
	} else if (action == 2 && m_progressDialog.IsOpen()) {
		((ProgressBar *)bar)->SetValue((float)value, false, ProgressBar::BAR_FORE);
		return 0;
	}
	return WEB_UI_ERR_GENERIC;
}

void WebUploadUiManager::OnCancelWaitEvent(int32_t event)
{
	switch (event) {
	case 0:
	case 1:
	case 2:
	case 3:
	case 4:
		m_cancelWaitDialog.Close();
		break;
	default:
		break;
	}
}

int WebUploadUiManager::ShowUploadSizeLimitAlert(const IDParam &msgId)
{
	if (msgId.GetIDHash() == WEB_RCO_MSG_OVER_3G_LIMIT) {
		WebGuiDialogParam param(m_plugin, IDParam());
		string limitStr;
		WebFormat3gLimitSize(&limitStr);

		const wchar_t *fmt = m_plugin->GetString(IDParam(WEB_RCO_MSG_OVER_3G_LIMIT));
		wstring fmtStr(fmt != NULL ? fmt : L"");
		wstring limitWide;
		Utf8ToUtf16(limitStr, &limitWide, 0);
		param.text = WebFormatMessage(fmtStr.c_str(), limitWide.c_str());
		m_alertDialog.Open(param);
	}
	return 0;
}

int WebUploadUiManager::ExtractBaseFileName(const string &path, string *outName)
{
	int32_t pos = (int32_t)path.rfind('/', string::npos);
	if (pos >= 0) {
		*outName = path.substr((size_t)(pos + 1), string::npos);
		return 0;
	}
	return WEB_UI_ERR_INVALID_ARG;
}

void WebUploadUiManager::OnPhotoImportEvent(int32_t event, const string *selectedPath)
{
	if (event == 2) {
		CloseAll(0);
		if (m_webMapView != NULL && selectedPath != NULL) {
			string fileName;
			ExtractBaseFileName(*selectedPath, &fileName);
			string pathCopy(selectedPath->c_str());
			if (m_sizeFilter.CheckUploadAllowed(pathCopy) != 0) {
				paf::common::String sPath(selectedPath->c_str());
				paf::common::String sName(fileName);
				ScePafWebMapView_B8CFECAE(m_webMapView, sPath, sName);
			} else {
				paf::common::String empty1("");
				paf::common::String empty2("");
				ScePafWebMapView_B8CFECAE(m_webMapView, empty1, empty2);
				ShowUploadSizeLimitAlert(IDParam(WEB_RCO_MSG_OVER_3G_LIMIT));
			}
		}
	} else if (event >= 0 && event <= 3) {
		if (m_webMapView != NULL) {
			paf::common::String empty1("");
			paf::common::String empty2("");
			ScePafWebMapView_B8CFECAE(m_webMapView, empty1, empty2);
		}
		CloseAll(0);
	}
}

void WebUploadUiManager::OnEvent(WebEventDispatcher *sender, int32_t event, void *arg)
{
	if (sender == &m_alertDialog || sender == &m_errorDialog)
		return;
	if (sender == &m_photoImportDialog)
		OnPhotoImportEvent(event, (const string *)arg);
	else if (sender == &m_cancelWaitDialog)
		OnCancelWaitEvent(event);
}

/* ========================================================================= */
/* NetCtl device type helper (0x8100595c)                                    */
/* ========================================================================= */

int WebGetNetDeviceType(int32_t *outType)
{
	WebNetCtlInfo info;
	sce_paf_memset(&info, 0, sizeof(info));
	int ret = SceNetCtl_C33D7374(2, &info);
	if (ret == 0) {
		if (info.device <= 1)
			*outType = (info.device != 0) ? 1 : 0;
		else if (info.device == 2)
			*outType = 2;
	}
	return ret;
}

/* ========================================================================= */
/* WebDownloadContext (0x810059bc..0x81006193)                               */
/* ========================================================================= */

static const char *const s_blockedMimeTypes[] = {
	"text/html",
	"text/plain",
	NULL
};

static const char *const s_photoExtensions[] = {
	"jpeg", "jpg", "png", "gif", "bmp", "tiff", "tif", "mpo", NULL
};

static const char *const s_videoExtensions[] = {
	"mp4", "mgv", "m4v", NULL
};

static const char *const s_musicExtensions[] = {
	"mp3", "mp4", "m4a", "ma4", "m4b", "aac", "3gp", "3g2", "3gp2", "wav", NULL
};

struct WebMediaExtGroup {
	int32_t category;
	const char *const *extensions;
	int32_t reserved;
};

static const WebMediaExtGroup s_mediaExtGroups[3] = {
	{ 0, s_photoExtensions, 0 },
	{ 2, s_videoExtensions, 0 },
	{ 1, s_musicExtensions, 0 }
};

WebDownloadContext::WebDownloadContext()
	: m_info(), m_displayName(), m_storage(), m_fd(-1)
{
}

WebDownloadContext::~WebDownloadContext()
{
}

int WebDownloadContext::OnInit()
{
	return 0;
}

int WebDownloadContext::OnTerm()
{
	return 0;
}

WebDownloadInfo *WebDownloadContext::GetInfo()
{
	return &m_info;
}

void WebDownloadContext::SetInfo(const WebDownloadInfo &info)
{
	m_info = info;
}

void WebDownloadContext::SetResult(int32_t res)
{
	m_info.result = res;
}

void WebDownloadContext::SetStatus(int32_t status)
{
	m_info.status = status;
}

int32_t WebDownloadContext::GetStatus() const
{
	return m_info.status;
}

int WebDownloadContext::CloseFile()
{
	if (m_fd >= 0) {
		int ret = sceIoClose(m_fd);
		m_fd = -1;
		return ret;
	}
	return -1;
}

int WebDownloadContext::OpenFile(const string &path)
{
	int ret = 0;
	if (m_fd >= 0) {
		sceIoClose(m_fd);
		m_fd = -1;
	}

	SceIoStat st;
	SceUID fd;
	if (sceIoGetstat(path.c_str(), &st) == 0)
		fd = sceIoOpen(path.c_str(), 3, 0606);
	else
		fd = sceIoOpen(path.c_str(), 0x603, 0606);

	m_fd = fd;
	if (fd < 0)
		ret = fd;
	return ret;
}

bool WebDownloadContext::IsFileOpen() const
{
	return m_fd >= 0;
}

int WebDownloadContext::WriteChunk(const void *data, SceSize size)
{
	int64_t pos = m_info.receivedSize;
	int ret = -1;

	if (m_fd >= 0) {
		sceIoLseek(m_fd, pos, 0);
		SceSSize written = sceIoWrite(m_fd, data, size);
		pos = m_info.receivedSize;
		ret = (int)written;
		m_info.result = (int32_t)written;
	}
	m_info.receivedSize = pos + (int64_t)size;
	return ret;
}

int WebDownloadContext::CheckFileExists(const string &path)
{
	if (path.length() == 0)
		return WEB_UI_ERR_INVALID_ARG;
	LocalFileStat st;
	return LocalFile::Getstat(path.c_str(), &st);
}

WebStorageInfo *WebDownloadContext::GetStorageInfo()
{
	return &m_storage;
}

int WebDownloadContext::QueryStorageAndNet(const string &device, WebStorageInfo *outInfo)
{
	WebIoDevctlFreeSize fs;
	int ret = sceIoDevctl(device.c_str(), 0x3001U, NULL, 0, &fs, sizeof(fs));
	if (ret == 0) {
		outInfo->maxSize = (int64_t)fs.maxSize;
		outInfo->freeSize = (int64_t)fs.freeSize;
		outInfo->clusterSize = fs.clusterSize;
		int32_t netDev = -1;
		ret = WebGetNetDeviceType(&netDev);
		if (ret == 0)
			outInfo->netDevice = netDev;
	}
	return ret;
}

int WebDownloadContext::UpdateStorageAndNet(const string &device)
{
	return QueryStorageAndNet(device, &m_storage);
}

int WebDownloadContext::UpdateStorageFreeSize(const string &device)
{
	WebIoDevctlFreeSize fs;
	int ret = sceIoDevctl(device.c_str(), 0x3001U, NULL, 0, &fs, sizeof(fs));
	if (ret == 0) {
		m_storage.maxSize = (int64_t)fs.maxSize;
		m_storage.freeSize = (int64_t)fs.freeSize;
		m_storage.clusterSize = fs.clusterSize;
	}
	return ret;
}

int WebDownloadContext::StripExtension(const string &filename, string *outBase)
{
	int32_t dotPos = (int32_t)filename.rfind(".", string::npos, sce_paf_strlen("."));
	if (dotPos >= 0) {
		*outBase = filename.substr(0, (size_t)dotPos);
		return 0;
	}
	return WEB_UI_ERR_NO_EXTENSION;
}

int WebDownloadContext::DetectMediaCategory(const string &filename, const string &mimeType,
					    int32_t *outCategory)
{
	bool allowed = true;
	for (const char *const *p = s_blockedMimeTypes; *p != NULL; ++p) {
		if (sce_paf_strcasecmp(mimeType.c_str(), *p) == 0)
			allowed = false;
	}
	if (!allowed)
		return WEB_DL_ERR_TYPE_UNSUPPORTED;

	const char *dot = sce_paf_strrchr(filename.c_str(), '.');
	if (dot == NULL)
		return WEB_DL_ERR_TYPE_UNSUPPORTED;

	const char *ext = dot + 1;
	for (uint32_t i = 0; i < 3; ++i) {
		for (const char *const *e = s_mediaExtGroups[i].extensions; *e != NULL; ++e) {
			if (sce_paf_strcasecmp(ext, *e) == 0) {
				*outCategory = s_mediaExtGroups[i].category;
				return 0;
			}
		}
	}
	return WEB_DL_ERR_TYPE_UNSUPPORTED;
}

int WebDownloadContext::ExportPhoto(const WebDownloadInfo &info)
{
	char exportedPath[1024];
	ScePhotoExportParam param;
	WebSystemSwVersion swVer;

	memset(exportedPath, 0, sizeof(exportedPath));
	sce_paf_memset(&param, 0, sizeof(param));
	sce_paf_memset(&swVer, 0, sizeof(swVer));
	swVer.size = sizeof(swVer);
	sceKernelGetSystemSwVersion(&swVer);

	param.version = swVer.version;
	param.gameTitle = "";
	param.gameComment = "";
	param.photoTitle = NULL;

	string title = info.title;
	if (title.length() >= 64)
		title = info.title.substr(0, 63);
	param.photoTitle = (const SceChar8 *)title.c_str();

	return scePhotoExportFromFile((const SceChar8 *)info.filePath.c_str(), &param, NULL, NULL,
				      NULL, (SceChar8 *)exportedPath, sizeof(exportedPath));
}

int WebDownloadContext::ExportMusic(const WebDownloadInfo &info, uint64_t *outContentId)
{
	MusicExportItem item;
	MusicExportResult res;

	sce_paf_memset(&item, 0, sizeof(item));
	sce_paf_memset(&res, 0, sizeof(res));
	sce_paf_strncpy(item.path, info.filePath.c_str(), sizeof(item.path));

	int ret = SceMusicExport_D1011570(&item, 1, NULL, NULL, NULL, NULL, 0, &res);
	if (ret == 0) {
		uint32_t *dst = (uint32_t *)outContentId;
		dst[0] = (uint32_t)res.contentIdLow;
		dst[1] = (uint32_t)res.contentIdHigh;
	}
	return ret;
}

int WebDownloadContext::ExportVideo(const WebDownloadInfo &info, uint64_t *outContentId)
{
	VideoExportInputParam item;
	VideoExportOutputParam res;

	sce_paf_memset(&item, 0, sizeof(item));
	sce_paf_memset(&res, 0, sizeof(res));
	sce_paf_strncpy(item.path, info.filePath.c_str(), sizeof(item.path));
	item.mode = 0;

	int ret = sceVideoExportFromFile(&item, 1, NULL, NULL, NULL, NULL, 0, &res);
	if (ret == 0) {
		uint32_t *dst = (uint32_t *)outContentId;
		dst[0] = (uint32_t)res.contentIdLow;
		dst[1] = (uint32_t)res.contentIdHigh;
	}
	return ret;
}

int WebDownloadContext::AppendContentIdParam(int32_t unused, uint64_t contentId, string *outUri)
{
	(void)unused;
	if (contentId == 0)
		return WEB_UI_ERR_INVALID_ARG;

	char buf[64];
	memset(buf, 0, sizeof(buf));
	sce_paf_snprintf(buf, sizeof(buf) - 1, "&content_id=%llu",
			 (unsigned long long)contentId);
	outUri->append(buf, sce_paf_strlen(buf));
	return 0;
}

int WebDownloadContext::NotifyLiveArea(int32_t category, const string &title,
				       int32_t unused, uint64_t contentId)
{
	(void)unused;
	WebLsdbNewEventData ev;

	ev.statusTag = "LOGSTATUS0";
	ev.taskTag = "BROWSERTASK";
	ev.title = title;
	ev.eventType = 81;
	ev.subType = 0;
	ev.priority = 2;
	ev.flag = true;

	if (category == 0) {
		ev.appTitleId = "NPXS10004";
		ev.launchUri = "photo:browse?category=ALL";
		ev.launchFlags = 0x20000;
	} else if (category == 1) {
		ev.appTitleId = "NPXS10009";
		ev.launchUri = "music:browse?category=ALL";
		ev.launchFlags = 0x20000;
		AppendContentIdParam(0, contentId, &ev.launchUri);
	} else if (category == 2) {
		ev.appTitleId = "NPXS10010";
		ev.launchUri = "video:browse?category=ALL";
		ev.launchFlags = 0x20000;
		AppendContentIdParam(0, contentId, &ev.launchUri);
	}

	return WebLsdbSendNewEvent(&ev, 1);
}

/* ========================================================================= */
/* WebMultiSelectModel (0x81006194..0x81006353)                              */
/* ========================================================================= */

WebMultiSelectModel::WebMultiSelectModel()
	: m_enabled(false), m_selected()
{
}

WebMultiSelectModel::~WebMultiSelectModel()
{
}

void WebMultiSelectModel::Enable()
{
	m_enabled = true;
}

void WebMultiSelectModel::Disable()
{
	m_enabled = false;
}

bool WebMultiSelectModel::IsEnabled()
{
	return m_enabled;
}

void WebMultiSelectModel::Select(int32_t section, int32_t row)
{
	if (IsEnabled()) {
		Key k;
		k.section = section;
		k.row = row;
		m_selected[k] = 1;
	}
}

void WebMultiSelectModel::Deselect(int32_t section, int32_t row)
{
	if (IsEnabled()) {
		Key k;
		k.section = section;
		k.row = row;
		map<Key, int32_t>::iterator it = m_selected.find(k);
		if (it != m_selected.end())
			m_selected.erase(it);
	}
}

int32_t WebMultiSelectModel::IsSelected(int32_t section, int32_t row)
{
	if (!IsEnabled())
		return -1;
	Key k;
	k.section = section;
	k.row = row;
	map<Key, int32_t>::iterator it = m_selected.find(k);
	if (it != m_selected.end())
		return it->second;
	return 0;
}

int32_t WebMultiSelectModel::GetSelectedCount()
{
	if (IsEnabled())
		return (int32_t)m_selected.size();
	return 0;
}

void WebMultiSelectModel::Clear()
{
	m_selected.clear();
}

/* ========================================================================= */
/* WebDownloadAnimPage (0x81006354..0x81006dcf)                              */
/* ========================================================================= */

WebDownloadAnimPage::WebDownloadAnimPage(Plugin *plugin, const IDParam &id,
					 const Plugin::PageOpenParam &openParam)
	: WebDialogPage(plugin, IDParam(WEB_RCO_PAGE_DL_ANIM), openParam,
			Plugin::PageCloseParam()),
	  m_step(1)
{
	(void)id;
}

WebDownloadAnimPage::~WebDownloadAnimPage()
{
}

void WebDownloadAnimPage::NotifyAnim(int32_t event)
{
	Notify(event, NULL);
}

void WebDownloadAnimPage::StepEndCB(Timer *t, AnimListener *listener,
				    void *animObj, void *pageUserData, void *extraUserData)
{
	(void)t;
	(void)listener;
	(void)animObj;
	(void)extraUserData;
	WebDownloadAnimPage *page = (WebDownloadAnimPage *)pageUserData;
	++page->m_step;
	page->AdvanceStep();
}

void WebDownloadAnimPage::AdvanceStep()
{
	if (m_step == 1) {
		Widget *icon = FindChild(IDParam(WEB_RCO_WIDGET_ANIM_ICON), 0);
		if (icon != NULL) {
			icon->SetPos(v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, Widget::ANIM_MOVE, 0,
				     0.0f, NULL, NULL);
			icon->SetSize(v4(64.0f, 64.0f, 0.0f, 0.0f), NULL, Widget::ANIM_SIZE, 0,
				      0.0f, NULL, NULL);
			icon->Hide(0xff, NULL, NULL, 0.0f);

			float curveParam[2] = { 0.2f, -0.2f };
			Timer2D *moveTimer = new Timer2D(500.0f, 0, 59, 0, -1, curveParam, NULL);
			icon->SetPos(v4(440.0f, 232.0f, 0.0f, 0.0f), moveTimer, Widget::ANIM_MOVE,
				     2, 0.0f, NULL, NULL);
			icon->SetSize(v4(43.0f, 43.0f, 0.0f, 0.0f), new Timer(500.0f),
				      Widget::ANIM_SIZE, 2, 0.0f, NULL, NULL);
			icon->SetMetaAlpha(1.0f, new Timer(200.0f, 7), Widget::ANIM_META_ALPHA,
					   2, 0.0f, NULL, NULL);
		}

		Widget *target = FindChild(IDParam(WEB_RCO_WIDGET_ANIM_TARGET), 0);
		if (target != NULL) {
			v4 startPos(-32.0f + 10.0f, -32.0f + 5.0f, 0.0f, 0.0f);
			target->SetPos(startPos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			target->SetScale(v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, Widget::ANIM_SCALE,
					 0, 0.0f, NULL, NULL);
			target->Hide(0xff, NULL, NULL, 0.0f);

			float scaleParam[4] = { 6.0f, 0.0f, 0.0f, 0.0f };
			target->SetScale(v4(1.0f, 1.0f, 1.0f, 1.0f),
					 new Timer(300.0f, 68, 0, 0, scaleParam),
					 Widget::ANIM_SCALE, 2, 0.0f, NULL, NULL);
			target->SetScale(v4(1.0f, 1.0f, 1.0f, 1.0f),
					 new Timer(200.0f, 32), Widget::ANIM_SCALE,
					 0, 0.0f, NULL, NULL);
		}

		Scene *root = GetRoot();
		if (root != NULL)
			root->SetMetaAlpha(1.0f, new Timer(500.0f), Widget::ANIM_META_ALPHA,
					   0, 0.0f, StepEndCB, this);
	} else if (m_step == 2) {
		Widget *plane = FindChild(IDParam(WEB_RCO_WIDGET_ANIM_PLANE), 0);
		if (plane != NULL)
			plane->Hide(200.0f, 0.0f);

		Widget *icon = FindChild(IDParam(WEB_RCO_WIDGET_ANIM_ICON), 0);
		Widget *target = FindChild(IDParam(WEB_RCO_WIDGET_ANIM_TARGET), 0);
		if (icon != NULL && target != NULL) {
			icon->SetParent(target, NULL, 0);
			icon->SetPos(v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, Widget::ANIM_MOVE, 0,
				     0.0f, NULL, NULL);
			icon->SetSize(v4(64.0f, 64.0f, 0.0f, 0.0f), NULL, Widget::ANIM_SIZE, 0,
				      0.0f, NULL, NULL);
			icon->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			icon->SetMetaAlpha(1.0f, new Timer(200.0f, 21), Widget::ANIM_SIZE, 2,
					   0.0f, NULL, NULL);
			icon->SetSize(v4(43.0f, 43.0f, 0.0f, 0.0f), new Timer(200.0f, 32),
				      Widget::ANIM_SIZE, 2, 0.0f, NULL, NULL);
		}

		if (target != NULL) {
			target->SetScale(v4(0.6f, 0.6f, 0.0f, 0.0f), new Timer(200.0f, 7),
					 Widget::ANIM_SCALE, 0, 0.0f, NULL, NULL);
			target->Hide(0xff, new Timer(200.0f), NULL, 0.0f);
		}

		Scene *root = GetRoot();
		if (root != NULL)
			root->SetMetaAlpha(1.0f, new Timer(300.0f), Widget::ANIM_META_ALPHA,
					   0, 0.0f, StepEndCB, this);
	} else if (m_step == 3) {
		NotifyAnim(3);
	}
}

void WebDownloadAnimPage::StartAnim()
{
	AdvanceStep();
}

int WebDownloadAnimPage::Open()
{
	int ret = WebDialogPage::Open();

	Widget *plane = FindChild(IDParam(WEB_RCO_WIDGET_ANIM_PLANE), 0);
	if (plane != NULL) {
		plane->Hide(0xff, NULL, NULL, 0.0f);
		plane->Show(0xff, new Timer(200.0f, 7), NULL, 0.0f);
	}

	Widget *icon = FindChild(IDParam(WEB_RCO_WIDGET_ANIM_ICON), 0);
	if (icon != NULL)
		icon->Hide(0xff, NULL, NULL, 0.0f);

	intrusive_ptr<Surface> tex = m_plugin->GetTexture(IDParam(WEB_RCO_TEX_ANIM_BG));
	Widget *target = FindChild(IDParam(WEB_RCO_WIDGET_ANIM_TARGET), 0);
	if (target != NULL && tex.get() != NULL) {
		uint32_t w = (uint32_t)tex->GetWidth();
		uint32_t h = (uint32_t)tex->GetHeight();
		uint32_t ml = tex->GetMarginLeft();
		uint32_t mt = tex->GetMarginTop();
		uint32_t mr = tex->GetMarginRight();
		uint32_t mb = tex->GetMarginBottom();
		uint32_t innerW = w - ml - mr;
		uint32_t innerH = h - mb - mt;

		target->Hide(0xff, NULL, NULL, 0.0f);
		target->SetPos(v4(15.0f, 15.0f, 0.0f, 0.0f), NULL, Widget::ANIM_MOVE, 0,
			       0.0f, NULL, NULL);
		target->SetSize(v4((float)innerW, (float)innerH, 0.0f, 0.0f), NULL,
				Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		target->SetTexture(tex);
		target->SetAlign(2, 2, 0, NULL);
		target->SetAnchor(2, 2, 0, NULL);
	}

	StartAnim();
	return ret;
}

int WebDownloadAnimPage::Close()
{
	m_step = 1;
	return WebDialogPage::Close();
}

int WebDownloadAnimPage::Activate()
{
	return WebDialogPage::Activate();
}

int WebDownloadAnimPage::Inactivate()
{
	return WebDialogPage::Inactivate();
}

void WebDownloadAnimPage::OnInit(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	(void)e;
}

/* ========================================================================= */
/* WebDownloadServiceController & Client (0x81006dd0..0x81007277)            */
/* ========================================================================= */

WebDownloadServiceController::WebDownloadServiceController() : m_client()
{
}

WebDownloadServiceController::~WebDownloadServiceController()
{
}

int WebDownloadServiceController::DispatchCommand(int32_t cmd, void *reqParam,
						  void *finishCb, void *cbContext)
{
	switch (cmd) {
	case 1:
		m_client.Initialize();
		break;
	case 2:
		JobQueue::default_queue->CancelAllItems();
		m_client.Terminate();
		break;
	case 5:
		JobQueue::default_queue->CancelAllItems();
		/* fall through */
	case 3:
	case 4:
	case 6:
	case 7: {
		WebDlJob *job = new WebDlJob(&m_client, cmd, reqParam, finishCb, cbContext);
		SharedPtr<JobItem> sp(job);
		if (sp.get() != NULL)
			JobQueue::default_queue->Enqueue(sp);
		break;
	}
	default:
		break;
	}
	return WEB_DL_SVC_ERR_GENERAL;
}

WebDownloadServiceClient::WebDownloadServiceClient() : m_status(), m_taskId(-1)
{
}

WebDownloadServiceClient::~WebDownloadServiceClient()
{
}

int WebDownloadServiceClient::Initialize()
{
	struct {
		uint8_t reserved[16];
		int32_t budget;
	} param;

	sce_paf_memset(&param, 0, sizeof(param));
	param.budget = 2;
	return WebDlIpmiInitialize(&param);
}

int WebDownloadServiceClient::CancelTask()
{
	return WebDlIpmiCancel(m_taskId);
}

int WebDownloadServiceClient::Terminate()
{
	int ret = WebDlIpmiCancel(m_taskId);
	return WebDlIpmiTerminate(ret);
}

int WebDownloadServiceClient::QueryMetadata(const WebBgdlRequestInfo *req,
					    WebBgdlRequestInfo *outResp)
{
	if (req == NULL || outResp == NULL)
		return WEB_DL_SVC_ERR_INVALID_ARG;

	struct {
		uint32_t version;
		uint32_t bufSize;
		uint32_t retryCount;
		uint32_t connectTimeout;
		uint32_t reserved;
		uint32_t recvTimeout;
		char url[2048];
	} reqBuf;

	struct {
		uint8_t flags;
		char id[32];
		char passwd[32];
		char referer[1024];
	} authBuf;

	uint8_t respBuf[736];

	sce_paf_memset(&reqBuf, 0, sizeof(reqBuf));
	sce_paf_memset(&authBuf, 0, sizeof(authBuf));
	sce_paf_memset(respBuf, 0, sizeof(respBuf));

	int ret = WEB_DL_SVC_ERR_GENERAL;
	if (req->url.length() != 0) {
		reqBuf.version = 1;
		reqBuf.bufSize = 4000000;
		reqBuf.retryCount = 2;
		reqBuf.connectTimeout = 30000000;
		reqBuf.recvTimeout = 30000000;
		sce_paf_strncpy(reqBuf.url, req->url.c_str(), 0x7FFU);

		if (req->authUser.length() != 0 && req->authPass.length() != 0) {
			sce_paf_strncpy(authBuf.id, req->authUser.c_str(), 0x1FU);
			sce_paf_strncpy(authBuf.passwd, req->authPass.c_str(), 0x1FU);
		}
		ret = WebDlIpmiQueryInfo(&reqBuf, &authBuf, respBuf);
		WebDlJobResponse *jobResp = (WebDlJobResponse *)outResp;
		sce_paf_memcpy(&jobResp->meta, respBuf, sizeof(respBuf));
	}
	return ret;
}

int WebDownloadServiceClient::StartDownload(const WebBgdlRequestInfo *req,
					    WebBgdlRequestInfo *outResp)
{
	if (req == NULL || outResp == NULL)
		return WEB_DL_SVC_ERR_INVALID_ARG;

	struct {
		uint32_t version;
		uint32_t reserved[6];
		char url[2564];
	} reqBuf;

	struct {
		uint8_t flags;
		char id[32];
		char passwd[32];
		char referer[1024];
	} authBuf;

	sce_paf_memset(&reqBuf, 0, sizeof(reqBuf));
	sce_paf_memset(&authBuf, 0, sizeof(authBuf));

	int ret = WEB_DL_SVC_ERR_GENERAL;
	if (req->url.length() != 0) {
		sce_paf_strncpy(reqBuf.url, req->url.c_str(), 0x7FFU);
		if (req->authUser.length() != 0 && req->authPass.length() != 0) {
			sce_paf_strncpy(authBuf.id, req->authUser.c_str(), 0x1FU);
			sce_paf_strncpy(authBuf.passwd, req->authPass.c_str(), 0x1FU);
			if (req->referer.length() != 0)
				sce_paf_strncpy(authBuf.referer, req->referer.c_str(), 0x3FFU);

			string logId = string("***** SceDownloadServiceAuth auth.id\t\t= ") +
				       string(authBuf.id) + string("\n");
			string logPw = string("***** SceDownloadServiceAuth auth.passwd\t= ") +
				       string(authBuf.passwd) + string("\n");
			string logRef = string("***** SceDownloadServiceAuth auth.referer\t= ") +
					string(authBuf.referer) + string("\n");
			(void)logId;
			(void)logPw;
			(void)logRef;
		}
		reqBuf.version = 1;
		ret = WebDlIpmiStartTask(&reqBuf, &authBuf, &req->meta, &m_taskId);
	}
	return ret;
}

int WebDownloadServiceClient::PauseTask()
{
	return WebDlIpmiPause(m_taskId);
}

int WebDownloadServiceClient::ResumeTask()
{
	return WebDlIpmiResume(m_taskId);
}

/* ========================================================================= */
/* Custom CommonGuiDialog builders (0x81007278..0x81007d4f)                  */
/* ========================================================================= */

class WebCustomDialogHandler : public CommonGuiDialogHandler {
public:
	WebCustomDialogHandler(Plugin *plugin, CommonGuiDialogFunction func, void *arg)
		: m_plugin(plugin), m_func(func), m_arg(arg)
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		if (m_func != NULL)
			m_func(value, button, m_arg);
	}

	Plugin *m_plugin;
	CommonGuiDialogFunction m_func;
	void *m_arg;
};

int WebOpenCustomAlertGuiDialog(const WebCustomAlertParam *param,
				CommonGuiDialogFunction cb, void *userdata)
{
	CommonGuiLayoutDialogParam layoutParam;

	layoutParam.resourcePlugin = param->resourcePlugin;
	*(v4 *)layoutParam.bgColor = *(const v4 *)param->bgColor;
	*(v4 *)layoutParam.dimmerColor = *(const v4 *)param->dimmerColor;
	layoutParam.soundId = param->soundId;
	layoutParam.priority = param->priority;
	layoutParam.notifyClose = param->notifyClose;
	layoutParam.dialogId = param->dialogId;
	layoutParam.layout = SceCommonGuiDialog_AF75CA6D;
	layoutParam.text = param->text;
	layoutParam.handler = new WebCustomDialogHandler(param->resourcePlugin, cb, userdata);

	int dialogId = SceCommonGuiDialog_CCFCD9A6(&layoutParam);
	if (dialogId >= 0) {
		Widget *box = SceCommonGuiDialog_8947FC23(dialogId, 10);
		if (box != NULL && box->IsInherit(Box::TypeName())) {
			param->resourcePlugin->TemplateOpen(box,
							    IDParam(WEB_RCO_TMPL_CUSTOM_ALERT_BOX),
							    Plugin::TemplateOpenParam());
			Box::LayoutVars vars = ((Box *)box)->m_layout_vars;
			vars.space = 24.0f;
			((Box *)box)->SetLayoutVars(vars);
		}
	}
	return dialogId;
}

int WebOpenDownloadProgressGuiDialog(const WebDownloadProgressParam *param,
				     CommonGuiDialogFunction cb, void *userdata)
{
	CommonGuiDialogPage page = {
		{ WEB_RCO_DLG_PAGE_BASE, WEB_RCO_DLG_PAGE_STYLE, WEB_RCO_DLG_PAGE_PROGRESS }
	};
	Dialog::PartsList parts[6] = {
		{  1, IDParam(WEB_RCO_DLG_PART_TEXT1)    },
		{  2, IDParam(WEB_RCO_DLG_PART_TEXT2)    },
		{ 12, IDParam(WEB_RCO_DLG_PART_BTN1)     },
		{ 18, IDParam(WEB_RCO_DLG_PART_PROGRESS) },
		{ 23, IDParam(WEB_RCO_DLG_PART_SIZE)     },
		{  0, IDParam("")                        }
	};

	CommonGuiLayoutDialogParam layoutParam;
	layoutParam.resourcePlugin = param->resourcePlugin;
	*(v4 *)layoutParam.bgColor = *(const v4 *)param->bgColor;
	*(v4 *)layoutParam.dimmerColor = *(const v4 *)param->dimmerColor;
	layoutParam.soundId = param->soundId;
	layoutParam.priority = param->priority;
	layoutParam.notifyClose = param->notifyClose;
	layoutParam.dialogId = param->dialogId;
	layoutParam.layout.page = &page;
	layoutParam.layout.parts = parts;
	layoutParam.layout.buttons = SceCommonGuiDialog_EF7F04DD.buttons;
	layoutParam.handler = new WebCustomDialogHandler(param->resourcePlugin, cb, userdata);

	int dialogId = SceCommonGuiDialog_CCFCD9A6(&layoutParam);
	if (dialogId >= 0) {
		Widget *titleWidget = SceCommonGuiDialog_8947FC23(dialogId, 1);
		if (titleWidget != NULL && titleWidget->IsInherit(Text::TypeName())) {
			Widget *titleText = SceCommonGuiDialog_8947FC23(dialogId, 1);
			if (titleText != NULL)
				titleText->SetString(param->titleText);
		}
		Widget *fileWidget = SceCommonGuiDialog_8947FC23(dialogId, 2);
		if (fileWidget != NULL && fileWidget->IsInherit(Text::TypeName())) {
			Widget *fileText = SceCommonGuiDialog_8947FC23(dialogId, 2);
			if (fileText != NULL)
				fileText->SetString(param->fileNameText);
		}
	}
	return dialogId;
}

static void MultiListTextLayoutDoneCB(int32_t type, Handler *self, Event *e, void *userdata)
{
	WebFitTextWidgetFontSize(type, self, e, userdata);
}

static void BindMultiListItem(Widget *item, int32_t index, bool disabled,
			      const WebMultiSelectDialogParam *param)
{
	if (item == NULL || param == NULL)
		return;

	wstring label = param->items[index].label;
	item->SetString(wstring(L" "));

	Widget *parent = item->m_parent;
	if (parent == NULL)
		return;

	param->resourcePlugin->TemplateOpen(parent, IDParam(WEB_RCO_TMPL_MULTI_ITEM),
					    Plugin::TemplateOpenParam());

	Text *textWidget = NULL;
	Widget *child = parent->FindChild(IDParam(WEB_RCO_WIDGET_MULTI_TEXT), 0);
	if (child != NULL && child->IsInherit(Text::TypeName()))
		textWidget = (Text *)parent->FindChild(IDParam(WEB_RCO_WIDGET_MULTI_TEXT), 0);

	if (textWidget != NULL) {
		textWidget->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		textWidget->SetString(label);
		if (disabled) {
			v4 curColor = textWidget->GetColor();
			v4 halfColor = curColor * 0.5f;
			textWidget->SetColor(halfColor, NULL, Widget::ANIM_COLOR, 0,
					     0.0f, NULL, NULL);
		}
		textWidget->AddEventCallback(0x00100004, MultiListTextLayoutDoneCB, (void *)param);
	}
}

static void ClearMultiListSelection(ListView *listView, intrusive_ptr<WebMultiSelectModel> model)
{
	if (listView == NULL || model.get() == NULL)
		return;

	uint32_t count = (uint32_t)listView->GetCellNum(0);
	for (uint32_t i = 0; i < count; ++i) {
		ListItem *cell = listView->GetListItem(0, (int32_t)i);
		Widget *cb = cell->FindChild(IDParam(WEB_RCO_WIDGET_CHECKBOX), 0);
		if (cb != NULL)
			((CheckBox *)cb)->SetCheck(false, 0.0f, true);
	}

	uint32_t selCount = (uint32_t)model->GetSelectedCount();
	for (uint32_t i = 0; i < selCount; ++i)
		model->Deselect(0, (int32_t)i);
}

static void ToggleMultiListItem(ListItem *item, WebMultiSelectDialogParam *param, bool toggleCheck)
{
	if (item == NULL || param == NULL)
		return;

	int32_t cellIdx = item->GetCellIndex();
	CheckBox *cb = (CheckBox *)item->FindChild(IDParam(WEB_RCO_WIDGET_CHECKBOX), 0);
	if (cb == NULL)
		return;

	intrusive_ptr<WebMultiSelectModel> model = param->model;
	if (param->singleSelect)
		ClearMultiListSelection(item->GetListView(), model);

	model->IsSelected(0, cellIdx);
	if (toggleCheck) {
		if (cb->m_is_checked)
			model->Deselect(0, cellIdx);
		else
			model->Select(0, cellIdx);
		cb->SetCheck(!cb->m_is_checked, 0.0f, true);
		cb->SetGlowAnim(5, false);
	} else {
		if (cb->m_is_checked)
			model->Select(0, cellIdx);
		else
			model->Deselect(0, cellIdx);
	}
}

static void MultiListCheckboxCB(int32_t type, Handler *self, Event *e, void *userdata)
{
	(void)type;
	(void)e;
	ListItem *item = NULL;
	if (self != NULL) {
		Widget *parentWidget = ((Widget *)self)->m_parent;
		if (parentWidget != NULL)
			item = (ListItem *)parentWidget->m_parent;
	}
	ToggleMultiListItem(item, (WebMultiSelectDialogParam *)userdata, false);
}

static void MultiListButtonCB(int32_t type, Handler *self, Event *e, void *userdata)
{
	(void)type;
	(void)e;
	ListItem *item = NULL;
	if (self != NULL)
		item = (ListItem *)((Widget *)self)->m_parent;
	ToggleMultiListItem(item, (WebMultiSelectDialogParam *)userdata, true);
}

static void ResizeBoxChildren(Widget *box, uint32_t adjustMode)
{
	Widget *boxTop = box->FindChild(IDParam(WEB_RCO_WIDGET_LIST_BOX_1), 0);
	if (boxTop != NULL)
		boxTop->SetAdjust(boxTop->m_adjust_x, adjustMode, boxTop->m_adjust_z);

	Widget *boxMid = box->FindChild(IDParam(WEB_RCO_WIDGET_LIST_BOX_2), 0);
	if (boxMid != NULL)
		boxMid->SetAdjust(boxMid->m_adjust_x, adjustMode, boxMid->m_adjust_z);

	IDParam listId("", WEB_RCO_WIDGET_LIST_VIEW);
	Widget *listChild = box->FindChild(listId, 0);
	if (listChild != NULL)
		listChild->SetAdjust(listChild->m_adjust_x, adjustMode, listChild->m_adjust_z);
}

class WebMultiListResizeListener : public EventListener {
public:
	WebMultiListResizeListener() {}
	virtual ~WebMultiListResizeListener() {}

	virtual int32_t Do(int32_t type, Handler *self, Event *e)
	{
		(void)type;
		(void)e;
		Widget *w = (Widget *)self;
		if (w->m_adjust_y == 2) {
			v4 sz = *w->GetSize(0);
			w->SetSize(sz, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		}
		return 0;
	}
};

class WebMultiListItemFactory : public listview::ItemFactory {
public:
	explicit WebMultiListItemFactory(const WebMultiSelectDialogParam *param)
		: m_param(*param)
	{
	}

	virtual ~WebMultiListItemFactory() {}

	virtual ListItem *Create(CreateParam &param)
	{
		ListItem *item = new ListItem(param.m_parent, NULL);
		if (item != NULL) {
			int32_t idx = param.m_cell;
			bool disabled = m_param.items[idx].disabled;
			BindMultiListItem(item, idx, disabled, &m_param);
			Widget *cb = item->FindChild(IDParam(WEB_RCO_WIDGET_CHECKBOX), 0);
			if (cb != NULL) {
				bool checked = m_param.model->IsSelected(0, idx) > 0;
				((CheckBox *)cb)->SetCheck(checked, 0.0f, false);
				cb->AddEventCallback(WEB_PAGE_EVENT_DECIDE, MultiListCheckboxCB,
						     &m_param);
			}
			item->AddEventCallback(WEB_PAGE_EVENT_DECIDE, MultiListButtonCB,
					       &m_param);
		}
		return item;
	}

	WebMultiSelectDialogParam m_param;
};

static void AttachListResizeListener(Widget *listView)
{
	WebMultiListResizeListener *listener = new WebMultiListResizeListener();
	listView->AddEventListener(0x00100004, listener, false);
}

static void SetupMultiSelectListView(int dialogId, const WebMultiSelectDialogParam *param)
{
	ListView *lv = (ListView *)SceCommonGuiDialog_8947FC23(dialogId, 11);
	if (lv == NULL) {
		sce_paf_printf_dummy();
		return;
	}

	AttachListResizeListener(lv);
	lv->SetItemFactory(new WebMultiListItemFactory(param));
	lv->InsertSegment(0, 1);

	v2 margin(0.0f, 0.0f);
	lv->SetGenerateMargin(margin);

	v4 cellSize(0.0f, 70.0f, 0.0f, 0.0f);
	lv->SetCellSizeDefault(0, cellSize);
	lv->BlockSync();
	lv->InsertCell(0, 0, (uint32_t)param->items.size());
	lv->UnblockSync();
}

int WebOpenMultiSelectGuiDialog(const WebMultiSelectDialogParam *param,
				CommonGuiDialogFunction cb, void *userdata)
{
	CommonGuiDialogPage page = {
		{ WEB_RCO_DLG_PAGE_BASE, WEB_RCO_DLG_PAGE_STYLE, WEB_RCO_DLG_PAGE_LIST }
	};
	Dialog::PartsList parts[4] = {
		{ 11, IDParam(WEB_RCO_WIDGET_LIST_VIEW) },
		{ 12, IDParam(WEB_RCO_DLG_PART_BTN1)    },
		{ 13, IDParam(WEB_RCO_DLG_PART_BTN2)    },
		{  0, IDParam("")                       }
	};

	int dialogId = -1;
	if (param->model.get() != NULL) {
		param->model->Enable();

		CommonGuiLayoutDialogParam layoutParam;
		layoutParam.resourcePlugin = param->resourcePlugin;
		*(v4 *)layoutParam.bgColor = *(const v4 *)param->bgColor;
		*(v4 *)layoutParam.dimmerColor = *(const v4 *)param->dimmerColor;
		layoutParam.soundId = param->soundId;
		layoutParam.priority = param->priority;
		layoutParam.notifyClose = param->notifyClose;
		layoutParam.dialogId = param->dialogId;
		layoutParam.layout.page = &page;
		layoutParam.layout.parts = parts;
		layoutParam.layout.buttons = SceCommonGuiDialog_92752DE2.buttons;
		layoutParam.handler = new WebCustomDialogHandler(param->resourcePlugin, cb,
								 userdata);

		dialogId = SceCommonGuiDialog_CCFCD9A6(&layoutParam);
		if (dialogId >= 0) {
			SetupMultiSelectListView(dialogId, param);
			if (param->adjustBox) {
				Widget *box = SceCommonGuiDialog_8947FC23(dialogId, 4);
				if (box != NULL && box->IsInherit(Box::TypeName())) {
					((Box *)box)->m_auto_show = false;
					((Box *)box)->SetChildrenAdjustY(Box::CHILDREN_ADJUST_NONE, 0.0f);
					ResizeBoxChildren(box, 1);
					v4 sz = *box->GetSize(0);
					sz.set_y(264.0f);
					box->SetSize(sz, NULL, Widget::ANIM_SIZE, 0,
						     0.0f, NULL, NULL);
				}
			}
		}
	}
	return dialogId;
}

/* ========================================================================= */
/* WebUploadFileSizeFilter (0x81007d50..0x81007f6f)                          */
/* ========================================================================= */

static const WebExtensionRule s_uploadDefaultRules[1] = {
	{ "", 0, "" }
};

static const WebExtensionRule s_uploadExtraRules[1] = {
	{ "", 0, "" }
};

WebUploadFileSizeFilter::WebUploadFileSizeFilter()
{
	m_rules.push_back(s_uploadDefaultRules[0]);
	m_extraRules.push_back(s_uploadExtraRules[0]);
}

WebUploadFileSizeFilter::~WebUploadFileSizeFilter()
{
}

int WebUploadFileSizeFilter::GetMountedFileSize(const string &path, int64_t *outSize)
{
	char mountPoint[16];
	int err = sceAppMgrAppDataMount(100, mountPoint);

	if (err == 0) {
		SharedPtr<File> fp = LocalFile::Open(path.c_str(), 0x10001U, 0, &err);
		if (fp.get() != NULL) {
			*outSize = fp->GetFileSize();
			fp->Close();
		}
	}
	return sceAppMgrUmount(mountPoint);
}

int WebUploadFileSizeFilter::CheckUploadAllowed(const string &path)
{
	int32_t netDev = -1;
	int64_t fileSize = 0;
	int allowed = 1;

	string pathCopy(path.c_str());
	if (GetMountedFileSize(pathCopy, &fileSize) == 0 &&
	    WebGetNetDeviceType(&netDev) == 0 && netDev == 2) {
		int64_t limit = 0;
		if (SceTelephonyUtil_68D0E38D(3, &limit) != 0 || limit <= fileSize)
			allowed = 0;
	}
	return allowed;
}
