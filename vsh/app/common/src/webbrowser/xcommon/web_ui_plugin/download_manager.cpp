/*
 * SceWebUIPlugin: download_manager.cpp
 * Direct download manager, WebCoreInitJob subclasses, DownloadConfirmPage,
 * and MimeExtensionFilter.
 */
#include "web_ui_plugin_internal.h"

using namespace paf;
using namespace paf::common;
using namespace paf::job;
using namespace paf::memory;
using namespace paf::ui;

/* ========================================================================= */
/* WebCoreInitJob hierarchy (0x81001b7c..0x81002143)                         */
/* ========================================================================= */

typedef void (*WebCoreJobDoneCB)(void *job, void *userdata);

/* The jobs' destructors call the base's out-of-line base-object destructor, which itself (like
   its deleting destructor) holds the body in full. */
#pragma control %push autoinlinesize=0
class WebCoreInitJobBase : public JobItem {
public:
	WebCoreInitJobBase(int32_t kind, WebCoreJobDoneCB cb, void *userdata)
		: JobItem("WebCoreInitJob", NULL), m_kind(kind), m_result(0),
		  m_cb(cb), m_userdata(userdata)
	{
	}

	virtual ~WebCoreInitJobBase();
	virtual int32_t Run() { return 0; }
	virtual void Finish(int32_t result)
	{
		(void)result;
		if (m_cb != NULL)
			m_cb(this, m_userdata);
	}

	int32_t m_kind;
	int32_t m_result;
	WebCoreJobDoneCB m_cb;
	void *m_userdata;
};

class WebDownloadWriteJob : public WebCoreInitJobBase {
public:
	WebDownloadWriteJob(WebDownloadContext *ctx, const void *buf, SceSize size,
			    void *webMapView, WebCoreJobDoneCB cb, void *userdata)
		: WebCoreInitJobBase(2, cb, userdata), m_info(),
		  m_ctx(ctx), m_buf(buf), m_size(size), m_webMapView(webMapView)
	{
	}

	virtual ~WebDownloadWriteJob() {}

	virtual int32_t Run()
	{
		int32_t ret = WEB_UI_ERR_CANCELED;
		if (m_ctx != NULL) {
			WebDownloadInfo info = *m_ctx->GetInfo();
			if (!IsCanceled() || info.status == -1) {
				ret = m_ctx->WriteChunk(m_buf, m_size);
				if (ret != 0)
					m_ctx->SetResult(ret);
			}
			if (info.mediaType == 1) {
				info = *m_ctx->GetInfo();
				if (m_webMapView != NULL && info.status != -3)
					m_buf = NULL;
			} else if (info.mediaType == 0) {
				delete[] (const uint8_t *)m_buf;
				m_buf = NULL;
			}
		}
		return ret;
	}

	WebDownloadInfo m_info;
	WebDownloadContext *m_ctx;
	const void *m_buf;
	SceSize m_size;
	void *m_webMapView;
};

/* the write job's pointer is built out of line where Sony's copy of the chunk is queued */
PAF_SHARED_PTR_NOINLINE_CTOR_TYPE(job::JobItem, WebDownloadWriteJob)

class WebDownloadPrepareJob : public WebCoreInitJobBase {
public:
	WebDownloadPrepareJob(WebDownloadContext *ctx, int32_t checkNet,
			      WebCoreJobDoneCB cb, void *userdata)
		: WebCoreInitJobBase(1, cb, userdata), m_ctx(ctx), m_checkNet(checkNet)
	{
	}

	virtual ~WebDownloadPrepareJob() {}

	virtual int32_t Run()
	{
		int32_t ret = WEB_UI_ERR_INVALID_ARG;
		if (m_ctx != NULL) {
			if (m_ctx->CheckFileExists(string("ux0:")) != 0) {
				ret = WEB_DL_ERR_DIRECT_DISK_FULL;
			} else {
				ret = WebRemoveDirIfExists("ux0:webbrowser/");
				if (ret == 0) {
					ret = WebEnsureDirExists("ux0:webbrowser/");
					if (ret == 0) {
						if (m_checkNet != 0)
							ret = m_ctx->UpdateStorageAndNet(string("ux0:"));
						else
							ret = m_ctx->UpdateStorageFreeSize(string("ux0:"));
					}
				}
			}
		}
		m_result = ret;
		return ret;
	}

