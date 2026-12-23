/*
 * IDU settings plugin — HTTP content list fetch job (0x8104f678..0x81051e40 CEX).
 */
#include "idu_get_list_job.h"
#include "idu_download_job.h"
#include <std/stdlib.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/list>
#include <std/algorithm>
#include <plugin.h>
#include <thread/thread.h>
#include <common/string_util.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <widget/w_text.h>
#include <widget/w_button.h>
#include <widget/w_scene.h>
#include <ui_manager.h>
#include <generic_page/element.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

extern "C" {
extern const char *SceSystemSettingsCore_0277BC7A(void);
extern int SceAppSettings_5FD4997E(Element *elem, const char *key, const char *val);
}

#define RCO_ID_MSG_WAIT                  0x632B6733u
#define RCO_ID_MSG_INCORRECT_INFO        0xA5068602u
#define RCO_ID_MSG_LIST_TOO_LARGE        0x49D945FFu
#define RCO_ID_MSG_NO_CONTENT_ITEMS      0x86A8C1ABu
#define RCO_ID_LIST_VIEW                 0x90531F74u

namespace {

class IduBackOnCloseHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
		UIManager::backToPage(NULL, false);
	}
};

class IduGetListCancelHandler : public CommonGuiDialogHandler {
public:
	explicit IduGetListCancelHandler(IduGetListJob *job)
		: m_job(job)
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)dialogId;
		if (button == 3) {
			m_job->Cancel();
			paf::HttpFile *httpFile = m_job->GetHttpFile();
			if (httpFile != NULL)
				httpFile->Abort();
		}
	}

private:
	IduGetListJob *m_job;
};

} /* namespace */

/* 0x8104f678 */
IduGetListJob::IduGetListJob(paf::vector<paf::string> *urlList, const paf::string &url,
			     SceInt32 *outIsHtml)
	: paf::job::JobItem("SceSettingsIduGetListJob", NULL),
	  m_dialogId(-1),
	  m_urlList(urlList),
	  m_url(url),
	  m_outIsHtml(outIsHtml),
	  m_httpFile(NULL)
{
	m_httpFile = new paf::HttpFile();
}

/* 0x8104f6dc / 0x8104f71e */
IduGetListJob::~IduGetListJob()
{
	if (m_httpFile != NULL)
		delete m_httpFile;
}

/* 0x8104f766 */
void IduGetListJob::AddUrl(const paf::string &entryUrl)
{
	paf::string fullUrl;
	if (entryUrl.find("http://") == 0 || entryUrl.find("https://") == 0) {
		fullUrl = entryUrl;
	} else {
		paf::string::size_type pos = m_url.rfind("/", paf::string::npos, sce_paf_strlen("/"));
		fullUrl = m_url.substr(0, pos + 1) + entryUrl;
	}

	paf::vector<paf::string>::iterator it = m_urlList->begin();
	for (; it != m_urlList->end(); ++it) {
		if (*it == fullUrl)
			break;
	}
	if (it == m_urlList->end())
		m_urlList->push_back(fullUrl);
}

