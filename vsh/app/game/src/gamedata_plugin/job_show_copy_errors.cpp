#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <plugin.h>
#include <thread/thread.h>
#include <common/string_util.h>
#include <file/localfile.h>
#include <file/openurl.h>
#include <graphics/surface/surface.h>
#include <livespace_db/lsdb_keys.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/app/online_storage/src/np_ubs.h>

#include "gamedata_plugin.h"
#include "host_export_view.h"
#include "gamedata_jobs.h"

int32_t gamedataMediaTypeToHostType(int32_t mediaType);
bool gamedataIsHostMediaType(int32_t mediaType);
void gamedataSetupIconLoadOption(int32_t iconType, paf::graph::Surface::LoadOption *opt);
int plusDownloadIconToCache(const char *titleId, paf::string &outIconPath,
			    paf::job::JobItem *job, bool *outCorrupted);
int plusFindServerListEntry(const char *titleId, SceNpUbsSaveDataEntry *outEntry,
			    bool *outCorrupted);
extern "C" int sce_paf_swprintf(wchar_t *dst, size_t count, const wchar_t *fmt, ...);
paf::wstring shellFormatText(const wchar_t *fmt, const wchar_t * = L"",
			     const wchar_t * = L"", const wchar_t * = L"",
			     const wchar_t * = L"", const wchar_t * = L"",
			     const wchar_t * = L"", const wchar_t * = L"",
			     const wchar_t * = L"", const wchar_t * = L"",
			     const wchar_t * = L"", const wchar_t * = L"");

namespace {

class ShowCopyErrorsDialogHandler : public CommonGuiDialogHandler {
public:
	ShowCopyErrorsDialogHandler(HostTransferExecJob *job) : m_job(job) {}
	virtual ~ShowCopyErrorsDialogHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		gamedataCloseItemErrorDialog(dialogId);
		m_job->m_dialogId = -1;
		m_job->m_waitingDialog = false;
	}

	HostTransferExecJob *m_job;
};

class ShowCopyErrorsV2ItemHandler : public CommonGuiDialogHandler {
public:
	ShowCopyErrorsV2ItemHandler(HostTransferExecJob2 *job) : m_job(job) {}
	virtual ~ShowCopyErrorsV2ItemHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		gamedataCloseItemErrorDialog(dialogId);
		m_job->m_dialogId = -1;
		m_job->m_waitingDialog = false;
	}

	HostTransferExecJob2 *m_job;
};

class ShowCopyErrorsV2GeneralHandler : public CommonGuiDialogHandler {
public:
	ShowCopyErrorsV2GeneralHandler(HostTransferExecJob2 *job) : m_job(job) {}
	virtual ~ShowCopyErrorsV2GeneralHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
		m_job->m_dialogId = -1;
		m_job->m_waitingDialog = false;
	}

	HostTransferExecJob2 *m_job;
};

class ShowCopyErrorsCloudHandler : public CommonGuiDialogHandler {
public:
	ShowCopyErrorsCloudHandler(PlusTransferExecJob *job) : m_job(job) {}
	virtual ~ShowCopyErrorsCloudHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		gamedataCloseItemErrorDialog(dialogId);
		m_job->m_dialogId = -1;
		m_job->m_waitingDialog = false;
	}

	PlusTransferExecJob *m_job;
};

} /* namespace */

/* -------------------------------------------------------------------------
 * HostTransferExecJob ("Job_ShowCopyErrors")
 * ------------------------------------------------------------------------- */

HostTransferExecJob::HostTransferExecJob(DoneCallback cb, int32_t category,
					 const paf::string *titleId,
					 const paf::vector<TransferCopyItem> *items,
					 void *userData)
	: paf::job::JobItem("Job_ShowCopyErrors", NULL),
	  m_callback(cb),
	  m_category(category),
	  m_items(*items),
	  m_userData(userData),
	  m_itemInfo(),
	  m_waitingDialog(false),
	  m_dialogId(-1),
	  m_titleId(*titleId)
{
}

HostTransferExecJob::~HostTransferExecJob()
{
}