	WebDownloadContext *m_ctx;
	int32_t m_checkNet;
};

struct WebExportJobParam {
	WebExportJobParam() : filePath(), title() {}
	virtual ~WebExportJobParam() {}

	string filePath;
	string title;
};

#pragma control %pop autoinlinesize

WebCoreInitJobBase::~WebCoreInitJobBase()
{
}

#pragma control %push autoinlinesize=0
class WebDownloadExportJob : public WebCoreInitJobBase {
public:
	WebDownloadExportJob(WebDownloadContext *ctx, const WebExportJobParam &param,
			     void *webMapView, WebCoreJobDoneCB cb, void *userdata)
		: WebCoreInitJobBase(3, cb, userdata), m_info(),
		  m_exportParam(param), m_ctx(ctx), m_webMapView(webMapView)
	{
	}

	__attribute__((noinline)) virtual ~WebDownloadExportJob() {}

	virtual int32_t Run()
	{
		int32_t ret = WEB_UI_ERR_CANCELED;
		if (m_ctx == NULL) {
			m_result = ret;
			return ret;
		}

		m_ctx->CloseFile();
		WebDownloadInfo info = *m_ctx->GetInfo();

		if (info.status != 0 || info.result < 0) {
			ret = WebRemoveDirIfExists("ux0:webbrowser/");
			if (info.status == 1) {
				m_ctx->SetResult(0);
				ret = 0;
			} else if (info.status != 0) {
				ret = WEB_UI_ERR_INVALID_ARG;
			} else if (info.result < 0) {
				ret = info.result;
			}
			m_result = ret;
			return ret;
		}

		ret = m_ctx->CheckFileExists(string("ux0:"));
		if (ret == 0) {
			uint64_t contentId = 0;
			int32_t category = -1;
			ret = m_ctx->DetectMediaCategory(info.fileName, info.mimeType, &category);
			if (ret == 0) {
				WebDownloadInfo exportInfo;
				exportInfo.filePath = m_exportParam.filePath;
				exportInfo.title = m_exportParam.title;

				if (category == 0) {
					ret = sceSysmoduleLoadModule(0x001FU);
					if (ret == 0) {
						ret = m_ctx->ExportPhoto(exportInfo);
						sceSysmoduleUnloadModule(0x001FU);
					}
				} else if (category == 1) {
					ret = sceSysmoduleLoadModuleInternal(0x80000018U);
					if (ret == 0) {
						ret = m_ctx->ExportMusic(exportInfo, &contentId);
						sceSysmoduleUnloadModuleInternal(0x80000018U);
					}
				} else if (category == 2) {
					ret = sceSysmoduleLoadModuleInternal(0x8000001AU);
					if (ret == 0) {
						ret = m_ctx->ExportVideo(exportInfo, &contentId);
						sceSysmoduleUnloadModuleInternal(0x8000001AU);
					}
				} else {
					ret = WEB_UI_ERR_BLOCKED_EXT;
				}

				if (ret == 0)
					m_ctx->NotifyLiveArea(category, info.fileName, 0,
							      contentId);
			}
			WebRemoveDirIfExists("ux0:webbrowser/");
		}

		m_result = ret;
		return ret;
	}

	WebDownloadInfo m_info;
	WebExportJobParam m_exportParam;
	WebDownloadContext *m_ctx;
	void *m_webMapView;
};

#pragma control %pop autoinlinesize

/* ========================================================================= */
/* WebDownloadManager (0x81000914..0x81001b7b)                               */
/* ========================================================================= */

WebDownloadManager::WebDownloadManager(Plugin *plugin)
	: m_waitDialog(), m_progressDialog(), m_errorDialog(),
	  m_confirmPage(plugin, IDParam(), Plugin::PageOpenParam()),
	  m_webMapView(NULL), m_state(-1), m_destAppName(),
	  m_context(), m_mimeFilter()
{
}

WebDownloadManager::~WebDownloadManager()
{
}

int WebDownloadManager::OnInit(Plugin *plugin)
{
	(void)plugin;
	m_waitDialog.AddListener(this);
	m_errorDialog.AddListener(this);
	m_confirmPage.AddListener(this);
	m_progressDialog.AddListener(this);
	m_context.OnInit();
	return 0;
}

