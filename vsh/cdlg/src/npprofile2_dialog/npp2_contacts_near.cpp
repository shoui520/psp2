/*
 * npp2_contacts_near.cpp: contacts_near_plugin loader (0x81007548..0x81007824),
 * NearProfileView / SceNearUseProfileJobQueue / SceNearUserProfileJob /
 * NearJobImageLoad (0x81025cc8..0x8102b128), and FriendsImageCacheManager
 * (0x8102b128..0x8102c696) for SceNpProfile2DialogPlugin
 * (vs0:sys/external/libcdlg_npprofile2.suprx).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <file/httpfile.h>
#include <file/localfile.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <image/image.h>
#include <job/job.h>
#include <plugin.h>
#include <thread/thread.h>
#include <widget/w_button.h>
#include <widget/w_scene.h>

#include "npp2_common.h"

namespace npp2 {

namespace {

/* RCO hashes used by contacts_near_plugin (0x81025cc8..0x8102b128) */
enum {
	kNearRcoPageMain             = 0x8CCCC1ADu,
	kNearRcoRootPanel            = 0x14666A03u,
	kNearRcoDistanceText         = 0x5D1FA524u,
	kNearRcoGameGroup            = 0x133D570Cu,
	kNearRcoBtnLaunchNear        = 0x00B6E007u,
	kNearRcoBtnBack              = 0x047FDEBBu,
	kNearRcoStrEncounterCount    = 0x07D242F6u,
	kNearRcoStrDistanceKm        = 0x095B3FCFu,
	kNearRcoStrDistanceMi        = 0x1D258719u,
	kNearRcoStrNoData            = 0x1EAF8D4Cu,
	kNearRcoStrHotTitle          = 0x2127C128u,
	kNearRcoStrMatchingRate      = 0x23ADBBDAu,
	kNearRcoStrRating            = 0x26252427u,
	kNearRcoTexDefaultThumb      = 0x27BCC732u,
	kNearRcoTexFrame             = 0x2E57C091u,
	kNearMaxGames                = 5,
	kNearMaxMatchingSlots        = 5,
	kNearJobQueueStackSize       = 0x10000u
};

static const char kCacheManagerName[] = "friends_image_cacheman";
static const char kCacheSubDir[]      = "/cache/friends/";
static const char kHttpPrefix[]       = "http://";

/* 0x8102bde4: MD5 hex digest for disk cache filename */
static SceInt32 FormatUrlMd5Hex(const char *url, char outHex[33])
{
	if (url == NULL || url[0] == '\0')
		return kErrImgCacheInvalid;

	SceUInt8 digest[16];
	sce_paf_memset(digest, 0, sizeof(digest));
	SceInt32 ret = sceMd5Digest(url, sce_paf_strlen(url), digest);
	if (ret < 0)
		return kErrContactsCacheIo;

	sce_paf_snprintf(
		outHex, 33,
		"%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
		digest[0], digest[1], digest[2], digest[3],
		digest[4], digest[5], digest[6], digest[7],
		digest[8], digest[9], digest[10], digest[11],
		digest[12], digest[13], digest[14], digest[15]);
	return SCE_OK;
}

/* Near user profile payload fetched via SceNearProfile (0x8102a8cc) */
struct NearGameEntry {
	char titleId[16];
	char titleName[128];
	char thumbnailUrl[256];
	int hotScore;
	int playCount;
};

struct NearUserProfileData {
	SceInt32 status;
	int encounterCount;
	int distanceMeters;
	int matchingPercent[kNearMaxMatchingSlots];
	int gameCount;
	NearGameEntry games[kNearMaxGames];
	bool useImperialUnits;
};

static FriendsImageCacheManager s_friendsImageCache;

/* Active contacts_near_plugin host & view state */
static ContactsNearLaunchArg s_nearLaunchArg;
static void (*s_nearFinishCb)(SceInt32, void *) = NULL;
static void *s_nearFinishArg = NULL;
static bool s_nearAborted = false;

