/*
 * SceWebUIPlugin: bgdl_manager.cpp
 * Background download manager (SceDownload IPMI + confirm/auth/anim/error UI).
 */
#include "web_ui_plugin_internal.h"

using namespace paf;
using namespace paf::common;

/* ========================================================================= */
/* URL scheme prefix table (0x81003e34..0x81003f19)                          */
/* ========================================================================= */

struct WebUrlSchemePair {
	string matchPrefix;
	string replacePrefix;
};

static const WebUrlSchemePair s_urlSchemeTable[4] = {
	{ "http://www.",  "http://"  },
	{ "https://www.", "https://" },
	{ "http://",      "http://"  },
	{ "https://",     "https://" }
};

/* ========================================================================= */
/* WebBgdlDownloadManager (0x81002e60..0x81003f8b)                           */
/* ========================================================================= */

WebBgdlDownloadManager::WebBgdlDownloadManager(Plugin *plugin)
	: m_cancelWaitDialog(), m_waitDialog(),
	  m_confirmPage(plugin, IDParam(), Plugin::PageOpenParam()),
	  m_animPage(plugin, IDParam(), Plugin::PageOpenParam()),
	  m_errorDialog(), m_alertDialog1(), m_confirmDialog(), m_alertDialog2(),
	  m_authDialog(), m_customAlertDialog(), m_serviceCtrl(), m_mimeFilter(),
	  m_requestInfo(), m_destAppName(), m_active(0)
{
}

WebBgdlDownloadManager::~WebBgdlDownloadManager()
{
}

int WebBgdlDownloadManager::OnInit(Plugin *plugin)
{
	(void)plugin;
	m_cancelWaitDialog.AddListener(this);
	m_waitDialog.AddListener(this);
	m_alertDialog1.AddListener(this);
	m_confirmDialog.AddListener(this);
	m_alertDialog2.AddListener(this);
	m_animPage.AddListener(this);
	m_authDialog.AddListener(this);
	m_customAlertDialog.AddListener(this);
	m_confirmPage.AddListener(this);
	m_errorDialog.AddListener(this);
	m_serviceCtrl.DispatchCommand(1, NULL, NULL, NULL);
	return 0;
}

int WebBgdlDownloadManager::OnSuspend(Plugin *plugin)
{
	(void)plugin;
	return 0;
}

int WebBgdlDownloadManager::CloseAll()
{
	InvokeCallback(m_closeCb, m_reserved, m_closeUserdata, 0);
	m_waitDialog.Close();
	m_cancelWaitDialog.Close();
	m_alertDialog1.Close();
	m_confirmDialog.Close();
	m_alertDialog2.Close();
	m_animPage.Close();
	m_authDialog.Close();
	m_customAlertDialog.Close();
	m_confirmPage.WebDialogPage::Close();
	m_errorDialog.Close();
	return 0;
}

int WebBgdlDownloadManager::OnResume(Plugin *plugin)
{
	(void)plugin;
	return CloseAll();
}

int WebBgdlDownloadManager::OnTerm(Plugin *plugin)
{
	(void)plugin;
	int ret = m_serviceCtrl.DispatchCommand(2, NULL, NULL, NULL);
	m_cancelWaitDialog.RemoveListener(this);
	m_waitDialog.RemoveListener(this);
	m_alertDialog1.RemoveListener(this);
	m_confirmDialog.RemoveListener(this);
	m_alertDialog2.RemoveListener(this);
	m_animPage.RemoveListener(this);
	m_authDialog.RemoveListener(this);
	m_customAlertDialog.RemoveListener(this);
	m_confirmPage.RemoveListener(this);
	m_errorDialog.RemoveListener(this);
	return ret;
}

int WebBgdlDownloadManager::OpenWaitReqDialog()
{
	WebGuiDialogParam param(m_plugin, IDParam());
	const wchar_t *msg = m_plugin->GetString(IDParam(WEB_RCO_MSG_PLEASE_WAIT));
	param.text = (msg != NULL ? msg : L"");

	m_cancelWaitDialog.Close();
	m_cancelWaitDialog.Open(param);
	return m_serviceCtrl.DispatchCommand(3, &m_requestInfo, (void *)DlJobCallback, this);
}

int WebBgdlDownloadManager::StartDownloadRequest(const string &url, int32_t mode)
{
	InvokeCallback(m_openCb, 0, m_openUserdata, 0);
	m_reserved = 0;
	m_requestInfo.url = url;
	m_active = mode;
	return OpenWaitReqDialog();
}