int WebDownloadManager::OnSuspend(Plugin *plugin)
{
	(void)plugin;
	return 0;
}

int WebDownloadManager::CloseAll()
{
	m_waitDialog.Close();
	m_errorDialog.Close();
	m_confirmPage.WebDialogPage::Close();
	m_progressDialog.Close();
	return 0;
}

int WebDownloadManager::OnResume(Plugin *plugin)
{
	(void)plugin;
	m_waitDialog.Close();
	m_errorDialog.Close();
	m_confirmPage.WebDialogPage::Close();
	m_progressDialog.Close();
	return 0;
}

int WebDownloadManager::OnTerm(Plugin *plugin)
{
	(void)plugin;
	m_waitDialog.RemoveListener(this);
	m_errorDialog.RemoveListener(this);
	m_confirmPage.RemoveListener(this);
	m_progressDialog.RemoveListener(this);
	m_context.OnTerm();
	return 0;
}

int WebDownloadManager::ShowError(int32_t errCode, const WebDownloadInfo *info,
				  const WebStorageInfo *storage)
{
	WebGuiErrorDialogParam param;
	param.plugin = m_plugin;
	Framework *fw = Framework::Instance();
	if (fw != NULL && fw->GetMode() == 5)
		param.optionFlags = 12;
	param.optionExtra = 0x210000;
	param.type = errCode;
	param.addHistory = true;

	switch (errCode) {
	case WEB_DL_ERR_DIRECT_DISK_FULL:
		param.textId.SetIDHash(WEB_RCO_MSG_CANNOT_SAVE);
		break;
	case WEB_DL_ERR_DIRECT_WRITE_FAIL:
		if (info != NULL && storage != NULL) {
			string sizeStr;
			WebFormatByteSize(&sizeStr, info->contentSize - storage->freeSize + 0x100000LL);
			wstring fmt(m_plugin->GetString(IDParam(WEB_RCO_MSG_NO_SPACE)));
			param.text = WebFormatMessage(fmt.c_str(), WebUtf8ToUtf16(sizeStr, 0).c_str());
		}
		break;
	case WEB_DL_ERR_DIRECT_ABORT:
		break;
	case WEB_DL_ERR_DIRECT_EXPORT_FAIL:
		param.textId.SetIDHash(WEB_RCO_MSG_ERR_UNSUPPORTED);
		break;
	case WEB_DL_ERR_DIRECT_SIZE_MISMATCH:
		param.textId.SetIDHash(WEB_RCO_MSG_ERR_3G_FORBIDDEN);
		break;
	case (SceInt32)0x80101A03: {
		const wchar_t *fmt = m_plugin->GetString(IDParam(WEB_RCO_MSG_NO_MC));
		const wchar_t *app = m_plugin->GetString(IDParam(WEB_RCO_MSG_PHOTO_APP));
		param.text = WebFormatMessage(fmt, app);
		break;
	}
	case WEB_DL_ERR_NO_MEMORY_CARD:
	case WEB_DL_ERR_TYPE_UNSUPPORTED:
	case WEB_DL_ERR_OVER_3G_LIMIT:
		param.textId.SetIDHash(WEB_RCO_MSG_3G_DISABLED);
		param.type = WEB_DL_ERR_DIRECT_UNKNOWN;
		break;
	case WEB_DL_ERR_NO_SPACE:
		break;
	case WEB_DL_ERR_3G_NOT_ALLOWED:
		param.textId.SetIDHash(WEB_RCO_MSG_CANNOT_SAVE);
		param.type = WEB_DL_ERR_DIRECT_DISK_FULL;
		break;
	default:
		break;
	}

	if (!m_errorDialog.IsOpen())
		m_errorDialog.OpenError(param);
	return 0;
}

int WebDownloadManager::OpenWaitDialog(const IDParam &msgId)
{
	WebGuiDialogParam param(m_plugin, msgId);
	m_waitDialog.Open(param);
	return 0;
}

