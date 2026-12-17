#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <common/shared_ptr.h>
#include <datetime/datetime.h>
#include <job/job.h>
#include <timer/timer.h>
#include <widget/w_list_view.h>
#include <widget/w_list_item.h>
#include <widget/w_button_base.h>
#include <widget/w_text.h>
#include <livespace_db/lsdb_keys.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <plugins.h>

extern "C" {
void *sceClibMemset(void *dst, int ch, SceSize len);
}

int32_t plusGetErrorLogHeader(void *outHeader, uint8_t *outIoError);
int32_t plusGetErrorLogCount(uint8_t *inOutMode, uint32_t *outCount, uint8_t *outIoError);
int32_t plusGetErrorLogEntry(uint32_t index, void *outEntry, uint8_t mode, uint8_t *outIoError);

paf::string gamedataFormatDateTime(const paf::datetime::DateTime &dt);
paf::wstring gamedataFormatSizeText(uint64_t size);
void gamedataClosePluginPages(void);
void gamedataFurlSetTitleWidget(GameDataFurlManager *furl, paf::ui::Widget *widget);
void gamedataSetBackButtonRightFocus(paf::ui::Widget *widget);
void gamedataSetFocusWidget(paf::ui::Widget *widget);
void gamedataShowBusyPage(bool show);

struct ErrorLogHeader {
	char magic[4];
	uint32_t version;
	uint32_t count;
	paf::datetime::DateTime lastDate;
	uint32_t extra[8];
};

struct ErrorLogRawEntry {
	char titleId[16];
	char titleName[64];
	int32_t errorCode;
	paf::datetime::DateTime date;
	uint8_t extra[256];
};

struct ErrorLogItem {
	ErrorLogItem() : titleName(), titleId(), date(0, 0, 0, 0, 0, 0, 0) {}

	paf::string titleName;
	paf::string titleId;
	paf::datetime::DateTime date;
	int32_t errorCode;
	uint8_t extra[256];
};
typedef char ErrorLogItemSize[sizeof(ErrorLogItem) == 0x134 ? 1 : -1];

struct ErrorLogListData {
	ErrorLogListData(uint32_t maxCount, const paf::datetime::DateTime &dt)
		: count(maxCount < 100 ? maxCount : 100), lastDate(dt), items(NULL)
	{
	}

	~ErrorLogListData()
	{
		if (items != NULL) {
			delete[] items;
			items = NULL;
		}
	}

	uint32_t count;
	paf::datetime::DateTime lastDate;
	ErrorLogItem *items;
};
typedef char ErrorLogListDataSize[sizeof(ErrorLogListData) == 0x20 ? 1 : -1];

struct ErrorLogCodeMap {
	int32_t errorCode;
	const char *msgId;
};

static ErrorLogCodeMap s_errorLogCodeMap[16] = {
	{ static_cast<int32_t>(0x801048CE), "msg_history_online_storage_full" },
	{ static_cast<int32_t>(0x801048CF), "msg_mc_full" },
	{ static_cast<int32_t>(0x801048CA), "msg_error_file_corrupted" },
	{ static_cast<int32_t>(0x801048D0), "msg_error_file_corrupted" },
	{ static_cast<int32_t>(0x801048D9), "msg_error_file_corrupted" },
	{ static_cast<int32_t>(0x801048CB), "msg_saveddata_copy_not_allowed" },
	{ static_cast<int32_t>(0x801048CD), "msg_saveddata_other_player_owns" },
	{ static_cast<int32_t>(0x801048D3), "msg_online_storage_over" },
	{ static_cast<int32_t>(0x801048DB), "msg_no_gc_this_application" },
	{ static_cast<int32_t>(0x80107340), "msg_history_application_in_use" },
	{ static_cast<int32_t>(0x80104821), "msg_history_application_in_use" },
	{ static_cast<int32_t>(0x80550707), "msg_history_application_in_use" },
	{ static_cast<int32_t>(0x801048C8), "msg_history_application_in_use" },
	{ static_cast<int32_t>(0x801048CC), "msg_history_application_in_use" },
	{ static_cast<int32_t>(0x801048DE), "msg_error_wifi_connection_required_upload_over_variable" },
	{ static_cast<int32_t>(0x801048DD), "msg_error_turned_off_auto_upload_mc" }
};

class PlusBackupView {
public:
	PlusBackupView()
		: m_mode(-1),
		  m_dialogId(-1),
		  m_hasHeader(false),
		  m_closing(false)
	{
		paf::job::JobQueue::Option opt;
		opt.priority = 0x100000FB;
		opt.stackSize = 0x4000;
		opt.numThreads = 1;
		m_jobQueue = new paf::job::JobQueue("SceGameHostErrorLogView", &opt);
	}