void HostTransferExecJob::MapCopyErrorToMsgId(int32_t errorCode, paf::IDParam *outMsgId,
					      bool *outUseSysError)
{
	switch (errorCode) {
	case static_cast<int32_t>(0x80104808u):
		outMsgId->SetIDHash(0xE833E509u);
		return;
	case static_cast<int32_t>(0x8010480Cu):
	case static_cast<int32_t>(0x8010480Du):
		if (gamedataGetHostDirection() != 0) {
			if (gamedataIsHostTransferMode())
				outMsgId->SetIDHash(0x2D257B83u);
			else if (gamedataIsHostUsbMode())
				outMsgId->SetIDHash(0x7E3AD6B7u);
			else
				outMsgId->SetIDHash(0xEC482AD3u);
		} else if (errorCode == static_cast<int32_t>(0x8010480Cu)) {
			outMsgId->SetIDHash(0xCD0A3775u);
		} else {
			outMsgId->SetIDHash(0x8F30A2EEu);
		}
		return;
	case static_cast<int32_t>(0x80104812u):
		outMsgId->SetIDHash(0x169D5E9Au);
		return;
	case static_cast<int32_t>(0x80104813u):
		outMsgId->SetIDHash(0x11855B63u);
		return;
	case static_cast<int32_t>(0x80104816u):
		outMsgId->SetIDHash(0x832192AFu);
		return;
	case static_cast<int32_t>(0x8010481Eu):
		outMsgId->SetIDHash(0xD468FF24u);
		return;
	case static_cast<int32_t>(0x8010481Fu):
	case static_cast<int32_t>(0x80104823u):
	case static_cast<int32_t>(0x80104824u):
		return;
	case static_cast<int32_t>(0x80101113u):
		outMsgId->SetIDHash(0x4AC0E11Au);
		return;
	case static_cast<int32_t>(0x80101115u):
		outMsgId->SetIDHash(0xFD01DE21u);
		return;
	case static_cast<int32_t>(0x80558322u):
		outMsgId->SetIDHash(0x4DF49CA9u);
		return;
	case static_cast<int32_t>(0x80558355u):
		outMsgId->SetIDHash(0x312E0EA9u);
		return;
	default:
		outMsgId->SetIDHash(0x9997ED01u);
		*outUseSysError = true;
		return;
	}
}

int32_t HostTransferExecJob::ShowItemErrorDialog(TransferCopyItem item)
{
	m_waitingDialog = true;
	bool useSysError = false;

	paf::thread::RMutex::main_thread_mutex.Lock();

	paf::IDParam msgId;
	MapCopyErrorToMsgId(static_cast<int32_t>(item.flags), &msgId, &useSysError);

	paf::wstring titleText;
	paf::common::Utf8ToUtf16(paf::string(m_itemInfo.title.c_str()), &titleText, 0);

	ItemErrorDialogParam param;
	param.resourcePlugin = g_plugin;
	param.title = titleText;

	if (useSysError) {
		paf::wstring errText;
		CommonGuiMessageDialogParam errParam;
		errParam.type = static_cast<int32_t>(item.flags);
		paf::wstring errCodeStr;
		SceCommonGuiDialog_6FF8219B(&errParam, &errText, &errCodeStr);
		errText.append(L"\n");
		errText.append(errCodeStr);

		param.header = g_plugin->GetString(paf::IDParam(0xDA61CA71u));
		param.message = errText;
	} else {
		param.header = g_plugin->GetString(paf::IDParam(0xDA61CA71u));
		param.message = g_plugin->GetString(msgId);
	}

	if (m_itemInfo.icon.get() != NULL) {
		param.icon = m_itemInfo.icon;
	} else {
		param.icon = g_plugin->GetTexture(paf::IDParam(0x414FAC00u));
	}

	param.handler = new ShowCopyErrorsDialogHandler(this);
	if (m_category == 4 || m_category == 13 || m_category == 14 ||
	    m_category == 10 || m_category == 3 || m_category == 11) {
		param.contentType = 1;
	} else if (m_category == 9) {
		param.contentType = 4;
	} else {
		param.contentType = 2;
	}

	m_dialogId = gamedataOpenItemErrorDialog(&param, gamedataIsHostMediaType(m_category));
	paf::thread::RMutex::main_thread_mutex.Unlock();

	while (m_waitingDialog) {
		if (IsCanceled()) {
			if (m_dialogId >= 0) {
				paf::thread::RMutex::main_thread_mutex.Lock();
				SceCommonGuiDialog_BC311DC0(m_dialogId);
				paf::thread::RMutex::main_thread_mutex.Unlock();
				m_dialogId = -1;
			}
			break;
		}
		paf::thread::Sleep(16);
	}

	return 0;
}

void HostTransferExecJob::ShowSummaryDialog()
{
	m_waitingDialog = true;
	paf::IDParam msgId(0x9997ED01u);

	paf::thread::RMutex::main_thread_mutex.Lock();
	paf::wstring text(g_plugin->GetString(msgId));
	paf::wstring heading;
	m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, heading, text,
						 &SceCommonGuiDialog_AF75CA6D,
						 OnSummaryDialogClose, this);
	paf::thread::RMutex::main_thread_mutex.Unlock();

	if (m_dialogId >= 0) {
		while (m_waitingDialog) {
			if (IsCanceled()) {
				if (m_dialogId >= 0) {
					paf::thread::RMutex::main_thread_mutex.Lock();
					SceCommonGuiDialog_BC311DC0(m_dialogId);
					paf::thread::RMutex::main_thread_mutex.Unlock();
					m_dialogId = -1;
				}
				break;
			}
			paf::thread::Sleep(16);
		}
	}
}