int WebDownloadManager::ResolveDestAppName(int32_t category, wstring *outName)
{
	wstring tmp;
	int ret = 0;

	switch (category) {
	case 0:
		*outName = m_plugin->GetString(IDParam(WEB_RCO_MSG_PHOTO_APP));
		break;
	case 1:
		*outName = m_plugin->GetString(IDParam(WEB_RCO_MSG_MUSIC_APP));
		break;
	case 2:
		*outName = m_plugin->GetString(IDParam(WEB_RCO_MSG_VIDEO_APP));
		break;
	default:
		ret = WEB_DL_ERR_CONTENT_UNSUPPORTED;
		break;
	}
	return ret;
}

int WebDownloadManager::ResolveImageExtension(int32_t imgType, string *outExt)
{
	if (imgType == 1)
		*outExt = ".bmp";
	else if (imgType == 2)
		*outExt = ".gif";
	else if (imgType == 3)
		*outExt = ".png";
	else if (imgType == 4)
		*outExt = ".jpg";
	else
		return WEB_UI_ERR_INVALID_ARG;
	return 0;
}

/* built without inlining: Sony's copy calls even the string length, its assignment and the
   allocator out of line */
#pragma control %push inlinemaxsize=0
int WebDownloadManager::StartDirectDownload(const string &url, int32_t sizeLow,
					    int32_t sizeHigh, int32_t mode,
					    const string &mimeType, int32_t imgType,
					    void *webMapView)
{
	int ret = WEB_UI_ERR_INVALID_ARG;
	int32_t category = -1;

	InvokeCallback(m_openCb, 0, m_openUserdata, 0);
	if (url.length() != 0 && webMapView != NULL) {
		m_webMapView = webMapView;
		m_state = 0;

		WebDownloadInfo info;
		info.url = url;
		info.contentSize = ((int64_t)sizeHigh << 32) | (uint32_t)sizeLow;
		info.mediaType = mode;
		info.mimeType = mimeType;

		ret = WebExtractUrlFilename(url, &info.fileName);
		if (ret == 0) {
			ret = m_context.StripExtension(info.fileName, &info.title);
			if (ret == 0)
				ret = m_context.DetectMediaCategory(info.fileName, mimeType,
								    &category);
		}

		if (ret != 0 && mode == 0) {
			category = 0;
			info.title = "image";
			string ext;
			ret = ResolveImageExtension(imgType, &ext);
			if (ret == 0)
				info.fileName = "image" + ext;
		}

		if (ret == 0) {
			ResolveDestAppName(category, &m_destAppName);
			info.filePath = string("ux0:webbrowser/") + info.fileName;
			m_context.SetInfo(info);
			OpenWaitDialog(IDParam(WEB_RCO_MSG_PLEASE_WAIT));

			JobQueue *jq = WebJobManagerGetQueue(0);
			if (jq != NULL) {
				WebDownloadPrepareJob *job =
					new WebDownloadPrepareJob(&m_context, mode, JobCallback, this);
				SharedPtr<JobItem> sp(job);
				if (sp.get() != NULL)
					jq->Enqueue(sp);
			}
		}
	}

	if (ret != 0)
		ShowError(ret, NULL, NULL);
	return ret;
}
#pragma control %pop inlinemaxsize

int WebDownloadManager::OnDownloadResponse(const string &header, int64_t contentLen,
					   const string &mimeType)
{
	m_context.SetStatus(-1);
	WebDownloadInfo info = *m_context.GetInfo();
	info.mimeType = mimeType;
	m_context.SetInfo(info);

	if (header.length() == 0 && contentLen <= 0)
		CloseAll();
	if (m_progressDialog.IsOpen())
		m_progressDialog.EnableCancel();

	int32_t category = -1;
	int ret = m_context.DetectMediaCategory(info.filePath, mimeType, &category);
	if (ret == 0)
		ret = m_context.OpenFile(info.filePath);
	m_context.SetResult(ret);
	return 0;
}

int WebDownloadManager::MarkCanceled()
{
	m_context.SetResult(-3);
	return 0;
}