	virtual ~PlusBackupView()
	{
		if (m_dialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(m_dialogId);
			m_dialogId = -1;
		}
	}

	static PlusBackupView *GetInstance();
	static void Close();

	void InitAndEnqueue();
	void Open(int32_t mode);
	void OnItemsLoaded(const paf::common::SharedPtr<ErrorLogListData> &data);

	static void OnGetItemsDone(int32_t result,
				   const paf::common::SharedPtr<ErrorLogListData> &data,
				   void *userData);
	static void OnDateTextLayout(int32_t eventId, paf::ui::Handler *handler,
				     paf::ui::Event *ev, void *userData);
	static void OnItemShowAnim(int32_t eventId, paf::ui::Handler *handler,
				   paf::ui::Event *ev, void *userData);
	static void OnItemButtonPressed(int32_t eventId, paf::ui::Handler *handler,
					paf::ui::Event *ev, void *userData);
	static void OnBackButtonPressed(int32_t eventId, paf::ui::Handler *handler,
					paf::ui::Event *ev, void *userData);

	int32_t m_mode;
	int32_t m_dialogId;
	paf::job::JobQueue *m_jobQueue;
	bool m_hasHeader;
	bool m_closing;
};
typedef char PlusBackupViewSize[sizeof(PlusBackupView) == 0x14 ? 1 : -1];

PlusBackupView *g_plusBackupView = NULL;

class GetErrorLogItemJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result,
				     const paf::common::SharedPtr<ErrorLogListData> &data,
				     void *userData);

	GetErrorLogItemJob(DoneCallback cb, paf::common::SharedPtr<ErrorLogListData> data,
			   void *userData)
		: paf::job::JobItem("Job_GetErrorLogItem", NULL),
		  m_callback(cb),
		  m_data(data),
		  m_userData(userData)
	{
	}

	virtual ~GetErrorLogItemJob() {}

	virtual int32_t Run()
	{
		paf::datetime::DateTime dt(0, 0, 0, 0, 0, 0, 0);
		uint8_t mode = 1;
		uint32_t totalCount = m_data->count;
		uint32_t modeCount = 0;

		if (plusGetErrorLogCount(&mode, &modeCount, 0) < 0) {
			totalCount = 0;
			m_data->items = NULL;
		} else {
			if (mode == 1)
				totalCount = modeCount;
			if (totalCount == 0) {
				m_data->items = NULL;
			} else {
				m_data->items = new ErrorLogItem[totalCount];
				if (m_data->items != NULL)
					m_data->count = totalCount;
				else
					m_data->count = 0;
			}
		}

		uint32_t outCount = 0;
		for (uint32_t i = 0; i < totalCount; ++i) {
			ErrorLogRawEntry raw;
			sceClibMemset(&raw, 0, sizeof(raw));
			if (IsCanceled())
				return 1;
			if (plusGetErrorLogEntry(i, &raw, mode, 0) >= 0) {
				if (raw.date.m_year == 0 && raw.date.m_month == 0 && raw.date.m_day == 0)
					raw.errorCode = static_cast<int32_t>(0x80104821);
				if (raw.errorCode != 0) {
					uint32_t idx = outCount++;
					if (m_data->items != NULL && idx < m_data->count) {
						m_data->items[idx].titleName.assign(
							raw.titleName,
							sce_paf_strlen(raw.titleName));
						m_data->items[idx].titleId.assign(
							raw.titleId, sce_paf_strlen(raw.titleId));
						m_data->items[idx].errorCode = raw.errorCode;
						m_data->items[idx].date = raw.date;
						sce_paf_memcpy(m_data->items[idx].extra, raw.extra,
							       sizeof(raw.extra));
					}
				}
			}
		}

		m_data->count = outCount;
		return 0;
	}

	virtual void Finish(int result)
	{
		if (IsCanceled() && result != 1)
			result = 1;
		if (m_callback != NULL) {
			paf::common::SharedPtr<ErrorLogListData> copy(m_data);
			m_callback(result, copy, m_userData);
		}
	}

private:
	DoneCallback m_callback;
	paf::common::SharedPtr<ErrorLogListData> m_data;
	void *m_userData;
};
typedef char GetErrorLogItemJobSize[sizeof(GetErrorLogItemJob) == 0x2C ? 1 : -1];

