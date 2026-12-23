/*
 * The application's work: it finds the title, makes the heaps and the surface pool, opens the
 * title's manual as a job and shows it, or tells what went wrong.
 */
#include <stddef.h>
#include <scetypes.h>
#include <file/localfile.h>
#include <framework.h>
#include <graphics/graphmem/graphmem.h>
#include <job/job.h>
#include <kernel/sysmem.h>
#include <std/string.h>
#include <widget/core/environment.h>
#include <widget/w_file_list.h>
#include <widget/w_scene.h>
#include "manual.h"
#include "manual_ids.h"
#include "manual_job.h"
#include "manual_source.h"
#include "manual_viewer.h"

using namespace paf;

/* paf's: the file does not exist */
#define MANUAL_PAF_ERROR_NO_FILE	((int32_t)0x80AF5022)

#define MANUAL_CARD_DEVICE		"gro0:"
#define MANUAL_LOAD_HEAP_SIZE		0x200000
#define MANUAL_DECODE_HEAP_SIZE		0x300000
#define MANUAL_SURFACE_POOL_SIZE	0xD00000
#define MANUAL_SCREEN_WIDTH		960.0f
/* Environment's focus is handled by the keys */
#define MANUAL_FOCUS_MODE		2

/* what an error is told with */
struct ManualErrorEntry {
	int32_t error;
	IDParam message;
	bool simple;
};

static ManualApp *s_app;

/* the title is on the game card */
bool ManualApp::IsGameCard() const
{
	return m_path.find(MANUAL_CARD_DEVICE, 0, sce_paf_strlen(MANUAL_CARD_DEVICE)) != string::npos;
}

void ManualApp::ShowError(int32_t error, int32_t event)
{
	/* the title's data is gone with its card */
	if (error == (int32_t)0x80010013 && IsGameCard())
		error = MANUAL_ERROR_NO_CARD;

	static ManualErrorEntry s_errors[] = {
		{ MANUAL_ERROR_BROKEN, IDParam(MANUAL_ID_MSG_CORRUPTED), true },
		{ MANUAL_ERROR_BROKEN_PAGE, IDParam(MANUAL_ID_MSG_CORRUPTED), true },
		{ MANUAL_ERROR_NO_CARD, IDParam(MANUAL_ID_MSG_INSERT_CARD), false },
		{ MANUAL_ERROR_NO_MANUAL, IDParam(MANUAL_ID_MSG_NO_MANUAL), true },
		{ (int32_t)0x80800005, IDParam(MANUAL_ID_MSG_CORRUPTED), true },
		{ (int32_t)0x80800006, IDParam(MANUAL_ID_MSG_CORRUPTED), true },
		{ (int32_t)0x8080000D, IDParam(MANUAL_ID_MSG_CORRUPTED), true },
		{ (int32_t)0x80800015, IDParam(MANUAL_ID_MSG_CORRUPTED), true },
		{ (int32_t)0x80870009, IDParam(MANUAL_ID_MSG_SIGN_IN), false },
		{ (int32_t)0x80870006, IDParam(MANUAL_ID_MSG_SIGN_IN), false },
		{ (int32_t)0x80870007, IDParam(MANUAL_ID_MSG_SIGN_IN), false },
		{ (int32_t)0x80800004, IDParam(MANUAL_ID_MSG_DOWNLOAD), false },
		{ (int32_t)0x80800010, IDParam(MANUAL_ID_MSG_DOWNLOAD), false },
		{ (int32_t)0x80870004, IDParam(MANUAL_ID_MSG_DOWNLOAD), false },
		{ (int32_t)0x80870003, IDParam(MANUAL_ID_MSG_DOWNLOAD), false },
		{ (int32_t)0x80870005, IDParam(MANUAL_ID_MSG_DOWNLOAD), false },
		{ (int32_t)0x80870008, IDParam(MANUAL_ID_MSG_OTHER_OWNER), false },
		{ (int32_t)0x80251002, IDParam(MANUAL_ID_MSG_UPDATE), false },
		{ MANUAL_ERROR_LICENSE_EXPIRED, IDParam(MANUAL_ID_MSG_EXPIRED), false },
		{ MANUAL_ERROR_LICENSE_NOT_YET, IDParam(MANUAL_ID_MSG_NOT_YET), false },
	};

	IDParam message(static_cast<uint32_t>(0));
	bool simple = false;
	for (int32_t i = 0; i < (int32_t)(sizeof(s_errors) / sizeof(s_errors[0])); i++) {
		if (s_errors[i].error == error) {
			message = s_errors[i].message;
			simple = s_errors[i].simple;
			break;
		}
	}

	m_error = error;
	m_errorDialog->Show(error, message, simple);
}