#pragma control %push inlinemaxsize=0
int WebDownloadManager::EnqueueWriteChunk(int32_t mode, const void *data, SceSize size)
{
	int ret = WEB_UI_ERR_INVALID_ARG;
	JobQueue *jq = WebJobManagerGetQueue(0);
	if (jq == NULL)
		return ret;

	switch (mode) {
	case 0: {
		uint8_t *copy = new uint8_t[size];
		if (copy != NULL) {
			sce_paf_memcpy(copy, data, size);
			ret = 0;
			WebDownloadWriteJob *job =
				new WebDownloadWriteJob(&m_context, copy, size, m_webMapView,
							JobCallback, this);
			SharedPtr<JobItem> sp(job);
			if (sp.CheckNull() != -1)
				jq->Enqueue(sp);
		} else {
			m_context.SetResult(WEB_DL_ERR_DIRECT_ABORT);
		}
		break;
	}
	case 1: {
		ret = 0;
		WebDownloadWriteJob *job =
			new WebDownloadWriteJob(&m_context, data, size, m_webMapView,
						JobCallback, this);
		SharedPtr<JobItem> sp(job);
		if (sp.get() != NULL)
			jq->Enqueue(sp);
		break;
	}
	}
	return ret;
}

#pragma control %pop inlinemaxsize

int WebDownloadManager::UpdateProgressUi(int64_t receivedBytes)
{
	if (m_progressDialog.IsOpen())
		m_progressDialog.UpdateProgress(receivedBytes);
	return 0;
}

int WebDownloadManager::OnReceiveChunk(int32_t unused, const void *data, SceSize size)
{
	(void)unused;
	int ret = WEB_UI_ERR_INVALID_ARG;
	WebDownloadInfo info = *m_context.GetInfo();

	if (m_context.IsFileOpen() && data != NULL && size != 0) {
		ret = 0;
		if (m_state == 1) {
			if (m_context.GetStatus() != -3) {
				ret = m_context.WriteChunk(data, size);
				if (ret != 0)
					m_context.SetResult(ret);
				UpdateProgressUi(m_context.GetInfo()->receivedSize);
			}
		} else if (m_state == 2 && m_context.GetStatus() == -1) {
			EnqueueWriteChunk(info.mediaType, data, size);
		}
	}
	return ret;
}

int WebDownloadManager::OnDownloadFinish(int32_t status)
{
	sce_paf_printf_dummy();
	m_context.SetStatus(status);
	WebDownloadInfo info = *m_context.GetInfo();
	m_state = 3;

	if (!m_waitDialog.IsOpen()) {
		CloseAll();
		OpenWaitDialog(IDParam(WEB_RCO_MSG_PLEASE_WAIT));
	}

	JobQueue *jq = WebJobManagerGetQueue(0);
	if (jq != NULL) {
		WebExportJobParam expParam;
		expParam.filePath = info.filePath;
		expParam.title = info.title;
		WebDownloadExportJob *job =
			new WebDownloadExportJob(&m_context, expParam, m_webMapView,
						 JobCallback, this);
		SharedPtr<JobItem> sp(job);
		if (sp.get() != NULL)
			jq->Enqueue(sp);
	}
	return 0;
}

void WebDownloadManager::OnErrorDialogEvent(int32_t event)
{
	switch (event) {
	case 0:
	case 1:
	case 2:
	case 3:
	case 4:
		CloseAll();
		break;
	}
}

void WebDownloadManager::OnProgressDialogEvent(int32_t event)
{
	WebDownloadInfo info = *m_context.GetInfo();
	switch (event) {
	case 0:
	case 1:
	case 2:
	case 3:
	case 4:
		CloseAll();
		OpenWaitDialog(IDParam(WEB_RCO_MSG_PLEASE_WAIT));
		break;
	}
}

void WebDownloadManager::OnWaitDialogEvent(int32_t event)
{
	switch (event) {
	case 0:
	case 1:
	case 2:
	case 3:
	case 4:
		CloseAll();
		break;
	}
}

int WebDownloadManager::SelectWriteMode(int32_t mediaType, int64_t contentSize, int32_t *outMode)
{
	(void)contentSize;
	*outMode = 2;
	HeapAllocator *alloc = GetGlobalHeapAllocator();
	if (alloc != NULL)
		alloc->GetFreeSize();
	if (mediaType == 1)
		*outMode = 2;
	return 0;
}

