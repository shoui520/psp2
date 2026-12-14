/*
 * SceWebUIPlugin: UploadUiManager, NetCtl helper, DownloadContext (file I/O,
 * storage query, Photo/Music/Video export, LiveArea notification), MultiSelectModel,
 * DownloadAnimPage, DownloadServiceController/Client, custom CommonGuiDialog builders,
 * and UploadFileSizeFilter.
 */
#include "web_ui_plugin_internal.h"
#include <vsh/app/common/include/libScePhotoExport/photo_export.h>
#include <vsh/app/common/include/libSceMusicExport/music_export.h>
#include <vsh/app/common/include/libSceVideoExport/video_export.h>
#include <arm_neon.h>

using namespace paf;
using namespace paf::common;
using namespace paf::graph;
using namespace paf::job;
using namespace paf::math;
using namespace paf::ui;

/* appending a C string frees the copy's old buffer in place */
#pragma control %push inlinesize=100
template<>
inline string paf::operator+(const string &left, const char *right)
{
	string result(left);

	return result.append(right);
}
#pragma control %pop inlinesize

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

/* frees its strings in place */
#pragma control %push inlinesize=100
int WebUploadUiManager::ExtractBaseFileName(const string &path, string *outName)
{
	int32_t pos = (int32_t)path.rfind('/', string::npos);
	if (pos >= 0) {
		*outName = path.substr((size_t)(pos + 1), string::npos);
		return 0;
	}
	return WEB_UI_ERR_INVALID_ARG;
}
#pragma control %pop inlinesize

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

/* frees its strings in place */
#pragma control %push inlinesize=100
int WebDownloadContext::StripExtension(const string &filename, string *outBase)
{
	int32_t dotPos = (int32_t)filename.rfind(".", string::npos, sce_paf_strlen("."));
	if (dotPos >= 0) {
		*outBase = filename.substr(0, (size_t)dotPos);
		return 0;
	}
	return WEB_UI_ERR_NO_EXTENSION;
}
#pragma control %pop inlinesize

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
	if (ret == 0)
		*outContentId = res.contentId;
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
	LsdbNewEvent event;

	event.titleId = "LOGSTATUS0";
	event.itemId = string("BROWSERTASK");
	event.title = title;
	event.msgType = 81;
	event.actType = 2;
	event.newFlag = true;

	switch (category) {
	case 0:
		event.execTitleId = "NPXS10004";
		event.execArg = "photo:browse?category=ALL";
		event.execMode = 0x20000;
		break;
	case 1:
		event.execTitleId = "NPXS10009";
		event.execArg = "music:browse?category=ALL";
		event.execMode = 0x20000;
		AppendContentIdParam(0, contentId, &event.execArg);
		break;
	case 2:
		event.execTitleId = "NPXS10010";
		event.execArg = "video:browse?category=ALL";
		event.execMode = 0x20000;
		AppendContentIdParam(0, contentId, &event.execArg);
		break;
	}

	return WebLsdbSendNewEvent(&event, true);
}

/* ========================================================================= */
/* WebMultiSelectModel (0x81006194..0x81006353)                              */
/* ========================================================================= */

WebMultiSelectModel::WebMultiSelectModel()
	: m_enabled(false), m_selected()
{
}

/* its deleting destructor holds this body in full */
#pragma control %push autoinlinesize=50
WebMultiSelectModel::~WebMultiSelectModel()
{
}
#pragma control %pop autoinlinesize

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

void WebMultiSelectModel::Select(int64_t index)
{
	if (IsEnabled())
		m_selected[index] = 1;
}

void WebMultiSelectModel::Deselect(int64_t index)
{
	if (IsEnabled()) {
		map<int64_t, int32_t>::iterator it = m_selected.find(index);
		if (it != m_selected.end())
			m_selected.erase(it);
	}
}

