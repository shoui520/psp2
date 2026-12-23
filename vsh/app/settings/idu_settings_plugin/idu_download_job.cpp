/*
 * IDU settings plugin — background download job (0x81048920..0x81049fe2 CEX).
 */
#include "idu_download_job.h"
#include "../common/bgdl_client.h"
#include <std/stdlib.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <thread/thread.h>
#include <common/char_encoding.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <ui_manager.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

extern void shellSizeTextKb(paf::wstring *text, SceUInt32 sizeKb);

#define RCO_ID_MSG_CANCELING      0x82AB838Fu
#define RCO_ID_MSG_PREPARING_DL   0xF0C10BDEu
#define RCO_ID_MSG_LIST_TOO_LARGE 0x49D945FFu
#define RCO_ID_MSG_ERROR_DOWNLOAD 0xE9FB03BCu
#define RCO_ID_MSG_NO_SPACE       0x14CAE26Fu
#define RCO_ID_MSG_NO_MC          0xD86752E2u
#define RCO_ID_MSG_CANT_PERFORM   0x162E8F16u
#define RCO_ID_MSG_CANT_SYSTEM    0xB7548437u

namespace {

class IduDownloadDismissHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

class IduDownloadCancelHandler : public CommonGuiDialogHandler {
public:
	explicit IduDownloadCancelHandler(IduDownloadJob *job) : m_job(job) {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		if (button == 3) {
			m_job->Cancel();
			if (m_job->m_httpFile != NULL)
				m_job->m_httpFile->Abort();
			SceCommonGuiDialog_BC311DC0(dialogId);
			m_job->ShowCancelingDialog();
		}
	}

private:
	IduDownloadJob *m_job;
};

} /* namespace */

/* 0x81048920 */
IduDownloadJob::IduDownloadJob(const char **urls, SceUInt32 count, const char *pluginName)
	: paf::job::JobItem("SceSettingsIduDownloadJob", NULL),
	  m_dialogId(-1),
	  m_cancelable(true),
	  m_urls(NULL),
	  m_urlCount(count),
	  m_requiredSpace(0),
	  m_failedIndex(0),
	  m_httpFile(NULL),
	  m_pluginName(pluginName)
{
	if (urls != NULL) {
		m_urls = (const char **)sce_paf_malloc(count * sizeof(const char *));
		sce_paf_memcpy(m_urls, urls, count * sizeof(const char *));
	}
}

/* 0x81048986 */
SceInt32 IduDownloadJob::ShowCancelingDialog()
{
	CommonGuiLayoutDialogParam param;
	paf::Plugin *plugin = paf::Plugin::Find(m_pluginName);
	param.resourcePlugin = plugin;
	param.text = plugin->GetString(paf::IDParam(RCO_ID_MSG_CANCELING));
	param.layout = SceCommonGuiDialog_2A68B4A4;
	param.waitTransition = true;

	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (m_dialogId < 0)
		return m_dialogId;
	return 0;
}