/* 0x8104fa20 */
SceInt32 IduGetListJob::Run()
{
	paf::thread::SyncCall::main_thread_synccall.Call(ShowWaitDialog, this);

	paf::HttpFile::OpenArg openArg;
	openArg.ParseUrl(m_url.c_str());
	SceInt32 ret = m_httpFile->Open(&openArg);
	if (IsCanceled())
		return 1;
	if (ret != 0)
		return ret;

	SceUInt16 statusCode = 0;
	m_httpFile->GetResponseCode(statusCode);
	if (statusCode != 200)
		return statusCode;

	paf::string contentType;
	m_httpFile->GetResponseHeader("Content-Type", contentType);
	if (contentType.find("text/html") == 0) {
		*m_outIsHtml = 1;
	} else if (contentType == "text/plain") {
		*m_outIsHtml = 0;
	} else {
		const char *ext = sce_paf_strrchr(m_url.c_str(), '.');
		if (sce_paf_strcmp(ext, ".ald") != 0 && sce_paf_strcmp(ext, ".ALD") != 0)
			return 2;
		*m_outIsHtml = 0;
	}

	SceOff fileSize = m_httpFile->GetFileSize();
	if (fileSize >= 0) {
		if (fileSize > 0x20000)
			return 3;
	} else {
		fileSize = 0x20000;
	}

	char *buf = (char *)sce_paf_malloc((SceSize)fileSize + 1);
	if (buf == NULL)
		return (SceInt32)0x80100800;

	sce_paf_memset(buf, 0, (SceSize)fileSize + 1);
	m_httpFile->Read(buf, (SceSize)fileSize + 1);
	m_httpFile->Close();
	if (IsCanceled()) {
		sce_paf_free(buf);
		return 1;
	}

	if (*m_outIsHtml != 0) {
		if (m_url[m_url.size() - 1] != '/')
			m_url += "/";

		paf::string html(buf);
		sce_paf_free(buf);

		paf::string::size_type pos = 0;
		while (1) {
			if (IsCanceled())
				return 1;

			paf::string::size_type posUpper = html.find("<A ", pos);
			paf::string::size_type posLower = html.find("<a ", pos);
			if (posUpper == paf::string::npos && posLower == paf::string::npos)
				break;

			paf::string::size_type tagPos;
			if (posUpper == paf::string::npos)
				tagPos = posLower;
			else if (posLower == paf::string::npos)
				tagPos = posUpper;
			else
				tagPos = (posUpper < posLower) ? posUpper : posLower;

			paf::string::size_type closePos = html.find(">", tagPos);

			paf::string::size_type hrefUpper = html.find("HREF=\"", tagPos);
			paf::string::size_type hrefLower = html.find("href=\"", tagPos);
			if (hrefUpper == paf::string::npos && hrefLower == paf::string::npos)
				break;

			paf::string::size_type hrefPos;
			if (hrefUpper == paf::string::npos)
				hrefPos = hrefLower;
			else if (hrefLower == paf::string::npos)
				hrefPos = hrefUpper;
			else
				hrefPos = (hrefUpper < hrefLower) ? hrefUpper : hrefLower;

			paf::string::size_type urlStart = hrefPos + 6;
			if (closePos > urlStart) {
				paf::string::size_type quotePos = html.find("\"", urlStart);
				paf::string relUrl = html.substr(urlStart, quotePos - urlStart);
				const char *ext = sce_paf_strrchr(relUrl.c_str(), '.');
				if (sce_paf_strcasecmp(ext, ".pkg") == 0 ||
				    sce_paf_strcasecmp(ext, ".MP4") == 0 ||
				    sce_paf_strcasecmp(ext, ".JPG") == 0 ||
				    sce_paf_strcasecmp(ext, ".PUP") == 0 ||
				    sce_paf_strcasecmp(ext, ".ald") == 0) {
					m_urlList->push_back(m_url + relUrl);
				}
			}
			pos = closePos;
		}
		paf::sort(m_urlList->begin(), m_urlList->end(), CompareUrls);
	} else {
		static const uint8_t s_utf8Bom[3] = { 0xEF, 0xBB, 0xBF };
		SceSize skip = (sce_paf_memcmp(buf, s_utf8Bom, 3) == 0) ? 3u : 0u;

		paf::list<paf::string> lines;
		paf::string content(buf + skip);
		paf::common::string_util::tokenize(lines, content, 0, '\n');

		SceUInt32 activeCount = iduGetBgdlActiveCount();
		bool inDataSection = false;
		while (lines.size() != 0) {
			paf::string &line = lines.front();
			paf::string::size_type cr = line.find("\r");
			if (cr != paf::string::npos)
				line.erase(cr, paf::string::npos);

			if (line == "--data--" || line == "--bgimage--") {
				inDataSection = true;
			} else if (!inDataSection) {
				const char *comma = sce_paf_strchr(line.c_str(), ',');
				if (comma != NULL) {
					const char *pkgUrl = comma + 1;
					const char *ext = sce_paf_strrchr(line.c_str(), '.');
					if (sce_paf_strcasecmp(ext, ".pkg") == 0) {
						paf::string entry(pkgUrl);
						AddUrl(entry);
					}
				}
				lines.pop_front();
				if (m_urlList->size() + activeCount > 32)
					ret = 4;
				continue;
			}

			const char *ext = sce_paf_strrchr(line.c_str(), '.');
			if (sce_paf_strcasecmp(ext, ".MP4") == 0 ||
			    sce_paf_strcasecmp(ext, ".JPG") == 0 ||
			    sce_paf_strcasecmp(ext, ".PUP") == 0) {
				paf::string entry(line);
				AddUrl(entry);
			}

			lines.pop_front();
			if (m_urlList->size() + activeCount > 32)
				ret = 4;
		}

		if (ret == 0) {
			paf::Dir::Create("ux0:shell", 7);
			paf::common::SharedPtr<paf::File> localFile =
				paf::LocalFile::Open("ux0:shell/applayout.ald", 0x10602u, 6, &ret);
			if (ret == 0) {
				localFile->Write(buf, (SceSize)fileSize);
				localFile->Close();
			}
		}
		sce_paf_free(buf);
	}

	return ret;
}