int32_t HostTransferExecJob::Run()
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	paf::wstring waitText(g_plugin->GetString(paf::IDParam(0x632B6733u)));
	paf::wstring emptyHeading;
	int32_t waitDlg = SceCommonGuiDialog_FA31832E(g_plugin, emptyHeading, waitText,
						      &SceCommonGuiDialog_2A68B4A4, 0);
	paf::thread::RMutex::main_thread_mutex.Unlock();

	GameDataItemInfo dummyInfo;
	sce_paf_memset(&dummyInfo, 0, sizeof(dummyInfo));

	if (IsCanceled())
		return 1;

	ShowSummaryDialog();

	int32_t hostType = gamedataMediaTypeToHostType(m_category);
	if (gamedataGetHostDirection() == 0) {
		for (paf::vector<TransferCopyItem>::iterator it = m_items.begin();
		     it != m_items.end(); ++it) {
			if (IsCanceled())
				return 1;
			gamedataLoadHostItemInfo(static_cast<uint32_t>(it->itemType),
						 it->contentId.c_str(), hostType, &m_itemInfo);
			if (IsCanceled())
				return 1;
			ShowItemErrorDialog(*it);
		}
	} else {
		for (paf::vector<TransferCopyItem>::iterator it = m_items.begin();
		     it != m_items.end(); ++it) {
			if (IsCanceled())
				return 1;
			if (m_category == 9)
				gamedataLoadVmcItemInfo((void *)m_titleId.c_str(),
							it->contentId.c_str(), &m_itemInfo);
			else
				gamedataLoadLocalItemInfo(it->contentId.c_str(), hostType,
							  &m_itemInfo, false);
			if (IsCanceled())
				return 1;
			ShowItemErrorDialog(*it);
		}
	}

	if (IsCanceled())
		return 1;

	paf::thread::RMutex::main_thread_mutex.Lock();
	if (waitDlg >= 0)
		SceCommonGuiDialog_BC311DC0(waitDlg);
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return 0;
}

void HostTransferExecJob::Finish(int result)
{
	if (result != 1 && IsCanceled())
		result = 1;

	if (m_callback != NULL)
		m_callback(result, m_userData);
}

void HostTransferExecJob::OnSummaryDialogClose(SceInt32 dialogId, SceInt32 button,
					       void *userData)
{
	(void)button;
	SceCommonGuiDialog_BC311DC0(dialogId);
	static_cast<HostTransferExecJob *>(userData)->m_waitingDialog = false;
}

/* -------------------------------------------------------------------------
 * HostTransferExecJob2 ("Job_ShowCopyErrorsV2")
 * ------------------------------------------------------------------------- */

HostTransferExecJob2::HostTransferExecJob2(DoneCallback cb, int32_t category,
					   const paf::string *titleId,
					   const paf::vector<HostTransferResultItem> *items,
					   void *userData)
	: paf::job::JobItem("Job_ShowCopyErrorsV2", NULL),
	  m_callback(cb),
	  m_category(category),
	  m_items(*items),
	  m_userData(userData),
	  m_itemInfo(),
	  m_waitingDialog(false),
	  m_dialogId(-1),
	  m_titleId(*titleId)
{
}

HostTransferExecJob2::~HostTransferExecJob2()
{
}

int32_t HostTransferExecJob2::ShowItemErrorDialog(HostTransferResultItem item)
{
	m_waitingDialog = true;
	bool useSysError = false;

	paf::thread::RMutex::main_thread_mutex.Lock();

	paf::IDParam msgId;
	HostTransferExecJob::MapCopyErrorToMsgId(item.errorCode, &msgId, &useSysError);

	paf::wstring titleText;
	paf::common::Utf8ToUtf16(paf::string(m_itemInfo.title.c_str()), &titleText, 0);

	ItemErrorDialogParam param;
	param.resourcePlugin = g_plugin;
	param.title = titleText;

	if (useSysError) {
		paf::wstring errText;
		CommonGuiMessageDialogParam errParam;
		errParam.type = item.errorCode;
		paf::wstring errCodeStr;
		SceCommonGuiDialog_6FF8219B(&errParam, &errText, &errCodeStr);
		errText.append(L"\n");
		errText.append(errCodeStr);

		param.header = g_plugin->GetString(paf::IDParam(0xDA61CA71u));
		param.message = errText;
	} else {
		param.header = g_plugin->GetString(paf::IDParam(0xDA61CA71u));
		param.message = g_plugin->GetString(msgId);
	}

	if (m_itemInfo.icon.get() != NULL) {
		param.icon = m_itemInfo.icon;
	} else {
		param.icon = g_plugin->GetTexture(paf::IDParam(0x414FAC00u));
	}

	param.handler = new ShowCopyErrorsV2ItemHandler(this);
	if (m_category == 4 || m_category == 13 || m_category == 14 ||
	    m_category == 10 || m_category == 3 || m_category == 11) {
		param.contentType = 1;
	} else if (m_category == 9) {
		param.contentType = 4;
	} else {
		param.contentType = 2;
	}

	m_dialogId = gamedataOpenItemErrorDialog(&param, gamedataIsHostMediaType(m_category));
	paf::thread::RMutex::main_thread_mutex.Unlock();

	while (m_waitingDialog) {
		if (IsCanceled()) {
			if (m_dialogId >= 0) {
				paf::thread::RMutex::main_thread_mutex.Lock();
				SceCommonGuiDialog_BC311DC0(m_dialogId);
				paf::thread::RMutex::main_thread_mutex.Unlock();
				m_dialogId = -1;
			}
			break;
		}
		paf::thread::Sleep(16);
	}

	return 0;
}