int WebBgdlDownloadManager::IsActive()
{
	return m_animPage.Open();
}

void WebBgdlDownloadManager::OnCustomAlertEvent(int32_t event)
{
	switch (event) {
	case 1:
	case 3:
		WebRegSetDownloadConfirmed(1);
		/* fall through */
	case 0:
	case 2:
	case 4:
		CloseAll();
		break;
	default:
		break;
	}
}

struct WebBgdlAuthResultArg : public WebGuiDialogResult {
	string username;
	string password;
};

void WebBgdlDownloadManager::OnAuthDialogEvent(int32_t event, void *arg)
{
	switch (event) {
	case 0:
	case 2:
	case 4:
		CloseAll();
		break;
	case 1:
	case 3: {
		WebGuiDialogParam param(m_plugin, IDParam());
		const wchar_t *msg = m_plugin->GetString(IDParam(WEB_RCO_MSG_PLEASE_WAIT));
		param.text = (msg != NULL ? msg : L"");
		m_cancelWaitDialog.Open(param);

		WebBgdlAuthResultArg *authRes = (WebBgdlAuthResultArg *)arg;
		m_requestInfo.authUser = authRes->username;
		m_requestInfo.authPass = authRes->password;
		m_serviceCtrl.DispatchCommand(3, &m_requestInfo, (void *)DlJobCallback, this);
		break;
	}
	default:
		break;
	}
}

void WebBgdlDownloadManager::OnAlertDialog1Event(int32_t event)
{
	if (event >= 0 && event <= 4)
		CloseAll();
}

void WebBgdlDownloadManager::OnErrorDialogEvent(int32_t event)
{
	if (event >= 0 && event <= 4)
		CloseAll();
}

void WebBgdlDownloadManager::OnConfirmPageEvent(int32_t event)
{
	if (event == 1) {
		CloseAll();
	} else if (event == 0) {
		WebGuiDialogParam param(m_plugin, IDParam(WEB_RCO_MSG_PLEASE_WAIT));
		param.name = "wait_req_dialog";
		m_waitDialog.Open(param);
		m_confirmPage.WebDialogPage::Close();
		m_serviceCtrl.DispatchCommand(4, &m_requestInfo, (void *)DlJobCallback, this);
	}
}

void WebBgdlDownloadManager::OnAlertDialog2Event(int32_t event)
{
	(void)event;
	m_alertDialog2.Close();
}

void WebBgdlDownloadManager::OnConfirmDialogEvent(int32_t event)
{
	m_confirmDialog.Close();
	switch (event) {
	case 0:
	case 2:
	case 4:
		CloseAll();
		break;
	case 1:
	case 3:
		m_confirmPage.OpenWithUrl(m_requestInfo.url, m_requestInfo.contentSize,
					  m_destAppName);
		break;
	default:
		break;
	}
}

void WebBgdlDownloadManager::OnAnimPageEvent(int32_t event)
{
	if (event >= 2 && event <= 3) {
		int32_t confirmed = 0;
		int ret = WebRegGetDownloadConfirmed(&confirmed);
		if ((ret | confirmed) != 0) {
			m_animPage.Close();
		} else {
			WebCustomAlertParam param;
			param.resourcePlugin = m_plugin;
			const wchar_t *msg =
				m_plugin->GetString(IDParam(WEB_RCO_MSG_DL_CONFIRM_FIRST));
			param.text = (msg != NULL ? msg : L"");
			m_customAlertDialog.OpenCustom(param);
		}
	}
}

void WebBgdlDownloadManager::OnWaitDialogEvent(int32_t event)
{
	if (event >= 0 && event <= 4) {
		m_serviceCtrl.DispatchCommand(5, NULL, NULL, NULL);
		CloseAll();
	}
}

void WebBgdlDownloadManager::OnCancelWaitDialogEvent(int32_t event)
{
	if (event >= 0 && event <= 4) {
		m_serviceCtrl.DispatchCommand(5, NULL, NULL, NULL);
		CloseAll();
	}
}

