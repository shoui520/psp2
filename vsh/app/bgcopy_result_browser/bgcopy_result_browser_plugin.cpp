/*
 * SceBgCopyResultBrowser plugin UI: loads the BGCP error log on a background JobQueue, opens a
 * CommonGuiDialog layout dialog listing the failed entries with formatted error codes, and shuts
 * down the framework when the dialog closes or loading fails.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <framework.h>
#include <plugin.h>
#include <file/localfile.h>
#include <job/job.h>
#include <common/char_encoding.h>
#include <common/shared_ptr.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <std/string>
#include <std/string.h>
#include <std/vector>
#define COMMON_GUI_DIALOG_DIRECT_BASE_INIT
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#define LSDB_KEYS_DIRECT
#include "../shell/src/livespace_db/lsdb_keys.h"
#include "bgcopy_result_browser.h"

extern "C" {
int sceAppMgrGetAppParam(char *param);
}

using namespace paf;

namespace {

enum {
	BGCOPY_ERROR_EMPTY = (int)0x80109500,
	BGCOPY_ERROR_IO = (int)0x80109501,
	BGCOPY_ERROR_FORMAT = (int)0x80109502,
	BGCOPY_LOG_VERSION = 1,
	BGCOPY_HEADER_SIZE = 128,
	BGCOPY_RECORD_SIZE = 256,
	BGCOPY_DIALOG_PRIORITY = 45,
	BGCOPY_JOB_PRIORITY = 0x100000FB,
	BGCOPY_JOB_STACK_SIZE = 0x4000,

	RES_DIALOG_PAGE_0 = 0x3A918C2C,
	RES_DIALOG_PAGE_1 = 0x438C7285,
	RES_DIALOG_PAGE_2 = 0xFEEF6233,
	RES_WIDGET_TITLE = 0xD0791765,
	RES_STRING_TITLE = 0xB77A0E97,
	RES_WIDGET_LIST_VIEW = 0xD635CD6F,
	RES_TEMPLATE_ITEM = 0x0B5E8E16,
	RES_WIDGET_LIST_ITEM = 0xC5D9DED2,
	RES_WIDGET_ITEM_BOX = 0x18CBFA5A,
	RES_WIDGET_ITEM_NAME = 0x6D5477CE,
	RES_WIDGET_ITEM_ERROR = 0x9B75B615
};

struct BgCopyLogHeader {
	char magic[4];
	uint32_t version;
	uint32_t reserved[3];
	uint32_t count;
	uint8_t padding[104];
};

struct BgCopyLogRecord {
	uint8_t header[64];
	char name[128];
	uint8_t reserved[32];
	int32_t errorCode;
	uint8_t trailer[28];
};

struct BgCopyErrorEntry {
	char name[128];
	int32_t errorCode;
};

class BgCopyResultBrowserView;

/*
 * The name is converted through two inline helpers, a call of paf::common::Utf8ToUtf16 with the
 * string to fill first and the converted string returned by value (out of line in Sony's -O0
 * build at 0x81002B1C and 0x81002B34; names ours).
 */
inline int Utf8ToUtf16Into(wstring *dst, const string &src, int flags)
{
	return common::Utf8ToUtf16(src, dst, flags);
}

inline wstring Utf8ToUtf16String(const string &src, int flags)
{
	wstring dst;

	Utf8ToUtf16Into(&dst, src, flags);
	return dst;
}

typedef void (*BgCopyLogLoadedCallback)(int32_t result, BgCopyResultBrowserView *view);

class GetBdglErrorLogJob : public job::JobItem {
public:
	GetBdglErrorLogJob(Plugin *plugin, BgCopyLogLoadedCallback callback,
			   BgCopyResultBrowserView *owner);
	virtual ~GetBdglErrorLogJob();
	virtual int Run();
	virtual void Finish(int result);

private:
	BgCopyResultBrowserView *m_owner;
	Plugin *m_plugin;
	BgCopyLogLoadedCallback m_callback;
};

/*
 * Sony's handler sits on an abstract class of its own between it and CommonGuiDialogHandler (the
 * binary carries a second vtable with the pure operator(), and constructor and destructor chains
 * through it); its name is not known.
 */
class BgCopyDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~BgCopyDialogHandler()
	{
	}
};

class BgCopyResultDialogHandler : public BgCopyDialogHandler {
public:
	BgCopyResultDialogHandler(BgCopyResultBrowserView *owner)
		: m_owner(owner)
	{
	}

	virtual ~BgCopyResultDialogHandler()
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
		Framework *fw = Framework::Instance();
		if (fw != NULL)
			fw->RequestShutdown();
	}

private:
	BgCopyResultBrowserView *m_owner;
};

class BgCopyErrorListFactory : public ui::listview::ItemFactory {
public:
	BgCopyErrorListFactory(BgCopyResultBrowserView *owner);
	virtual ui::ListItem *Create(CreateParam &param);

private:
	BgCopyResultBrowserView *m_owner;
};

class BgCopyResultBrowserView {
public:
	BgCopyResultBrowserView(Plugin *plugin);
	~BgCopyResultBrowserView();

