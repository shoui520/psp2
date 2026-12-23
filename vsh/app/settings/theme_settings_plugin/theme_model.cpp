/*
 * ThemeModel, ThemeInfoProviderBase, CustomThemeProvider, StartScreenProvider,
 * GetThemeInfoJob, StartScreenUpdateInfoJob, ThemeDefaultItem, ThemePreinstalledItem,
 * ThemeTempItem, ThemeCustomItem, ThemeImageViewJob, DeleteThemeJob
 * (0x81119946..0x8111dc30).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <image/image.h>
#include <timer/timer.h>
#include <graphics/surface/surface.h>
#include <vsh/app/settings/common/theme_util.h>
#include "theme_settings_plugin.h"

using namespace paf;

/* --------------------------------------------------------------------------
 * ThemeModel (0x81119946..0x81119d4d)
 * -------------------------------------------------------------------------- */
static ThemeModel *s_themeModel = NULL;

ThemeModel::ThemeModel()
{
	m_mountMutex = new thread::Mutex("SceThemeSettingsMountThemeMutex", 0);
	m_providers.push_back(common::SharedPtr<ThemeInfoProviderBase>(new CustomThemeProvider()));
	m_providers.push_back(common::SharedPtr<ThemeInfoProviderBase>(new StartScreenProvider()));
}

__attribute__((always_inline))
ThemeModel::~ThemeModel()
{
	m_providers.clear();
	if (m_mountMutex != NULL) {
		delete m_mountMutex;
		m_mountMutex = NULL;
	}
}

ThemeModel *ThemeModel::Instance()
{
	if (s_themeModel == NULL)
		s_themeModel = new ThemeModel();
	return s_themeModel;
}

void ThemeModel::Release()
{
	if (s_themeModel != NULL) {
		delete s_themeModel;
		s_themeModel = NULL;
	}
}

