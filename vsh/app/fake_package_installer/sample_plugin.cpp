/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): sample_plugin
 * lifecycle and root view initialization.
 */
#include <scetypes.h>
#include <kernel/sysmem/dipsw.h>
#include <libkernel/libkernel.h>
#include <plugin.h>
#include <framework.h>
#include <file/localfile.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <widget/w_file_list.h>
#include <savedata_filelist.h>
#include "fpkg_common.h"
#include "root_view.h"

/* RCO widget & string IDs in sample_plugin.rco */
#define RCO_PAGE_BG			0x9573096EU
#define RCO_PAGE_MAIN			0x5FCD170EU
#define RCO_PAGE_PROGRESS		0xE8F15A1CU
#define RCO_PAGE_GUIDE			0xB7D3F7A1U
#define RCO_WIDGET_BACK_BUTTON		0xA20371F2U
#define RCO_WIDGET_OPTION_BUTTON	0x95110B01U
#define RCO_WIDGET_TITLE_BAR		0xB0BD2AB4U
#define RCO_STR_NO_MEMORY_CARD		0x4DF6D49EU

#define FPKG_TIMER_INIT_ROOT_VIEW	0x01000002
#define FPKG_TIMER_ENTRY_VIS_FACTORY	0x01000003
#define FPKG_EVENT_BACK_PRESS		0x10000008

static const uint32_t s_progressChildIds[6] = {
	0x3014F891U,
	0x43032685U,
	0x152FD145U,
	0x45F554B5U,
	0x026B1BB7U,
	0xE42D506FU
};

paf::Plugin *g_fpkgPlugin = NULL;
paf::ui::Widget *g_fpkgPageBg = NULL;
paf::ui::Widget *g_fpkgPageMain = NULL;
paf::ui::Widget *g_fpkgPageProgress = NULL;
paf::ui::Widget *g_fpkgPageGuide = NULL;
paf::ui::Widget *g_fpkgBackButton = NULL;
paf::ui::Widget *g_fpkgOptionButton = NULL;
paf::ui::Widget *g_fpkgTitleBar = NULL;
FpkgViewStack *g_fpkgViewStack = NULL;
bool g_fpkgStopping = false;
int g_fpkgQafAllowSystemAppDebug = 0;
int g_fpkgDipsw159 = 0;

static void OnBackButtonPress(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	FpkgViewStackBack(g_fpkgViewStack);
}

static void OnPageMainInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	if (self == NULL)
		return;

	paf::ui::Widget *page = static_cast<paf::ui::Widget *>(self);
	static const uint32_t kButtonIds[2] = {
		RCO_WIDGET_BACK_BUTTON,
		RCO_WIDGET_OPTION_BUTTON
	};
	for (int i = 0; i < 2; i++) {
		paf::ui::Widget *w = page->FindChild(paf::IDParam(kButtonIds[i]), 0);
		if (w != NULL)
			w->Hide(0.0f, 0.0f);
	}
}

static const paf::InitEventFunctionEntry s_initEventTable[] = {
	{ paf::IDParam(), NULL },
	{ paf::IDParam(), OnPageMainInit }
};

static void OnInitRootViewTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	if (paf::LocalFile::Exists("ux0:")) {
		FpkgInitRootView();
	} else {
		const wchar_t *msg = g_fpkgPlugin->GetString(paf::IDParam(RCO_STR_NO_MEMORY_CARD));
		paf::wstring wmsg(msg);
		FpkgShowOkDialog(wmsg);
		paf::Framework::Instance()->RequestShutdown();
	}
}

void FpkgInitRootView(void)
{
	FpkgViewStack *viewStack = g_fpkgViewStack;

	g_fpkgDipsw159 = sceKernelCheckDipsw(159);
	if (g_fpkgDipsw159 == 0)
		sceClibPrintf("[%4s/%6s: %-26s] ** Release Check Mode **\n",
			      "FPKG", "ROOTVW", "InitRootView");

	paf::ui::Widget *titleBar = g_fpkgPageMain->FindChild(paf::IDParam(RCO_WIDGET_TITLE_BAR), 0);
	if (titleBar != NULL) {
		paf::wstring title(L"HOGE TEST");
		titleBar->SetString(title);
	}

	filelist::BasicSegmentSource *segSource = new filelist::BasicSegmentSource();

	paf::common::SharedPtr<filelist::NullVisualizerFactory> rootFactory(
		new RootVisualizerFactory());
	paf::intrusive_ptr<paf::ui::filelist::CellSource> cellSource(
		new filelist::NullCellSource(rootFactory, 2));

	paf::ui::filelist::SegmentListAccessor::OptionParam segOpt(
		paf::ui::ListView::LAYOUT_TYPE_LIST, NULL, false, false);
	segSource->InsertSegment(0, cellSource, segOpt);

	paf::string listId("root_file_list");
	paf::ui::Widget *listWidget = viewStack->plugin->CreateWidget(
		viewStack->rootBg, "file_list", paf::IDParam(listId), paf::IDParam(""));
	listWidget->SetPos(paf::math::v4(-32.0f, -32.0f, 0.0f, 0.0f), NULL, 0x10000, 0.0f);
	listWidget->SetSize(paf::math::v4(960.0f, 480.0f, 0.0f, 0.0f), NULL, 0x10004, 0.0f);
	listWidget->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10001, 0.0f);

	paf::ui::FileList *fileList = static_cast<paf::ui::FileList *>(listWidget);
	fileList->SetSegmentSource(segSource);
	FpkgViewStackPush(viewStack, fileList);
}

void SamplePluginSetParam(paf::Plugin::InitParam2 *param)
{
	param->draw_priority = 1000;
}