class NearProfileView;
static paf::Plugin *s_nearPlugin = NULL;
static NearProfileView *s_nearView = NULL;

/* 0x810260b6: Launch Near app PlayerProfile view */
static void LaunchNearPlayerProfileApp()
{
	sceAppMgrLaunchAppByUri(0x20000, "near:1,PlayerProfile");
}

/* 0x81028066: Check /CONFIG/SYSTEM language and /CONFIG/NP country for unit formatting */
static bool CheckNearImperialUnits(char outCountry[8], int *outLang)
{
	int lang = 1;
	if (sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &lang) < 0)
		lang = 1;
	if (outLang != NULL)
		*outLang = lang;

	char country[8];
	sce_paf_memset(country, 0, sizeof(country));
	if (sceRegMgrGetKeyStr("/CONFIG/NP", "country", country, sizeof(country), 0) < 0)
		sce_paf_strncpy(country, "---", sizeof(country) - 1);
	if (outCountry != NULL)
		sce_paf_strncpy(outCountry, country, 8);

	return (sce_paf_strncmp(country, "us", 2) == 0 ||
		sce_paf_strncmp(country, "US", 2) == 0 ||
		sce_paf_strncmp(country, "gb", 2) == 0 ||
		sce_paf_strncmp(country, "GB", 2) == 0);
}

/* 0x8102a810 / 0x8102a8cc: SceNearUserProfileJob calling all 8 SceNearProfile imports */
class SceNearUserProfileJob : public paf::job::JobItem {
public:
	SceNearUserProfileJob(const SceNpId &npId, NearUserProfileData *outData,
			      bool *doneFlag)
		: paf::job::JobItem("SceNearUserProfileJob", NULL),
		  m_outData(outData),
		  m_doneFlag(doneFlag)
	{
		sce_paf_memcpy(&m_npId, &npId, sizeof(m_npId));
	}

	virtual ~SceNearUserProfileJob()
	{
	}

	virtual SceInt32 Run()
	{
		if (m_outData == NULL)
			return kErrNearUnavailable;

		sce_paf_memset(m_outData, 0, sizeof(*m_outData));
		int ctx = SceNearProfile_4172E56B();
		if (ctx < 0) {
			m_outData->status = kErrNearUnavailable;
			if (m_doneFlag != NULL)
				*m_doneFlag = true;
			return m_outData->status;
		}

		SceInt32 ret = SceNearProfile_BE9CBDC3(ctx, 0);
		if (ret >= 0 && !IsCanceled()) {
			ret = SceNearProfile_198A0293(ctx, &m_npId, m_outData);
		}
		if (ret >= 0 && !IsCanceled()) {
			ret = SceNearProfile_5528D78C(ctx, &m_npId, m_outData->games);
		}
		if (ret >= 0 && !IsCanceled()) {
			ret = SceNearProfile_6CAE5051(ctx, &m_npId, m_outData->matchingPercent);
		}
		if (ret >= 0 && !IsCanceled()) {
			ret = SceNearProfile_773510AF(ctx, &m_npId, &m_outData->encounterCount);
		}

		SceNearProfile_58780C39(ctx);
		SceNearProfile_D595DAE0();

		m_outData->status = (ret < 0) ? kErrNearUnavailable : SCE_OK;
		if (m_doneFlag != NULL)
			*m_doneFlag = true;
		return m_outData->status;
	}

	virtual void Finish(SceInt32 err)
	{
		(void)err;
	}

private:
	SceNpId m_npId;
	NearUserProfileData *m_outData;
	bool *m_doneFlag;
};

/* 0x8102a97c..0x8102b05a: NearJobImageLoad fetching game thumbnails via HTTP/cache */
class NearJobImageLoad : public paf::job::JobItem {
public:
	NearJobImageLoad(const char *url, paf::ui::Widget *targetWidget)
		: paf::job::JobItem("NearJobImageLoad", NULL),
		  m_url(url != NULL ? url : ""),
		  m_targetWidget(targetWidget)
	{
	}