int32_t HostTransferExecJob2::ShowPatchErrorDialog(HostTransferResultItem item)
{
	m_waitingDialog = true;

	paf::thread::RMutex::main_thread_mutex.Lock();

	ItemErrorDialogParam param;
	param.resourcePlugin = g_plugin;

	paf::wstring titleText;
	paf::common::Utf8ToUtf16(paf::string(m_itemInfo.title.c_str()), &titleText, 0);
	param.title = titleText;

	if (item.errorCode == static_cast<int32_t>(0x80104823u)) {
		paf::wstring sizeStr = gamedataFormatByteSize(item.requiredSize + m_itemInfo.size);
		const wchar_t *fmt = g_plugin->GetString(paf::IDParam(0x87614938u));
		param.header = shellFormatText(fmt, sizeStr.c_str(), L"", L"", L"", L"", L"", L"",
					       L"", L"", L"");
	} else if (item.errorCode == static_cast<int32_t>(0x80104824u)) {
		param.header = g_plugin->GetString(paf::IDParam(0x5CC9B98Eu));
	} else {
		paf::wstring body;
		CommonGuiMessageDialogParam errParam;
		errParam.type = item.errorCode;
		errParam.defaultButton = 1;
		paf::wstring errCodeStr;
		SceCommonGuiDialog_6FF8219B(&errParam, NULL, &errCodeStr);

		body = g_plugin->GetString(paf::IDParam(0x8782A8C7u));
		if (!errCodeStr.empty()) {
			body.append(L"\n");
			body.append(errCodeStr);
		}
		body.append(L"\n");
		body.append(g_plugin->GetString(paf::IDParam(0x29A5C1C0u)));
		param.header = body;
	}

	if (m_itemInfo.icon.get() != NULL) {
		param.icon = m_itemInfo.icon;
	} else {
		param.icon = g_plugin->GetTexture(paf::IDParam(0x414FAC00u));
	}

	param.handler = new ShowCopyErrorsV2ItemHandler(this);
	param.contentType = 3;

	m_dialogId = gamedataOpenItemErrorDialog(&param, gamedataIsHostMediaType(m_category));
	paf::thread::RMutex::main_thread_mutex.Unlock();

	while (m_waitingDialog) {
		if (IsCanceled()) {
			if (m_dialogId >= 0) {
				paf::thread::RMutex::main_thread_mutex.Lock();
				SceCommonGuiDialog_BC311DC0(m_dialogId);
				paf::thread::RMutex::main_thread_mutex.Unlock();
				m_dialogId = -1;
			}
			break;
		}
		paf::thread::Sleep(16);
	}

	return 0;
}