/* 0x81048b3c */
SceInt32 IduDownloadJob::Run()
{
	paf::thread::SyncCall::main_thread_synccall.Call(ShowPreparingDialog, this);

	paf::vector<SceInt32> taskIds;
	SceInt32 result = 0;
	SceUInt32 idx = 0;

	if (m_urlCount != 0) {
		BgdlDownloadReq dlReq;
		BgdlUrlResolveReq resolveReq;
		BgdlUrlResolveExtra resolveExtra;

		for (idx = 0; idx < m_urlCount; ++idx) {
			if (IsCanceled()) {
				result = 1;
				break;
			}

			const char *url = m_urls[idx];
			sce_paf_memset(&dlReq, 0, sizeof(dlReq));
			sce_paf_memcpy(dlReq.url, url, 0x7FFu);

			const char *slash = sce_paf_strrchr(url, '/');
			sce_paf_memcpy(dlReq.titleName, slash + 1, 0x100u);

			const char *iconPath = GetIconPath();
			if (iconPath != NULL)
				sce_paf_memcpy(dlReq.iconPath, iconPath, 0xFFu);

			SceInt32 taskId = -1;
			const char *ext = sce_paf_strrchr(url, '.');
			if (sce_paf_strcasecmp(ext, ".ald") == 0) {
				m_httpFile = new paf::HttpFile();
				paf::HttpFile::OpenArg openArg;
				openArg.ParseUrl(url);
				result = m_httpFile->Open(&openArg);
				if (IsCanceled()) {
					result = 1;
					break;
				}
				if (result != 0)
					break;

				SceUInt16 statusCode = 0;
				m_httpFile->GetResponseCode(statusCode);
				if (statusCode != 200) {
					result = statusCode;
					break;
				}

				SceOff fileSize = m_httpFile->GetFileSize();
				if (fileSize >= 0) {
					if (fileSize > 0x20000) {
						result = 3;
						break;
					}
				} else {
					fileSize = 0x20000;
				}

				void *buf = sce_paf_malloc((SceSize)fileSize + 1);
				if (buf == NULL) {
					result = (SceInt32)0x80100800;
					break;
				}

				sce_paf_memset(buf, 0, (SceSize)fileSize + 1);
				m_httpFile->Read(buf, (SceSize)fileSize + 1);
				m_httpFile->Close();
				m_httpFile = NULL;

				if (IsCanceled()) {
					sce_paf_free(buf);
					result = 1;
					break;
				}

				paf::Dir::Create("ux0:shell", 7);
				paf::common::SharedPtr<paf::File> localFile =
					paf::LocalFile::Open("ux0:shell/applayout.ald", 0x10602u, 6, &result);
				if (result == 0) {
					localFile->Write(buf, (SceSize)fileSize);
					localFile->Close();
				}
				sce_paf_free(buf);
			} else if (sce_paf_strcasecmp(ext, ".PUP") == 0) {
				result = paf::Dir::Remove("ux0:data/PSP2/UPDATE/PSP2UPDAT.PUP");
				if (result != 0)
					result = 0;

				paf::Dir::CreateRecursive("ux0:data/PSP2/UPDATE", 6);
				sce_paf_snprintf(dlReq.dir, 0xFFu, "ux0:data/PSP2/UPDATE");
				sce_paf_snprintf(dlReq.fileName, 0xC0u, "PSP2UPDAT.PUP");
				dlReq.type = 2;

				sce_paf_memset(&resolveReq, 0, sizeof(resolveReq));
				sce_paf_memset(&resolveExtra, 0, sizeof(resolveExtra));
				BgdlContentInfo contentInfo;
				sce_paf_memset(&contentInfo, 0, sizeof(contentInfo));
				sce_paf_memcpy(resolveReq.url, url, 0x7FFu);

				result = bgdlClientResolveUrl(&resolveReq, &resolveExtra, &contentInfo);
				if (result != 0) {
					if (result == (SceInt32)0x80103A23)
						result = contentInfo.httpStatusCode;
					break;
				}
				if (contentInfo.requiredFreeSpace > contentInfo.freeSpace) {
					m_requiredSpace = contentInfo.requiredFreeSpace;
					result = (SceInt32)0x80103A01;
					break;
				}

				result = bgdlClientRegisterTask(2, &dlReq, &taskId);
				if (result == 0)
					taskIds.push_back(taskId);
			} else {
				BgdlContentInfo contentInfo;
				sce_paf_memset(&contentInfo, 0, sizeof(contentInfo));
				dlReq.type = 6;
				dlReq.flags |= 6u;

				result = bgdlClientRequestDownload(&dlReq, &contentInfo, &taskId);
				if (result != 0) {
					if (result == (SceInt32)0x80103A01)
						m_requiredSpace = contentInfo.requiredFreeSpace;
					if (result == (SceInt32)0x80103A23)
						result = contentInfo.httpStatusCode;
				} else {
					taskIds.push_back(taskId);
				}
			}

			if (result != 0)
				break;
		}
	}

	if (result != 0) {
		bgdlClientRollbackBatch();
		for (paf::vector<SceInt32>::iterator it = taskIds.begin(); it != taskIds.end(); ++it)
			bgdlClientDeleteTask(*it);
		m_failedIndex = idx;
	} else {
		bgdlClientCommitBatch();
	}

	if (IsCanceled())
		result = 1;

	return result;
}