/* 0x81050ebe */
void IduGetListJob::Finish(SceInt32 result)
{
	SceCommonGuiDialog_BC311DC0(m_dialogId);
	paf::Plugin *plugin = paf::Plugin::Find("idu_settings_plugin");

	if (result < 0) {
		CommonGuiMessageDialogParam param(result);
		SceCommonGuiDialog_A6422883(plugin, &param, new IduBackOnCloseHandler(), NULL);
		return;
	}

	switch (result) {
	case 1:
		UIManager::backToPage(NULL, false);
		return;
	case 2: {
		CommonGuiLayoutDialogParam param;
		param.text = plugin->GetString(paf::IDParam(RCO_ID_MSG_INCORRECT_INFO));
		param.handler = new IduBackOnCloseHandler();
		SceCommonGuiDialog_CCFCD9A6(&param);
		return;
	}
	case 3: {
		CommonGuiLayoutDialogParam param;
		param.text = plugin->GetString(paf::IDParam(RCO_ID_MSG_LIST_TOO_LARGE));
		param.handler = new IduBackOnCloseHandler();
		SceCommonGuiDialog_CCFCD9A6(&param);
		return;
	}
	case 4: {
		CommonGuiLayoutDialogParam param;
		param.text = L"Too many contents.";
		param.handler = new IduBackOnCloseHandler();
		SceCommonGuiDialog_CCFCD9A6(&param);
		return;
	}
	default:
		break;
	}

	if (result > 0) {
		CommonGuiLayoutDialogParam param;
		param.text = plugin->GetString(paf::IDParam(RCO_ID_MSG_INCORRECT_INFO));
		wchar_t codeBuf[8];
		sce_paf_memset(codeBuf, 0, sizeof(codeBuf));
		sce_paf_swprintf(codeBuf, 7, L"\n(%3d)", result);
		param.text.append(codeBuf);
		param.handler = new IduBackOnCloseHandler();
		SceCommonGuiDialog_CCFCD9A6(&param);
		return;
	}

	if (m_urlList->size() != 0) {
		SceInt32 index = 0;
		for (paf::vector<paf::string>::iterator it = m_urlList->begin();
		     it != m_urlList->end(); ++it) {
			const char *name = sce_paf_strrchr(it->c_str(), '/') + 1;
			const char *ext = sce_paf_strrchr(name, '.');
			const char *icon = NULL;
			if (sce_paf_strcasecmp(ext, ".pkg") == 0)
				icon = "tex_game";
			else if (sce_paf_strcasecmp(ext, ".MP4") == 0)
				icon = "tex_video";
			else if (sce_paf_strcasecmp(ext, ".JPG") == 0)
				icon = "tex_photo";
			else if (sce_paf_strcasecmp(ext, ".PUP") == 0)
				icon = "tex_updater";
			else if (sce_paf_strcasecmp(ext, ".ald") == 0)
				icon = "tex_spanner";
			else
				continue;

			char idBuf[16];
			sce_paf_snprintf(idBuf, sizeof(idBuf), "idu_pkg_%d", index++);
			idBuf[15] = '\0';

			ButtonElement *elem = new ButtonElement(true);
			SceAppSettings_5FD4997E(elem, "id", idBuf);
			SceAppSettings_5FD4997E(elem, "title", name);
			SceAppSettings_5FD4997E(elem, "icon", icon);
			UIManager::addElement(NULL, elem);
		}
		return;
	}

	const char *pageId = SceSystemSettingsCore_0277BC7A();
	paf::ui::Scene *pageRoot = plugin->PageRoot(paf::IDParam(pageId));
	paf::ui::Widget *listView = pageRoot->FindChild(paf::IDParam(RCO_ID_LIST_VIEW), 0);
	paf::ui::Widget *noItem = plugin->CreateWidget(
		listView, paf::ui::Text::TypeName(), paf::IDParam("no_item"), paf::IDParam());
	if (noItem != NULL && noItem->IsInherit(paf::ui::Text::TypeName())) {
		paf::ui::Text *text = (paf::ui::Text *)noItem;
		text->SetAnchor(text->m_anchor_x, 2, text->m_anchor_z, NULL);
		text->SetAlign(text->m_align_x, 4, text->m_align_z, NULL);
		paf::math::v4 pos(0.0f, -168.0f, 0.0f, 0.0f);
		text->SetPos(pos);
		text->SetAdjust(2);
		text->SetAdjustY(2);
		paf::math::v4 color(1.0f, 1.0f, 1.0f, 1.0f);
		text->SetColor(color);
		paf::wstring msg(plugin->GetString(paf::IDParam(RCO_ID_MSG_NO_CONTENT_ITEMS)));
		text->SetString(msg);
	}

	paf::ui::Widget *execChild = pageRoot->FindChild(paf::IDParam("download_footer_exec"), 0);
	if (execChild != NULL) {
		paf::ui::Widget *execW = pageRoot->FindChild(paf::IDParam("download_footer_exec"), 0);
		if (execW->IsInherit(paf::ui::Button::TypeName())) {
			paf::ui::Button *execBtn = (paf::ui::Button *)pageRoot->FindChild(
				paf::IDParam("download_footer_exec"), 0);
			if (execBtn != NULL)
				execBtn->Disable(false);
		}
	}
}

