/*
 * SceSettings theme_settings_plugin (0x8110dfb6..0x811204d2 in NPXS10015 CEX).
 */
#ifndef SETTINGS_THEME_SETTINGS_PLUGIN_H
#define SETTINGS_THEME_SETTINGS_PLUGIN_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <photoimport_dialog.h>
#include <plugin.h>
#include <framework.h>
#include <job/job.h>
#include <thread/thread.h>
#include <common/shared_ptr.h>
#include <common/ref_obj.h>
#include <common/job_slots.h>
#include <std/string>
#include <std/vector>
#include <std/list>
#include <std/map>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_list_view.h>
#include <widget/w_list_item.h>
#include <widget/w_file_list.h>
#include <widget/w_corner_button.h>
#include <widget/core/focus.h>
#include <graphics/surface/surface.h>
#include <allocator/heap_allocator.h>
#include <kernel/regmgr.h>
#include <ui_manager.h>
#include <data_accessor.h>
#define LSDB_SKIP_KEYS_H
#include <vsh/app/shell/src/livespace_db/livespace_db_internal.h>
#include <vsh/app/shell/src/nsx/nsx_internal.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/cdlg/src/savedata_dialog/savedata_filelist.h>
#include <vsh/lowlayer/src/shell_svc/shell_util.h>

extern "C" {
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
int *SceSystemSettingsCore_5666E5C5(void);
void _Z9lockInputPi(int *lock);
void _Z11unlockInputPi(int *lock);
int SceNetInternal_0DFC23D6(int pid, int mode, int flags);
int ScePafMisc_C51EF81D(void);
int32_t ScePafGraphics_F4986A3A(paf::graph::SurfaceCLUT *clut, const void *src);
int scePowerCancelRequest(void);
int sceAppMgrGrowMemory(SceSize size, SceInt32 flags);
SceInt32 scePhotoImportDialogInit(const ScePhotoImportDialogParam *param);
SceCommonDialogStatus scePhotoImportDialogGetStatus(void);
SceInt32 scePhotoImportDialogGetResult(ScePhotoImportDialogResult *result);
SceInt32 scePhotoImportDialogTerm(void);
}

static inline void InitPhotoImportDialogParam(ScePhotoImportDialogParam *param)
{
	sce_paf_memset(param, 0, sizeof(ScePhotoImportDialogParam));
	_sceCommonDialogSetMagicNumber(&param->commonParam);
	param->sdkVersion = 0x03650011;
}

/* Plugin lifecycle entry points (wired in system_settings_main.cpp) */
void themeSettingsPluginInit(paf::Plugin *plugin);
void themeSettingsPluginStart(paf::Plugin *plugin);
void themeSettingsPluginStop(paf::Plugin *plugin);
void themeSettingsPluginExit(paf::Plugin *plugin);

/* Forward declarations */
class ThemeSettingsPlugin;
class ThemePageInterface;
class ThemePageBase;
class ThemeModelObserver;
class ThemeItemInterface;
class ThemeItemBase;
class ThemeInfoProviderBase;
class CustomThemeProvider;
class StartScreenProvider;
class ThemeModel;
class ThemeWallpaperState;
class ThemeNsxAccessor;
class CustomThemesPage;

/* --------------------------------------------------------------------------
 * ThemeDialogManager (0x81112250..0x81112b88, size 12B)
 * -------------------------------------------------------------------------- */
class ThemeDialogManager {
public:
	typedef void (*EventCallback)(int result, int eventType, void *userData);

	static ThemeDialogManager *Instance();

	int OpenWaitDialog(paf::Plugin *plugin);
	int OpenThemePreviewDialog(paf::Plugin *plugin,
				   paf::intrusive_ptr<paf::graph::Surface> &surface,
				   const paf::wstring &title, const paf::wstring &msg,
				   EventCallback cb, void *userData);
	int OpenMessageDialog(paf::Plugin *plugin, int errorCode, const paf::wstring &msg,
			      bool isError, EventCallback cb, void *userData);
	int Close();

private:
	ThemeDialogManager() : m_dialogId(-1), m_callback(NULL), m_userData(NULL) {}
	~ThemeDialogManager() {}

	static void OnDialogEvent(int result, int eventType, void *userData);

	int m_dialogId;
	EventCallback m_callback;
	void *m_userData;
};

/* --------------------------------------------------------------------------
 * ThemeJobQueueManager (0x81113de0..0x8111402c)
 * -------------------------------------------------------------------------- */