int32_t WebMultiSelectModel::IsSelected(int64_t index)
{
	if (!IsEnabled())
		return -1;
	map<int64_t, int32_t>::iterator it = m_selected.find(index);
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
/* the selection map's tree (0x81012D90..0x810134B4)                         */
/* ========================================================================= */

typedef _Tree<_Tmap_traits<int64_t, int32_t, less<int64_t> > > WebSelectTree;

/* Deletes every node but the head, children before their parents. */
void WebSelectTree::_Tidy()
{
	if (head == NULL)
		return;

	_Node *node = _Lmost();

	while (!node->isnil) {
		if (!node->left->isnil) {
			node = node->left;
		} else if (!node->right->isnil) {
			node = node->right;
		} else {
			_Node *parent = node->parent;

			if (!parent->isnil) {
				if (parent->left == node)
					parent->left = head;
				else
					parent->right = head;
			}
			alnod.destroy(node);
			alnod.deallocate(node, 1);
			node = parent;
		}
	}
	head->parent = head;
	head->left = head;
	head->right = head;
	count = 0;
}

void WebSelectTree::_Rebalance(_Node *node)
{
	if (head == NULL)
		return;

	node->color = _Red;
	while (node != _Root() && node->parent->color != _Black) {
		if (node->parent == node->parent->parent->left) {
			_Node *uncle = node->parent->parent->right;

			if (uncle->color != _Black) {
				node->parent->color = _Black;
				uncle->color = _Black;
				node->parent->parent->color = _Red;
				node = node->parent->parent;
			} else {
				if (node == node->parent->right) {
					node = node->parent;
					_Lrotate(node);
				}
				node->parent->color = _Black;
				node->parent->parent->color = _Red;
				_Rrotate(node->parent->parent);
			}
		} else {
			_Node *uncle = node->parent->parent->left;

			if (uncle->color != _Black) {
				node->parent->color = _Black;
				uncle->color = _Black;
				node->parent->parent->color = _Red;
				node = node->parent->parent;
			} else {
				if (node == node->parent->left) {
					node = node->parent;
					_Rrotate(node);
				}
				node->parent->color = _Black;
				node->parent->parent->color = _Red;
				_Lrotate(node->parent->parent);
			}
		}
	}
	head->parent->color = _Black;
}

WebSelectTree::_Node *WebSelectTree::_Insert(const value_type &val, bool *inserted)
{
	if (head == NULL)
		return NULL;

	_Node *where = head;
	_Node *node = _Root();
	int dir = 0;

	if (inserted != NULL)
		*inserted = false;
	while (!node->isnil) {
		key_compare comp;

		where = node;
		if (comp(val.first, node->value.first)) {
			node = node->left;
			dir = -1;
		} else if (comp(node->value.first, val.first)) {
			node = node->right;
			dir = 1;
		} else {
			return node;
		}
	}

	_Node *newnode = alnod.allocate(1, NULL);

	if (newnode == NULL)
		return head;
	new (newnode) _Node(where, head, head, val, _Red);
	if (dir == 0) {
		_Root() = newnode;
		_Lmost() = newnode;
		_Rmost() = newnode;
	} else if (dir < 0) {
		where->left = newnode;
		if (where == _Lmost())
			head->left = newnode;
	} else {
		where->right = newnode;
		if (where == head->right)
			head->right = newnode;
	}
	++count;
	_Rebalance(newnode);
	if (inserted != NULL)
		*inserted = true;
	return newnode;
}

/* Restores the red-black rules after a black node left fixnodeparent's subtree. */
void WebSelectTree::_EraseFixup(_Node *fixnode, _Node *fixnodeparent)
{
	if (head == NULL)
		return;

	while (!fixnodeparent->isnil && _Isblack(fixnode)) {
		if (fixnode == fixnodeparent->left) {
			_Node *sibling = fixnodeparent->right;

			if (sibling->color != _Black) {
				sibling->color = _Black;
				fixnodeparent->color = _Red;
				sibling = sibling->left;
				_Lrotate(fixnodeparent);
			}
			if (_Isblack(sibling->left) && _Isblack(sibling->right)) {
				sibling->color = _Red;
				fixnode = fixnodeparent;
				fixnodeparent = fixnode->parent;
			} else {
				if (_Isblack(sibling->right)) {
					sibling->left->color = _Black;
					_Node *rotated = sibling;

					sibling->color = _Red;
					sibling = sibling->left;
					_Rrotate(rotated);
				}
				sibling->color = fixnodeparent->color;
				fixnodeparent->color = _Black;
				sibling->right->color = _Black;
				_Lrotate(fixnodeparent);
				fixnode = _Root();
				fixnodeparent = fixnode->parent;
			}
		} else {
			_Node *sibling = fixnodeparent->left;

			if (sibling->color != _Black) {
				sibling->color = _Black;
				fixnodeparent->color = _Red;
				sibling = sibling->right;
				_Rrotate(fixnodeparent);
			}
			if (sibling->left->color == _Black && sibling->right->color == _Black) {
				sibling->color = _Red;
				fixnode = fixnodeparent;
				fixnodeparent = fixnode->parent;
			} else {
				if (sibling->left->color == _Black) {
					sibling->right->color = _Black;
					_Node *rotated = sibling;

					sibling->color = _Red;
					sibling = sibling->right;
					_Lrotate(rotated);
				}
				sibling->color = fixnodeparent->color;
				fixnodeparent->color = _Black;
				sibling->left->color = _Black;
				_Rrotate(fixnodeparent);
				fixnode = head->parent;
				fixnodeparent = fixnode->parent;
			}
		}
	}
	fixnode->color = _Black;
}

/*
 * Unlinks erasednode, or its in-order successor when erasednode has two children (the
 * successor then takes its place and color), and deletes it.
 */
void WebSelectTree::_Erase(_Node *erasednode)
{
	if (head == NULL)
		return;

	bool fixup = false;
	_Node *pnode;
	_Node *fixnodeparent;

	if (erasednode->left->isnil || erasednode->right->isnil) {
		pnode = erasednode;
		fixnodeparent = pnode->parent;
	} else if (erasednode->right->left->isnil) {
		pnode = erasednode->right;
		fixnodeparent = pnode;
	} else {
		pnode = _Inc(erasednode);
		fixnodeparent = pnode->parent;
	}

	_Node *fixnode = !pnode->left->isnil ? pnode->left : pnode->right;

	if (!fixnode->isnil)
		fixnode->parent = pnode->parent;
	if (pnode->parent->isnil)
		_Root() = fixnode;
	else if (pnode->parent->left == pnode)
		pnode->parent->left = fixnode;
	else
		pnode->parent->right = fixnode;
	if (_Isblack(pnode))
		fixup = true;

	if (pnode != erasednode) {
		pnode->parent = erasednode->parent;
		if (erasednode->parent->isnil)
			_Root() = pnode;
		else if (erasednode->parent->left == erasednode)
			erasednode->parent->left = pnode;
		else
			erasednode->parent->right = pnode;
		pnode->left = erasednode->left;
		if (!erasednode->left->isnil)
			erasednode->left->parent = pnode;
		pnode->right = erasednode->right;
		if (!erasednode->right->isnil)
			erasednode->right->parent = pnode;
		pnode->color = erasednode->color;
	}
	if (fixup)
		_EraseFixup(fixnode, fixnodeparent);
	if (head->left == erasednode)
		head->left = !fixnode->isnil ? _Min(fixnode) : fixnodeparent;
	if (head->right == erasednode)
		head->right = !fixnode->isnil ? _Max(fixnode) : fixnodeparent;
	alnod.heap->sce_paf_free(erasednode);
	--count;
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

/* its deleting destructor holds this body in full */
#pragma control %push autoinlinesize=50
WebDownloadAnimPage::~WebDownloadAnimPage()
{
}
#pragma control %pop autoinlinesize

void WebDownloadAnimPage::NotifyAnim(int32_t event)
{
	Notify(event, NULL);
}

void WebDownloadAnimPage::StepEndCB(int32_t type, Handler *self, Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	WebDownloadAnimPage *page = (WebDownloadAnimPage *)userdata;
	++page->m_step;
	page->AdvanceStep();
}

void WebDownloadAnimPage::AdvanceStep()
{
	switch (m_step) {
	case 1: {
		Widget *icon = FindChild(IDParam(WEB_RCO_WIDGET_ANIM_ICON), 0);
		if (icon != NULL) {
			icon->SetPos(0.0f, 0.0f, 0.0f, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			icon->SetSize(200.0f, 200.0f, 0.0f, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
			icon->Hide(0xff, NULL, NULL, 0.0f);

			float curveParam[2] = { 0.2f, -0.2f };
			icon->SetPos(380.0f, 128.0f, 0.0f,
				     new Timer2D(600.0f, 0, 59, 0, -1, NULL, curveParam),
				     Widget::ANIM_MOVE, 2, 450.0f, NULL, NULL);
			icon->SetSize(70.0f, 70.0f, 0.0f, new Timer(600.0f), Widget::ANIM_SIZE, 2,
				      450.0f, NULL, NULL);
			icon->Show(200.0f, 0.0f);
			icon->SetMetaAlpha(0.0f, new Timer(180.0f, 7), Widget::ANIM_META_ALPHA, 2,
					   870.0f, NULL, NULL);
		}

		Widget *target = FindChild(IDParam(WEB_RCO_WIDGET_ANIM_TARGET), 0);
		if (target != NULL) {
			target->SetPos(v4(0.0f, -32.0f, 0.0f, 0.0f) + v4(10.0f, 5.0f, 0.0f, 0.0f), NULL,
				       Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			target->SetScale(0.95f, 0.95f, 0.0f, NULL, Widget::ANIM_SCALE, 0, 0.0f, NULL,
					 NULL);
			target->Hide(0xff, NULL, NULL, 0.0f);
			target->Show(200.0f, 0.0f);

			float bounceParam[4] = { 6.0f, 0.0f, 0.0f, 0.0f };
			target->SetScale(1.1f, 1.1f, 0.0f, new Timer(800.0f, 68, 0, 0, bounceParam),
					 Widget::ANIM_SCALE, 2, 0.0f, NULL, NULL);
			float popStart = 250.0f;
			float popLead = 100.0f;
			float delay = popStart - popLead;
			if (delay < 0.0f)
				delay = 0.0f;
			target->SetScale(1.4f, 1.4f, 0.0f, new Timer(350.0f, 32), Widget::ANIM_SCALE, 0,
					 delay, NULL, NULL);
		}

		Scene *root = GetRoot();
		if (root != NULL)
			root->SetTimeoutEvent(0, 1050.0f, StepEndCB, this);
		break;
	}
	case 2: {
		Widget *plane = FindChild(IDParam(WEB_RCO_WIDGET_ANIM_PLANE), 0);
		if (plane != NULL)
			plane->Hide(800.0f, 700.0f);

		Widget *icon = FindChild(IDParam(WEB_RCO_WIDGET_ANIM_ICON), 0);
		Widget *target = FindChild(IDParam(WEB_RCO_WIDGET_ANIM_TARGET), 0);
		if (icon != NULL && target != NULL) {
			icon->SetParent(target, NULL, 0);
			icon->SetPos(8.0f, 8.0f, 0.0f, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			icon->SetSize(20.0f, 20.0f, 0.0f, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
			icon->SetMetaAlpha(0.2f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			icon->SetMetaAlpha(0.8f, new Timer(200.0f, 21), Widget::ANIM_SIZE, 2, 0.0f,
					   NULL, NULL);
			icon->SetSize(v4(43.0f, 43.0f, 0.0f, 0.0f), new Timer(200.0f, 32),
				      Widget::ANIM_SIZE, 2, 0.0f, NULL, NULL);
		}

		target->SetScale(v4(0.6f, 0.6f, 0.0f, 0.0f), new Timer(200.0f, 7), Widget::ANIM_SCALE,
				 0, 500.0f, NULL, NULL);
		target->Hide(0xff, new Timer(140.0f), NULL, 800.0f);

		Scene *root = GetRoot();
		if (root != NULL)
			root->SetTimeoutEvent(0, 1500.0f, StepEndCB, this);
		break;
	}
	case 3:
		NotifyAnim(3);
		break;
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
		plane->Show(new Timer(240.0f, 7), NULL, 560.0f);
	}

	Widget *icon = FindChild(IDParam(WEB_RCO_WIDGET_ANIM_ICON), 0);
	if (icon != NULL)
		icon->Hide(0xff, NULL, NULL, 0.0f);

	intrusive_ptr<Surface> tex = m_plugin->GetTexture(IDParam(WEB_RCO_TEX_ANIM_BG));
	Widget *target = FindChild(IDParam(WEB_RCO_WIDGET_ANIM_TARGET), 0);
	if (target != NULL && WebCheckTexture(tex) != -1) {
		uint32_t w = (uint32_t)tex->GetWidth();
		uint32_t h = (uint32_t)tex->GetHeight();
		uint32_t left, bottom, right, top;

		tex->GetMargin(&left, &bottom, &right, &top);

		uint32_t innerW = w - left - right;
		uint32_t innerH = h - top - bottom;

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

int WebDownloadAnimPage::Open(const Plugin::PageOpenParam &openParam)
{
	return WebDialogPage::Open(openParam);
}

int WebDownloadAnimPage::Close(const Plugin::PageCloseParam &closeParam)
{
	return WebDialogPage::Close(closeParam);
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

/* its deleting destructor holds this body in full */
#pragma control %push autoinlinesize=50
WebDownloadServiceClient::~WebDownloadServiceClient()
{
}
#pragma control %pop autoinlinesize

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

			string logId = "***** SceDownloadServiceAuth auth.id\t\t= " +
				       string(authBuf.id) + "\n";
			string logPw = "***** SceDownloadServiceAuth auth.passwd\t= " +
				       string(authBuf.passwd) + "\n";
			string logRef = "***** SceDownloadServiceAuth auth.referer\t= " +
					string(authBuf.referer) + "\n";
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

int WebOpenCustomAlertGuiDialog(const WebCustomAlertParam *param,
				CommonGuiDialogFunction cb, void *userdata)
{
	WEB_GUI_DIALOG_RESULT_HANDLER(ResultHandler);
	CommonGuiLayoutDialogParam layoutParam;

	layoutParam.resourcePlugin = param->resourcePlugin;
	__builtin_memcpy(layoutParam.bgColor, param->bgColor, sizeof(layoutParam.bgColor));
	*(v4 *)layoutParam.dimmerColor = *(const v4 *)param->dimmerColor;
	layoutParam.soundId = param->soundId;
	layoutParam.priority = param->priority;
	layoutParam.notifyClose = param->notifyClose;
	layoutParam.dialogId = param->dialogId;
	layoutParam.layout = SceCommonGuiDialog_AF75CA6D;
	layoutParam.text = param->text;
	layoutParam.handler = new ResultHandler(param->resourcePlugin, cb, userdata);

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

#pragma control %push inlinemaxsize=100
int WebOpenDownloadProgressGuiDialog(const WebDownloadProgressParam *param,
				     CommonGuiDialogFunction cb, void *userdata)
{
	WEB_GUI_DIALOG_RESULT_HANDLER(ResultHandler);
	CommonGuiDialogPage page = {
		{ WEB_RCO_DLG_PAGE_BASE, WEB_RCO_DLG_PAGE_STYLE, WEB_RCO_DLG_PAGE_PROGRESS }
	};
	Dialog::PartsList parts[6] = {
		{  1, IDParam(WEB_RCO_DLG_PART_TEXT1)    },
		{  2, IDParam(WEB_RCO_DLG_PART_TEXT2)    },
		{ 12, IDParam(WEB_RCO_DLG_PART_BTN1)     },
		{ 18, IDParam(WEB_RCO_DLG_PART_PROGRESS) },
		{ 23, IDParam(WEB_RCO_DLG_PART_SIZE)     },
		{  0, IDParam()                          }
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
	layoutParam.handler = new ResultHandler(param->resourcePlugin, cb, userdata);

	int dialogId = SceCommonGuiDialog_CCFCD9A6(&layoutParam);
	if (dialogId >= 0) {
		if (SceCommonGuiDialog_8947FC23(dialogId, 1) != NULL &&
		    SceCommonGuiDialog_8947FC23(dialogId, 1)->IsInherit(Text::TypeName())) {
			Widget *titleText = SceCommonGuiDialog_8947FC23(dialogId, 1);
			if (titleText != NULL)
				titleText->SetString(param->titleText);
		}
		if (SceCommonGuiDialog_8947FC23(dialogId, 2) != NULL &&
		    SceCommonGuiDialog_8947FC23(dialogId, 2)->IsInherit(Text::TypeName())) {
			Widget *fileText = SceCommonGuiDialog_8947FC23(dialogId, 2);
			if (fileText != NULL)
				fileText->SetString(param->fileNameText);
		}
	}
	return dialogId;
}
#pragma control %pop inlinemaxsize

static void MultiListTextLayoutDoneCB(int32_t type, Handler *self, Event *e, void *userdata)
{
	WebFitTextWidgetFontSize(type, self, e, userdata);
}

class WebMultiListItemFactory;

static void BindMultiListItem(Widget *item, int32_t index, bool disabled,
			      const WebMultiListItemFactory *factory);

static void ClearMultiListSelection(ListView *listView, intrusive_ptr<WebMultiSelectModel> model)
{
	if (listView == NULL || model.get() == NULL)
		return;

	for (int32_t i = 0; i < listView->GetCellNum(0); ++i) {
		ListItem *cell = listView->GetListItem(0, i);
		Widget *cb = cell->FindChild(IDParam(WEB_RCO_WIDGET_CHECKBOX), 0);
		if (cb != NULL)
			((CheckBox *)cb)->SetCheck(false, -0.1f, true);
	}

	for (int32_t i = 0; i < model->GetSelectedCount(); ++i)
		model->Deselect(i);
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

	model->IsSelected(cellIdx);
	if (toggleCheck) {
		if (cb->m_is_checked)
			model->Deselect(cellIdx);
		else
			model->Select(cellIdx);
		cb->SetCheck(!cb->m_is_checked, -0.1f, true);
		cb->SetGlowAnim(5, false);
	} else {
		if (cb->m_is_checked)
			model->Select(cellIdx);
		else
			model->Deselect(cellIdx);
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

#pragma control %push inlinemaxsize=100
static void ResizeBoxChildren(Widget *box, uint32_t adjustMode)
{
	Widget *boxTop = box->FindChild(IDParam(WEB_RCO_WIDGET_LIST_BOX_1), 0);
	if (boxTop != NULL)
		boxTop->SetAdjustY(adjustMode);

	Widget *boxMid = box->FindChild(IDParam(WEB_RCO_WIDGET_LIST_BOX_2), 0);
	if (boxMid != NULL)
		boxMid->SetAdjustY(adjustMode);

	IDParam listId("", WEB_RCO_WIDGET_LIST_VIEW);
	Widget *listChild = box->FindChild(listId, 0);
	if (listChild != NULL)
		listChild->SetAdjustY(adjustMode);
}
#pragma control %pop inlinemaxsize

class WebMultiListResizeListener : public EventListener {
public:
	WebMultiListResizeListener() {}
	virtual ~WebMultiListResizeListener() {}

	virtual int32_t Do(int32_t type, Handler *self, Event *e)
	{
		(void)type;
		(void)e;
		ListView *listView = (ListView *)self;
		if (listView->m_adjust_y == 2) {
			v4 size = *listView->GetSize(0);
			size.set_y(listView->m_view_box_size.extract_y());
			listView->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		}
		return 0;
	}
};

/* makes the rows of the multi-select list: each row a template with a check box and a button
   across it, both toggling the row's selection */
class WebMultiListItemFactory : public listview::ItemFactory {
public:
	explicit WebMultiListItemFactory(const WebMultiSelectDialogParam *param)
		: m_param(*param), m_itemCount(param->items.size())
	{
	}

	virtual ~WebMultiListItemFactory();

	virtual ListItem *Create(CreateParam &param)
	{
		Widget *parent = param.m_parent;
		int32_t rowIndex = parent->m_children.size();
		if (m_param.resourcePlugin->TemplateOpen(parent, IDParam(WEB_RCO_TMPL_MULTI_ROW),
							 Plugin::TemplateOpenParam()) != 0)
			return NULL;

		Widget *row = parent->GetChild(rowIndex);
		const WebMultiSelectItem &entry = m_param.items[param.m_cell];
		Widget *button = NULL;
		if (row != NULL) {
			m_param.resourcePlugin->TemplateOpen(row, IDParam(WEB_RCO_TMPL_MULTI_ROW_BODY),
							     Plugin::TemplateOpenParam());
			if (row->FindChild(IDParam(WEB_RCO_WIDGET_MULTI_BUTTON), 0) != NULL &&
			    row->FindChild(IDParam(WEB_RCO_WIDGET_MULTI_BUTTON), 0)
				    ->IsInherit(Button::TypeName()))
				button = row->FindChild(IDParam(WEB_RCO_WIDGET_MULTI_BUTTON), 0);
		}

		CheckBox *checkBox = (CheckBox *)row->FindChild(IDParam(WEB_RCO_WIDGET_CHECKBOX), 0);
		if (checkBox != NULL) {
			checkBox->Hide(0xff, NULL, NULL, 0.0f);
			checkBox->SetEventCallback(WEB_PAGE_EVENT_DECIDE, MultiListCheckboxCB, &m_param);
			intrusive_ptr<WebMultiSelectModel> model = m_param.model;
			if (model.get() != NULL && model->IsSelected(param.m_cell) == 1)
				checkBox->SetCheck(true, -0.1f, false);
			checkBox->EnableFocusEvent(false);
		}

		if (button != NULL) {
			FocusShape shape;
			shape.m_shape = 3;
			ScePafWidget_13B246E0(button, &shape);
			button->SetEventCallback(WEB_PAGE_EVENT_DECIDE, MultiListButtonCB, &m_param);
		}

		if (entry.disabled && checkBox != NULL && button != NULL) {
			checkBox->Disable(false);
			((Button *)button)->Disable(false);
		}

		BindMultiListItem(button, param.m_cell, entry.disabled, this);
		if (checkBox != NULL)
			checkBox->Show(150.0f, 0.0f);
		return (ListItem *)row;
	}

	WebMultiSelectDialogParam m_param;
	/* the rows the list was opened with (name ours) */
	int32_t m_itemCount;
};

WebMultiListItemFactory::~WebMultiListItemFactory()
{
}

static void BindMultiListItem(Widget *item, int32_t index, bool disabled,
			      const WebMultiListItemFactory *factory)
{
	if (item != NULL && factory != NULL) {
		const WebMultiSelectDialogParam *param = &factory->m_param;
		wstring label = param->items[index].label;
		item->SetString(wstring(L" "));

		Widget *parent = item->m_parent;
		if (parent != NULL) {
			param->resourcePlugin->TemplateOpen(parent, IDParam(WEB_RCO_TMPL_MULTI_ITEM),
							    Plugin::TemplateOpenParam());

			Text *textWidget = NULL;
			if (parent->FindChild(IDParam(WEB_RCO_WIDGET_MULTI_TEXT), 0) != NULL &&
			    parent->FindChild(IDParam(WEB_RCO_WIDGET_MULTI_TEXT), 0)
				    ->IsInherit(Text::TypeName()))
				textWidget = (Text *)parent->FindChild(
					IDParam(WEB_RCO_WIDGET_MULTI_TEXT), 0);

			if (textWidget != NULL) {
				textWidget->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f,
							 NULL, NULL);
				textWidget->SetString(label);
				if (disabled) {
					v4 curColor = textWidget->GetColor();
					v4 halfColor = curColor * 0.5f;
					textWidget->SetColor(halfColor, NULL, Widget::ANIM_COLOR, 0,
							     0.0f, NULL, NULL);
				}
				textWidget->AddEventCallback(0x00100004, MultiListTextLayoutDoneCB,
							     (void *)factory);
			}
		}
	}
}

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

#pragma control %push inlinemaxsize=100
int WebOpenMultiSelectGuiDialog(const WebMultiSelectDialogParam *param,
				CommonGuiDialogFunction cb, void *userdata)
{
	WEB_GUI_DIALOG_RESULT_HANDLER(ResultHandler);
	CommonGuiDialogPage page = {
		{ WEB_RCO_DLG_PAGE_BASE, WEB_RCO_DLG_PAGE_STYLE, WEB_RCO_DLG_PAGE_LIST }
	};
	Dialog::PartsList parts[4] = {
		{ 11, IDParam(WEB_RCO_WIDGET_LIST_VIEW) },
		{ 12, IDParam(WEB_RCO_DLG_PART_BTN1)    },
		{ 13, IDParam(WEB_RCO_DLG_PART_BTN2)    },
		{  0, IDParam()                         }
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
		layoutParam.handler = new ResultHandler(param->resourcePlugin, cb,
								 userdata);

		dialogId = SceCommonGuiDialog_CCFCD9A6(&layoutParam);
		if (dialogId >= 0) {
			SetupMultiSelectListView(dialogId, param);
			if (param->adjustBox) {
				Widget *box = SceCommonGuiDialog_8947FC23(dialogId, 4);
				if (box != NULL && box->IsInherit(Box::TypeName())) {
					((Box *)box)->SetAutoShow(false);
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
#pragma control %pop inlinemaxsize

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