void SamplePluginInit(paf::Plugin *plugin)
{
	g_fpkgPlugin = plugin;

	paf::ui::filelist::Manager::InitParam fmParam(paf::string("ur0:.."));
	paf::ui::filelist::Manager::Initialize(fmParam);

	plugin->SetInitEventHandler(s_initEventTable);
}

void SamplePluginStart(paf::Plugin *plugin)
{
	paf::Plugin::PageOpenParam progParam;
	progParam.overwrite_draw_priority = 0;
	g_fpkgPageProgress = reinterpret_cast<paf::ui::Widget *>(
		plugin->PageOpen(paf::IDParam(RCO_PAGE_PROGRESS), progParam));
	if (g_fpkgPageProgress != NULL) {
		g_fpkgPageProgress->Hide(0.0f, 0.0f);
		for (int i = 0; i < 6; i++) {
			paf::ui::Widget *child = g_fpkgPageProgress->FindChild(
				paf::IDParam(s_progressChildIds[i]), 0);
			if (child != NULL)
				child->Hide(0.0f, 0.0f);
		}
	}

	bool hasMode = false;
	int launchMode = plugin->GetArg("launch_mode", &hasMode);
	if (!hasMode)
		launchMode = FPKG_LAUNCH_NONE;

	paf::string pkgPath = plugin->GetArg("pkg_path", NULL);

	bool hasUid = false;
	int targetUid = plugin->GetArg("target_uid", &hasUid);
	if (!hasUid)
		targetUid = -1;

	switch (launchMode) {
	case FPKG_LAUNCH_BATCH:
		FpkgBatchInstallStart(pkgPath, g_fpkgPageProgress);
		break;
	case FPKG_LAUNCH_LIST:
		FpkgBatchInstallListStart(pkgPath, g_fpkgPageProgress);
		break;
	case FPKG_LAUNCH_UNINST:
		FpkgBatchUninstallStart(pkgPath, g_fpkgPageProgress);
		break;
	case FPKG_LAUNCH_IMPS:
		FpkgBatchImportSaveStart(pkgPath, &targetUid, g_fpkgPageProgress);
		break;
	case FPKG_LAUNCH_FMTS:
		FpkgBatchFormatSaveStart(pkgPath, &targetUid, g_fpkgPageProgress);
		break;
	case FPKG_LAUNCH_IMPR:
		FpkgBatchImportRestoreStart(pkgPath, &targetUid, g_fpkgPageProgress);
		break;
	case FPKG_LAUNCH_FMTR:
		pkgPath = "RAWDELETE";
		FpkgBatchFormatSaveStart(pkgPath, &targetUid, g_fpkgPageProgress);
		break;
	default: {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Invalid launch_mode : %d\n",
			      "FPKG", "SAMPLE", "sample_plugin_start", 199, launchMode);

		paf::Plugin::PageOpenParam bgParam;
		g_fpkgPageBg = reinterpret_cast<paf::ui::Widget *>(
			plugin->PageOpen(paf::IDParam(RCO_PAGE_BG), bgParam));

		paf::Plugin::PageOpenParam mainParam;
		mainParam.overwrite_draw_priority = 0;
		g_fpkgPageMain = reinterpret_cast<paf::ui::Widget *>(
			plugin->PageOpen(paf::IDParam(RCO_PAGE_MAIN), mainParam));
		if (g_fpkgPageMain == NULL) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) ",
				      "FPKG", "SAMPLE", "sample_plugin_start", 247);
			return;
		}

		g_fpkgBackButton = g_fpkgPageMain->FindChild(paf::IDParam(RCO_WIDGET_BACK_BUTTON), 0);
		if (g_fpkgBackButton != NULL) {
			g_fpkgBackButton->SetParent(g_fpkgBackButton->m_parent, NULL, 6);
			g_fpkgBackButton->Hide(0.0f, 0.0f);
			g_fpkgBackButton->AddEventListener(
				FPKG_EVENT_BACK_PRESS,
				new paf::ui::EventCBListener(OnBackButtonPress, NULL),
				false);
		}

		g_fpkgOptionButton = g_fpkgPageMain->FindChild(paf::IDParam(RCO_WIDGET_OPTION_BUTTON), 0);
		if (g_fpkgOptionButton != NULL) {
			g_fpkgOptionButton->SetParent(g_fpkgOptionButton->m_parent, NULL, 6);
			g_fpkgOptionButton->Hide(0.0f, 0.0f);
		}

		g_fpkgTitleBar = g_fpkgPageMain->FindChild(paf::IDParam(RCO_WIDGET_TITLE_BAR), 0);
		if (g_fpkgTitleBar != NULL)
			g_fpkgTitleBar->Hide(0.0f, 0.0f);

		paf::Plugin::PageOpenParam guideParam;
		paf::ui::Widget *guide = reinterpret_cast<paf::ui::Widget *>(
			g_fpkgPlugin->PageOpen(paf::IDParam(RCO_PAGE_GUIDE), guideParam));
		if (guide == NULL) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) PageOpen fail.\n",
				      "FPKG", "SAMPLE", "sample_plugin_start", 261);
			return;
		}
		guide->Hide(0.0f, 0.0f);
		g_fpkgPageGuide = guide;

		FpkgViewStackCreate(plugin, g_fpkgPageBg);
		g_fpkgPageGuide->SetTimerListener(
			FPKG_TIMER_INIT_ROOT_VIEW,
			1000.0f,
			new paf::ui::EventCBListener(OnInitRootViewTimer, NULL));
		break;
	}
	}
}

void SamplePluginStop(paf::Plugin *plugin)
{
	plugin->PageCloseAll();
	g_fpkgStopping = true;
	FpkgViewStackDestroy();
}

void SamplePluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	g_fpkgStopping = true;
	paf::ui::filelist::Manager::Finalize();
}