class ErrorLogItemFactory : public paf::ui::listview::ItemFactory {
public:
	ErrorLogItemFactory(paf::Plugin *plugin, PlusBackupView *view,
			    paf::common::SharedPtr<ErrorLogListData> data)
		: m_plugin(plugin), m_view(view), m_data(data)
	{
	}

	virtual ~ErrorLogItemFactory() {}

	virtual paf::ui::ListItem *Create(CreateParam &param)
	{
		if (m_plugin == NULL)
			return NULL;

		ErrorLogItem *entry = NULL;
		if (m_data->items != NULL && static_cast<uint32_t>(param.m_cell) < m_data->count)
			entry = &m_data->items[param.m_cell];

		paf::Plugin::TemplateOpenParam openParam;
		m_plugin->TemplateOpen(param.m_parent, paf::IDParam(0xC89EF6DAu), openParam);

		if (param.m_parent == NULL)
			return NULL;

		paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(
			param.m_parent->FindChild(paf::IDParam(0x1AE08A43u), 0));
		if (item == NULL)
			return NULL;

		item->SetName("");
		item->SetTextAutoScrollTarget(paf::IDParam(0xACEB896Cu));

		paf::ui::Widget *box = item->FindChild(paf::IDParam(0xD27D3DDDu), 0);
		if (box == NULL)
			return item;

		box->SetClipChildren(true);
		if (entry == NULL)
			return item;

		paf::ui::Widget *titleText = box->FindChild(paf::IDParam(0x2B568371u), 0);
		if (titleText != NULL) {
			char titleBuf[65];
			sce_paf_memset(titleBuf, 0, sizeof(titleBuf));
			sce_paf_strncpy(titleBuf, entry->titleName.c_str(), 64);
			for (char *p = sce_paf_strchr(titleBuf, '\r'); p != NULL;
			     p = sce_paf_strchr(p + 1, '\r')) {
				*p = ' ';
			}
			for (char *p = sce_paf_strchr(titleBuf, '\n'); p != NULL;
			     p = sce_paf_strchr(p + 1, '\n')) {
				*p = ' ';
			}
			paf::string titleStr(titleBuf);
			paf::wstring wTitle;
			paf::common::Utf8ToUtf16(titleStr, &wTitle, 0);
			paf::wstring wId;
			paf::common::Utf8ToUtf16(entry->titleId, &wId, 0);
			paf::wstring combined = (wId + L" ") + wTitle;
			titleText->SetString(combined);
		}

		paf::ui::Widget *dateText = box->FindChild(paf::IDParam(0x3176F76Du), 0);
		if (dateText != NULL) {
			paf::datetime::DateTime dt = entry->date;
			if (dt.m_year != 0 || dt.m_month != 0 || dt.m_day != 0) {
				paf::string dateStr = gamedataFormatDateTime(dt);
				paf::wstring wDate;
				paf::common::Utf8ToUtf16(dateStr.c_str(), &wDate, 0);
				dateText->SetString(wDate);
			}
			dateText->AddEventCallback(0x100004, PlusBackupView::OnDateTextLayout,
						   NULL);
		}

		paf::ui::Widget *msgText = item->FindChild(paf::IDParam(0xBE616560u), 0);
		if (msgText != NULL) {
			int32_t errCode = entry->errorCode;
			CommonGuiMessageDialogParam errParam(errCode);
			paf::wstring errMsg;
			paf::wstring errCodeStr;
			SceCommonGuiDialog_6FF8219B(&errParam, &errMsg, &errCodeStr);

			for (uint32_t i = 0; i < 16; ++i) {
				if (s_errorLogCodeMap[i].errorCode == errCode) {
					const char *msgId = s_errorLogCodeMap[i].msgId;
					if (msgId != NULL) {
						if (errCode ==
						    static_cast<int32_t>(0x801048DE)) {
							uint64_t reqSize = 0;
							sce_paf_memcpy(&reqSize, entry->extra,
								       sizeof(reqSize));
							paf::wstring sizeText =
								gamedataFormatByteSize(reqSize);
							const wchar_t *fmt = m_plugin->GetString(
								paf::IDParam(msgId));
							errMsg = shellFormatText(fmt,
										 sizeText.c_str());
						} else {
							const wchar_t *s = m_plugin->GetString(
								paf::IDParam(msgId));
							errMsg = (s != NULL) ? s : L"";
						}
					}
					break;
				}
			}

			paf::wstring fullMsg = errMsg + errCodeStr;
			msgText->SetString(fullMsg);
		}

		paf::ui::Widget *btn = item->FindChild(paf::IDParam(0xACEB896Cu), 0);
		if (btn != NULL) {
			btn->Hide(0.0f, 0.0f);
			btn->AddEventCallback(0x100004, PlusBackupView::OnItemShowAnim, NULL);
			btn->AddEventCallback(0x10000008, PlusBackupView::OnItemButtonPressed,
					      NULL);
			static_cast<paf::ui::ButtonBase *>(btn)->EnableLongPressTextAutoScroll(500);
		}

		return item;
	}

private:
	paf::Plugin *m_plugin;
	PlusBackupView *m_view;
	paf::common::SharedPtr<ErrorLogListData> m_data;
};
typedef char ErrorLogItemFactorySize[sizeof(ErrorLogItemFactory) == 0x14 ? 1 : -1];