	static BgCopyResultBrowserView *Create(Plugin *plugin);
	static void Destroy();
	static void OnLogLoaded(int32_t result, BgCopyResultBrowserView *view);

	Plugin *m_plugin;
	vector<BgCopyErrorEntry> m_entries;
	int32_t m_dialogId;
	int32_t m_entryCount;
	job::JobQueue *m_jobQueue;
};

BgCopyResultBrowserView *g_view;

GetBdglErrorLogJob::GetBdglErrorLogJob(Plugin *plugin, BgCopyLogLoadedCallback callback,
				       BgCopyResultBrowserView *owner)
	: job::JobItem("Sce_Job_GetBdglErrorLog", NULL),
	  m_owner(owner),
	  m_plugin(plugin),
	  m_callback(callback)
{
}

GetBdglErrorLogJob::~GetBdglErrorLogJob()
{
}

int GetBdglErrorLogJob::Run()
{
	int32_t err = 0;
	common::SharedPtr<File> file;
	char param[1024] = { 0 };
	int32_t validCount = 0;
	BgCopyResultBrowserView *owner = m_owner;

	err = sceAppMgrGetAppParam(param);
	if (err != 0)
		return err;

	param[sizeof(param) - 1] = '\0';
	string path(param);
	if (LocalFile::Exists(path.c_str()) == 1) {
		file = LocalFile::Open(path.c_str(), 3, 6, &err);
		if (err < 0 && err != (int32_t)0x80010011)
			return err;
		if (!file) {
			err = BGCOPY_ERROR_IO;
			return err;
		}

		BgCopyLogHeader header;
		sce_paf_memset(&header, 0, sizeof(header));
		if (file->Read(&header, sizeof(header)) != (int32_t)sizeof(header)) {
			file->Close();
			err = BGCOPY_ERROR_IO;
			return err;
		}
		if (sce_paf_strncmp(header.magic, "BGCP", 4) != 0) {
			file->Close();
			err = BGCOPY_ERROR_FORMAT;
			return err;
		}
		if (header.version != BGCOPY_LOG_VERSION) {
			file->Close();
			err = BGCOPY_ERROR_FORMAT;
			return err;
		}
		if (header.count == 0) {
			file->Close();
			err = BGCOPY_ERROR_EMPTY;
			return err;
		}

		for (uint32_t i = 0; i < header.count; i++) {
			BgCopyLogRecord rec;
			sce_paf_memset(&rec, 0, sizeof(rec));
			if (file->Read(&rec, sizeof(rec)) != (int32_t)sizeof(rec)) {
				file->Close();
				err = BGCOPY_ERROR_IO;
				return err;
			}
			if (rec.errorCode != 0) {
				BgCopyErrorEntry entry;
				sce_paf_memset(&entry, 0, sizeof(entry));
				sce_paf_memcpy(entry.name, rec.name, sizeof(entry.name));
				entry.errorCode = rec.errorCode;
				owner->m_entries.push_back(entry);
				validCount++;
			}
		}
		file->Close();
	}

	if (validCount == 0)
		err = BGCOPY_ERROR_EMPTY;
	owner->m_entryCount = validCount;
	return err;
}

void GetBdglErrorLogJob::Finish(int result)
{
	if (!IsCanceled() && m_callback != NULL)
		m_callback(result, m_owner);
}

BgCopyResultBrowserView::BgCopyResultBrowserView(Plugin *plugin)
	: m_plugin(plugin),
	  m_entries(),
	  m_entryCount(0)
{
	g_view = this;
	m_entries.clear();

	job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = BGCOPY_JOB_PRIORITY;
	opt.stackSize = BGCOPY_JOB_STACK_SIZE;
	m_jobQueue = new job::JobQueue("SceGameHostErrorLogView", &opt);

	common::SharedPtr<job::JobItem> jobItem(
		new GetBdglErrorLogJob(plugin, OnLogLoaded, this));
	if (jobItem.get() != NULL)
		m_jobQueue->Enqueue(jobItem);
}

BgCopyResultBrowserView::~BgCopyResultBrowserView()
{
	if (m_jobQueue != NULL) {
		m_jobQueue->CancelAllItems();
		delete m_jobQueue;
		m_jobQueue = NULL;
	}
}

BgCopyResultBrowserView *BgCopyResultBrowserView::Create(Plugin *plugin)
{
	return new BgCopyResultBrowserView(plugin);
}

void BgCopyResultBrowserView::Destroy()
{
	delete g_view;
}