/* 0x81051b50 */
SceInt32 IduGetListJob::ShowWaitDialog(void *arg)
{
	IduGetListJob *self = (IduGetListJob *)arg;
	CommonGuiLayoutDialogParam param;
	paf::Plugin *plugin = paf::Plugin::Find("idu_settings_plugin");
	param.resourcePlugin = plugin;
	param.text = plugin->GetString(paf::IDParam(RCO_ID_MSG_WAIT));
	param.layout = SceCommonGuiDialog_F8B2D7E1;
	param.handler = new IduGetListCancelHandler(self);
	param.waitTransition = true;

	self->m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (self->m_dialogId < 0)
		return self->m_dialogId;
	return 0;
}

/* 0x81051d2c */
bool IduGetListJob::CompareUrls(const paf::string &a, const paf::string &b)
{
	if (a == b)
		return false;

	const char *nameA = sce_paf_strrchr(a.c_str(), '/') + 1;
	const char *nameB = sce_paf_strrchr(b.c_str(), '/') + 1;
	const char *extA = sce_paf_strrchr(nameA, '.');
	const char *extB = sce_paf_strrchr(nameB, '.');

	if (sce_paf_strcasecmp(extA, extB) == 0)
		return sce_paf_strcasecmp(nameA, nameB) < 0;

	if (sce_paf_strcasecmp(extA, ".ald") == 0)
		return true;
	if (sce_paf_strcasecmp(extB, ".ald") == 0)
		return false;
	if (sce_paf_strcasecmp(extA, ".pkg") == 0)
		return true;
	if (sce_paf_strcasecmp(extB, ".pkg") == 0)
		return false;
	if (sce_paf_strcasecmp(extA, ".mp4") == 0)
		return true;
	if (sce_paf_strcasecmp(extB, ".mp4") == 0)
		return false;
	if (sce_paf_strcasecmp(extA, ".jpg") == 0)
		return true;
	if (sce_paf_strcasecmp(extB, ".jpg") == 0)
		return false;

	return sce_paf_strcasecmp(extA, extB) < 0;
}