/* 0x810496e6 */
void IduDownloadJob::Finish(SceInt32 result)
{
	SceCommonGuiDialog_BC311DC0(m_dialogId);
	paf::Plugin *plugin = paf::Plugin::Find(m_pluginName);
	sce_paf_printf_dummy();

	if (result < 0) {
		paf::Plugin *errPlugin = paf::Plugin::Find(m_pluginName);
		CommonGuiMessageDialogParam param(result);
		param.message = errPlugin->GetString(paf::IDParam(RCO_ID_MSG_ERROR_DOWNLOAD));
		if (m_urls != NULL) {
			param.message.erase(param.message.size() - 1, 1);
			param.message.append(L": ");
			paf::string utf8Url(m_urls[m_failedIndex]);
			paf::wstring utf16Url;
			paf::common::Utf8ToUtf16(utf8Url, &utf16Url, 0);
			param.message.append(utf16Url);
		}

		if (result == (SceInt32)0x80103A21) {
			param.messageId = RCO_ID_MSG_CANT_SYSTEM;
			param.defaultButton = 0;
			param.cancelButton = 0;
		} else if (result == (SceInt32)0x80103A01) {
			paf::wstring sizeText;
			shellSizeTextKb(&sizeText, (SceUInt32)(m_requiredSpace >> 10));
			param.title.format = errPlugin->GetString(paf::IDParam(RCO_ID_MSG_NO_SPACE));
			param.title.args.push_back(sizeText);
			param.defaultButton = 0;
			param.cancelButton = 0;
		} else if (result == (SceInt32)0x80103A02) {
			param.messageId = RCO_ID_MSG_NO_MC;
			param.defaultButton = 0;
			param.cancelButton = 0;
		} else if (result == (SceInt32)0x80103A19) {
			param.messageId = RCO_ID_MSG_CANT_PERFORM;
			param.defaultButton = 0;
			param.cancelButton = 0;
		}

		SceCommonGuiDialog_A6422883(errPlugin, &param, new IduDownloadDismissHandler(), NULL);
	} else if (result == 3) {
		CommonGuiLayoutDialogParam param;
		param.text = plugin->GetString(paf::IDParam(RCO_ID_MSG_LIST_TOO_LARGE));
		param.handler = new IduDownloadDismissHandler();
		SceCommonGuiDialog_CCFCD9A6(&param);
	} else if (result != 1 && result > 0) {
		CommonGuiLayoutDialogParam param;
		param.text = plugin->GetString(paf::IDParam(RCO_ID_MSG_ERROR_DOWNLOAD));
		if (m_urls != NULL) {
			param.text.erase(param.text.size() - 1, 1);
			param.text.append(L": ");
			paf::string utf8Url(m_urls[m_failedIndex]);
			paf::wstring utf16Url;
			paf::common::Utf8ToUtf16(utf8Url, &utf16Url, 0);
			param.text.append(utf16Url);
		}
		wchar_t codeBuf[8];
		sce_paf_memset(codeBuf, 0, sizeof(codeBuf));
		sce_paf_swprintf(codeBuf, 7, L"\n(%3d)", result);
		param.text.append(codeBuf);
		param.handler = new IduDownloadDismissHandler();
		SceCommonGuiDialog_CCFCD9A6(&param);
	}
}

/* 0x81049dda */
SceInt32 IduDownloadJob::ShowPreparingDialog(void *arg)
{
	IduDownloadJob *self = (IduDownloadJob *)arg;
	CommonGuiLayoutDialogParam param;
	paf::Plugin *plugin = paf::Plugin::Find(self->m_pluginName);
	param.resourcePlugin = plugin;
	param.text = plugin->GetString(paf::IDParam(RCO_ID_MSG_PREPARING_DL));
	if (self->m_cancelable)
		param.layout = SceCommonGuiDialog_F8B2D7E1;
	else
		param.layout = SceCommonGuiDialog_2A68B4A4;
	param.handler = new IduDownloadCancelHandler(self);
	param.waitTransition = true;

	self->m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (self->m_dialogId < 0)
		return self->m_dialogId;
	return 0;
}

/* 0x81049fca */
void IduDownloadBackJob::Finish(SceInt32 result)
{
	IduDownloadJob::Finish(result);
	if (result == 0)
		UIManager::backToPage(NULL, false);
}

/* 0x81049fe2 */
SceUInt32 iduGetBgdlActiveCount(void)
{
	SceUInt32 count;
	BgdlTaskListItem items[32];
	if (bgdlClientListTasksByState(32, -1, &count, items) != 0)
		return 0;
	return count;
}