	virtual ~NearJobImageLoad()
	{
	}

	virtual SceInt32 Run()
	{
		if (IsCanceled() || m_url.empty())
			return -1;
		if (sce_paf_strncmp(m_url.c_str(), kHttpPrefix, 7) != 0)
			return -1;

		paf::intrusive_ptr<paf::graph::Surface> surf;
		SceInt32 ret = s_friendsImageCache.LoadSurface(m_url.c_str(), &surf);
		if (ret >= 0 && surf.get() != NULL && !IsCanceled())
			m_surface = surf;
		return ret;
	}

	virtual void Finish(SceInt32 err)
	{
		if (err >= 0 && m_surface.get() != NULL && m_targetWidget != NULL) {
			paf::Plugin *plg = paf::Plugin::Find("contacts_near_plugin");
			if (plg != NULL)
				m_targetWidget->SetTexture(m_surface);
		}
	}

private:
	paf::string m_url;
	paf::ui::Widget *m_targetWidget;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
};

/* 0x81026162..0x8102a70a: NearProfileView controller */
class NearProfileView {
public:
	NearProfileView(paf::Plugin *plugin, paf::ui::Widget *page)
		: m_plugin(plugin),
		  m_page(page),
		  m_jobQueue(NULL),
		  m_profileLoaded(false),
		  m_uiPopulated(false)
	{
		sce_paf_memset(&m_profileData, 0, sizeof(m_profileData));
		paf::job::JobQueue::Option qOpt;
		qOpt.stackSize = kNearJobQueueStackSize;
		m_jobQueue = new paf::job::JobQueue("SceNearUseProfileJobQueue", &qOpt);
	}

	virtual ~NearProfileView()
	{
		CancelAllJobs();
		if (m_jobQueue != NULL) {
			delete m_jobQueue;
			m_jobQueue = NULL;
		}
	}

	void StartLoad(const ContactsNearLaunchArg *arg)
	{
		if (arg == NULL || m_jobQueue == NULL)
			return;
		m_profileLoaded = false;
		m_uiPopulated = false;
		paf::common::SharedPtr<paf::job::JobItem> job(
			new SceNearUserProfileJob(arg->npId, &m_profileData, &m_profileLoaded));
		m_jobQueue->Enqueue(job);
	}

	/* 0x8102a446: MainThreadCallList periodic update */
	void Update()
	{
		if (m_profileLoaded && !m_uiPopulated) {
			m_uiPopulated = true;
			ApplyProfileToWidgets();
		}
	}