PlusBackupView *PlusBackupView::GetInstance()
{
	if (g_plusBackupView == NULL)
		g_plusBackupView = new PlusBackupView();
	return g_plusBackupView;
}

void PlusBackupView::Close()
{
	if (g_plusBackupView == NULL)
		return;
	if (g_plusBackupView->m_jobQueue != NULL) {
		g_plusBackupView->m_jobQueue->WaitEmpty();
		delete g_plusBackupView->m_jobQueue;
		g_plusBackupView->m_jobQueue = NULL;
	}
	delete g_plusBackupView;
	g_plusBackupView = NULL;
}

void PlusBackupView::InitAndEnqueue()
{
	paf::datetime::DateTime dt(0, 0, 0, 0, 0, 0, 0);
	ErrorLogHeader hdr;
	sce_paf_memset(&hdr, 0, sizeof(hdr));
	int32_t ret = plusGetErrorLogHeader(&hdr, 0);
	if (ret != 0)
		hdr.count = 0;
	else
		m_hasHeader = true;

	GameDataFurlManager *furl = g_furlMgr;
	if (furl->page != NULL) {
		paf::ui::Widget *lv = furl->page->FindChild(paf::IDParam(0x8753926Cu), 0);
		if (lv != NULL) {
			paf::math::v4 color(1.0f, 1.0f, 1.0f, 0.0f);
			lv->SetColor(color, NULL, 0, 0x10001, 0.0f, NULL, NULL);
			lv->Hide(0.0f, 0.0f);
		}
	}

	if (hdr.count == 0 && furl->page != NULL) {
		paf::ui::Widget *statusText =
			furl->page->FindChild(paf::IDParam(0x9509DEBDu), 0);
		if (statusText != NULL) {
			const wchar_t *baseStr =
				furl->plugin->GetString(paf::IDParam(0x3D12ADF2u));
			paf::wstring msg(baseStr != NULL ? baseStr : L"");
			if (ret < 0) {
				if (ret != static_cast<int32_t>(0x801048DC)) {
					paf::wstring errCodeStr;
					CommonGuiMessageDialogParam errParam(ret);
					SceCommonGuiDialog_6FF8219B(&errParam, NULL, &errCodeStr);
					if (!errCodeStr.empty())
						msg.append(paf::wstring(L" ") + errCodeStr);
				}
			} else {
				paf::string dateStr = gamedataFormatDateTime(dt);
				paf::wstring wDate;
				paf::common::Utf8ToUtf16(dateStr.c_str(), &wDate, 0);
				if (!wDate.empty())
					msg.append((paf::wstring(L" (") + wDate) + L")");
			}
			statusText->SetString(msg);
		}
	}

	paf::Plugin::PageOpenParam pageParam;
	pageParam.overwrite_draw_priority = 99;
	pageParam.fade = true;
	paf::ui::Widget *backPage =
		g_plugin->PageOpen(paf::IDParam(0x5FC861D1u), pageParam);
	if (backPage != NULL) {
		paf::ui::Widget *backBtn =
			backPage->FindChild(paf::IDParam(0xA5E6544Eu), 0);
		if (backBtn != NULL) {
			backBtn->AddEventCallback(0x10000008, OnBackButtonPressed, this);
		}
	}

	paf::common::SharedPtr<ErrorLogListData> data(new ErrorLogListData(hdr.count, dt));
	if (data.get() != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new GetErrorLogItemJob(OnGetItemsDone, data, this));
		if (job.get() != NULL)
			m_jobQueue->Enqueue(job);
	}
}

void PlusBackupView::Open(int32_t mode)
{
	m_mode = mode;
	InitAndEnqueue();
	GameDataFurlManager *furl = g_furlMgr;
	if (furl->page != NULL) {
		paf::ui::Widget *titleWidget =
			furl->page->FindChild(paf::IDParam(0x028C8B3Bu), 0);
		if (titleWidget != NULL)
			gamedataFurlSetTitleWidget(furl, titleWidget);
	}
}