void WebBgdlDownloadManager::OnEvent(WebEventDispatcher *sender, int32_t event, void *arg)
{
	if (sender == &m_cancelWaitDialog)
		OnCancelWaitDialogEvent(event);
	else if (sender == &m_waitDialog)
		OnWaitDialogEvent(event);
	else if (sender == &m_animPage)
		OnAnimPageEvent(event);
	else if (sender == &m_confirmDialog)
		OnConfirmDialogEvent(event);
	else if (sender == &m_alertDialog2)
		OnAlertDialog2Event(event);
	else if (sender == &m_confirmPage)
		OnConfirmPageEvent(event);
	else if (sender == &m_errorDialog)
		OnErrorDialogEvent(event);
	else if (sender == &m_alertDialog1)
		OnAlertDialog1Event(event);
	else if (sender == &m_authDialog)
		OnAuthDialogEvent(event, arg);
	else if (sender == &m_customAlertDialog)
		OnCustomAlertEvent(event);
}

int WebBgdlDownloadManager::ShowError(int32_t errCode, const WebDlJobResponse *resp)
{
	WebGuiErrorDialogParam param(m_plugin, IDParam(), errCode, 0, 0x210000);
	Framework *fw = Framework::Instance();
	if (fw != NULL && fw->GetMode() == 5)
		param.optionFlags = 12;
	param.addHistory = true;

	bool showDialog = true;
	bool formatSpaceDeficit = false;

	switch (errCode) {
	case WEB_BGDL_ERR_QUEUE_FULL:
	case WEB_BGDL_ERR_AUTH:
	case WEB_BGDL_ERR_NET_20:
		if (m_active == 2)
			showDialog = false;
		/* fall through */
	case WEB_BGDL_ERR_NET_21:
	case WEB_DL_ERR_NO_MEMORY_CARD:
	case WEB_DL_ERR_TYPE_UNSUPPORTED:
	case WEB_DL_ERR_OVER_3G_LIMIT:
		param.textId = IDParam(WEB_RCO_MSG_3G_DISABLED);
		break;
	case WEB_BGDL_ERR_NO_MC:
		param.textId = IDParam(WEB_RCO_MSG_OVER_3G_DL);
		break;
	case WEB_BGDL_ERR_UNKNOWN_2:
	case WEB_DL_ERR_3G_NOT_ALLOWED:
		param.textId = IDParam(WEB_RCO_MSG_CANNOT_SAVE);
		break;
	case WEB_BGDL_ERR_UNKNOWN_1:
	case WEB_DL_ERR_BGDL_QUEUE_FULL:
		formatSpaceDeficit = true;
		break;
	case WEB_DL_ERR_NO_SPACE:
		break;
	default:
		break;
	}

	if (formatSpaceDeficit && resp != NULL) {
		const uint64_t *meta64 = (const uint64_t *)resp;
		int64_t freeSpace = (int64_t)(meta64[3] - meta64[4]);
		int64_t deficit = (int64_t)meta64[6] - freeSpace;
		string sizeStr;
		WebFormatByteSize(&sizeStr, deficit);
		const wchar_t *fmt = m_plugin->GetString(IDParam(WEB_RCO_MSG_NO_SPACE));
		wstring fmtStr(fmt != NULL ? fmt : L"");
		wstring sizeWide;
		Utf8ToUtf16(sizeStr, &sizeWide, 0);
		param.text = WebFormatMessage(fmtStr.c_str(), sizeWide.c_str());
	}

	m_reserved = errCode;
	if (showDialog)
		m_errorDialog.OpenError(param);
	else
		InvokeCallback(m_closeCb, errCode, m_closeUserdata, 0);
	return 0;
}

int WebBgdlDownloadManager::ResolveDestAppName(int32_t mediaType, wstring *outName)
{
	int ret = WEB_DL_ERR_CONTENT_UNSUPPORTED;
	if (mediaType == 1) {
		const wchar_t *s = m_plugin->GetString(IDParam(WEB_RCO_MSG_PHOTO_APP));
		*outName = (s != NULL ? s : L"");
		ret = 0;
	} else if (mediaType == 2) {
		const wchar_t *s = m_plugin->GetString(IDParam(WEB_RCO_MSG_MUSIC_APP));
		*outName = (s != NULL ? s : L"");
		ret = 0;
	} else if (mediaType == 3) {
		const wchar_t *s = m_plugin->GetString(IDParam(WEB_RCO_MSG_VIDEO_APP));
		*outName = (s != NULL ? s : L"");
		ret = 0;
	}
	return ret;
}