	/* 0x81026314 / 0x8102820a: Populate matching meters and played games */
	void ApplyProfileToWidgets()
	{
		if (m_page == NULL)
			return;

		char country[8];
		int lang = 1;
		m_profileData.useImperialUnits = CheckNearImperialUnits(country, &lang);

		char widgetName[64];
		wchar_t wBuf[64];

		/* Matching fill bars and color textures (0x81026314) */
		for (int i = 0; i < kNearMaxMatchingSlots; ++i) {
			int slotNum = i + 1;
			sce_paf_snprintf(widgetName, sizeof(widgetName),
					 "pp_matching_default_color0%d", slotNum);
			paf::ui::Widget *defColor = m_page->FindChild(paf::IDParam(widgetName), 0);
			sce_paf_snprintf(widgetName, sizeof(widgetName),
					 "pp_matching_fill_color0%d", slotNum);
			paf::ui::Widget *fillColor = m_page->FindChild(paf::IDParam(widgetName), 0);
			sce_paf_snprintf(widgetName, sizeof(widgetName),
					 "pp_matching_frame0%d", slotNum);
			paf::ui::Widget *frameW = m_page->FindChild(paf::IDParam(widgetName), 0);
			sce_paf_snprintf(widgetName, sizeof(widgetName),
					 "playersprofile_pp_matching_fill_color0%d_tex", slotNum);
			paf::IDParam texId(widgetName);

			if (defColor != NULL && fillColor != NULL && frameW != NULL &&
			    m_plugin != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> tex =
					m_plugin->GetTexture(texId);
				if (tex.get() != NULL)
					fillColor->SetTexture(tex);
			}
		}

		/* Played game thumbnails, titles, and hot scores (0x8102820a) */
		int count = m_profileData.gameCount;
		if (count > kNearMaxGames)
			count = kNearMaxGames;

		for (int i = 0; i < kNearMaxGames; ++i) {
			int slotNum = i + 1;
			sce_paf_snprintf(widgetName, sizeof(widgetName),
					 "pp_gamethumbnail0%d", slotNum);
			paf::ui::Widget *thumbW = m_page->FindChild(paf::IDParam(widgetName), 0);
			sce_paf_snprintf(widgetName, sizeof(widgetName),
					 "pp_gametitle_text0%d", slotNum);
			paf::ui::Widget *titleW = m_page->FindChild(paf::IDParam(widgetName), 0);
			sce_paf_snprintf(widgetName, sizeof(widgetName),
					 "pp_hot_text0%d", slotNum);
			paf::ui::Widget *hotW = m_page->FindChild(paf::IDParam(widgetName), 0);

			if (i < count) {
				if (titleW != NULL) {
					paf::wstring wTitle;
					paf::common::Utf8ToUtf16(
						paf::string(m_profileData.games[i].titleName),
						&wTitle);
					titleW->SetString(wTitle);
				}
				if (hotW != NULL) {
					sce_paf_swprintf(wBuf, 64, L"  %d",
							 m_profileData.games[i].hotScore);
					hotW->SetString(paf::wstring(wBuf));
				}
				if (thumbW != NULL && m_profileData.games[i].thumbnailUrl[0] != '\0' &&
				    m_jobQueue != NULL) {
					paf::common::SharedPtr<paf::job::JobItem> imgJob(
						new NearJobImageLoad(
							m_profileData.games[i].thumbnailUrl,
							thumbW));
					m_jobQueue->Enqueue(imgJob);
				}
			} else {
				if (titleW != NULL)
					titleW->SetString(paf::wstring(L"---"));
				if (hotW != NULL)
					hotW->SetString(paf::wstring(L"%1"));
			}
		}

		paf::ui::Widget *distW = m_page->FindChild(paf::IDParam(kNearRcoDistanceText), 0);
		if (distW != NULL) {
			if (m_profileData.status < 0) {
				distW->SetString(paf::wstring(L"---"));
			} else {
				sce_paf_swprintf(wBuf, 64, L"  %d", m_profileData.distanceMeters);
				distW->SetString(paf::wstring(wBuf));
			}
		}
	}

	/* 0x8102a70a */
	void CancelAllJobs()
	{
		if (m_jobQueue != NULL)
			m_jobQueue->CancelAllItems();
	}

	void CloseView(bool notifyCaller)
	{
		CancelAllJobs();
		if (m_plugin != NULL) {
			paf::Plugin::PageCloseParam closeParam;
			m_plugin->PageClose(paf::IDParam(kNearRcoPageMain), closeParam);
		}
		if (notifyCaller && s_nearFinishCb != NULL) {
			void (*cb)(SceInt32, void *) = s_nearFinishCb;
			void *arg = s_nearFinishArg;
			s_nearFinishCb = NULL;
			s_nearFinishArg = NULL;
			cb(SCE_OK, arg);
		}
	}

private:
	paf::Plugin *m_plugin;
	paf::ui::Widget *m_page;
	paf::job::JobQueue *m_jobQueue;
	NearUserProfileData m_profileData;
	bool m_profileLoaded;
	bool m_uiPopulated;
};

/* 0x81025f0e: MainThreadCallList tick for NearProfileView */
static void OnNearViewUpdate(void *userData)
{
	(void)userData;
	if (s_nearView != NULL)
		s_nearView->Update();
}