void PlusBackupView::OnItemsLoaded(const paf::common::SharedPtr<ErrorLogListData> &data)
{
	uint32_t count = data->count;
	GameDataFurlManager *furl = g_furlMgr;

	if (count != 0) {
		if (furl->page != NULL) {
			paf::ui::Widget *statusText =
				furl->page->FindChild(paf::IDParam(0x9509DEBDu), 0);
			if (statusText != NULL) {
				const wchar_t *s =
					furl->plugin->GetString(paf::IDParam(0xCCA77B2Eu));
				paf::wstring ws(s != NULL ? s : L"");
				statusText->SetString(ws);
			}
		}

		if (furl->page != NULL) {
			paf::ui::ListView *lv = static_cast<paf::ui::ListView *>(
				furl->page->FindChild(paf::IDParam(0x8753926Cu), 0));
			if (lv != NULL) {
				lv->SetItemFactory(
					new ErrorLogItemFactory(furl->plugin, this, data));
				lv->InsertSegment(0, 1);
				lv->SetSegmentLayoutType(0, paf::ui::ListView::LAYOUT_TYPE_LIST);
				paf::math::v4 cellSize(880.0f, 90.0f, 0.0f, 0.0f);
				lv->SetCellSizeDefault(0, cellSize);
				lv->InsertCell(0, 0, count);
				lv->Show(0xFF, NULL, NULL, 0.0f);
				gamedataSetBackButtonRightFocus(lv);
				gamedataSetFocusWidget(lv);
			}
		}
	} else if (m_hasHeader && furl->page != NULL) {
		paf::ui::Widget *statusText =
			furl->page->FindChild(paf::IDParam(0x9509DEBDu), 0);
		if (statusText != NULL) {
			const wchar_t *baseStr =
				furl->plugin->GetString(paf::IDParam(0x3D12ADF2u));
			paf::wstring msg(baseStr != NULL ? baseStr : L"");
			paf::datetime::DateTime dt = data->lastDate;
			paf::string dateStr = gamedataFormatDateTime(dt);
			paf::wstring wDate;
			paf::common::Utf8ToUtf16(dateStr.c_str(), &wDate, 0);
			msg.append((paf::wstring(L" (") + wDate) + L")");
			statusText->SetString(msg);
		}
	}

	gamedataShowBusyPage(false);
}

void PlusBackupView::OnGetItemsDone(int32_t result,
				    const paf::common::SharedPtr<ErrorLogListData> &data,
				    void *userData)
{
	if (userData == NULL || result < 0 || result == 1)
		gamedataClosePluginPages();
	else
		static_cast<PlusBackupView *>(userData)->OnItemsLoaded(data);
}

void PlusBackupView::OnDateTextLayout(int32_t eventId, paf::ui::Handler *handler,
				      paf::ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)ev;
	(void)userData;
	if (handler == NULL)
		return;
	handler->DeleteEventCallback(0x100004, NULL, NULL);
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(handler);
	paf::ui::Widget *parent = w->m_parent;
	if (parent == NULL)
		return;
	paf::ui::Widget *titleText = parent->FindChild(paf::IDParam(0x2B568371u), 0);
	if (titleText == NULL)
		return;
	paf::math::v4 dateSize = *w->GetSize(0);
	paf::math::v4 titleSize = *titleText->GetSize(0);
	titleSize.set_x(732.0f - dateSize.extract_x());
	titleText->SetSize(titleSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
}

void PlusBackupView::OnItemShowAnim(int32_t eventId, paf::ui::Handler *handler,
				    paf::ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)ev;
	(void)userData;
	if (handler == NULL)
		return;
	handler->DeleteEventCallback(0x100004, NULL, NULL);
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(handler);
	w->Show(0xff, new paf::Timer(100.0f), NULL, 0.0f);
}

void PlusBackupView::OnItemButtonPressed(int32_t eventId, paf::ui::Handler *handler,
					 paf::ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	(void)userData;
}

void PlusBackupView::OnBackButtonPressed(int32_t eventId, paf::ui::Handler *handler,
					 paf::ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	PlusBackupView *self = static_cast<PlusBackupView *>(userData);
	if (self == NULL || self->m_closing)
		return;
	self->m_closing = true;
	if (self->m_jobQueue != NULL && self->m_jobQueue->NumItems() != 0)
		self->m_jobQueue->CancelAllItems();
	else
		gamedataClosePluginPages();
}