void gamedataFormatErrorMessage(paf::Plugin *plugin, int32_t errorCode, uint64_t requiredSize,
				int32_t category, int32_t opType, paf::IDParam *defaultMsgId,
				paf::wstring *outText, bool *outUseMsgDialog)
{
	switch (errorCode) {
	case static_cast<int32_t>(0x8054002Du):
		*outText = plugin->GetString(paf::IDParam(0xBEE5E469u));
		return;
	case static_cast<int32_t>(0x8054002Eu):
		*outText = plugin->GetString(paf::IDParam(0x5D33C374u));
		return;
	case static_cast<int32_t>(0x80558228u):
	case static_cast<int32_t>(0x80558350u): {
		wchar_t numBuf[4];
		sce_paf_swprintf(numBuf, 4, L"%d", static_cast<int32_t>(requiredSize));
		defaultMsgId->SetIDHash(0x1D8E791Bu);
		const wchar_t *fmt = plugin->GetString(*defaultMsgId);
		*outText = shellFormatText(fmt, numBuf, L"", L"", L"", L"", L"", L"", L"", L"", L"");
		return;
	}
	case static_cast<int32_t>(0x80540005u):
		if (gamedataGetHostDirection() == 1) {
			if (gamedataIsHostTransferMode())
				defaultMsgId->SetIDHash(0x9A272FCCu);
			else if (gamedataIsHostUsbMode())
				defaultMsgId->SetIDHash(0xC83924D4u);
			else
				defaultMsgId->SetIDHash(0xB6B97D69u);
		} else {
			defaultMsgId->SetIDHash(0xE2A2DDCCu);
		}
		*outText = plugin->GetString(*defaultMsgId);
		return;
	case static_cast<int32_t>(0x801048D3u):
		*outText = plugin->GetString(paf::IDParam(0x0F5F3AC8u));
		return;
	case static_cast<int32_t>(0x8010480Au):
	case static_cast<int32_t>(0x801048CFu): {
		paf::wstring sizeStr = gamedataFormatByteSize(requiredSize);
		if (gamedataGetHostDirection() == 1) {
			if (gamedataIsHostTransferMode())
				defaultMsgId->SetIDHash(0x7D37E5FFu);
			else if (gamedataIsHostUsbMode())
				defaultMsgId->SetIDHash(0xE166DFB2u);
			else
				defaultMsgId->SetIDHash(0x0AA40BF4u);
		} else {
			defaultMsgId->SetIDHash(0x3BABF33Cu);
		}
		const wchar_t *fmt = plugin->GetString(*defaultMsgId);
		*outText = shellFormatText(fmt, sizeStr.c_str(), L"", L"", L"", L"", L"", L"", L"",
					   L"", L"");
		return;
	}
	case static_cast<int32_t>(0x8010480Eu):
	case static_cast<int32_t>(0x8010480Fu):
		*outText = plugin->GetString(paf::IDParam(0x26FCB046u));
		return;
	case static_cast<int32_t>(0x80104816u):
		*outText = plugin->GetString(paf::IDParam(0x832192AFu));
		return;
	case static_cast<int32_t>(0x80104817u):
	case static_cast<int32_t>(0x80104818u):
	case static_cast<int32_t>(0x80104819u):
	case static_cast<int32_t>(0x8010481Au):
	case static_cast<int32_t>(0x8010481Bu):
		*outUseMsgDialog = true;
		*outText = plugin->GetString(paf::IDParam(0xC51AA4A4u));
		return;
	case static_cast<int32_t>(0x80104820u):
		*outText = plugin->GetString(paf::IDParam(0x5BD3BA98u));
		return;
	case static_cast<int32_t>(0x80104826u): {
		paf::wstring sizeStr = gamedataFormatByteSize(requiredSize);
		const wchar_t *fmt = plugin->GetString(paf::IDParam(0x3BABF33Cu));
		*outText = shellFormatText(fmt, sizeStr.c_str(), L"", L"", L"", L"", L"", L"", L"",
					   L"", L"");
		return;
	}
	case static_cast<int32_t>(0x801048CEu): {
		paf::wstring sizeStr = gamedataFormatByteSize(requiredSize);
		defaultMsgId->SetIDHash(0xE4F4362Fu);
		const wchar_t *fmt = plugin->GetString(*defaultMsgId);
		*outText = shellFormatText(fmt, sizeStr.c_str(), L"", L"", L"", L"", L"", L"", L"",
					   L"", L"");
		return;
	}
	default:
		*outUseMsgDialog = true;
		if (category == 3 || category == 11 || category == 12 ||
		    opType == 2 || opType == 3 || opType == 5 || opType == 6 || opType == 7) {
			defaultMsgId->SetIDHash(0xC51AA4A4u);
		} else {
			defaultMsgId->SetIDHash(0x9997ED01u);
		}
		return;
	}
}

int32_t HostTransferExecJob2::ShowGeneralErrorDialog(HostTransferResultItem item)
{
	paf::thread::RMutex::main_thread_mutex.Lock();

	paf::wstring text;
	paf::IDParam msgId(0x9997ED01u);
	bool useMsgDialog = false;
	m_waitingDialog = true;

	int32_t opType = (item.flags == 2) ? 5 : 4;
	gamedataFormatErrorMessage(g_plugin, item.errorCode, item.requiredSize,
				   m_category, opType, &msgId, &text, &useMsgDialog);

	if (useMsgDialog) {
		CommonGuiMessageDialogParam param;
		param.resourcePlugin = g_plugin;
		param.type = item.errorCode;
		param.defaultButton = 1;
		param.cancelButton = 0;
		param.title.format = text;
		param.handler = new ShowCopyErrorsV2GeneralHandler(this);
		m_dialogId = SceCommonGuiDialog_20B141F1(&param);
	} else {
		CommonGuiLayoutDialogParam param;
		param.resourcePlugin = g_plugin;
		param.text = text;
		param.layout = SceCommonGuiDialog_AF75CA6D;
		param.handler = new ShowCopyErrorsV2GeneralHandler(this);
		param.waitTransition = true;
		m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	}

	paf::thread::RMutex::main_thread_mutex.Unlock();

	while (m_waitingDialog) {
		if (IsCanceled()) {
			if (m_dialogId >= 0) {
				paf::thread::RMutex::main_thread_mutex.Lock();
				SceCommonGuiDialog_BC311DC0(m_dialogId);
				paf::thread::RMutex::main_thread_mutex.Unlock();
				m_dialogId = -1;
			}
			break;
		}
		paf::thread::Sleep(16);
	}

	return 0;
}