/* 0x81025f22: ContactsNearInterface::openView */
static int NearInterfaceOpenView(const ContactsNearLaunchArg *arg)
{
	if (s_nearPlugin == NULL || arg == NULL)
		return -1;
	if (sce_paf_strncmp(arg->viewName, "near_view", sce_paf_strlen("near_view")) == 0) {
		paf::Plugin::PageOpenParam openParam;
		s_nearPlugin->PageOpen(paf::IDParam(kNearRcoPageMain), openParam);
	}
	if (s_nearView != NULL)
		s_nearView->StartLoad(arg);
	return SCE_OK;
}

/* 0x81026012: ContactsNearInterface::closeView */
static int NearInterfaceCloseView(const char *viewName, int flags)
{
	(void)viewName;
	(void)flags;
	if (s_nearView != NULL)
		s_nearView->CloseView(false);
	return SCE_OK;
}

static ContactsNearInterface s_nearInterface = {
	NearInterfaceOpenView,
	NearInterfaceCloseView
};

/* Event listener for Near back button and Launch Near button */
class NearButtonListener : public paf::ui::EventListener {
public:
	explicit NearButtonListener(SceInt32 actionId)
		: m_actionId(actionId)
	{
	}

	virtual ~NearButtonListener()
	{
	}

	virtual int32_t Do(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		(void)type;
		(void)self;
		(void)e;
		if (m_actionId == 0) {
			if (s_nearView != NULL)
				s_nearView->CloseView(true);
			paf::Plugin *plg = paf::Plugin::Find("contacts_near_plugin");
			if (plg != NULL)
				paf::Plugin::UnloadAsync(plg, NULL, paf::Plugin::LoadUnloadOption_None);
		} else if (m_actionId == 1) {
			LaunchNearPlayerProfileApp();
		}
		return 0;
	}

private:
	SceInt32 m_actionId;
};

/* 0x81007548: contacts_near_plugin load completion */
static void OnContactsNearLoaded(paf::Plugin *plugin)
{
	if (s_nearAborted || s_nearLaunchArg.status == -2) {
		paf::Plugin *plg = paf::Plugin::Find("contacts_near_plugin");
		if (plg != NULL)
			paf::Plugin::UnloadAsync(plg, NULL, paf::Plugin::LoadUnloadOption_None);
		return;
	}
	if (plugin == NULL)
		return;

	sce_paf_strncpy(s_nearLaunchArg.pluginName, "contacts_near_plugin",
			sizeof(s_nearLaunchArg.pluginName) - 1);
	sce_paf_strncpy(s_nearLaunchArg.viewName, "near_view",
			sizeof(s_nearLaunchArg.viewName) - 1);
	sce_paf_strncpy(s_nearLaunchArg.dataTag, "data",
			sizeof(s_nearLaunchArg.dataTag) - 1);
	s_nearLaunchArg.dataTagLen = sce_paf_strlen("data");

	ContactsNearInterface *iface =
		static_cast<ContactsNearInterface *>(plugin->GetInterface(1));
	if (iface != NULL && iface->openView != NULL)
		iface->openView(&s_nearLaunchArg);
}

} /* namespace */

/* ---------------- FriendsImageCacheManager (0x8102b128..0x8102c696) ---------------- */

FriendsImageCacheManager::FriendsImageCacheManager()
	: m_lock(kCacheManagerName, 0),
	  m_pool(NULL),
	  m_initialized(false)
{
}

FriendsImageCacheManager::~FriendsImageCacheManager()
{
	Terminate();
}

SceInt32 FriendsImageCacheManager::Initialize(paf::graph::SurfacePool *pool, const char *cacheRoot)
{
	m_lock.Lock();
	if (m_initialized) {
		m_lock.Unlock();
		return SCE_OK;
	}
	if (pool == NULL) {
		m_lock.Unlock();
		return kErrImgCacheInvalid;
	}
	m_pool = pool;
	m_cacheDir.clear();
	if (cacheRoot != NULL && cacheRoot[0] != '\0')
		m_cacheDir = cacheRoot;
	m_cacheDir.append(kCacheSubDir);
	m_initialized = true;
	m_lock.Unlock();
	return SCE_OK;
}