int32_t ManualApp::Enqueue(int32_t event, const string &name)
{
	common::SharedPtr<job::JobItem> job(new ManualJob(event, name, this));

	int32_t ret = job::JobQueue::default_queue->Enqueue(job);
	if (ret < 0)
		return ret;
	return ret;
}

int32_t ManualApp::InitHeaps()
{
	m_errorDialog = new ManualErrorDialog(this);
	if (m_errorDialog == NULL)
		return MANUAL_ERROR_NO_MEMORY;

	m_loadMemoryId = sceKernelAllocMemBlock("GameManualLoadHeap",
						SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,
						MANUAL_LOAD_HEAP_SIZE, NULL);
	if (sceKernelGetMemBlockBase(m_loadMemoryId, &m_loadMemory) < 0) {
		ShowError(MANUAL_ERROR_NO_MEMORY, MANUAL_EVENT_EXIT);
		return 0;
	}

	memory::HeapAllocator::Option loadOption;
	loadOption.entry_max = 0;
	loadOption.warning_size = 0;
	loadOption.disable_dbgprint = true;
	loadOption.disable_assert_on_alloc_failure = true;
	loadOption.memblk_type = memory::AllocationBlockType_User;
	loadOption.alignment = 0;
	m_loadHeap = new memory::HeapAllocator(m_loadMemory, MANUAL_LOAD_HEAP_SIZE,
					       "GameManualLoadHeap", &loadOption);
	if (m_loadHeap == NULL) {
		ShowError(MANUAL_ERROR_NO_MEMORY, MANUAL_EVENT_EXIT);
		return 0;
	}

	m_decodeMemoryId = sceKernelAllocMemBlock("GameManualDecodeHeap",
						  SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,
						  MANUAL_DECODE_HEAP_SIZE, NULL);
	if (sceKernelGetMemBlockBase(m_decodeMemoryId, &m_decodeMemory) < 0) {
		ShowError(MANUAL_ERROR_NO_MEMORY, MANUAL_EVENT_EXIT);
		return 0;
	}

	memory::HeapAllocator::Option decodeOption;
	decodeOption.entry_max = 0;
	decodeOption.warning_size = 0;
	decodeOption.disable_dbgprint = true;
	decodeOption.disable_assert_on_alloc_failure = true;
	decodeOption.memblk_type = memory::AllocationBlockType_User;
	decodeOption.alignment = 0;
	m_decodeHeap = new memory::HeapAllocator(m_decodeMemory, MANUAL_DECODE_HEAP_SIZE,
						 "GameManualDecodeHeap", &decodeOption);
	if (m_decodeHeap == NULL) {
		ShowError(MANUAL_ERROR_NO_MEMORY, MANUAL_EVENT_EXIT);
		return 0;
	}

	m_surfaceMemory = GraphMem::AllocOSMemory(GraphMem::DeviceType_SystemMemory,
						  MANUAL_SURFACE_POOL_SIZE,
						  "GameManualSurfacePoolMem", NULL);
	if (m_surfaceMemory == NULL) {
		ShowError(MANUAL_ERROR_NO_MEMORY, MANUAL_EVENT_EXIT);
		return 0;
	}

	memory::HeapAllocator::Option surfaceOption;
	surfaceOption.entry_max = 0;
	surfaceOption.warning_size = 0;
	surfaceOption.disable_dbgprint = true;
	surfaceOption.disable_assert_on_alloc_failure = true;
	surfaceOption.memblk_type = memory::AllocationBlockType_User;
	surfaceOption.alignment = 0;
	m_surfacePool = new graph::SurfacePool(m_surfaceMemory, MANUAL_SURFACE_POOL_SIZE,
					       "GameManualSurfacePool", &surfaceOption);
	if (m_surfacePool == NULL) {
		ShowError(MANUAL_ERROR_NO_MEMORY, MANUAL_EVENT_EXIT);
		return 0;
	}

	ui::filelist::Manager::InitParam listParam = ui::filelist::Manager::InitParam(string());
	ui::filelist::Manager::Initialize(listParam);

	Framework *framework = Framework::Instance();
	if (!framework->GetEnvironmentInstance()->m_focus_enabled) {
		ui::Environment *env = framework->GetEnvironmentInstance();
		env->m_focus_mode = MANUAL_FOCUS_MODE;
		ScePafWidget_A6B659BB(env, 0);
	}

	int32_t ret = Enqueue(MANUAL_EVENT_OPEN, "");
	if (ret < 0)
		ShowError(ret, MANUAL_EVENT_EXIT);
	return 0;
}