void HostTransferExecJob2::ShowSummaryDialog()
{
	m_waitingDialog = true;
	paf::IDParam msgId(0x9997ED01u);

	paf::thread::RMutex::main_thread_mutex.Lock();
	paf::wstring text(g_plugin->GetString(msgId));
	paf::wstring heading;
	m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, heading, text,
						 &SceCommonGuiDialog_AF75CA6D,
						 OnSummaryDialogClose, this);
	paf::thread::RMutex::main_thread_mutex.Unlock();

	if (m_dialogId >= 0) {
		while (m_waitingDialog) {
			if (IsCanceled()) {
				if (m_dialogId >= 0) {
					paf::thread::RMutex::main_thread_mutex.Lock();
					SceCommonGuiDialog_BC311DC0(m_dialogId);
					paf::thread::RMutex::main_thread_mutex.Unlock();
					m_dialogId = -1;
				}
				break;
			}
			paf::thread::Sleep(16);
		}
	}
}

int32_t HostTransferExecJob2::Run()
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	paf::wstring waitText(g_plugin->GetString(paf::IDParam(0x632B6733u)));
	paf::wstring emptyHeading;
	int32_t waitDlg = SceCommonGuiDialog_FA31832E(g_plugin, emptyHeading, waitText,
						      &SceCommonGuiDialog_2A68B4A4, 0);
	paf::thread::RMutex::main_thread_mutex.Unlock();

	GameDataItemInfo dummyInfo;
	sce_paf_memset(&dummyInfo, 0, sizeof(dummyInfo));

	if (IsCanceled())
		return 1;

	paf::vector<HostTransferResultItem> sorted;
	for (int32_t bucket = 0; bucket < 4; ++bucket) {
		for (paf::vector<HostTransferResultItem>::iterator it = m_items.begin();
		     it != m_items.end(); ) {
			if (it->flags == bucket) {
				sorted.push_back(*it);
				it = m_items.erase(it);
			} else {
				++it;
			}
		}
	}
	m_items.swap(sorted);

	if (IsCanceled())
		return 1;

	for (paf::vector<HostTransferResultItem>::iterator it = m_items.begin();
	     it != m_items.end(); ++it) {
		if (it->flags == 1) {
			ShowSummaryDialog();
			break;
		}
	}

	int32_t hostType = gamedataMediaTypeToHostType(m_category);
	if (gamedataGetHostDirection() == 0) {
		for (paf::vector<HostTransferResultItem>::iterator it = m_items.begin();
		     it != m_items.end(); ++it) {
			if (IsCanceled())
				return 1;
			if (it->flags == 0 || it->flags == 2) {
				ShowGeneralErrorDialog(*it);
			} else if (it->flags == 3) {
				gamedataLoadLocalItemInfo(it->contentId.c_str(), 5,
							  &m_itemInfo, true);
				ShowPatchErrorDialog(*it);
			} else {
				gamedataLoadHostItemInfo(it->itemType, it->contentId.c_str(),
							 hostType, &m_itemInfo);
				ShowItemErrorDialog(*it);
			}
		}
	} else {
		for (paf::vector<HostTransferResultItem>::iterator it = m_items.begin();
		     it != m_items.end(); ++it) {
			if (IsCanceled())
				return 1;
			if (it->flags == 0 || it->flags == 2) {
				ShowGeneralErrorDialog(*it);
			} else if (it->flags == 3) {
				gamedataLoadLocalItemInfo(it->contentId.c_str(), 5,
							  &m_itemInfo, true);
				ShowPatchErrorDialog(*it);
			} else {
				if (m_category == 9)
					gamedataLoadVmcItemInfo((void *)m_titleId.c_str(),
								it->contentId.c_str(), &m_itemInfo);
				else
					gamedataLoadLocalItemInfo(it->contentId.c_str(), hostType,
								  &m_itemInfo, false);
				ShowItemErrorDialog(*it);
			}
		}
	}

	if (IsCanceled())
		return 1;

	paf::thread::RMutex::main_thread_mutex.Lock();
	if (waitDlg >= 0)
		SceCommonGuiDialog_BC311DC0(waitDlg);
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return 0;
}

void HostTransferExecJob2::Finish(int result)
{
	if (result != 1 && IsCanceled())
		result = 1;

	if (m_callback != NULL)
		m_callback(result, m_userData);
}

void HostTransferExecJob2::OnSummaryDialogClose(SceInt32 dialogId, SceInt32 button,
						void *userData)
{
	(void)button;
	SceCommonGuiDialog_BC311DC0(dialogId);
	static_cast<HostTransferExecJob2 *>(userData)->m_waitingDialog = false;
}

/* -------------------------------------------------------------------------
 * PlusTransferExecJob ("Job_ShowCopyErrorsCloud")
 * ------------------------------------------------------------------------- */