void FriendsImageCacheManager::Terminate()
{
	m_lock.Lock();
	m_entries.clear();
	m_pool = NULL;
	m_initialized = false;
	m_lock.Unlock();
}

/* 0x8102bcf8 */
SceInt32 FriendsImageCacheManager::BuildCachePath(const char *url, paf::string &outPath)
{
	outPath.clear();
	if (!m_initialized)
		return kErrImgCacheNotInit;
	if (url == NULL || url[0] == '\0')
		return kErrImgCacheInvalid;

	char hexName[33];
	SceInt32 ret = FormatUrlMd5Hex(url, hexName);
	if (ret < 0)
		return ret;

	outPath = m_cacheDir;
	outPath.append(hexName);
	return SCE_OK;
}

/* 0x8102b480 / 0x8102bbea */
SceInt32 FriendsImageCacheManager::LoadSurface(
	const char *url, paf::intrusive_ptr<paf::graph::Surface> *outSurf)
{
	if (outSurf == NULL || url == NULL || url[0] == '\0')
		return kErrImgCacheInvalid;

	m_lock.Lock();
	if (!m_initialized || m_pool == NULL) {
		m_lock.Unlock();
		return kErrImgCacheNotInit;
	}

	paf::string key(url);
	paf::map<paf::string, paf::intrusive_ptr<paf::graph::Surface> >::iterator it =
		m_entries.find(key);
	if (it != m_entries.end() && it->second.get() != NULL) {
		*outSurf = it->second;
		m_lock.Unlock();
		return SCE_OK;
	}

	paf::string diskPath;
	SceInt32 ret = BuildCachePath(url, diskPath);
	if (ret < 0) {
		m_lock.Unlock();
		return ret;
	}

	SceInt32 openErr = 0;
	paf::common::SharedPtr<paf::File> file;
	if (sce_paf_strncmp(url, kHttpPrefix, 7) == 0) {
		file = paf::LocalFile::Open(diskPath.c_str(), 1, 0, &openErr);
		if (openErr != 0 || file.get() == NULL) {
			file = paf::HttpFile::Open(url, &openErr, 0);
			if (openErr != 0 || file.get() == NULL) {
				m_lock.Unlock();
				return kErrCacheNotFound;
			}
		}
	} else {
		file = paf::LocalFile::Open(url, 1, 0, &openErr);
		if (openErr != 0 || file.get() == NULL) {
			m_lock.Unlock();
			return kErrImgCacheFile;
		}
	}

	paf::graph::Surface::LoadOption loadOpt;
	loadOpt.keep_aspect = true;
	loadOpt.resize_type = paf::image::ImageResizeType_Linear;
	paf::intrusive_ptr<paf::graph::Surface> decoded =
		paf::graph::Surface::Load(m_pool, file, &loadOpt);
	file->Close();
	if (decoded.get() == NULL) {
		m_lock.Unlock();
		return kErrCacheDecode;
	}

	m_entries[key] = decoded;
	*outSurf = decoded;
	m_lock.Unlock();
	return SCE_OK;
}

/* 0x8102b28a / 0x8102b400 */
SceInt32 FriendsImageCacheManager::SaveToDiskCache(const char *url, const void *data, SceSize size)
{
	if (url == NULL || data == NULL || size == 0)
		return kErrImgCacheInvalid;
	if (!m_initialized)
		return kErrImgCacheNotInit;

	paf::string diskPath;
	SceInt32 ret = BuildCachePath(url, diskPath);
	if (ret < 0)
		return ret;

	SceInt32 openErr = 0;
	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open(diskPath.c_str(), 0x602, 6, &openErr);
	if (openErr != 0 || file.get() == NULL)
		return kErrImgCacheFile;

	SceInt32 written = file->Write(data, size);
	file->Close();
	if (written <= 0)
		return kErrCacheExpired;
	return SCE_OK;
}