int ThemeModel::Initialize(Plugin *plugin)
{
	int ret = sceThemeUtilInit();
	if (ret != 0)
		return ret;

	for (vector<common::SharedPtr<ThemeInfoProviderBase> >::iterator it = m_providers.begin();
	     it != m_providers.end(); ++it) {
		common::SharedPtr<ThemeInfoProviderBase> prov = *it;
		ret = prov->Initialize(plugin);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int ThemeModel::Terminate()
{
	for (vector<common::SharedPtr<ThemeInfoProviderBase> >::iterator it = m_providers.begin();
	     it != m_providers.end(); ++it) {
		common::SharedPtr<ThemeInfoProviderBase> prov = *it;
		prov->Terminate();
	}
	return sceThemeUtilTerm();
}

ThemeInfoProviderBase *ThemeModel::GetProvider(unsigned int index)
{
	if ((int)index < 0 || (int)index >= 2)
		return NULL;
	return m_providers.at(index).get();
}

int ThemeModel::MountTheme(const string &id, string *outMountPoint)
{
	return sceThemeUtilMount(id, outMountPoint);
}

int ThemeModel::UnmountTheme(const string &id)
{
	return sceThemeUtilUnmount(id);
}

bool CustomThemeProvider::HasTempTheme() const
{
	return m_hasTemp;
}

/* --------------------------------------------------------------------------
 * ThemeInfoProviderBase & GetThemeInfoJob (0x81119d4e..0x8111a2b3)
 * -------------------------------------------------------------------------- */
ThemeInfoProviderBase::~ThemeInfoProviderBase()
{
}

int ThemeInfoProviderBase::Initialize(Plugin *plugin)
{
	m_plugin = plugin;
	return 0;
}

void ThemeInfoProviderBase::SetSelectedItem(common::SharedPtr<ThemeItemInterface> item)
{
	m_selectedItem = item;
}

common::SharedPtr<ThemeItemInterface> ThemeInfoProviderBase::GetSelectedItem()
{
	return m_selectedItem;
}

void ThemeInfoProviderBase::SetCurrentItem(const common::SharedPtr<ThemeItemInterface> &item)
{
	m_currentItem = item;
}

common::SharedPtr<ThemeItemInterface> ThemeInfoProviderBase::GetCurrentItem()
{
	return m_currentItem;
}

bool ThemeInfoProviderBase::IsCurrentItem(ThemeItemInterface *item)
{
	if (m_currentItem.get() == NULL || item == NULL)
		return false;
	return sce_paf_strcmp(m_currentItem->GetId().c_str(), item->GetId().c_str()) == 0;
}

common::SharedPtr<ThemeItemInterface>
ThemeInfoProviderBase::CreateItemFromLsdb(const LsdbTheme &theme)
{
	switch (theme.type) {
	case 300:
		return common::SharedPtr<ThemeItemInterface>(
			new ThemeDefaultItem(m_plugin, theme));
	case 200:
		return common::SharedPtr<ThemeItemInterface>(
			new ThemePreinstalledItem(m_plugin, theme));
	case 100:
		return common::SharedPtr<ThemeItemInterface>(
			new ThemeCustomItem(m_plugin, theme));
	case 50:
		return common::SharedPtr<ThemeItemInterface>(
			new ThemeTempItem(m_plugin, theme));
	default:
		return common::SharedPtr<ThemeItemInterface>(
			new ThemeNullItem(m_plugin));
	}
}

GetThemeInfoJob::GetThemeInfoJob(ThemeInfoProviderBase *provider,
				 vector<common::SharedPtr<ThemeItemInterface> > *outItems,
				 unsigned int rowIndex)
	: common::SlotJobItem("SceThemeSettingsGetThemeInfoJob", NULL),
	  m_provider(provider),
	  m_outItems(outItems),
	  m_rowIndex(rowIndex),
	  m_result(0)
{
}

GetThemeInfoJob::~GetThemeInfoJob()
{
}

int GetThemeInfoJob::Run()
{
	if (IsCanceled())
		return 0;
	return m_provider->LoadRowItems(this, m_items, m_rowIndex);
}

void GetThemeInfoJob::Finish(int result)
{
	if (!IsCanceled()) {
		*m_outItems = m_items;
		m_result = result;
		common::SlotJobItem::Finish(result);
	}
}

/* --------------------------------------------------------------------------
 * CustomThemeProvider (0x8111a2b4..0x8111b963)
 * -------------------------------------------------------------------------- */
CustomThemeProvider::CustomThemeProvider()
	: m_hasPreinstalled(false), m_hasTemp(false)
{
}

CustomThemeProvider::~CustomThemeProvider()
{
}

int CustomThemeProvider::ReloadList(bool reinitUtil)
{
	m_themeIds.clear();

	if (reinitUtil) {
		ThemeModel *model = ThemeModel::Instance();
		model->GetMountMutex()->Lock();
		sceThemeUtilTerm();
		int ret = sceThemeUtilInit();
		model->GetMountMutex()->Unlock();
		if (ret != 0)
			return ret;
	}

	int ret = sceThemeUtilGetList(&m_themeIds);
	if (ret != 0)
		return ret;

	int enableStore = 0;
	ret = ThemeNsxAccessor::Instance()->GetEnableStoreLink(&enableStore);
	if (ret != 0)
		return ret;
	if (enableStore == 1)
		m_themeIds.push_back(string("ps_store"));

	if (m_themeIds.size() > 0) {
		LsdbTheme firstTheme;
		if (sceThemeUtilGetInfo(m_themeIds[0], &firstTheme) == 0 && firstTheme.type == 50)
			m_hasTemp = true;
	}

	string currentId;
	ret = sceThemeUtilGetCurrentTheme(&currentId);
	if (ret != 0)
		return ret;

	if (currentId.size() != 0) {
		LsdbTheme curTheme;
		ret = sceThemeUtilGetInfo(currentId, &curTheme);
		if (ret == 0) {
			m_currentItem = CreateItemFromLsdb(curTheme);
		} else {
			m_currentItem = common::SharedPtr<ThemeItemInterface>(
				new ThemeNullItem(m_plugin));
			return ret;
		}
	} else {
		m_currentItem = common::SharedPtr<ThemeItemInterface>(
			new ThemeNullItem(m_plugin));
	}
	return 0;
}

int CustomThemeProvider::Initialize(Plugin *plugin)
{
	m_plugin = plugin;
	int ret = ReloadList(false);
	if (ret != 0)
		return ret;

	for (int i = (int)m_themeIds.size() - 1; i >= 0; i--) {
		LsdbTheme theme;
		ret = sceThemeUtilGetInfo(m_themeIds[i], &theme);
		if (ret == 0) {
			if (theme.type == 200) {
				m_hasPreinstalled = true;
				break;
			}
			if (theme.type == 100)
				break;
		}
	}
	return ret;
}

int CustomThemeProvider::Terminate()
{
	m_themeIds.clear();
	return 0;
}

void CustomThemeProvider::RemoveThemeId(const string &id)
{
	for (vector<string>::iterator it = m_themeIds.begin(); it != m_themeIds.end(); ++it) {
		if (*it == id) {
			m_themeIds.erase(it);
			break;
		}
	}
}

void CustomThemeProvider::RemoveTempTheme()
{
	m_hasTemp = false;
	RemoveThemeId(m_themeIds[0]);
}

void CustomThemeProvider::AddThemeIdIfMissing(const string &id)
{
	for (vector<string>::iterator it = m_themeIds.begin(); it != m_themeIds.end(); ++it) {
		if (*it == id)
			return;
	}
	m_themeIds.push_back(id);
}

common::SharedPtr<ThemeItemInterface> CustomThemeProvider::GetPreinstalledItem()
{
	for (int i = (int)m_themeIds.size() - 1; i >= 0; i--) {
		LsdbTheme theme;
		if (sceThemeUtilGetInfo(m_themeIds[i], &theme) == 0 && theme.type == 200)
			return CreateItemFromLsdb(theme);
	}
	return common::SharedPtr<ThemeItemInterface>(new ThemeNullItem(m_plugin));
}

common::SharedPtr<ThemeItemInterface> CustomThemeProvider::GetDefaultItem()
{
	for (int i = (int)m_themeIds.size() - 1; i >= 0; i--) {
		LsdbTheme theme;
		if (sceThemeUtilGetInfo(m_themeIds[i], &theme) == 0 && theme.type == 300)
			return CreateItemFromLsdb(theme);
	}
	return common::SharedPtr<ThemeItemInterface>(new ThemeNullItem(m_plugin));
}

int CustomThemeProvider::LoadRowItems(job::JobItem *job,
				      vector<common::SharedPtr<ThemeItemInterface> > &outItems,
				      unsigned int rowIndex)
{
	unsigned int start = rowIndex * 3;
	unsigned int end = m_themeIds.size();
	if (start + 3 < end)
		end = start + 3;

	int ret = 0;
	for (unsigned int i = start; i < end; i++) {
		string id = m_themeIds[i];
		if (id == "ps_store") {
			outItems.push_back(common::SharedPtr<ThemeItemInterface>(
				new ThemeStoreItem(m_plugin)));
			continue;
		}

		LsdbTheme theme;
		ret = sceThemeUtilGetInfo(id, &theme);
		if (ret != 0)
			break;
		if (job->IsCanceled())
			return 0;
		outItems.push_back(CreateItemFromLsdb(theme));
	}
	return ret;
}

/* --------------------------------------------------------------------------
 * StartScreenProvider & StartScreenUpdateInfoJob (0x8111b964..0x8111cc93)
 * -------------------------------------------------------------------------- */
namespace {

class StartScreenUpdateInfoJob : public job::JobItem {
public:
	StartScreenUpdateInfoJob(StartScreenProvider *prov,
				 StartScreenProvider::UpdateCallback cb, void *userData)
		: job::JobItem("SceThemeSettingsStartScreenUpdateInfoJob", NULL),
		  m_provider(prov),
		  m_cb(cb),
		  m_userData(userData)
	{
		_Z9lockInputPi(SceSystemSettingsCore_5666E5C5());
	}

	virtual ~StartScreenUpdateInfoJob()
	{
		_Z11unlockInputPi(SceSystemSettingsCore_5666E5C5());
	}

	virtual int Run()
	{
		return m_provider->Initialize(m_provider->m_plugin);
	}

	virtual void Finish(int result)
	{
		if (m_cb != NULL)
			m_cb(result, m_userData);
	}

	StartScreenProvider *m_provider;
	StartScreenProvider::UpdateCallback m_cb;
	void *m_userData;
};

} /* namespace */

StartScreenProvider::StartScreenProvider()
{
}

StartScreenProvider::~StartScreenProvider()
{
}

int StartScreenProvider::Initialize(Plugin *plugin)
{
	m_plugin = plugin;
	int ret = ThemeWallpaperState::Instance()->LoadFromRegistry();
	if (ret != 0)
		return ret;

	int wpType = ThemeWallpaperState::Instance()->GetWallpaperType();
	if (wpType == 0) {
		string defId;
		ret = sceThemeUtilGetDefaultTheme(&defId);
		if (ret != 0)
			return ret;
		LsdbTheme theme;
		ret = sceThemeUtilGetInfo(defId, &theme);
		if (ret == 0)
			m_currentItem = CreateItemFromLsdb(theme);
		else
			m_currentItem = common::SharedPtr<ThemeItemInterface>(
				new ThemeNullItem(m_plugin));
		return ret;
	}
	if (wpType == 1) {
		m_currentItem = common::SharedPtr<ThemeItemInterface>(
			new ThemePhotoItem(m_plugin));
		return 0;
	}
	if (wpType == 2) {
		string curId;
		ret = sceThemeUtilGetCurrentTheme(&curId);
		if (ret != 0)
			return ret;
		if (curId.size() == 0) {
			m_currentItem = common::SharedPtr<ThemeItemInterface>(
				new ThemeNullItem(m_plugin));
			return 0;
		}
		LsdbTheme theme;
		ret = sceThemeUtilGetInfo(curId, &theme);
		if (ret == 0)
			m_currentItem = CreateItemFromLsdb(theme);
		else
			m_currentItem = common::SharedPtr<ThemeItemInterface>(
				new ThemeNullItem(m_plugin));
		return ret;
	}

	m_currentItem = common::SharedPtr<ThemeItemInterface>(new ThemeNullItem(m_plugin));
	return 0;
}

unsigned int StartScreenProvider::GetItemCount()
{
	string defId;
	string curId;
	sceThemeUtilGetDefaultTheme(&defId);
	sceThemeUtilGetCurrentTheme(&curId);
	if (curId.size() != 0 && curId != defId)
		return 3;
	return 2;
}

void StartScreenProvider::RequestUpdate(UpdateCallback cb, void *userData)
{
	common::SharedPtr<job::JobItem> item(
		new StartScreenUpdateInfoJob(this, cb, userData));
	ThemeJobQueueManager::Instance()->GetQueue(1)->Enqueue(item);
}

int StartScreenProvider::LoadRowItems(job::JobItem *job,
				      vector<common::SharedPtr<ThemeItemInterface> > &outItems,
				      unsigned int rowIndex)
{
	(void)rowIndex;
	string defId;
	int ret = sceThemeUtilGetDefaultTheme(&defId);
	if (ret != 0)
		return ret;

	string curId;
	ret = sceThemeUtilGetCurrentTheme(&curId);
	if (ret != 0)
		return ret;

	if (curId.size() != 0 && curId != defId) {
		LsdbTheme curTheme;
		ret = sceThemeUtilGetInfo(curId, &curTheme);
		if (ret != 0)
			return ret;
		outItems.push_back(CreateItemFromLsdb(curTheme));
	}

	outItems.push_back(common::SharedPtr<ThemeItemInterface>(new ThemePhotoItem(m_plugin)));

	if (!job->IsCanceled()) {
		LsdbTheme defTheme;
		ret = sceThemeUtilGetInfo(defId, &defTheme);
		if (ret != 0)
			return ret;
		outItems.push_back(CreateItemFromLsdb(defTheme));
	}
	return 0;
}

/* --------------------------------------------------------------------------
 * ThemeDefaultItem, ThemePreinstalledItem, ThemeTempItem (0x8111cc94..0x8111ce43,
 * 0x8111d830..0x8111d8b7)
 * -------------------------------------------------------------------------- */
ThemeDefaultItem::ThemeDefaultItem(Plugin *plugin, const LsdbTheme &theme)
	: ThemeItemBase(plugin, theme)
{
	const wchar_t *defStr = plugin->GetString(IDParam("", 0xA84E4F78u));
	m_theme.titleDefault = defStr;
}

ThemeDefaultItem::~ThemeDefaultItem()
{
}

int ThemeDefaultItem::ApplyStartScreenWallpaper()
{
	return ThemeWallpaperState::Instance()->ApplyCurrentTheme(this);
}

ThemePreinstalledItem::ThemePreinstalledItem(Plugin *plugin, const LsdbTheme &theme)
	: ThemeItemBase(plugin, theme)
{
}

ThemePreinstalledItem::~ThemePreinstalledItem()
{
}

int ThemePreinstalledItem::ApplyStartScreenWallpaper()
{
	return ThemeWallpaperState::Instance()->ApplyCurrentTheme(this);
}

ThemeTempItem::ThemeTempItem(Plugin *plugin, const LsdbTheme &theme)
	: ThemeItemBase(plugin, theme)
{
	const wchar_t *defStr = plugin->GetString(IDParam("", 0xA84E4F78u));
	m_theme.titleDefault.assign(defStr, defStr != NULL ? sce_paf_wcslen(defStr) : 0);
}

ThemeTempItem::~ThemeTempItem()
{
}

int ThemeTempItem::ApplyStartScreenWallpaper()
{
	return ThemeWallpaperState::Instance()->RestoreDefault(this);
}

/* --------------------------------------------------------------------------
 * ThemeImageViewJob (0x8111ce44..0x8111d82f)
 * -------------------------------------------------------------------------- */
ThemeImageViewJob::ThemeImageViewJob(Plugin *plugin, ui::Widget *widget,
				     const string &imagePath, const string &themeId,
				     int fallbackKind, int texIndex)
	: common::SlotJobItem("SceCustomThemeSettingsViewImageJob", NULL),
	  m_plugin(plugin),
	  m_widget(widget),
	  m_imagePath(imagePath),
	  m_themeId(themeId),
	  m_fallbackKind(fallbackKind),
	  m_texIndex(texIndex),
	  m_callback(NULL),
	  m_userData(NULL)
{
}

ThemeImageViewJob::ThemeImageViewJob(Plugin *plugin,
				     const string &imagePath, const string &themeId,
				     int fallbackKind, SurfaceCallback cb, void *userData)
	: common::SlotJobItem("SceCustomThemeSettingsViewImageJob", NULL),
	  m_plugin(plugin),
	  m_widget(NULL),
	  m_imagePath(imagePath),
	  m_themeId(themeId),
	  m_fallbackKind(fallbackKind),
	  m_texIndex(0),
	  m_callback(cb),
	  m_userData(userData)
{
}

ThemeImageViewJob::~ThemeImageViewJob()
{
}

int ThemeImageViewJob::DecodeImage()
{
	if (IsCanceled())
		return 2;

	memory::HeapAllocator heap(NULL, 0x100000, "ScePafHeap", NULL);
	common::SharedPtr<image::Image> img = image::Image::Open(
		m_imagePath.c_str(), &heap, (image::ImageFormat)0, 0, 0);
	if (img.get() == NULL)
		return 1;
	if (IsCanceled())
		return 2;

	image::ImageExtent ext = img->GetExtent();
	int pitchAlign = img->GetPitchAlign();
	image::ImageBuffer buf = img->ToBuffer(true);
	if (buf.buff == NULL)
		return 1;
	if (IsCanceled())
		return 2;

	graph::SurfacePool *pool = m_plugin->m_surface_pool;
	intrusive_ptr<graph::Surface> surf(new graph::Surface(
		pool, ext.w, ext.h, img->GetMode(), img->GetOrder(), 1, 1, false));
	m_surface = surf;

	int rowBytes = m_surface->PixelsToBytes(ext.w);
	int stride = ((rowBytes + pitchAlign - 1) / pitchAlign) * pitchAlign;
	m_surface->Copy(0, buf.buff, img->GetOrder(), stride, -1);

	if (IsCanceled())
		return 2;

	ImageMode mode = img->GetMode();
	if (mode == (ImageMode)21 || mode == (ImageMode)22 ||
	    mode == (ImageMode)23 || mode == (ImageMode)24) {
		intrusive_ptr<graph::SurfaceCLUT> clut;
		image::ImageBuffer clutBuf = img->ToCLUTBuffer(true);
		if (clutBuf.buff != NULL) {
			ImageMode clutMode = img->GetCLUTMode();
			switch (clutMode) {
			case 0:
			case 1:
			case 2:
				clut = intrusive_ptr<graph::SurfaceCLUT>(
					new graph::SurfaceCLUT(pool, clutMode, clutBuf.size >> 1));
				if (clut.get() != NULL)
					ScePafGraphics_F4986A3A(clut.get(), clutBuf.buff);
				break;
			case 3:
			case 4:
				clut = intrusive_ptr<graph::SurfaceCLUT>(
					new graph::SurfaceCLUT(pool, clutMode, clutBuf.size >> 2));
				if (clut.get() != NULL)
					ScePafGraphics_F4986A3A(clut.get(), clutBuf.buff);
				break;
			default:
				break;
			}
			m_surface->AttachCLUT(clut);
		}
	}
	return 0;
}

int ThemeImageViewJob::Run()
{
	if (m_plugin == NULL || m_imagePath.size() == 0) {
		if (m_fallbackKind == 0)
			m_surface = m_plugin->GetTexture(IDParam("", 0xB76FB04Fu));
		else if (m_fallbackKind == 1)
			m_surface = m_plugin->GetTexture(IDParam("", 0xDA9642DFu));
		else
			return 1;
		return 0;
	}

	if (m_themeId.size() != 0) {
		ThemeModel::Instance()->GetMountMutex()->Lock();
		string mountPoint;
		if (ThemeModel::Instance()->MountTheme(m_themeId, &mountPoint) != 0) {
			if (m_fallbackKind == 0)
				m_surface = m_plugin->GetTexture(IDParam("", 0xB76FB04Fu));
			else if (m_fallbackKind == 1)
				m_surface = m_plugin->GetTexture(IDParam("", 0xDA9642DFu));
			ThemeModel::Instance()->GetMountMutex()->Unlock();
			return 0;
		}
		m_imagePath.insert(0, mountPoint.c_str(), mountPoint.size());
	}

	int ret = 2;
	if (!IsCanceled())
		ret = DecodeImage();

	if (m_themeId.size() != 0) {
		ThemeModel::Instance()->UnmountTheme(m_themeId);
		ThemeModel::Instance()->GetMountMutex()->Unlock();
	}
	return ret;
}

void ThemeImageViewJob::ApplySurfaceToWidget()
{
	if (m_widget == NULL)
		return;
	m_widget->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	m_widget->SetTexture(m_surface, 0, m_texIndex);
	if (m_themeId.size() != 0) {
		Timer *timer = new Timer(300.0f, 0, 0, -1, NULL);
		m_widget->SetMetaAlpha(1.0f, timer, 0x10003, 0, 0.0f, NULL, NULL);
	} else {
		m_widget->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	}
}

void ThemeImageViewJob::Finish(int result)
{
	if (!IsCanceled()) {
		if (result == 0) {
			if (m_callback != NULL) {
				intrusive_ptr<graph::Surface> surf = m_surface;
				m_callback(surf, m_userData);
				m_callback = NULL;
				m_userData = NULL;
			} else {
				ApplySurfaceToWidget();
			}
		}
		common::SlotJobItem::Finish(result);
	}
}

/* --------------------------------------------------------------------------
 * ThemeCustomItem & DeleteThemeJob (0x8111d8b8..0x8111dc2f)
 * -------------------------------------------------------------------------- */
namespace {

class DeleteThemeJob : public job::JobItem {
public:
	DeleteThemeJob(ThemeCustomItem *item)
		: job::JobItem("SceThemeSettingsDeleteThemeJob", NULL),
		  m_item(item)
	{
	}

	virtual ~DeleteThemeJob() {}

	virtual int Run()
	{
		ThemeShellUtilLock *lock = ThemeShellUtilLock::Instance();
		lock->PowerLock();
		int ret = lock->Lock();
		if (ret != 0) {
			lock->PowerUnlock();
			return ret;
		}

		ThemeModel::Instance()->GetMountMutex()->Lock();
		ret = sceThemeUtilDelete(m_item->m_theme.id);
		ThemeModel::Instance()->GetMountMutex()->Unlock();

		lock->Unlock();
		lock->PowerUnlock();
		return ret;
	}

	virtual void Finish(int result)
	{
		m_item->OnDeleteThemeDone(result);
	}

	ThemeCustomItem *m_item;
};

} /* namespace */

ThemeCustomItem::ThemeCustomItem(Plugin *plugin, const LsdbTheme &theme)
	: ThemeItemBase(plugin, theme)
{
}

ThemeCustomItem::~ThemeCustomItem()
{
}

void ThemeCustomItem::SetupThumbnail(ui::Widget *group, common::JobSlots *slots, int slotIdx)
{
	(void)slots;
	(void)slotIdx;
	ui::Widget *thumb = group->FindChild(IDParam("", 0xD4D9295Cu), 0);
	if (thumb != NULL) {
		intrusive_ptr<graph::Surface> tex =
			m_plugin->GetTexture(IDParam("", 0xB76FB04Fu));
		thumb->SetTexture(tex, 0, 1);
		thumb->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	}
}

int ThemeCustomItem::ApplyStartScreenWallpaper()
{
	return ThemeWallpaperState::Instance()->ApplyCurrentTheme(this);
}

void ThemeCustomItem::EnqueueDeleteThemeJob()
{
	common::SharedPtr<job::JobItem> item(new DeleteThemeJob(this));
	ThemeJobQueueManager::Instance()->GetQueue(0)->Enqueue(item);
}

int ThemeCustomItem::Delete(ThemeModelObserver *observer)
{
	m_observer = observer;
	EnqueueDeleteThemeJob();
	m_observer->OnDeleteStart();
	return 0;
}

int ThemeCustomItem::OnDeleteThemeDone(int result)
{
	m_observer->OnDeleteFinish(result);
	m_observer = NULL;
	return 0;
}