void WebDownloadManager::OnConfirmPageEvent(int32_t event)
{
	WebDownloadInfo info = *m_context.GetInfo();

	if (event == 1) {
		CloseAll();
		InvokeCallback(m_closeCb, 0, m_closeUserdata, 0);
	} else if (event == 0) {
		SelectWriteMode(info.mediaType, info.contentSize, &m_state);
		if (m_webMapView != NULL) {
			if (info.mediaType != 0) {
				WebDownloadProgressParam dlgParam;
				dlgParam.resourcePlugin = m_plugin;
				Utf8ToUtf16(info.fileName, &dlgParam.titleText, 0);
				dlgParam.totalSize = info.contentSize;
				const wchar_t *s = m_plugin->GetString(IDParam(WEB_RCO_MSG_SAVING));
				dlgParam.fileNameText = (s != NULL ? s : L"");
				m_progressDialog.OpenProgress(dlgParam);
				if (info.contentSize == 0)
					m_progressDialog.HideProgress();
				m_progressDialog.DisableCancel();
			} else {
				OpenWaitDialog(IDParam(WEB_RCO_MSG_PLEASE_WAIT));
				ScePafWebMapView_DBC34D76(m_webMapView);
				ScePafWebMapView_F2D31841(m_webMapView, 0x10000, 0, 0x10000, 0);
			}
		}
		m_confirmPage.WebDialogPage::Close();
	}
}

void WebDownloadManager::OnEvent(WebEventDispatcher *sender, int32_t event, void *arg)
{
	(void)arg;
	if (sender == &m_confirmPage)
		OnConfirmPageEvent(event);
	else if (sender == &m_waitDialog)
		OnWaitDialogEvent(event);
	else if (sender == &m_progressDialog)
		OnProgressDialogEvent(event);
	else if (sender == &m_errorDialog)
		OnErrorDialogEvent(event);
}

void WebDownloadManager::OnPrepareJobDone(void *jobPtr)
{
	WebCoreInitJobBase *job = (WebCoreInitJobBase *)jobPtr;
	int32_t res = job->m_result;

	CloseAll();
	WebDownloadInfo info = *m_context.GetInfo();
	WebStorageInfo storage = *m_context.GetStorageInfo();

	if (job != NULL && res == 0) {
		res = WEB_DL_ERR_DIRECT_EXPORT_FAIL;
		if (info.mediaType != 1 || info.contentSize == 0 ||
		    m_mimeFilter.CheckSizeUnder3gLimit(info.contentSize, storage.netDevice) != 0) {
			res = WEB_DL_ERR_DIRECT_WRITE_FAIL;
			if ((uint64_t)(info.contentSize + 0x100000LL) < (uint64_t)storage.freeSize) {
				m_confirmPage.OpenWithFile(info.url, info.fileName,
							   info.contentSize, m_destAppName);
				return;
			}
		}
	}
	if (res != 0)
		ShowError(res, &info, &storage);
}

void WebDownloadManager::OnWriteJobDone(void *jobPtr)
{
	if (jobPtr == NULL)
		return;

	WebDownloadInfo info = *m_context.GetInfo();
	WebStorageInfo storage = *m_context.GetStorageInfo();

	if (info.mediaType != 1 ||
	    m_mimeFilter.CheckSizeUnder3gLimit(info.receivedSize, storage.netDevice) != 0) {
		if ((uint64_t)(storage.freeSize - info.receivedSize) > 0x100000ULL) {
			UpdateProgressUi(info.receivedSize);
			if (m_state != 3)
				ScePafWebMapView_F2D31841(m_webMapView, 0, info.receivedSize,
							  0x10000, 0);
		} else {
			m_context.SetResult(WEB_DL_ERR_DIRECT_SIZE_MISMATCH);
		}
	} else {
		m_context.SetResult(WEB_DL_ERR_DIRECT_EXPORT_FAIL);
	}
}

void WebDownloadManager::OnExportJobDone(void *jobPtr)
{
	CloseAll();
	m_context.CloseFile();
	WebDownloadInfo info = *m_context.GetInfo();
	WebStorageInfo storage = *m_context.GetStorageInfo();

	if (jobPtr != NULL) {
		int32_t err = info.result;
		if (err >= 0)
			err = ((WebCoreInitJobBase *)jobPtr)->m_result;
		if (err != 0)
			ShowError(err, &info, &storage);
	}
	InvokeCallback(m_closeCb, 0, m_closeUserdata, 0);
}