void FriendsImageCacheManager::ClearMemoryCache()
{
	m_lock.Lock();
	if (!m_initialized) {
		m_lock.Unlock();
		return;
	}
	m_entries.clear();
	m_lock.Unlock();
}

FriendsImageCacheManager *GetFriendsImageCache()
{
	return &s_friendsImageCache;
}

/* ---------------- contacts_near_plugin lifecycle (0x8100762a / 0x81025cc8..0x81025e44) ---------------- */

void LoadContactsNearPlugin(const SceNpId *targetNpId, void (*onFinished)(SceInt32, void *),
			    void *userArg)
{
	s_nearAborted = false;
	s_nearFinishCb = onFinished;
	s_nearFinishArg = userArg;
	sce_paf_memset(&s_nearLaunchArg, 0, sizeof(s_nearLaunchArg));
	if (targetNpId != NULL)
		sce_paf_memcpy(&s_nearLaunchArg.npId, targetNpId, sizeof(s_nearLaunchArg.npId));

	paf::Plugin::InitParam initParam;
	initParam.name = "contacts_near_plugin";
	initParam.caller_name = "friend_profile_plugin";
	initParam.resource_file = "vs0:data/external/cdlg/contacts_near_plugin.rco";
	initParam.set_param_func = ContactsNearSetParam;
	initParam.init_func = ContactsNearInit;
	initParam.start_func = ContactsNearStart;
	initParam.stop_func = ContactsNearStop;
	initParam.exit_func = ContactsNearExit;
	paf::Plugin::LoadAsync(initParam, OnContactsNearLoaded, paf::Plugin::LoadUnloadOption_None);
}

/* 0x810077ee */
void AbortContactsNearPlugin()
{
	s_nearAborted = true;
	s_nearLaunchArg.status = -2;
	paf::Plugin *plg = paf::Plugin::Find("contacts_near_plugin");
	if (plg != NULL) {
		ContactsNearInterface *iface =
			static_cast<ContactsNearInterface *>(plg->GetInterface(1));
		if (iface != NULL && iface->closeView != NULL)
			iface->closeView("near_view", 0);
		paf::Plugin::UnloadAsync(plg, NULL, paf::Plugin::LoadUnloadOption_None);
	}
}

void ContactsNearSetParam(paf::Plugin::InitParam2 *param)
{
	(void)param;
}

/* 0x81025cca */
void ContactsNearInit(paf::Plugin *plugin)
{
	s_nearPlugin = plugin;
	if (plugin != NULL)
		plugin->SetInterface(1, &s_nearInterface);
}

/* 0x81025d00 */
void ContactsNearStart(paf::Plugin *plugin)
{
	if (plugin != NULL) {
		paf::Plugin::PageOpenParam openParam;
		paf::ui::Widget *page =
			plugin->PageOpen(paf::IDParam(kNearRcoPageMain), openParam);
		if (page != NULL) {
			s_nearPlugin = plugin;
			paf::ui::Widget *backBtn = page->FindChild(paf::IDParam(kNearRcoBtnBack), 0);
			if (backBtn != NULL)
				backBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE,
							  new NearButtonListener(0), NULL);
			paf::ui::Widget *nearBtn =
				page->FindChild(paf::IDParam(kNearRcoBtnLaunchNear), 0);
			if (nearBtn != NULL)
				nearBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE,
							  new NearButtonListener(1), NULL);
		}
		s_nearView = new NearProfileView(plugin, page);
	}
	paf::common::MainThreadCallList::Register(OnNearViewUpdate, NULL);
}

/* 0x81025de0 */
void ContactsNearStop(paf::Plugin *plugin)
{
	(void)plugin;
	paf::common::MainThreadCallList::Unregister(OnNearViewUpdate, NULL);
}

/* 0x81025e10 */
void ContactsNearExit(paf::Plugin *plugin)
{
	(void)plugin;
	if (s_nearView != NULL) {
		s_nearView->CancelAllJobs();
		delete s_nearView;
		s_nearView = NULL;
	}
	s_nearPlugin = NULL;
}

} /* namespace npp2 */