void BgCopyResultBrowserView::OnLogLoaded(int32_t result, BgCopyResultBrowserView *view)
{
	if (result != 0) {
		Framework *fw = Framework::Instance();
		if (fw != NULL)
			fw->RequestShutdown();
		return;
	}

	vector<BgCopyErrorEntry>::iterator it;
	uint32_t idx = 0;
	for (it = view->m_entries.begin(); it != view->m_entries.end(); it++) {
		BgCopyErrorEntry entry = view->m_entries.at(idx);
		(void)entry;
		idx++;
	}

	static const CommonGuiDialogPage kDialogPage = {
		{ RES_DIALOG_PAGE_0, RES_DIALOG_PAGE_1, RES_DIALOG_PAGE_2 }
	};

	CommonGuiDialogLayout layout = SceCommonGuiDialog_AF75CA6D;
	layout.page = &kDialogPage;

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = view->m_plugin;
	param.heading = L"";
	param.layout = layout;
	param.handler = new BgCopyResultDialogHandler(view);
	param.priority = BGCOPY_DIALOG_PRIORITY;

	view->m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (view->m_dialogId < 0)
		Destroy();

	ui::Widget *dialogWidget = SceCommonGuiDialog_8947FC23(view->m_dialogId, 4);
	if (dialogWidget == NULL) {
		Destroy();
		return;
	}

	ui::Widget *titleWidget = dialogWidget->FindChild(IDParam(RES_WIDGET_TITLE), 0);
	if (titleWidget == NULL) {
		Destroy();
		return;
	}
	titleWidget->SetString(wstring(view->m_plugin->GetString(IDParam(RES_STRING_TITLE))));

	ui::ListView *listView = static_cast<ui::ListView *>(
		dialogWidget->FindChild(IDParam(RES_WIDGET_LIST_VIEW), 0));
	if (listView == NULL) {
		Destroy();
		return;
	}

	listView->BlockSync();
	listView->Clear();
	listView->SetItemFactory(new BgCopyErrorListFactory(view));
	listView->InsertSegment(0, 1);
	listView->SetSegmentLayoutType(0, ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);
	listView->ScePafWidget_5B94F2B4(math::v2(30.0f, 30.0f), NULL);
	listView->InsertCell(0, 0, view->m_entryCount);
	listView->SetCellSize(0, 0, math::v4(0.0f, 128.0f, 0.0f, 0.0f));
	listView->UnblockSync();
	listView->Show(0xFF, NULL, NULL, 0.0f);
}

BgCopyErrorListFactory::BgCopyErrorListFactory(BgCopyResultBrowserView *owner)
	: ui::listview::ItemFactory(),
	  m_owner(owner)
{
}

ui::ListItem *BgCopyErrorListFactory::Create(CreateParam &param)
{
	ui::ListItem *listItem = NULL;
	Plugin *plugin = Plugin::Find("bgcopy_result_browser_plugin");
	if (plugin == NULL)
		return listItem;

	vector<BgCopyErrorEntry>::iterator it = m_owner->m_entries.begin();
	vector<BgCopyErrorEntry>::iterator endIt = m_owner->m_entries.end();
	int32_t idx = 0;
	while (idx < param.m_cell) {
		if (it == endIt)
			return NULL;
		idx++;
		++it;
	}

	Plugin::TemplateOpenParam tplParam;
	plugin->TemplateOpen(param.m_parent, IDParam(RES_TEMPLATE_ITEM), tplParam);

	ui::Widget *found = param.m_parent->FindChild(IDParam(RES_WIDGET_LIST_ITEM), 0);
	if (found != NULL &&
	    param.m_parent->FindChild(IDParam(RES_WIDGET_LIST_ITEM), 0)->IsInherit(
		    ui::ListItem::TypeName())) {
		listItem = static_cast<ui::ListItem *>(
			param.m_parent->FindChild(IDParam(RES_WIDGET_LIST_ITEM), 0));
	}

	if (listItem != NULL) {
		listItem->SetName("");
		ui::Widget *box = listItem->FindChild(IDParam(RES_WIDGET_ITEM_BOX), 0);
		if (box != NULL) {
			ui::Widget *nameWidget = box->FindChild(IDParam(RES_WIDGET_ITEM_NAME), 0);
			if (nameWidget != NULL) {
				string utf8Name(it->name);
				nameWidget->SetString(Utf8ToUtf16String(utf8Name, 0));
			}

			ui::Widget *errWidget = box->FindChild(IDParam(RES_WIDGET_ITEM_ERROR), 0);
			if (errWidget != NULL) {
				CommonGuiMessageDialogParam errParam;
				errParam.type = it->errorCode;
				wstring msgText;
				wstring codeText;
				SceCommonGuiDialog_6FF8219B(&errParam, &msgText, &codeText);
				errWidget->SetString(codeText);
			}
		}
	}

	return listItem;
}

} /* namespace */

void bgCopyPluginSetParam(Plugin::InitParam2 *param)
{
	(void)param;
}

void bgCopyPluginInit(Plugin *plugin)
{
	(void)plugin;
}

void bgCopyPluginStart(Plugin *plugin)
{
	BgCopyResultBrowserView::Create(plugin);
}

void bgCopyPluginStop(Plugin *plugin)
{
	(void)plugin;
	BgCopyResultBrowserView::Destroy();
}

void bgCopyPluginExit(Plugin *plugin)
{
	(void)plugin;
	Plugin::UnloadAsync("bgcopy_result_browser_plugin", NULL, Plugin::LoadUnloadOption_None);
}