void WebDownloadManager::JobCallback(void *jobPtr, void *userdata)
{
	WebDownloadManager *mgr = (WebDownloadManager *)userdata;
	WebCoreInitJobBase *job = (WebCoreInitJobBase *)jobPtr;
	if (mgr == NULL || job == NULL)
		return;

	if (job->m_kind == 1)
		mgr->OnPrepareJobDone(job);
	else if (job->m_kind == 2)
		mgr->OnWriteJobDone(job);
	else if (job->m_kind == 3)
		mgr->OnExportJobDone(job);
}

/* ========================================================================= */
/* WebDownloadConfirmPage (0x81002144..0x81002993)                           */
/* ========================================================================= */

WebDownloadConfirmPage::WebDownloadConfirmPage(Plugin *plugin, const IDParam &id,
					       const Plugin::PageOpenParam &openParam)
	: WebDialogPage(plugin, IDParam(WEB_RCO_PAGE_DL_CONFIRM), openParam,
			Plugin::PageCloseParam())
{
	(void)id;
}

WebDownloadConfirmPage::~WebDownloadConfirmPage()
{
}

static inline __attribute__((always_inline)) Text *FindConfirmTextWidget(WebDialogPage *page,
									uint32_t hash)
{
	Text *text = NULL;

	if (page->FindChild(IDParam(hash), 0) != NULL &&
	    page->FindChild(IDParam(hash), 0)->IsInherit(Text::TypeName()))
		text = (Text *)page->FindChild(IDParam(hash), 0);
	return text;
}

int WebDownloadConfirmPage::OpenWithUrl(const string &url, int64_t contentSize,
					const wstring &destApp)
{
	int ret = WebDialogPage::Open();

	Text *urlText = FindConfirmTextWidget(this, WEB_RCO_WIDGET_CONFIRM_TYPE);
	if (urlText != NULL) {
		wstring ws;
		Utf8ToUtf16(url, &ws, 0);
		urlText->SetString(ws);
	}

	Text *nameText = FindConfirmTextWidget(this, WEB_RCO_WIDGET_CONFIRM_DEST);
	if (nameText != NULL) {
		string fileName;
		WebExtractUrlFilename(url, &fileName);
		wstring ws;
		Utf8ToUtf16(fileName, &ws, 0);
		nameText->SetString(ws);
	}

	Text *sizeText = FindConfirmTextWidget(this, WEB_RCO_WIDGET_CONFIRM_SIZE);
	if (sizeText != NULL) {
		if (contentSize <= 0) {
			const wchar_t *s = m_plugin->GetString(IDParam(WEB_RCO_WIDGET_CONFIRM_BG));
			sizeText->SetString(wstring(s != NULL ? s : L""));
		} else {
			string szStr;
			WebFormatByteSize(&szStr, contentSize);
			wstring ws;
			Utf8ToUtf16(szStr, &ws, 0);
			sizeText->SetString(ws);
		}
	}

	Text *destText = FindConfirmTextWidget(this, WEB_RCO_WIDGET_CONFIRM_NAME);
	if (destText != NULL)
		destText->SetString(destApp);

	FocusChild(IDParam(WEB_RCO_WIDGET_CONFIRM_CANCEL));
	/* key mask 0x20 (meaning not traced) */
	SetChildKeycode(IDParam(WEB_RCO_WIDGET_CONFIRM_SAVE), 0x20);
	return ret;
}