class ThemeJobQueueManager {
public:
	enum QueueId {
		QUEUE_NORMAL = 0,
		QUEUE_FAST   = 1,
		QUEUE_SLOW   = 2,
		QUEUE_COUNT  = 3,
	};

	static ThemeJobQueueManager *Instance();

	void Initialize();
	void CreateQueues();
	void DestroyQueues();
	void Finalize();
	paf::job::JobQueue *GetQueue(unsigned int index);

private:
	ThemeJobQueueManager() {}
	~ThemeJobQueueManager() {}

	paf::vector<paf::job::JobQueue *> m_queues;
};

/* --------------------------------------------------------------------------
 * ThemeShellUtilLock (0x811197f4..0x81119944)
 * -------------------------------------------------------------------------- */
class ThemeShellUtilLock {
public:
	static ThemeShellUtilLock *Instance();

	int PowerLock();
	int PowerUnlock();
	int Lock();
	int Unlock();

private:
	ThemeShellUtilLock();
	~ThemeShellUtilLock();

	static void OnShellUtilEvent(int result, int mode, int type, void *userData);

	int m_lockType;				/* +0x00 */
	int m_pad;				/* +0x04 */
	paf::thread::Mutex m_mutex;		/* +0x08 */
	paf::thread::Cond m_cond;		/* +0x28 */
	int m_result;				/* +0x3C */
};

/* --------------------------------------------------------------------------
 * ThemePageInterface & ThemePageBase (0x81291ec0, 0x8129227c)
 * -------------------------------------------------------------------------- */
class ThemePageInterface {
public:
	ThemePageInterface() {}
	virtual ~ThemePageInterface() = 0;

	virtual int OnInit(paf::Plugin *plugin) { (void)plugin; return 0; }
	virtual int OnExit(paf::Plugin *plugin) { (void)plugin; return 0; }
	virtual void OnStartPageTransition(const char *pageId, SceInt32 type, paf::ui::Scene *page)
	{ (void)pageId; (void)type; (void)page; }
	virtual void OnPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page)
	{ (void)pageId; (void)type; (void)page; }
	virtual void OnPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page)
	{ (void)pageId; (void)type; (void)page; }
	virtual SceInt32 OnCheckVisible(const char *elementId, bool *visible)
	{ (void)elementId; (void)visible; return 0; }
	virtual SceInt32 OnPreCreate(const char *elementId, Element *element)
	{ (void)elementId; (void)element; return 0; }
	virtual SceInt32 OnPostCreate(const char *elementId, paf::ui::Widget *widget)
	{ (void)elementId; (void)widget; return 0; }
	virtual SceInt32 OnPress(const char *elementId, const char *newValue, paf::ui::Widget *widget)
	{ (void)elementId; (void)newValue; (void)widget; return 0; }
	virtual SceInt32 OnPress2(const char *elementId, const char *newValue, paf::ui::Widget *widget)
	{ (void)elementId; (void)newValue; (void)widget; return 0; }
	virtual void OnTerm(SceInt32 *event) { (void)event; }
};

class ThemePageBase : public ThemePageInterface {
public:
	ThemePageBase();
	virtual ~ThemePageBase();

	virtual int OnInit(paf::Plugin *plugin);
	virtual SceInt32 OnCheckVisible(const char *elementId, bool *visible);
	virtual void OnTerm(SceInt32 *event);
	virtual void OnStartScreenUpdated(int result) { (void)result; }

	static void OnStartScreenUpdateCb(int result, void *userData);

	paf::Plugin *m_plugin;	/* +0x04 */
};

/* --------------------------------------------------------------------------
 * ThemeModelObserver (0x81291dc8, 8 slots)
 * -------------------------------------------------------------------------- */
class ThemeModelObserver {
public:
	virtual ~ThemeModelObserver() {}
	virtual void OnItemSelected() = 0;
	virtual void OnApplyStart() = 0;
	virtual void OnApplyFinish(int result) = 0;
	virtual void OnDeleteStart() {}
	virtual void OnDeleteFinish(int result) { (void)result; }
	virtual void OnItemFocused(paf::ui::Widget *widget, int cellIndex, int subIndex)
	{ (void)widget; (void)cellIndex; (void)subIndex; }
};

/* --------------------------------------------------------------------------
 * ThemePluginBase & ThemeSettingsPlugin (0x81291efc, 0x81291d60)
 * -------------------------------------------------------------------------- */