int32_t ManualApp::InitPath()
{
	m_path = string(static_cast<string>(m_plugin->GetArg("game_path", NULL)));
	if (ManualGetTitleId(m_path, &m_titleId) < 0)
		m_titleId.clear();
	return 0;
}

void ManualApp::SaveHistory()
{
	if (m_viewer == NULL)
		return;
	m_history.Save(m_titleId, m_viewer->m_page, m_content.m_version);
}

void ManualApp::Release()
{
	if (m_error == 0 && m_viewer != NULL)
		m_history.Save(m_titleId, m_viewer->m_page, m_content.m_version);
	if (m_viewer != NULL)
		delete m_viewer;
	m_viewer = NULL;
	if (m_errorDialog != NULL)
		delete m_errorDialog;
	m_errorDialog = NULL;
	if (m_source != NULL)
		delete m_source;
	m_source = NULL;
	if (m_surfacePool != NULL)
		delete m_surfacePool;
	m_surfacePool = NULL;
	GraphMem::FreeOSMemory(GraphMem::DeviceType_SystemMemory, m_surfaceMemory);
	m_surfaceMemory = NULL;
	if (m_loadHeap != NULL)
		delete m_loadHeap;
	m_loadHeap = NULL;
	if (m_decodeHeap != NULL)
		delete m_decodeHeap;
	m_decodeHeap = NULL;
	sceKernelFreeMemBlock(m_loadMemoryId);
	m_loadMemory = NULL;
	m_loadMemoryId = -1;
	sceKernelFreeMemBlock(m_decodeMemoryId);
	m_decodeMemory = NULL;
	m_decodeMemoryId = -1;
}

inline void ManualApp::Clear()
{
	m_loadMemory = NULL;
	m_decodeHeap = NULL;
	m_surfacePool = NULL;
	m_decodeMemoryId = -1;
	m_surfaceMemory = NULL;
	m_loadHeap = NULL;
	m_loadMemoryId = -1;
	m_decodeMemory = NULL;
	m_reserved = 0;
	m_viewer = NULL;
	m_errorDialog = NULL;
	m_source = NULL;
}

inline void ManualApp::Terminate()
{
	if (m_initialized) {
		m_initialized = false;
		Release();
		m_plugin = NULL;
		Clear();
		m_path.clear();
		m_dialogId = -1;
		m_startPage = 0;
		m_error = 0;
		m_manualPath = "";
	}
}

int32_t ManualApp::Initialize(Plugin *plugin)
{
	Terminate();

	m_plugin = plugin;
	m_initialized = true;
	Clear();
	m_path = "";
	m_dialogId = -1;
	m_startPage = 0;
	m_error = 0;
	m_manualPath = "";

	int32_t ret = InitPath();
	if (ret < 0)
		return ret;
	ret = InitHeaps();
	if (ret < 0)
		return ret;
	return 0;
}

ManualApp::ManualApp()
	: m_initialized(false), m_plugin(NULL), m_loadMemory(NULL), m_loadMemoryId(-1),
	  m_decodeMemory(NULL), m_decodeMemoryId(-1), m_surfaceMemory(NULL), m_loadHeap(NULL),
	  m_decodeHeap(NULL), m_surfacePool(NULL), m_reserved(0), m_viewer(NULL),
	  m_errorDialog(NULL), m_source(NULL), m_dialogId(-1), m_startPage(0), m_error(0),
	  m_manualPath("")
{
}

int32_t ManualApp::Start(Plugin *plugin)
{
	s_app = new ManualApp();
	if (s_app == NULL)
		return MANUAL_ERROR_NO_MEMORY;

	int32_t ret = s_app->Initialize(plugin);
	if (ret < 0)
		return ret;
	return 0;
}

ManualApp::~ManualApp()
{
	Terminate();
}

void ManualApp::Stop()
{
	if (s_app != NULL) {
		s_app->Terminate();
		if (s_app != NULL)
			delete s_app;
		s_app = NULL;
	}
}