int WebDownloadConfirmPage::OpenWithFile(const string &url, const string &fileName,
					 int64_t contentSize, const wstring &destApp)
{
	int ret = WebDialogPage::Open();

	Text *urlText = FindConfirmTextWidget(this, WEB_RCO_WIDGET_CONFIRM_TYPE);
	if (urlText != NULL) {
		wstring ws;
		Utf8ToUtf16(url, &ws, 0);
		urlText->SetString(ws);
	}

	Text *nameText = FindConfirmTextWidget(this, WEB_RCO_WIDGET_CONFIRM_DEST);
	if (nameText != NULL) {
		wstring ws;
		Utf8ToUtf16(fileName, &ws, 0);
		nameText->SetString(ws);
	}

	Text *sizeText = FindConfirmTextWidget(this, WEB_RCO_WIDGET_CONFIRM_SIZE);
	if (sizeText != NULL) {
		if (contentSize <= 0) {
			const wchar_t *s = m_plugin->GetString(IDParam(WEB_RCO_WIDGET_CONFIRM_BG));
			sizeText->SetString(wstring(s != NULL ? s : L""));
		} else {
			string szStr;
			WebFormatByteSize(&szStr, contentSize);
			wstring ws;
			Utf8ToUtf16(szStr, &ws, 0);
			sizeText->SetString(ws);
		}
	}

	Text *destText = FindConfirmTextWidget(this, WEB_RCO_WIDGET_CONFIRM_NAME);
	if (destText != NULL)
		destText->SetString(destApp);

	FocusChild(IDParam(WEB_RCO_WIDGET_CONFIRM_CANCEL));
	/* key mask 0x20 (meaning not traced) */
	SetChildKeycode(IDParam(WEB_RCO_WIDGET_CONFIRM_SAVE), 0x20);
	return ret;
}

void WebDownloadConfirmPage::OnInit(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	(void)e;
	ListenDecide(IDParam(WEB_RCO_WIDGET_CONFIRM_CANCEL));
	ListenDecide(IDParam(WEB_RCO_WIDGET_CONFIRM_SAVE));
}

void WebDownloadConfirmPage::OnDecide(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)e;
	uint32_t idHash = ((Widget *)self)->m_name.GetIDHash();
	if (idHash == WEB_RCO_WIDGET_CONFIRM_SAVE)
		Notify(1, NULL);
	else if (idHash == WEB_RCO_WIDGET_CONFIRM_CANCEL)
		Notify(0, NULL);
}

/* ========================================================================= */
/* WebMimeExtensionFilter (0x81002994..0x81002e5f)                           */
/* ========================================================================= */

static const WebExtensionRule s_blockedExtensions[7] = {
	{ "html", 0, ""           },
	{ "cgi",  0, ""           },
	{ "pup",  0, ""           },
	{ "pkg",  0, ""           },
	{ "mnv",  0, ""           },
	{ "3gp",  0, "video/3gpp" },
	{ "3g2",  0, "video/3gpp" }
};

static const WebExtensionRule s_allowedMediaExtensions[13] = {
	{ "aac",  0, "" },
	{ "mp3",  0, "" },
	{ "riff", 0, "" },
	{ "wav",  0, "" },
	{ "bmp",  0, "" },
	{ "jpg",  0, "" },
	{ "jpeg", 0, "" },
	{ "png",  0, "" },
	{ "tiff", 0, "" },
	{ "tiff", 0, "" },
	{ "mp4",  0, "" },
	{ "mnv",  0, "" },
	{ "mgv",  0, "" }
};

WebMimeExtensionFilter::WebMimeExtensionFilter()
{
	for (int32_t i = 0; i < 7; ++i)
		m_rules.push_back(s_blockedExtensions[i]);
	for (int32_t i = 0; i < 13; ++i)
		m_extraRules.push_back(s_allowedMediaExtensions[i]);
}

WebMimeExtensionFilter::~WebMimeExtensionFilter()
{
}

int WebMimeExtensionFilter::CheckSizeUnder3gLimit(int64_t sizeBytes, int32_t netDevice)
{
	int allowed = 1;
	if (netDevice == 2) {
		int64_t limit = 0;
		if (SceTelephonyUtil_68D0E38D(3, &limit) != 0 || limit <= sizeBytes)
			allowed = 0;
	}
	return allowed;
}

int WebMimeExtensionFilter::CheckSizeUnderCurrent3gLimit(int64_t sizeBytes)
{
	int32_t netDev = -1;
	int allowed = 1;
	if (WebGetNetDeviceType(&netDev) == 0 && netDev == 2) {
		int64_t limit = 0;
		if (SceTelephonyUtil_68D0E38D(3, &limit) != 0 || limit <= sizeBytes)
			allowed = 0;
	}
	return allowed;
}

bool WebMimeExtensionFilter::Is3gDownloadWarningEnabled()
{
	int32_t netDev = -1;
	bool enabled = false;
	WebGetNetDeviceType(&netDev);
	if (netDev == 2) {
		int32_t flag = 0;
		enabled = (SceTelephonyUtil_D7362313(3, &flag) == 0);
	}
	return enabled;
}