PlusTransferExecJob::PlusTransferExecJob(DoneCallback cb, int32_t category,
					 const paf::vector<PlusOverwriteItem> *items,
					 void *userData)
	: paf::job::JobItem("Job_ShowCopyErrorsCloud", NULL),
	  m_callback(cb),
	  m_category(category),
	  m_items(*items),
	  m_userData(userData),
	  m_itemInfo(),
	  m_waitingDialog(false),
	  m_dialogId(-1),
	  m_hasAuthError(false)
{
}

int32_t PlusTransferExecJob::ShowItemErrorDialog(PlusOverwriteItem item)
{
	m_waitingDialog = true;
	paf::thread::RMutex::main_thread_mutex.Lock();

	paf::IDParam msgId;
	bool useSysError = false;

	switch (item.flags) {
	case static_cast<int32_t>(0x801048CAu):
	case static_cast<int32_t>(0x801048D0u):
	case static_cast<int32_t>(0x801048D9u):
		msgId.SetIDHash(0xC8FAD0B6u);
		break;
	case static_cast<int32_t>(0x801048CBu):
		msgId.SetIDHash(0x707820D3u);
		break;
	case static_cast<int32_t>(0x8010481Cu):
	case static_cast<int32_t>(0x801048CCu):
		msgId.SetIDHash(0x534A58C1u);
		break;
	case static_cast<int32_t>(0x801048CDu):
		msgId.SetIDHash(0x939814FAu);
		break;
	case static_cast<int32_t>(0x801048CEu):
	case static_cast<int32_t>(0x801048CFu):
		break;
	case static_cast<int32_t>(0x801048D7u):
		useSysError = true;
		break;
	case static_cast<int32_t>(0x801048DAu):
		msgId.SetIDHash(0x98F0A155u);
		break;
	case static_cast<int32_t>(0x801048DBu):
		msgId.SetIDHash(0xD468FF24u);
		break;
	case static_cast<int32_t>(0x801048D4u):
		m_hasAuthError = true;
		msgId.SetIDHash(0x9997ED01u);
		useSysError = true;
		break;
	default:
		msgId.SetIDHash(0x9997ED01u);
		useSysError = true;
		break;
	}

	char *titleBuf = const_cast<char *>(m_itemInfo.title.c_str());
	for (size_t i = 0; titleBuf[i] != '\0'; ++i) {
		if (titleBuf[i] == '\n')
			titleBuf[i] = ' ';
	}

	paf::wstring titleText;
	paf::common::Utf8ToUtf16(paf::string(m_itemInfo.title.c_str()), &titleText, 0);

	ItemErrorDialogParam param;
	param.resourcePlugin = g_plugin;
	param.title = titleText;

	if (useSysError) {
		paf::wstring errText;
		CommonGuiMessageDialogParam errParam;
		errParam.type = item.flags;
		paf::wstring errCodeStr;
		SceCommonGuiDialog_6FF8219B(&errParam, &errText, &errCodeStr);
		errText.append(L"\n");
		errText.append(errCodeStr);

		param.header = g_plugin->GetString(paf::IDParam(0xDA61CA71u));
		param.message = errText;
	} else {
		param.header = g_plugin->GetString(paf::IDParam(0xDA61CA71u));
		if (item.flags == static_cast<int32_t>(0x801048CEu)) {
			paf::wstring sizeStr = gamedataFormatByteSize(item.size);
			const wchar_t *fmt = g_plugin->GetString(paf::IDParam(0xE4F4362Fu));
			param.message = shellFormatText(fmt, sizeStr.c_str(), L"", L"", L"", L"",
							L"", L"", L"", L"", L"");
		} else if (item.flags == static_cast<int32_t>(0x801048CFu)) {
			paf::wstring sizeStr = gamedataFormatByteSize(item.size);
			const wchar_t *fmt = g_plugin->GetString(paf::IDParam(0x3BABF33Cu));
			param.message = shellFormatText(fmt, sizeStr.c_str(), L"", L"", L"", L"",
							L"", L"", L"", L"", L"");
		} else {
			param.message = g_plugin->GetString(msgId);
		}
	}

	if (m_itemInfo.icon.get() != NULL) {
		param.icon = m_itemInfo.icon;
	} else {
		param.icon = g_plugin->GetTexture(paf::IDParam(0x414FAC00u));
	}

	param.handler = new ShowCopyErrorsCloudHandler(this);
	if (m_category == 4 || m_category == 13 || m_category == 14 ||
	    m_category == 10 || m_category == 3 || m_category == 11) {
		param.contentType = 1;
	} else if (m_category == 9) {
		param.contentType = 4;
	} else {
		param.contentType = 2;
	}

	m_dialogId = gamedataOpenItemErrorDialog(&param, gamedataIsHostMediaType(m_category));
	paf::thread::RMutex::main_thread_mutex.Unlock();

	while (m_waitingDialog) {
		if (IsCanceled()) {
			if (m_dialogId >= 0) {
				paf::thread::RMutex::main_thread_mutex.Lock();
				SceCommonGuiDialog_BC311DC0(m_dialogId);
				paf::thread::RMutex::main_thread_mutex.Unlock();
				m_dialogId = -1;
			}
			break;
		}
		paf::thread::Sleep(16);
	}

	return 0;
}