int WebBgdlDownloadManager::ValidateMetadata(const WebDlJobResponse *resp)
{
	const uint64_t *q = (const uint64_t *)resp;
	if (q[8] == 0)
		return WEB_DL_ERR_OVER_3G_LIMIT;
	if (q[3] == 0 || q[4] == 0)
		return WEB_DL_ERR_3G_NOT_ALLOWED;
	if (q[6] >= (uint64_t)(q[3] - q[4]))
		return WEB_DL_ERR_BGDL_QUEUE_FULL;
	return 0;
}

void WebBgdlDownloadManager::OnMetadataReceived(const WebDlJobResponse *resp)
{
	m_cancelWaitDialog.Close();
	int32_t status = resp->result;

	if (status != 0) {
		if (status == WEB_BGDL_ERR_AUTH) {
			int32_t httpStatus = resp->meta.httpStatus;
			if (httpStatus == 401) {
				WebGuiAuthParam authParam;
				authParam.resourcePlugin = m_plugin;
				authParam.host = m_requestInfo.url;
				authParam.realm = string(resp->meta.realm);
				m_authDialog.OpenAuth(authParam, string());
				return;
			}
		} else if (status == WEB_DL_ERR_CANCELED) {
			return;
		}
		ShowError(status, NULL);
		return;
	}

	int32_t httpStatus = resp->meta.httpStatus;
	if (httpStatus != 200) {
		ShowError(httpStatus, NULL);
		return;
	}

	sce_paf_memcpy(&m_requestInfo.meta, &resp->meta, sizeof(m_requestInfo.meta));

	int32_t validErr = ValidateMetadata(resp);
	string fileName(m_requestInfo.meta.fileName);
	string mimeType(m_requestInfo.meta.mimeType);
	int32_t filterErr = m_mimeFilter.CheckMimeAndExtension(fileName, mimeType);

	if (validErr == 0 && resp->meta.validFlag != 0) {
		if (filterErr != 0) {
			ShowError(filterErr, resp);
		} else if (m_mimeFilter.CheckSizeUnderCurrent3gLimit(
				resp->meta.contentSize) != 0) {
			if (m_mimeFilter.Is3gDownloadWarningEnabled()) {
				WebGuiDialogParam warnParam(m_plugin, IDParam());
				const wchar_t *msg =
					m_plugin->GetString(IDParam(WEB_RCO_MSG_AUTH_HOST));
				warnParam.text = (msg != NULL ? msg : L"");
				m_alertDialog2.Open(warnParam);
			}

			string displayUrl = m_requestInfo.url;
			string serverFile(resp->meta.fileName);
			if (serverFile.length() != 0)
				displayUrl = serverFile;

			int32_t mediaType = m_requestInfo.meta.mediaType;
			ResolveDestAppName(mediaType, &m_destAppName);
			int64_t contentSize = resp->meta.contentSize;
			m_confirmPage.OpenWithUrl(displayUrl, contentSize, m_destAppName);
		} else {
			string limitStr;
			WebFormat3gLimitSize(&limitStr);
			const wchar_t *fmt = m_plugin->GetString(IDParam(WEB_RCO_MSG_AUTH_REALM));
			wstring fmtStr(fmt != NULL ? fmt : L"");
			WebGuiDialogParam dlgParam(m_plugin, IDParam());
			wstring limitWide;
			Utf8ToUtf16(limitStr, &limitWide, 0);
			dlgParam.text = WebFormatMessage(fmtStr.c_str(), limitWide.c_str());
			m_confirmDialog.Open(dlgParam);
		}
	} else {
		ShowError(validErr, resp);
	}
}

int WebBgdlDownloadManager::OnStartTaskReceived(const WebDlJobResponse *resp)
{
	CloseAll();
	int32_t status = resp->result;
	if (status > WEB_DL_ERR_CANCELED) {
		if (status == 0)
			return m_animPage.Open();
		return ShowError(status, NULL);
	}
	if (status <= WEB_DL_ERR_AUTH_REQUIRED)
		return ShowError(status, NULL);
	return WEB_DL_ERR_AUTH_REQUIRED;
}

void WebBgdlDownloadManager::DlJobCallback(WebDlJob *job, void *userdata)
{
	WebBgdlDownloadManager *mgr = (WebBgdlDownloadManager *)userdata;
	if (mgr == NULL || job == NULL)
		return;

	if (job->m_cmd == 3)
		mgr->OnMetadataReceived(&job->m_response);
	else if (job->m_cmd == 4)
		mgr->OnStartTaskReceived(&job->m_response);
}