class ThemePluginBase {
public:
	ThemePluginBase(uint16_t initialIndex);
	virtual ~ThemePluginBase() = 0;

	virtual void OnInit(paf::Plugin *plugin) { (void)plugin; }
	virtual void OnStart(paf::Plugin *plugin) { (void)plugin; }
	virtual void OnStop(paf::Plugin *plugin) { (void)plugin; }
	virtual void OnExit(paf::Plugin *plugin) { (void)plugin; }
	virtual void CreatePages(paf::vector<paf::common::SharedPtr<ThemePageInterface> > &pages) = 0;
	virtual int GetPageIndex(const char *pageId) = 0;

	void Init(paf::Plugin *plugin, int ifaceId);
	void Start(paf::Plugin *plugin);
	void Stop(paf::Plugin *plugin);
	void Exit(paf::Plugin *plugin);
	ThemePageInterface *GetActivePage();

	static void OnStartPageTransitionCb(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	static void OnPageActivateCb(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	static void OnPageDeactivateCb(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	static SceInt32 OnCheckVisibleCb(const char *elementId, bool *visible);
	static SceInt32 OnPreCreateCb(const char *elementId, Element *element);
	static SceInt32 OnPostCreateCb(const char *elementId, paf::ui::Widget *widget);
	static SceInt32 OnPressCb(const char *elementId, const char *newValue, paf::ui::Widget *widget);
	static SceInt32 OnPress2Cb(const char *elementId, const char *newValue, paf::ui::Widget *widget);
	static void OnTermCb(SceInt32 event);

	paf::vector<paf::common::SharedPtr<ThemePageInterface> > m_pages;	/* +0x04 (16B) */
	uint16_t m_activeIndex;							/* +0x14 */
};

class ThemeSettingsPlugin : public ThemePluginBase {
public:
	static ThemeSettingsPlugin *Instance();
	static void Release();

	ThemeSettingsPlugin();
	virtual ~ThemeSettingsPlugin();

	virtual void OnInit(paf::Plugin *plugin);
	virtual void OnExit(paf::Plugin *plugin);
	virtual void CreatePages(paf::vector<paf::common::SharedPtr<ThemePageInterface> > &pages);
	virtual int GetPageIndex(const char *pageId);
};

/* --------------------------------------------------------------------------
 * ThemeWallpaperCallback & ThemeWallpaperState (0x81291f74, 0x8111402c)
 * -------------------------------------------------------------------------- */
class ThemeWallpaperCallback {
public:
	virtual ~ThemeWallpaperCallback() {}
	virtual int OnWallpaperApplied(int result) = 0;
};

class ThemeWallpaperState {
public:
	static ThemeWallpaperState *Instance();

	int LoadFromRegistry();
	void SetValues(int wallpaper, int texW, int texH);
	int GetWallpaperType() const { return m_wallpaper; }

	int ApplyPhotoWallpaper(const paf::string &path, int format, int orientation,
				ThemeWallpaperCallback *cb);
	int RestoreDefault(ThemeWallpaperCallback *cb);
	int ApplyCurrentTheme(ThemeWallpaperCallback *cb);

	ThemeWallpaperCallback *m_callback;		/* +0x00 */
	paf::memory::HeapAllocator *m_decHeap;		/* +0x04 */
	bool m_memGrown;				/* +0x08 */
	char m_mountPoint[16];				/* +0x09 */
	int m_wallpaper;				/* +0x1C */
	int m_texW;					/* +0x20 */
	int m_texH;					/* +0x24 */

private:
	ThemeWallpaperState();
	~ThemeWallpaperState() {}
};

/* --------------------------------------------------------------------------
 * ThemeItemInterface & ThemeItemBase (0x81292138, 0x81291f88)
 * -------------------------------------------------------------------------- */
class ThemeItemInterface {
public:
	ThemeItemInterface(paf::Plugin *plugin);
	virtual ~ThemeItemInterface();

	virtual int OnSelect(ThemeModelObserver *observer) = 0;
	virtual int Apply(ThemeModelObserver *observer) = 0;
	virtual paf::intrusive_ptr<paf::graph::Surface> GetIconSurface();
	virtual void SetupThumbnail(paf::ui::Widget *group, paf::common::JobSlots *slots, int slotIdx)
	{ (void)group; (void)slots; (void)slotIdx; }
	virtual paf::string GetId();
	virtual paf::wstring GetTitle();
	virtual paf::string GetPackageImagePath();

	paf::Plugin *m_plugin;	/* +0x04 */
};

class ThemeItemBase : public ThemeItemInterface, public ThemeWallpaperCallback {
public:
	ThemeItemBase(paf::Plugin *plugin, const LsdbTheme &theme);
	virtual ~ThemeItemBase() = 0;

	virtual int OnSelect(ThemeModelObserver *observer);
	virtual int Apply(ThemeModelObserver *observer);
	virtual paf::string GetId();
	virtual paf::wstring GetTitle();
	virtual paf::string GetPackageImagePath();
	virtual unsigned int GetOptionFlags() { return 0x80000000u; }
	virtual unsigned int GetInfoFlags() { return 0x80000000u; }
	virtual int ApplyStartScreenWallpaper() = 0;
	virtual int Delete(ThemeModelObserver *observer) { (void)observer; return 0; }
	virtual int OnApplyThemeDone(int result);
	virtual int OnWallpaperApplied(int result);

	int GetOptionActionAt(unsigned int index);
	int ApplyStartScreen(ThemeModelObserver *observer);
	paf::string GetHomePreviewPath();
	paf::string GetStartPreviewPath();
	paf::wstring GetProviderText();
	paf::wstring GetUpdatedText();
	paf::string GetVersionText();
	paf::wstring GetSizeText();
	void EnqueueApplyThemeJob();

	LsdbTheme m_theme;		/* +0x10 (104 bytes) */
	ThemeModelObserver *m_observer;	/* +0x78 (120) */
};

class ThemeDefaultItem : public ThemeItemBase {
public:
	ThemeDefaultItem(paf::Plugin *plugin, const LsdbTheme &theme);
	virtual ~ThemeDefaultItem();

	virtual unsigned int GetOptionFlags() { return 1; }
	virtual unsigned int GetInfoFlags() { return 3; }
	virtual int ApplyStartScreenWallpaper();
};

class ThemePreinstalledItem : public ThemeItemBase {
public:
	ThemePreinstalledItem(paf::Plugin *plugin, const LsdbTheme &theme);
	virtual ~ThemePreinstalledItem();

	virtual unsigned int GetOptionFlags() { return 1; }
	virtual unsigned int GetInfoFlags() { return 31; }
	virtual int ApplyStartScreenWallpaper();
};

class ThemeTempItem : public ThemeItemBase {
public:
	ThemeTempItem(paf::Plugin *plugin, const LsdbTheme &theme);
	virtual ~ThemeTempItem();

	virtual int ApplyStartScreenWallpaper();
};

class ThemeCustomItem : public ThemeItemBase {
public:
	ThemeCustomItem(paf::Plugin *plugin, const LsdbTheme &theme);
	virtual ~ThemeCustomItem();

	virtual void SetupThumbnail(paf::ui::Widget *group, paf::common::JobSlots *slots, int slotIdx);
	virtual unsigned int GetOptionFlags() { return 3; }
	virtual unsigned int GetInfoFlags() { return 31; }
	virtual int ApplyStartScreenWallpaper();
	virtual int Delete(ThemeModelObserver *observer);
	virtual int OnDeleteThemeDone(int result);

	void EnqueueDeleteThemeJob();
};

class ThemeStoreItem : public ThemeItemInterface {
public:
	ThemeStoreItem(paf::Plugin *plugin);
	virtual ~ThemeStoreItem();

	virtual int OnSelect(ThemeModelObserver *observer);
	virtual int Apply(ThemeModelObserver *observer) { (void)observer; return 0; }
	virtual paf::intrusive_ptr<paf::graph::Surface> GetIconSurface();
	virtual paf::string GetId();
	virtual paf::wstring GetTitle();
	virtual paf::string GetPackageImagePath();

	ThemeModelObserver *m_observer;	/* +0x08 */
};

class ThemeNullItem : public ThemeItemInterface {
public:
	ThemeNullItem(paf::Plugin *plugin);
	virtual ~ThemeNullItem();

	virtual int OnSelect(ThemeModelObserver *observer) { (void)observer; return 0; }
	virtual int Apply(ThemeModelObserver *observer) { (void)observer; return 0; }
};

class ThemePhotoItem : public ThemeItemInterface, public ThemeWallpaperCallback {
public:
	ThemePhotoItem(paf::Plugin *plugin);
	virtual ~ThemePhotoItem();

	virtual int OnSelect(ThemeModelObserver *observer);
	virtual int Apply(ThemeModelObserver *observer) { (void)observer; return 0; }
	virtual void SetupThumbnail(paf::ui::Widget *group, paf::common::JobSlots *slots, int slotIdx);
	virtual paf::string GetId();
	virtual paf::wstring GetTitle();
	virtual paf::string GetPackageImagePath();
	virtual int OnWallpaperApplied(int result);

	int OpenPhotoDialog();
	void PollPhotoDialog();
	void OnThumbnailLoaded(paf::intrusive_ptr<paf::graph::Surface> &surf);

	static void OnPollPhotoDialogCb(void *userData);
	static void OnThumbnailLoadedCb(paf::intrusive_ptr<paf::graph::Surface> &surf, void *userData);

	char m_photoPath[1320];		/* +0x0C (photo import result path/info buffer, 0x570 total) */
	int m_photoFormat;		/* +0x534 (a1+333) */
	int m_photoOrientation;		/* +0x538 (a1+334) */
	char m_photoPad[0x40];		/* pad to 0x57C */
	ThemeModelObserver *m_observer;	/* +0x57C (a1+351) */
	paf::ui::Widget *m_groupWidget;	/* +0x580 (a1+352) */
};

/* --------------------------------------------------------------------------
 * ThemeImageViewJob (0x8111ce44..0x8111d82f, size 84B)
 * -------------------------------------------------------------------------- */
class ThemeImageViewJob : public paf::common::SlotJobItem {
public:
	typedef void (*SurfaceCallback)(paf::intrusive_ptr<paf::graph::Surface> &surf, void *userData);

	ThemeImageViewJob(paf::Plugin *plugin, paf::ui::Widget *widget,
			  const paf::string &imagePath, const paf::string &themeId,
			  int fallbackKind, int texIndex);
	ThemeImageViewJob(paf::Plugin *plugin,
			  const paf::string &imagePath, const paf::string &themeId,
			  int fallbackKind, SurfaceCallback cb, void *userData);
	virtual ~ThemeImageViewJob();

	virtual int Run();
	virtual void Finish(int result);

private:
	int DecodeImage();
	void ApplySurfaceToWidget();

	paf::Plugin *m_plugin;				/* +0x20 */
	paf::ui::Widget *m_widget;			/* +0x24 */
	paf::string m_imagePath;			/* +0x28 */
	paf::string m_themeId;				/* +0x34 */
	int m_fallbackKind;				/* +0x40 */
	int m_texIndex;					/* +0x44 */
	SurfaceCallback m_callback;			/* +0x48 */
	void *m_userData;				/* +0x4C */
	paf::intrusive_ptr<paf::graph::Surface> m_surface; /* +0x50 */
};

/* --------------------------------------------------------------------------
 * ThemeInfoProviderBase, CustomThemeProvider, StartScreenProvider, ThemeModel
 * -------------------------------------------------------------------------- */
class ThemeInfoProviderBase {
public:
	ThemeInfoProviderBase() : m_plugin(NULL) {}
	virtual ~ThemeInfoProviderBase();

	virtual int Initialize(paf::Plugin *plugin);
	virtual int Terminate() { return 0; }
	virtual unsigned int GetItemCount() = 0;
	virtual int LoadRowItems(paf::job::JobItem *job,
				 paf::vector<paf::common::SharedPtr<ThemeItemInterface> > &outItems,
				 unsigned int rowIndex) = 0;

	void SetSelectedItem(paf::common::SharedPtr<ThemeItemInterface> item);
	paf::common::SharedPtr<ThemeItemInterface> GetSelectedItem();
	void SetCurrentItem(const paf::common::SharedPtr<ThemeItemInterface> &item);
	paf::common::SharedPtr<ThemeItemInterface> GetCurrentItem();
	bool IsCurrentItem(ThemeItemInterface *item);
	paf::common::SharedPtr<ThemeItemInterface> CreateItemFromLsdb(const LsdbTheme &theme);

	paf::common::SharedPtr<ThemeItemInterface> m_selectedItem;	/* +0x04 */
	paf::common::SharedPtr<ThemeItemInterface> m_currentItem;	/* +0x0C */
	paf::Plugin *m_plugin;						/* +0x14 */
};

class GetThemeInfoJob : public paf::common::SlotJobItem {
public:
	GetThemeInfoJob(ThemeInfoProviderBase *provider,
			paf::vector<paf::common::SharedPtr<ThemeItemInterface> > *outItems,
			unsigned int rowIndex);
	virtual ~GetThemeInfoJob();

	virtual int Run();
	virtual void Finish(int result);

	ThemeInfoProviderBase *m_provider;				/* +0x20 */
	paf::vector<paf::common::SharedPtr<ThemeItemInterface> > *m_outItems; /* +0x24 */
	paf::vector<paf::common::SharedPtr<ThemeItemInterface> > m_items;     /* +0x28 */
	unsigned int m_rowIndex;					/* +0x38 */
	int m_result;							/* +0x3C */
};

class CustomThemeProvider : public ThemeInfoProviderBase {
public:
	CustomThemeProvider();
	virtual ~CustomThemeProvider();

	virtual int Initialize(paf::Plugin *plugin);
	virtual int Terminate();
	virtual unsigned int GetItemCount() { return m_themeIds.size(); }
	virtual int LoadRowItems(paf::job::JobItem *job,
				 paf::vector<paf::common::SharedPtr<ThemeItemInterface> > &outItems,
				 unsigned int rowIndex);

	int ReloadList(bool reinitUtil);
	bool HasPreinstalledTheme() const { return m_hasPreinstalled; }
	bool HasTempTheme() const;
	void RemoveThemeId(const paf::string &id);
	void RemoveTempTheme();
	void AddThemeIdIfMissing(const paf::string &id);
	paf::common::SharedPtr<ThemeItemInterface> GetPreinstalledItem();
	paf::common::SharedPtr<ThemeItemInterface> GetDefaultItem();

	paf::vector<paf::string> m_themeIds;	/* +0x18 */
	bool m_hasPreinstalled;			/* +0x28 */
	bool m_hasTemp;				/* +0x29 */
};

class StartScreenProvider : public ThemeInfoProviderBase {
public:
	typedef void (*UpdateCallback)(int result, void *userData);

	StartScreenProvider();
	virtual ~StartScreenProvider();

	virtual int Initialize(paf::Plugin *plugin);
	virtual unsigned int GetItemCount();
	virtual int LoadRowItems(paf::job::JobItem *job,
				 paf::vector<paf::common::SharedPtr<ThemeItemInterface> > &outItems,
				 unsigned int rowIndex);

	void RequestUpdate(UpdateCallback cb, void *userData);
};

class ThemeModel {
public:
	static ThemeModel *Instance();
	static void Release();

	int Initialize(paf::Plugin *plugin);
	int Terminate();
	ThemeInfoProviderBase *GetProvider(unsigned int index);
	int MountTheme(const paf::string &id, paf::string *outMountPoint);
	int UnmountTheme(const paf::string &id);
	paf::thread::Mutex *GetMountMutex() { return m_mountMutex; }

private:
	ThemeModel();
	~ThemeModel();

	paf::vector<paf::common::SharedPtr<ThemeInfoProviderBase> > m_providers;	/* +0x00 (16B) */
	paf::thread::Mutex *m_mountMutex;						/* +0x10 */
};

/* --------------------------------------------------------------------------
 * MpoExifHelper & ThemeNsxAccessor (0x8111dfb0..0x8111f940)
 * -------------------------------------------------------------------------- */
struct MpoInfoResult {
	int type;
	int offset;
	int size;
};

class MpoExifHelper {
public:
	MpoExifHelper(paf::memory::HeapAllocator *heap) : m_heap(heap) {}

	int Parse(const paf::string &path, MpoInfoResult *outResult);

private:
	bool IsSonyMaker(void *parser);
	static void *AllocCb(SceSize size, void *userData);
	static int FreeCb(void *ptr, void *userData);

	paf::memory::HeapAllocator *m_heap;
};

class ThemeNsxAccessor {
public:
	typedef void (*StoreLinkCallback)(bool changed, bool enabled, void *userData);

	static ThemeNsxAccessor *Instance();

	void StartFetch();
	int RequestFetch();
	void SetCallback(StoreLinkCallback cb, void *userData);
	int SetNetMode(bool disable);
	paf::string GetCategoryId();
	static paf::string BuildXmlUrl();
	int GetEnableStoreLink(int *outVal);
	void OnFetchFinished(int result, uint16_t statusCode);

	StoreLinkCallback m_callback;	/* +0x00 */
	void *m_userData;		/* +0x04 */
	bool m_fetching;		/* +0x08 */
	paf::string m_categoryId;	/* +0x0C */

private:
	ThemeNsxAccessor() : m_callback(NULL), m_userData(NULL), m_fetching(false) {}
	~ThemeNsxAccessor() {}
};

/* --------------------------------------------------------------------------
 * ListView CellSource & Visualizer (0x811181f0..0x8111975f)
 * -------------------------------------------------------------------------- */
struct ThemeCellObserverHolder {
	ThemeCellObserverHolder(ThemeModelObserver *obs) : observer(obs) {}
	ThemeModelObserver *observer;
};

class ThemeListCellSource : public paf::ui::filelist::CellSource {
public:
	ThemeListCellSource(paf::common::SharedPtr<ThemeCellObserverHolder> observer,
			    ThemeInfoProviderBase *provider, paf::Plugin *plugin);
	virtual ~ThemeListCellSource();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName() const;
	virtual bool IsDirty();
	virtual void Update(paf::ui::filelist::CellListAccessor &accessor);
	virtual int64_t GetID(int index) { return index; }
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> GetVisualizer(
		paf::ui::filelist::VisualizerBindParam &param);
	virtual paf::math::v4 GetVisualSize();

	void RequestReload();
	void RequestRefreshCheckmarks();
	void RequestHideCheckmarks();

	paf::common::SharedPtr<ThemeCellObserverHolder> m_observer;	/* +0x08 */
	ThemeInfoProviderBase *m_provider;				/* +0x10 */
	paf::Plugin *m_plugin;						/* +0x14 */
	bool m_dirty;							/* +0x18 */
	int m_updateMode;						/* +0x1C */
};

class ThemeListVisualizer : public filelist::BasicVisualizer {
public:
	ThemeListVisualizer(paf::ui::ListItem *listItem, paf::Plugin *plugin, int cellIndex,
			    ThemeInfoProviderBase *provider, ThemeModelObserver *observer);
	virtual ~ThemeListVisualizer();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName() const;
	virtual void Stop() { filelist::BasicVisualizer::Stop(); }

	void ClearLastButton();
	paf::ui::Widget *FindItemGroup(int subIndex);
	void UpdateCheckmarks();
	void HideCheckmarks();
	void LoadItemThumbnail(unsigned int subIndex);
	void OnButtonFocused(paf::ui::Widget *btn);
	void OnButtonPressed(paf::ui::Widget *btn);
	void OnRowItemsLoaded(int result);

	static void OnButtonEventCb(int32_t eventType, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userData);
	static void OnSlotRemovedCb(uint32_t slot, paf::common::SharedPtr<paf::job::JobItem> item,
				    void *userData);

	int m_cellIndex;							/* +0x2C */
	ThemeInfoProviderBase *m_provider;					/* +0x30 */
	ThemeModelObserver *m_observer;						/* +0x34 */
	paf::common::JobSlots m_jobSlots;					/* +0x38 */
	paf::vector<paf::common::SharedPtr<ThemeItemInterface> > m_rowItems;	/* +0x50 (16B) */
	paf::ui::Widget *m_lastPressedBtn;					/* +0x60 */
};

/* --------------------------------------------------------------------------
 * Page Controllers
 * -------------------------------------------------------------------------- */
class ThemeMainPage : public ThemePageBase {
public:
	ThemeMainPage();
	virtual ~ThemeMainPage();

	virtual void OnPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual void OnPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual SceInt32 OnCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 OnPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual void OnTerm(SceInt32 *event);

private:
	void RefreshCurrentThemeName();
	void AdjustMenuItemTitleLayout(const paf::string &itemId);

	paf::ui::Text *m_customThemeValueText;	/* +0x08 */
};

class HomeScreenPage : public ThemePageBase {
public:
	HomeScreenPage();
	virtual ~HomeScreenPage();

	virtual SceInt32 OnPostCreate(const char *elementId, paf::ui::Widget *widget);

private:
	void AdjustTextLayout(paf::ui::Widget *textWidget);
	static void OnButtonPressedCb(int32_t eventType, paf::ui::Handler *handler,
				      paf::ui::Event *event, void *userData);
	static void OnTextLayoutCb(int32_t eventType, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userData);
};

class CustomThemeDetailPage : public ThemePageBase, public ThemeModelObserver {
public:
	CustomThemeDetailPage();
	virtual ~CustomThemeDetailPage();

	virtual void OnStartPageTransition(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual void OnPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual void OnPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual SceInt32 OnPostCreate(const char *elementId, paf::ui::Widget *widget);

	virtual void OnItemSelected() {}
	virtual void OnApplyStart();
	virtual void OnApplyFinish(int result);
	virtual void OnDeleteStart();
	virtual void OnDeleteFinish(int result);

private:
	void OnSelectButtonPressed();
	void OnOptionButtonPressed(paf::ui::Widget *optBtn);
	void OnOptionMenuClosed(int selectedIndex);
	void OnDeletePreviewLoaded(paf::intrusive_ptr<paf::graph::Surface> &surf);
	void OnDeleteDialogResult(int result, int eventType);

	static void OnSelectButtonCb(int32_t eventType, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData);
	static void OnOptionButtonCb(int32_t eventType, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData);
	static void OnOptionMenuClosedCb(int selectedIndex, void *userData);
	static void OnDeletePreviewLoadedCb(paf::intrusive_ptr<paf::graph::Surface> &surf, void *userData);
	static void OnDeleteDialogResultCb(int result, int eventType, void *userData);

	paf::ui::Scene *m_scene;		/* +0x0C */
	paf::common::JobSlots m_jobSlots;	/* +0x10 */
};

class CustomThemeInfoPage : public ThemePageBase {
public:
	CustomThemeInfoPage();
	virtual ~CustomThemeInfoPage();

	virtual void OnStartPageTransition(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual void OnPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual SceInt32 OnCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 OnPreCreate(const char *elementId, Element *element);
	virtual SceInt32 OnPostCreate(const char *elementId, paf::ui::Widget *widget);

	paf::common::JobSlots m_jobSlots;	/* +0x08 */
};

class StartScreenConfirmPage : public ThemePageBase, public ThemeModelObserver {
public:
	StartScreenConfirmPage();
	virtual ~StartScreenConfirmPage();

	virtual void OnStartPageTransition(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual void OnPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual SceInt32 OnPostCreate(const char *elementId, paf::ui::Widget *widget);

	virtual void OnItemSelected() {}
	virtual void OnApplyStart();
	virtual void OnApplyFinish(int result);

private:
	void OnSelectButtonPressed();
	static void OnSelectButtonCb(int32_t eventType, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData);

	paf::common::JobSlots m_jobSlots;	/* +0x0C */
};

class StartScreenPage : public ThemePageBase, public ThemeModelObserver {
public:
	StartScreenPage();
	virtual ~StartScreenPage();

	virtual int OnInit(paf::Plugin *plugin);
	virtual int OnExit(paf::Plugin *plugin);
	virtual void OnPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual void OnPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual SceInt32 OnPostCreate(const char *elementId, paf::ui::Widget *widget);

	virtual void OnItemSelected();
	virtual void OnApplyStart();
	virtual void OnApplyFinish(int result);

private:
	void OnFirstFocus(paf::ui::Widget *fileList);
	static void OnFirstFocusCb(int32_t eventType, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userData);

	paf::ui::FileList *m_fileList;		/* +0x0C */
};

class CustomThemesPage : public ThemePageBase, public ThemeModelObserver {
public:
	CustomThemesPage();
	virtual ~CustomThemesPage();

	virtual int OnInit(paf::Plugin *plugin);
	virtual int OnExit(paf::Plugin *plugin);
	virtual void OnPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual void OnPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual SceInt32 OnPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual void OnTerm(SceInt32 *event);

	virtual void OnItemSelected();
	virtual void OnApplyStart() {}
	virtual void OnApplyFinish(int result) { (void)result; }
	virtual void OnItemFocused(paf::ui::Widget *widget, int cellIndex, int subIndex);
	virtual void OnThemeInfoInitialized(int result);

	void ReloadFileList();

private:
	void UpdateListPosition(unsigned int rowCount);
	void EnqueueInitializeThemeInfoJob();
	void RestoreFocus(paf::ui::Widget *fileList);
	void OnStoreLinkUpdated(bool changed, bool enabled);

	static void OnRestoreFocusCb(int32_t eventType, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData);
	static void OnStoreLinkUpdatedCb(bool changed, bool enabled, void *userData);

	paf::ui::FileList *m_fileList;		/* +0x0C */
	int m_savedCellIndex;			/* +0x10 */
	uint32_t m_savedGroupHash;		/* +0x14 */
	int m_focusedCellIndex;			/* +0x18 */
	int m_focusedSubIndex;			/* +0x1C */
	bool m_needResetFocus;			/* +0x20 */
};

#endif