void PlusTransferExecJob::ShowSummaryDialog()
{
	m_waitingDialog = true;
	paf::IDParam msgId(0x9997ED01u);
	if (m_category == 12)
		msgId.SetIDHash(0x5BD3BA98u);

	paf::thread::RMutex::main_thread_mutex.Lock();
	paf::wstring text(g_plugin->GetString(msgId));
	paf::wstring heading;
	m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, heading, text,
						 &SceCommonGuiDialog_AF75CA6D,
						 OnSummaryDialogClose, this);
	paf::thread::RMutex::main_thread_mutex.Unlock();

	if (m_dialogId >= 0) {
		while (m_waitingDialog) {
			if (IsCanceled()) {
				if (m_dialogId >= 0) {
					paf::thread::RMutex::main_thread_mutex.Lock();
					SceCommonGuiDialog_BC311DC0(m_dialogId);
					paf::thread::RMutex::main_thread_mutex.Unlock();
					m_dialogId = -1;
				}
				break;
			}
			paf::thread::Sleep(16);
		}
	}
}

int32_t PlusTransferExecJob::Run()
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	paf::wstring waitText(g_plugin->GetString(paf::IDParam(0x632B6733u)));
	paf::wstring emptyHeading;
	int32_t waitDlg = SceCommonGuiDialog_FA31832E(g_plugin, emptyHeading, waitText,
						      &SceCommonGuiDialog_2A68B4A4, 0);
	paf::thread::RMutex::main_thread_mutex.Unlock();

	GameDataItemInfo dummyInfo;
	sce_paf_memset(&dummyInfo, 0, sizeof(dummyInfo));

	int32_t localCat = 4;
	if (m_category == 11 || m_category == 12)
		localCat = 12;
	else if (m_category == 3)
		localCat = 11;

	ShowSummaryDialog();
	if (IsCanceled())
		return 0;

	int32_t res = 0;
	if (gamedataGetHostDirection() != 0) {
		for (paf::vector<PlusOverwriteItem>::iterator it = m_items.begin();
		     it != m_items.end(); ++it) {
			gamedataLoadLocalItemInfo(it->contentId.c_str(), localCat,
						  &m_itemInfo, false);
			res = ShowItemErrorDialog(*it);
		}
	} else {
		for (paf::vector<PlusOverwriteItem>::iterator it = m_items.begin();
		     it != m_items.end(); ++it) {
			paf::string iconPath;
			paf::OpenUrl openUrl;
			openUrl.RegisterOpenFunc(paf::LocalFile::OpenUrl);
			plusDownloadIconToCache(it->contentId.c_str(), iconPath, this, NULL);

			SceInt32 openErr = 0;
			paf::common::SharedPtr<paf::File> file =
				openUrl.Open(iconPath.c_str(), 1, 0, &openErr);

			paf::graph::Surface::LoadOption loadOpt;
			loadOpt.decode_heap = g_plugin->m_private_heap;
			loadOpt.data_load_heap = loadOpt.decode_heap;
			loadOpt.direct_load = true;
			loadOpt.extra_flag = true;

			int32_t iconType = 0;
			if (m_category == 15 || m_category == 14 || m_category == 13)
				iconType = 2;
			else if (m_category == 5 || m_category == 7 || m_category == 6)
				iconType = 1;
			gamedataSetupIconLoadOption(iconType, &loadOpt);

			m_itemInfo.icon = paf::graph::Surface::Load(g_plugin->m_surface_pool, file,
								    &loadOpt);

			SceNpUbsSaveDataEntry entry;
			if (plusFindServerListEntry(it->contentId.c_str(), &entry, NULL) >= 0)
				m_itemInfo.title = paf::string(entry.info.title);
			else
				m_itemInfo.title = paf::string("");

			res = ShowItemErrorDialog(*it);
		}
	}

	paf::thread::RMutex::main_thread_mutex.Lock();
	if (waitDlg >= 0)
		SceCommonGuiDialog_BC311DC0(waitDlg);
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return res;
}

void PlusTransferExecJob::Finish(int result)
{
	if (m_hasAuthError)
		result = static_cast<int32_t>(0x801048D4u);

	if (m_callback != NULL)
		m_callback(result, m_userData);
}

void PlusTransferExecJob::OnSummaryDialogClose(SceInt32 dialogId, SceInt32 button,
					       void *userData)
{
	(void)button;
	SceCommonGuiDialog_BC311DC0(dialogId);
	static_cast<PlusTransferExecJob *>(userData)->m_waitingDialog = false;
}