int32_t ManualApp::OnRun(int32_t event, const string &name)
{
	int32_t ret = 0;

	switch (event) {
	case MANUAL_EVENT_OPEN:
	{
		if (m_path.find(MANUAL_CARD_DEVICE, 0, sce_paf_strlen(MANUAL_CARD_DEVICE)) != string::npos) {
			LocalFileStat stat;

			if (LocalFile::Getstat(m_path.c_str(), &stat) ==
			    MANUAL_PAF_ERROR_NO_FILE)
				return MANUAL_ERROR_NO_CARD;
		}

		ret = m_content.Load(m_titleId);
		if (ret < 0)
			return ret;
		ret = m_history.Load(m_titleId, m_content.m_version, &m_startPage);
		if (ret < 0)
			return ret;

		ManualSourceParam param;
		param.path = m_path;
		param.loadHeap = m_loadHeap;
		param.decodeHeap = m_decodeHeap;
		m_plugin->m_private_heap->SetDisableAssertOnAllocFailure(true);
		param.cacheHeap = NULL;
		param.surfacePool = m_surfacePool;
		param.width = MANUAL_SCREEN_WIDTH;
		param.warning = m_content.m_warning;
		param.region = m_content.m_region;
		m_source = ManualContent::CreateSource(m_content.m_type, &param);
		if (m_source == NULL)
			return MANUAL_ERROR_NO_MEMORY;
		ret = m_source->Open();
		if (ret < 0)
			return ret;
		if (m_source->m_pageNum == 0)
			return MANUAL_ERROR_NO_MANUAL;
		m_manualPath = m_source->m_path;
		break;
	}
	case 2:
		ret = 0;
		break;
	}
	return ret;
}

void ManualApp::OnEvent(int32_t event, int32_t result)
{
	switch (event) {
	case MANUAL_EVENT_OPEN:
		if (result < 0) {
			ShowError(result, MANUAL_EVENT_EXIT);
			break;
		}
		if (m_source == NULL) {
			ShowError(MANUAL_ERROR_NOT_READY, MANUAL_EVENT_EXIT);
			break;
		}
		m_viewer = new ManualViewer(this, m_source->m_pageNum);
		if (m_viewer == NULL) {
			ShowError(MANUAL_ERROR_NOT_READY, MANUAL_EVENT_EXIT);
			break;
		}
		m_viewer->Initialize();
		{
			int32_t ret = m_viewer->Open(m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN)),
						     m_startPage);
			if (ret < 0)
				ShowError(ret, MANUAL_EVENT_EXIT);
		}
		break;
	case 2:
	case 3:
	case 4:
		break;
	case MANUAL_EVENT_EXIT:
		Plugin::UnloadAsync("game_manual_plugin", NULL, Plugin::LoadUnloadOption_None);
		break;
	default:
		break;
	}
}

void ManualApp::OnFinish(int32_t event, const string &name, int32_t result)
{
	OnEvent(event, result);
}

void ManualApp::OnDialog(int32_t id, int32_t button, int32_t event)
{
	m_dialogId = -1;
	OnEvent(event, 0);
}

void ManualApp::HideViewer()
{
	if (m_viewer != NULL)
		m_viewer->RemoveInputListeners();
}

int32_t ManualApp::GetContentType() const
{
	return m_content.m_type;
}

bool ManualApp::HasWarningPage() const
{
	return m_content.m_warning;
}

int32_t ManualApp::GetWarningType() const
{
	int32_t type = MANUAL_WARNING_COMMON;

	switch (m_content.m_region) {
	case 1:
		type = MANUAL_WARNING_JAPAN;
		break;
	case 3:
	case 4:
	case 5:
	case 9:
		type = MANUAL_WARNING_ENGLISH;
		break;
	case 6:
	case 7:
	case 8:
		type = MANUAL_WARNING_AMERICA;
		break;
	case 2:
	case 10:
	case 11:
		break;
	}
	return type;
}

string ManualApp::GetPagePath(int32_t page) const
{
	string path;

	switch (m_content.m_type) {
	case MANUAL_CONTENT_GAME:
		if (m_content.m_warning) {
			if (page == 1)
				path = "";
			else
				path = GameManualPagePath(m_manualPath, page - 1);
		} else {
			path = GameManualPagePath(m_manualPath, page);
		}
		break;
	case MANUAL_CONTENT_UNKNOWN:
	case MANUAL_CONTENT_PSP:
	case MANUAL_CONTENT_PSP_OTHER:
	case MANUAL_CONTENT_PSONE:
		if (page > 0)
			path = PspManualPagePath(m_manualPath, page - 1);
		break;
	case MANUAL_CONTENT_PSM:
		path = "";
		break;
	default:
		break;
	}
	return path;
}
