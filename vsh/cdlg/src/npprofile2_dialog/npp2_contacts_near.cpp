/*
 * npp2_contacts_near.cpp: contacts_near_plugin (0x81025cc8..0x8102b128) and
 * FriendsImageCacheManager / FriendsCacheManager / FriendsCacheImage
 * (0x8102b128..0x8102c696) for SceNpProfile2DialogPlugin
 * (vs0:sys/external/libcdlg_npprofile2.suprx).
 */
#define PAF_FOCUS_NOINLINE_SHAPE
#define PAF_WIDGET_NOINLINE_FINDCHILD_STR
#define PAF_WIDGET_NOINLINE_SETFOCUSDIROFF
#define PAF_HANDLER_NOINLINE_ENABLE_EVENT
#define PAF_STRING_NOINLINE_DEFAULT_CTOR
#define PAF_STRING_NOINLINE_PLUS_CSTR
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <cache/cache_base.h>
#include <cache/cache_image.h>
#include <cache/cache_manager.h>
#include <cache/cache_manager_impl.h>
#include <common/char_encoding.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <common/transition.h>
#include <datetime/datetime.h>
#include <file/httpfile.h>
#include <file/localfile.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/gutil.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <image/image.h>
#include <inputdevice/inputdevice.h>
#include <job/job.h>
#include <allocator/heap_allocator.h>
#include <plugin.h>
#include <rtc/rtc.h>
#include <std/new>
#include <thread/thread.h>
#include <timer/timer.h>
#include <widget/w_appicon_simple.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>

#include "npp2_common.h"

extern paf::string shellFormatNumber(int value, int languageCode, const paf::string &countryCode);

extern "C" {
void ScePafMisc_925B7948(paf::cache::CacheImage *cache);
paf::intrusive_ptr<paf::graph::Surface> ScePafGraphics_AD93FF1B(
	paf::graph::SurfacePool *pool, paf::common::SharedPtr<paf::File> fp,
	paf::graph::Surface::LoadOption *option);
paf::intrusive_ptr<paf::graph::Surface> ScePafGraphics_476AB004(
	paf::graph::SurfacePool *pool, void *buf, int64_t size,
	paf::graph::Surface::LoadOption *option);
}

namespace npp2 {

namespace {

/* RCO widget / string / texture hashes for contacts_near_plugin (0x81025cc8..0x8102b128) */
enum {
	kNearRcoPageMain             = 0x8CCCC1ADu,
	kNearRcoRootPanel            = 0x14666A03u,
	kNearRcoBtnBack              = 0x047FDEBBu,
	kNearRcoUserIdText           = 0x5D1FA524u,
	kNearRcoAppIconPlane         = 0x696C86C3u,
	kNearRcoSelfStatPlane1       = 0xB8677345u,
	kNearRcoSelfStatPlane2       = 0xB53D59DBu,
	kNearRcoSelfStatPlane3       = 0x9C26E01Fu,
	kNearRcoSelfStatPlane4       = 0x1EAF8D4Cu,
	kNearRcoMatchingTitleText    = 0x00B6E007u,
	kNearRcoEncounterTitleText   = 0x52BED35Bu,
	kNearRcoEncounterIconPlane   = 0x95E5CBD6u,
	kNearRcoEncounterCountText   = 0x97F13236u,
	kNearRcoEncounterPlusPlane   = 0xF544984Bu,
	kNearRcoEncounterUnitText    = 0x3CBDECE8u,
	kNearRcoSectionTitleText     = 0x92F2F56Cu,
	kNearRcoCommentText          = 0xB5D4A7CAu,
	kNearRcoLastUpdateText       = 0x27BCC732u,
	kNearRcoHotGamesHeaderText   = 0x26252427u,
	kNearRcoSelfHeaderText       = 0x133D570Cu,
	kNearRcoSelfTimesFirst       = 0xC06534D1u,
	kNearRcoSelfCountFirst       = 0x1D258719u,
	kNearRcoSelfTimesSecond      = 0x5930B3D2u,
	kNearRcoSelfCountSecond      = 0xDCF038EEu,
	kNearRcoSelfTimesThird       = 0xEE4B0C66u,
	kNearRcoSelfCountThird       = 0x407786E7u,
	kNearRcoDistanceValText      = 0x095B3FCFu,
	kNearRcoDistanceUnitText     = 0x2E57C091u,
	kNearRcoPrivateNoticeText    = 0xD6D45929u,
	kNearRcoCommentBgPlane       = 0x8AD2383Au,
	kNearRcoDateIconPlane        = 0x23ADBBDAu,

	/* String & texture resource hashes */
	kNearRcoStrHotGamesHeader    = 0xABB3B545u,
	kNearRcoTexThumbMask         = 0x7DA384C1u,
	kNearRcoStrSelfHeader        = 0x2127C128u,
	kNearRcoStrUnitKm            = 0x90FFCC8Au,
	kNearRcoStrUnitMile          = 0xA9B23AF4u,
	kNearRcoStrUnitMiles         = 0xF940E866u,
	kNearRcoStrPrivateNotice     = 0x95FCD201u,
	kNearRcoStrSelfSection       = 0xF470BCCEu,
	kNearRcoStrMatchingTitle     = 0xB44F45FDu,
	kNearRcoTexMatchingEmpty     = 0x99F28760u,
	kNearRcoTexMatchingFull      = 0x7D13DDE1u,
	kNearRcoStrEncounterTitle    = 0x3FCD675Fu,
	kNearRcoStrEncounterSingular = 0x6F56903Fu,
	kNearRcoStrEncounterPlural   = 0x4302EB8Fu,
	kNearRcoStrOtherSection      = 0x6B3C9232u,
	kNearRcoStrCommentFallback   = 0x07D242F6u,
	kNearRcoStrHotLabel          = 0xCF1A4775u,

	kNearMaxGames                = 5,
	kNearMaxMatchingSlots        = 5,
	kNearJobQueueStackSize       = 0x4000u,
	kNearSysmoduleId             = 0x8000001Au
};

static const char kCacheManagerName[] = "friends_image_cacheman";
static const char kCacheSubDir[]      = "/cache/friends/";
static const char kHttpPrefix[]       = "http://";

template <typename WidgetT>
static inline __attribute__((always_inline)) WidgetT *FindTypedChild(
	paf::ui::Widget *root, const paf::IDParam &id)
{
	if (root->FindChild(id, 0) != NULL) {
		paf::ui::Widget *child = root->FindChild(id, 0);
		if (child->IsInherit(WidgetT::TypeName()))
			return static_cast<WidgetT *>(root->FindChild(id, 0));
	}
	return NULL;
}

template <typename WidgetT>
static inline __attribute__((always_inline)) WidgetT *FindTypedChildByName(
	paf::ui::Widget *root, const char *name)
{
	paf::ui::Widget *child = root->FindChild(name, 0);
	if (child != NULL && child->IsInherit(WidgetT::TypeName()))
		return static_cast<WidgetT *>(child);
	return NULL;
}

/* 0x81060fa0: Convert a UTF-8 paf::string to a newly constructed paf::wstring */
static __attribute__((noinline)) paf::wstring NearUtf8ToUtf16(const paf::string &src, int flags = 0)
{
	paf::wstring out;
	paf::common::Utf8ToUtf16(src, &out, flags);
	return out;
}

/* 312B: Per-game entry inside NearSelfProfileInfo / NearOtherProfileInfo */
struct NearProfileGameEntry {
	SceInt32 hotCount;
	uint8_t titleMeta[51];
	char titleName[129];
	char thumbnailUrl[128];
};
typedef char NearProfileGameEntrySize[sizeof(NearProfileGameEntry) == 312 ? 1 : -1];

/* 1792B: Self Near profile payload filled by SceNearProfile_773510AF */
struct NearSelfProfileInfo {
	SceInt32 statCount1;
	SceInt32 statCount2;
	SceInt32 statCount3;
	SceInt32 distanceUnit;
	SceInt32 distanceMeters;
	uint8_t isPrivate;
	uint8_t pad[3];
	uint64_t lastUpdateTick;
	char comment[196];
	SceInt32 gameCount;
	NearProfileGameEntry games[kNearMaxGames];
};
typedef char NearSelfProfileInfoSize[sizeof(NearSelfProfileInfo) == 1792 ? 1 : -1];

/* 1776B: Other player's Near profile payload filled by SceNearProfile_6CAE5051 */
struct NearOtherProfileInfo {
	SceInt32 matchingScore;
	SceInt32 encounterCount;
	uint64_t lastEncounterTick;
	char comment[196];
	SceInt32 gameCount;
	NearProfileGameEntry games[kNearMaxGames];
};
typedef char NearOtherProfileInfoSize[sizeof(NearOtherProfileInfo) == 1776 ? 1 : -1];

/* 24B: On-disk cache header validated by OpenCachedHttpFile (0x8102bde4) */
struct FriendsDiskCacheHeader {
	SceUInt32 magic;
	SceUInt32 version;
	SceInt64 dataSize;
	SceUInt32 urlLength;
	SceUInt32 reserved;
};

/* Forward declarations for contacts_near_plugin */
class NearProfileView;
static paf::Plugin *s_nearPlugin = NULL;
static NearProfileView *s_nearView = NULL;

/* FriendsImageCacheManager global singleton state (0x8108f0e0 / 0x81090758 / 0x8109075c) */
static FriendsImageCacheManager *s_friendsImageCache = NULL;
static SceInt32 s_friendsCacheInitialized = 0;
static bool s_friendsCacheTerminating = false;

/* ---------------- FriendsCacheImage & Disk Cache (0x8102b3e8..0x8102c694) ---------------- */

/* 0x8102bcf8: Resolve mounted friends disk cache directory */
__attribute__((noinline)) static paf::string BuildFriendsDiskCacheDir()
{
	paf::string mountPoint;
	if (GetFriendsDbMountPoint(mountPoint) < 0)
		return paf::string("");
	mountPoint.append(kCacheSubDir);
	return mountPoint;
}

/* 0x8102bde4: Open HTTP image from disk cache if valid header matches, else HttpFile::Open */
__attribute__((noinline)) static paf::common::SharedPtr<paf::File> OpenCachedHttpFile(
	const char *url, SceInt32 *outError)
{
	if (url == NULL)
		return paf::HttpFile::Open(static_cast<const char *>(NULL), outError, 0);

	paf::string urlStr(url);
	if (urlStr.find(kHttpPrefix) == paf::string::npos)
		return paf::LocalFile::Open(url, 1, 0, outError);

	SceUInt8 digest[16];
	sce_paf_memset(digest, 0, sizeof(digest));
	if (sceMd5Digest(url, sce_paf_strlen(url), digest) >= 0) {
		char hexName[33];
		sce_paf_snprintf(
			hexName, sizeof(hexName),
			"%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
			digest[0], digest[1], digest[2], digest[3],
			digest[4], digest[5], digest[6], digest[7],
			digest[8], digest[9], digest[10], digest[11],
			digest[12], digest[13], digest[14], digest[15]);
		paf::string cachePath = BuildFriendsDiskCacheDir();
		if (!cachePath.empty()) {
			cachePath.append(hexName);
			paf::common::SharedPtr<paf::File> localFile =
				paf::LocalFile::Open(cachePath.c_str(), 1, 0, outError);
			if (localFile.get() != NULL && outError != NULL && *outError >= 0) {
				FriendsDiskCacheHeader hdr;
				if (localFile->Read(&hdr, sizeof(hdr)) >=
				    static_cast<SceInt32>(sizeof(hdr)) &&
				    hdr.magic == 0x80101C00u && hdr.version == 1u) {
					char *storedUrl = new char[hdr.urlLength + 1u];
					sce_paf_memset(storedUrl, 0, hdr.urlLength + 1u);
					SceInt32 nRead = localFile->Read(storedUrl, hdr.urlLength);
					if (nRead >= 0 &&
					    static_cast<SceUInt32>(nRead) >= hdr.urlLength) {
						SceInt64 totalSize = localFile->GetFileSize();
						SceInt64 payloadSize =
							totalSize -
							static_cast<SceInt64>(hdr.urlLength +
									      sizeof(hdr));
						if (sce_paf_strcmp(url, storedUrl) == 0 &&
						    payloadSize == hdr.dataSize) {
							delete[] storedUrl;
							return localFile;
						}
					}
					delete[] storedUrl;
				}
				localFile->Close();
			}
		}
	}

	if (outError != NULL)
		*outError = 0;
	return paf::HttpFile::Open(url, outError, 0);
}

/* 0x8108bb1c / 0x8108bb64: Custom paf::cache::CacheImage subclass with disk cache lookup */
class FriendsCacheImage : public paf::cache::CacheImage {
public:
	/* 0x8102bcac */
	__attribute__((noinline)) static FriendsCacheImage *CreateCacheInstance(
		paf::cache::CacheManagerImpl *manager,
		const paf::cache::CacheImage::Option *option)
	{
		void *mem;
		if (manager->m_cache_instance_heap != NULL)
			mem = manager->m_cache_instance_heap->sce_paf_malloc(
				sizeof(FriendsCacheImage));
		else
			mem = sce_paf_malloc(sizeof(FriendsCacheImage));
		return new (mem) FriendsCacheImage(manager, option);
	}

	FriendsCacheImage(paf::cache::CacheManagerImpl *manager,
			  const paf::cache::CacheImage::Option *option)
		: paf::cache::CacheImage(manager, option)
	{
	}

	virtual ~FriendsCacheImage()
	{
	}

	/* 0x8102b480 */
	virtual int32_t JobRun()
	{
		int32_t ret = 0;
		if (m_job->IsCanceled() == true)
			return kErrCacheNotFound;
		paf::cache::CacheManagerImpl *manager = m_manager;
		if (manager == NULL)
			return kErrCacheDecode;
		if (manager->m_is_shutdown)
			return kErrCacheExpired;

		if (m_load_step == LoadStep_Direct) {
			paf::common::SharedPtr<paf::File> fp;
			if (m_open_func != NULL) {
				fp = m_open_func(m_path.c_str(), m_open_userdata, &ret);
			} else if (paf::cache::CacheManager::IsHttpFile(m_path)) {
				fp = OpenCachedHttpFile(m_path.c_str(), &ret);
			} else {
				fp = paf::LocalFile::Open(m_path.c_str(), 1, 0, &ret);
			}
			if (fp.get() == NULL) {
				Clear();
				return ret;
			}
			if (m_job->IsCanceled() == true) {
				fp->Close();
				return kErrCacheNotFound;
			}

			paf::intrusive_ptr<paf::graph::Surface> surface;
			paf::graph::Surface::LoadOption option;
			option.decode_heap = m_manager->m_instant_heap;
			option.alloc_heap = AllocHeap;
			option.alloc_heap_userdata = this;
			option.free_heap = FreeHeap;
			option.free_heap_userdata = this;
			option.alloc_surface = AllocSurface;
			option.alloc_surface_userdata = this;
			option.cancel = IsCancel;
			option.cancel_userdata = this;
			option.sub_rect = m_sub_rect;
			option.scale = m_scale;
			option.resize_type = m_resize_type;
			option.read_size = m_read_size;
			option.read_offset = m_read_offset;
			option.direct_load = m_direct_load;
			if (m_image_order != ImageOrder_NONE) {
				option.image_order = m_image_order;
				option.image_order_param = m_image_order_param;
				surface = ScePafGraphics_AD93FF1B(
					m_manager->m_surface_pool, fp, &option);
			} else {
				surface = paf::graph::Surface::Load(
					m_manager->m_surface_pool, fp, &option);
			}
			ret = option.error;
			if (ret < 0) {
				m_surface.clear();
				fp->Close();
				return ret;
			}
			fp->Close();
			paf::cache::CacheManagerImpl::m_rmutex.Lock();
			m_surface = surface;
			m_data = option.data_buff;
			m_size = option.size;
			if (!m_manager->m_cache_longlife_heap)
				m_data = NULL;
			paf::cache::CacheManagerImpl::m_rmutex.Unlock();
			return ret;
		} else if (m_load_step == LoadStep_ReadFile) {
			if (m_data == NULL && m_size == 0)
				ret = LoadFile();
			return ret;
		} else if (m_load_step == LoadStep_Decode) {
			paf::intrusive_ptr<paf::graph::Surface> surface;
			paf::graph::Surface::LoadOption option;
			option.decode_heap = manager->m_instant_heap;
			option.alloc_surface = AllocSurface;
			option.alloc_surface_userdata = this;
			option.cancel = IsCancel;
			option.cancel_userdata = this;
			option.sub_rect = m_sub_rect;
			option.scale = m_scale;
			option.resize_type = m_resize_type;
			option.read_size = m_read_size;
			option.read_offset = m_read_offset;
			option.direct_load = m_direct_load;
			if (m_image_order != ImageOrder_NONE) {
				option.image_order = m_image_order;
				option.image_order_param = m_image_order_param;
				surface = ScePafGraphics_476AB004(
					manager->m_surface_pool, m_data, m_size, &option);
			} else {
				surface = paf::graph::Surface::Load(
					manager->m_surface_pool, m_data, m_size, &option);
			}
			ret = option.error;
			paf::cache::CacheManagerImpl::m_rmutex.Lock();
			if (ret < 0) {
				if (!m_manager->m_cache_longlife_heap) {
					FreeHeap(m_data, this);
					m_data = NULL;
					m_size = 0;
				}
				m_surface.clear();
			} else {
				m_surface = surface;
				if (!m_manager->m_cache_longlife_heap) {
					FreeHeap(m_data, this);
					m_data = NULL;
					m_size = 0;
				}
			}
			paf::cache::CacheManagerImpl::m_rmutex.Unlock();
			return ret;
		}
		return ret;
	}

	/* 0x8102bbea */
	virtual int32_t JobFinish(int32_t result, bool &is_finished)
	{
		int32_t ret = 0;
		paf::cache::CacheManagerImpl::m_rmutex.Lock();
		if (m_manager == NULL) {
			ret = kErrCacheDecode;
		} else {
			if (result < 0) {
				Clear();
				m_surface.clear();
			}
			m_error = result;
			if (result < 0) {
				is_finished = true;
				m_retry_count = 0;
				Touch();
			} else if (m_load_step == LoadStep_ReadFile) {
				if (m_manager->m_is_shutdown) {
					is_finished = true;
					m_load_step = LoadStep_ReadFile;
					ret = kErrCacheExpired;
				} else {
					is_finished = false;
					m_jobq[0] = paf::cache::CacheManager::GetJobQueue(
						paf::cache::CacheManager::JobQueueType_Operating);
					m_load_step = LoadStep_Decode;
				}
			} else if (m_load_step == LoadStep_Decode || m_load_step == LoadStep_Direct) {
				is_finished = true;
				ScePafMisc_925B7948(this);
				Touch();
			}
		}
		m_job = NULL;
		paf::cache::CacheManagerImpl::m_rmutex.Unlock();
		return ret;
	}
};

/* 0x8102b3e8 / 0x8102b400: Custom CacheManager creating FriendsCacheImage instances */
class FriendsCacheManager : public paf::cache::CacheManager {
public:
	/* 0x8102b3e8 */
	__attribute__((noinline)) explicit FriendsCacheManager(
		const paf::cache::CacheManager::Params *params)
		: paf::cache::CacheManager(params)
	{
	}

	virtual ~FriendsCacheManager()
	{
	}

	/* 0x8102b400 */
	virtual int32_t CreateCache(
		const paf::string &path,
		paf::intrusive_ptr<paf::cache::CacheImageInterface> &ptr,
		const paf::cache::CacheImage::Option *option,
		paf::job::JobQueue *loadQueue,
		paf::job::JobQueue *decodeQueue)
	{
		paf::cache::CacheManagerImpl::m_rmutex.Lock();
		if (m_impl == NULL) {
			paf::cache::CacheManagerImpl::m_rmutex.Unlock();
			return kErrCacheAlloc;
		}
		if (m_impl->m_is_shutdown) {
			paf::cache::CacheManagerImpl::m_rmutex.Unlock();
			return kErrCacheExpired;
		}
		paf::job::JobQueue *queue = GetJobQueue(path, loadQueue);
		int32_t ret = m_impl->CreateCache<FriendsCacheImage,
						  paf::cache::CacheImageInterface>(
			path, ptr, option, queue, decodeQueue);
		paf::cache::CacheManagerImpl::m_rmutex.Unlock();
		return ret;
	}
};

/* ---------------- SceNearUserProfileJob (0x8102a810..0x8102a97c) ---------------- */

/* 88B: Worker job fetching Near profile via SceNearProfile imports */
class SceNearUserProfileJob : public paf::job::JobItem {
public:
	/* 0x8102a810 */
	__attribute__((noinline)) SceNearUserProfileJob(
		const SceNpId *npId, NearSelfProfileInfo *selfOut,
		NearOtherProfileInfo *otherOut)
		: paf::job::JobItem("SceNearUserProfileJob", NULL),
		  m_client(NULL),
		  m_result(0),
		  m_isSelf(false),
		  m_selfOut(selfOut),
		  m_otherOut(otherOut),
		  m_finished(false)
	{
		m_npId = *npId;
	}

	/* 0x8102a884 / 0x8102a8a0 */
	virtual ~SceNearUserProfileJob()
	{
	}

	/* 0x8102a8c0 */
	virtual void Cancel()
	{
		if (m_client != NULL)
			SceNearProfile_4172E56B(m_client);
	}

	/* 0x8102a8cc */
	virtual SceInt32 Run()
	{
		if (m_selfOut == NULL || m_otherOut == NULL)
			return kErrNearUnavailable;

		SceInt32 loadRet = SubPluginLoadSysmodule(kNearSysmoduleId);
		if (loadRet < 0)
			return loadRet;

		void *raw = operator new(4);
		void *client = (raw != NULL) ? SceNearProfile_D595DAE0(raw) : NULL;
		m_client = client;

		SceInt32 opRet;
		if (client != NULL) {
			opRet = SceNearProfile_198A0293(client, &m_npId, &m_isSelf);
			if (opRet == 0) {
				if (m_isSelf)
					opRet = SceNearProfile_773510AF(m_client, m_selfOut, 0);
				else
					opRet = SceNearProfile_6CAE5051(m_client, &m_npId,
									m_otherOut);
			}
		} else {
			opRet = kErrNearUnavailable;
		}
		m_result = opRet;

		if (m_client != NULL) {
			void *destroyed = SceNearProfile_58780C39(m_client);
			operator delete(destroyed);
			m_client = NULL;
		}
		return SubPluginUnloadSysmodule(kNearSysmoduleId);
	}

	/* 0x8102a974 */
	virtual void Finish(SceInt32 err)
	{
		(void)err;
		m_finished = true;
	}

	SceNpId m_npId;
	void *m_client;
	SceInt32 m_result;
	bool m_isSelf;
	NearSelfProfileInfo *m_selfOut;
	NearOtherProfileInfo *m_otherOut;
	bool m_finished;
};
typedef char SceNearUserProfileJobSize[sizeof(SceNearUserProfileJob) == 88 ? 1 : -1];

/* ---------------- NearJobImageLoad (0x8102a97c..0x8102b128) ---------------- */

/* 80B: Worker job loading game thumbnail texture via HttpFile / LocalFile */
class NearJobImageLoad : public paf::job::JobItem {
public:
	/* 0x8102a97c */
	__attribute__((noinline)) NearJobImageLoad(
		const char *url, paf::ui::Widget *rootWidget,
		const paf::IDParam &widgetId,
		const paf::intrusive_ptr<paf::graph::Surface> &maskSurface)
		: paf::job::JobItem("NearJobImageLoad", NULL),
		  m_url(url),
		  m_surface(),
		  m_file(),
		  m_rootWidget(rootWidget),
		  m_widgetId(widgetId),
		  m_maskSurface(maskSurface),
		  m_finished(false)
	{
		m_file.reset();
	}

	/* 0x8102aa5a / 0x8102ab1c */
	__attribute__((noinline)) virtual ~NearJobImageLoad()
	{
		m_surface.clear();
		m_maskSurface.clear();
	}

	/* 0x8102ab2c */
	virtual void Cancel()
	{
		paf::job::JobItem::Cancel();
		if (m_file.get() != NULL)
			m_file->Abort();
	}

	/* 0x8102ab40 */
	static bool IsCancelCallback(void *userdata)
	{
		NearJobImageLoad *self = static_cast<NearJobImageLoad *>(userdata);
		if (self != NULL)
			return self->IsCanceled();
		return false;
	}

	/* 0x8102ab52 */
	__attribute__((noinline)) paf::intrusive_ptr<paf::graph::Surface> LoadImage(
		const char *url, void *resource)
	{
		if (IsCanceled() || resource == NULL)
			return paf::intrusive_ptr<paf::graph::Surface>();

		SceInt32 openErr = 0;
		paf::string urlStr(url);
		if (urlStr.find(kHttpPrefix) != paf::string::npos)
			m_file = paf::HttpFile::Open(url, &openErr, 0);
		else
			m_file = paf::LocalFile::Open(url, 1, 0, &openErr);

		if (m_file.get() == NULL)
			return paf::intrusive_ptr<paf::graph::Surface>();

		paf::intrusive_ptr<paf::graph::Surface> surf;
		paf::graph::Surface::LoadOption loadOpt;
		loadOpt.cancel = IsCancelCallback;
		loadOpt.cancel_userdata = this;
		loadOpt.keep_aspect = true;
		loadOpt.resize_type = paf::image::ImageResizeType_Linear;
		if (!IsCanceled()) {
			surf = paf::graph::Surface::Load(
				paf::gutil::GetDefaultSurfacePool(), m_file, &loadOpt);
		}
		if (m_file.get() != NULL) {
			m_file->Close();
			m_file.reset();
		}
		return surf;
	}

	/* 0x8102afe4 */
	virtual SceInt32 Run()
	{
		if (!IsCanceled() && !m_url.empty()) {
			paf::Plugin *plg = paf::Plugin::Find("contacts_near_plugin");
			if (plg != NULL)
				m_surface = LoadImage(m_url.c_str(), plg->m_surface_pool);
		}
		return 0;
	}

	/* 0x8102b05a */
	virtual void Finish(SceInt32 err)
	{
		(void)err;
		m_finished = true;
		if (IsCanceled() || m_surface.get() == NULL)
			return;
		if (m_rootWidget == NULL || m_rootWidget->m_parent == NULL)
			return;
		paf::ui::Plane *plane = FindTypedChild<paf::ui::Plane>(m_rootWidget, m_widgetId);
		if (plane != NULL) {
			static_cast<paf::ui::Widget *>(plane)->SetTexture(m_surface);
			if (m_maskSurface.get() != NULL) {
				paf::graph::DrawObj *drawObj = plane->GetDrawObj(0);
				if (drawObj == NULL)
					return;
				drawObj->SetTexture(m_maskSurface, 1);
			}
			plane->Show(0xff, NULL, NULL, 0.0f);
		}
	}

	paf::string m_url;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
	paf::common::SharedPtr<paf::File> m_file;
	paf::ui::Widget *m_rootWidget;
	paf::IDParam m_widgetId;
	paf::intrusive_ptr<paf::graph::Surface> m_maskSurface;
	bool m_finished;
};
typedef char NearJobImageLoadSize[sizeof(NearJobImageLoad) == 80 ? 1 : -1];

/* ---------------- DateTime & Number Formatting Helpers (0x81027f6c..0x8102820a) ---------------- */

/* 0x81027f6c: Convert UTC RTC tick to localized "%c" date/time string */
__attribute__((noinline)) static paf::wstring FormatNearRtcDateTime(const paf::rtc::Tick *utcTick)
{
	paf::datetime::DateTime dt(0, 0, 0, 0, 0, 0, 0);
	if (*utcTick != 0) {
		paf::rtc::Tick localTick = 0;
		if (paf::rtc::ConvertUtcToLocalTime(utcTick, &localTick) != 0)
			return paf::wstring(L"");
		dt = paf::datetime::DateTime::ConvertRtcTickToDateTime(&localTick);
	} else {
		dt.m_parse_failed = true;
	}
	wchar_t buf[128];
	dt.Format(buf, 128, L"%c", false);
	return paf::wstring(buf);
}

/* 0x81028066: Format integer using system language & NP country locale */
__attribute__((noinline)) static paf::wstring FormatNearNumber(SceInt32 value)
{
	int lang = 0;
	paf::string utf8Text;
	if (sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &lang) != 0) {
		utf8Text = "---";
	} else {
		char country[4];
		country[0] = '\0';
		country[1] = '\0';
		country[2] = '\0';
		if (sceRegMgrGetKeyStr("/CONFIG/NP", "country", country, 3, 0) != 0) {
			utf8Text = "---";
		} else {
			paf::string countryStr(country);
			paf::string formatted = shellFormatNumber(value, lang, countryStr);
			if (!formatted.empty())
				utf8Text = formatted;
			else
				utf8Text = "---";
		}
	}
	paf::wstring wideText;
	paf::common::Utf8ToUtf16(utf8Text, &wideText, 0);
	return wideText;
}

/* ---------------- NearProfileView (0x810260a0..0x8102a810) ---------------- */

static void OnNearIconDecideStatic(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userdata);
static void OnNearCloseTimerStatic(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userdata);

/* 3680B: Main contacts_near_plugin view controller */
class NearProfileView {
public:
	/* 0x810260b6 (vtable slot 0) */
	virtual void OnNearIconDecide(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		(void)type;
		(void)self;
		(void)e;
		if (m_state == 0)
			sceAppMgrLaunchAppByUri(0x20000, "near:1,PlayerProfile");
	}

	/* 0x810262d8 (vtable slot 1) */
	virtual void OnCloseTimer(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		(void)type;
		(void)self;
		(void)e;
		if (m_state == 5) {
			for (int i = 0; i < kNearMaxGames; ++i) {
				if (m_imageJobs[i].get() != NULL)
					m_imageJobs[i]->Cancel();
			}
			if (m_profileJob.get() != NULL)
				m_profileJob->Cancel();
			m_state = 7;
		}
	}

	/* 0x81027950 */
	__attribute__((noinline)) NearProfileView(paf::Plugin *plugin, paf::ui::Widget *page)
		: m_plugin(plugin),
		  m_page(page),
		  m_jobQueue(NULL),
		  m_state(2),
		  m_closeAction(0),
		  m_reserved(0)
	{
		sce_paf_memset(&m_selfProfile, 0, sizeof(m_selfProfile));
		sce_paf_memset(&m_otherProfile, 0, sizeof(m_otherProfile));
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));

		paf::rtc::Tick tick = 0;
		paf::rtc::GetCurrentTick(&tick);
		sce_paf_srand(static_cast<unsigned int>(tick));

		paf::job::JobQueue::Option qOpt;
		qOpt.numThreads = 1;
		qOpt.priority = paf::thread::GetPriority()->low;
		qOpt.stackSize = kNearJobQueueStackSize;
		m_jobQueue = new paf::job::JobQueue("SceNearUseProfileJobQueue", &qOpt);
		InitWidgets();
	}

	/* 0x81027a38 / 0x81027b14 (vtable slots 2/3) */
	__attribute__((noinline)) virtual ~NearProfileView()
	{
	}

	/* 0x810260d2 */
	__attribute__((noinline)) SceInt32 BeginBackClose()
	{
		if (m_state != 0)
			return m_state;
		float time = ScePafCommon_B48C9BDC(
			0.0f, m_page, static_cast<paf::common::transition::Type>(22), false, false);
		m_page->SetTimerListener(
			0x01000001, time,
			new paf::ui::EventCBListener(OnNearCloseTimerStatic, this));
		ScePafMisc_CAABF0B0(127, time);
		m_state = 5;
		m_closeAction = 1;
		return 1;
	}

	/* 0x81026162 */
	__attribute__((noinline)) void StartFadeOut(SceInt32 closeAction)
	{
		paf::ui::Widget *panel = m_page->FindChild(paf::IDParam(kNearRcoRootPanel), 0);
		if (panel != NULL) {
			paf::Timer *timer = new paf::Timer(200.0f, 0, 0, -1, NULL);
			panel->Hide(0xff, timer, NULL, 0.0f);
		}
		m_closeAction = closeAction;
		m_state = 3;
	}

	/* 0x810262aa */
	__attribute__((noinline)) void RequestClose(bool checkIdle)
	{
		if (!checkIdle || m_state == 0)
			StartFadeOut(2);
	}

	/* 0x81026314: Initialize Near view widgets, AppIconSimple button, and placeholders */
	__attribute__((noinline)) void InitWidgets()
	{
		char nameBuf[256];

		paf::ui::Text *userIdText =
			FindTypedChild<paf::ui::Text>(m_page, paf::IDParam(kNearRcoUserIdText));
		if (userIdText != NULL)
			userIdText->Hide(0xff, NULL, NULL, 0.0f);

		paf::ui::Plane *appIconPlane =
			FindTypedChild<paf::ui::Plane>(m_page, paf::IDParam(kNearRcoAppIconPlane));
		if (appIconPlane != NULL) {
			paf::math::v4 zeroColor(0.0f, 0.0f, 0.0f, 0.0f);
			appIconPlane->SetColor(zeroColor, NULL, paf::ui::Widget::ANIM_COLOR, 0,
					       0.0f, NULL, NULL);
			paf::ui::AppIconSimple *appIcon =
				new paf::ui::AppIconSimple(appIconPlane, NULL);
			if (appIcon != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> iconTex;
				static_cast<paf::ui::Widget *>(appIconPlane)->GetTexture(iconTex);
				static_cast<paf::ui::Widget *>(appIcon)->SetTexture(iconTex);

				paf::math::v4 *planeSize = appIconPlane->GetSize(0);
				appIcon->SetSize(*planeSize, NULL, paf::ui::Widget::ANIM_SIZE, 0,
						 0.0f, NULL, NULL);

				paf::ui::FocusShape shape;
				shape.m_shape = 4;
				shape.m_size = paf::math::v2(
					appIconPlane->GetSize(0)->extract_x() + 16.0f,
					appIconPlane->GetSize(0)->extract_y() + 16.0f);
				ScePafWidget_13B246E0(appIcon, &shape);
				appIcon->EnableTap(true);
				appIcon->AddEventCallback(0x10000001, OnNearIconDecideStatic, this);

				paf::ui::Widget *backBtn =
					m_page->FindChild(paf::IDParam(kNearRcoBtnBack), 0);
				if (backBtn != NULL) {
					backBtn->SetFocusDirectionOff(false);
					backBtn->SetFocusDirectionWidget(3, appIcon);
					appIcon->SetFocusDirectionWidget(2, backBtn);
					paf::ui::Widget *hostBack = SubPluginGetBackButton();
					if (hostBack != NULL) {
						backBtn->SetFocusDirectionWidget(2, hostBack);
						hostBack->SetFocusDirectionWidget(3, backBtn);
					}
				}
				appIcon->EnableEvent(0x450);
			}
		}

		paf::ui::Plane *statPlaneFirst =
			FindTypedChild<paf::ui::Plane>(m_page, paf::IDParam(kNearRcoSelfStatPlane1));
		if (statPlaneFirst != NULL)
			statPlaneFirst->Hide(0xff, NULL, NULL, 0.0f);
		paf::ui::Plane *statPlaneSecond =
			FindTypedChild<paf::ui::Plane>(m_page, paf::IDParam(kNearRcoSelfStatPlane2));
		if (statPlaneSecond != NULL)
			statPlaneSecond->Hide(0xff, NULL, NULL, 0.0f);
		paf::ui::Plane *statPlaneThird =
			FindTypedChild<paf::ui::Plane>(m_page, paf::IDParam(kNearRcoSelfStatPlane3));
		if (statPlaneThird != NULL)
			statPlaneThird->Hide(0xff, NULL, NULL, 0.0f);
		paf::ui::Plane *statPlaneFourth =
			FindTypedChild<paf::ui::Plane>(m_page, paf::IDParam(kNearRcoSelfStatPlane4));
		if (statPlaneFourth != NULL)
			statPlaneFourth->Hide(0xff, NULL, NULL, 0.0f);
		paf::ui::Text *matchTitle =
			FindTypedChild<paf::ui::Text>(m_page, paf::IDParam(kNearRcoMatchingTitleText));
		if (matchTitle != NULL)
			matchTitle->Hide(0xff, NULL, NULL, 0.0f);

		for (int i = 1; i <= kNearMaxMatchingSlots; ++i) {
			sce_paf_snprintf(nameBuf, sizeof(nameBuf),
					 "pp_matching_default_color0%d", i);
			paf::ui::Plane *defCol = FindTypedChildByName<paf::ui::Plane>(m_page, nameBuf);
			if (defCol != NULL)
				defCol->Hide(0xff, NULL, NULL, 0.0f);

			sce_paf_snprintf(nameBuf, sizeof(nameBuf),
					 "pp_matching_fill_color0%d", i);
			paf::ui::Plane *fillCol = FindTypedChildByName<paf::ui::Plane>(m_page, nameBuf);
			if (fillCol != NULL)
				fillCol->Hide(0xff, NULL, NULL, 0.0f);

			sce_paf_snprintf(nameBuf, sizeof(nameBuf), "pp_matching_frame0%d", i);
			paf::ui::Plane *frame = FindTypedChildByName<paf::ui::Plane>(m_page, nameBuf);
			if (frame != NULL)
				frame->Hide(0xff, NULL, NULL, 0.0f);
		}

		paf::ui::Text *encTitle = FindTypedChild<paf::ui::Text>(
			m_page, paf::IDParam(kNearRcoEncounterTitleText));
		if (encTitle != NULL)
			encTitle->Hide(0xff, NULL, NULL, 0.0f);
		paf::ui::Plane *encIcon = FindTypedChild<paf::ui::Plane>(
			m_page, paf::IDParam(kNearRcoEncounterIconPlane));
		if (encIcon != NULL)
			encIcon->Hide(0xff, NULL, NULL, 0.0f);
		paf::ui::Text *encCount = FindTypedChild<paf::ui::Text>(
			m_page, paf::IDParam(kNearRcoEncounterCountText));
		if (encCount != NULL)
			encCount->Hide(0xff, NULL, NULL, 0.0f);
		paf::ui::Plane *encPlus = FindTypedChild<paf::ui::Plane>(
			m_page, paf::IDParam(kNearRcoEncounterPlusPlane));
		if (encPlus != NULL)
			encPlus->Hide(0xff, NULL, NULL, 0.0f);
		paf::ui::Text *encUnit = FindTypedChild<paf::ui::Text>(
			m_page, paf::IDParam(kNearRcoEncounterUnitText));
		if (encUnit != NULL)
			encUnit->Hide(0xff, NULL, NULL, 0.0f);
		paf::ui::Text *secTitle = FindTypedChild<paf::ui::Text>(
			m_page, paf::IDParam(kNearRcoSectionTitleText));
		if (secTitle != NULL)
			secTitle->Hide(0xff, NULL, NULL, 0.0f);

		paf::ui::Text *commentText =
			FindTypedChild<paf::ui::Text>(m_page, paf::IDParam(kNearRcoCommentText));
		if (commentText != NULL)
			commentText->SetString(paf::wstring(L"-"));

		paf::ui::Text *lastUpdText =
			FindTypedChild<paf::ui::Text>(m_page, paf::IDParam(kNearRcoLastUpdateText));
		if (lastUpdText != NULL)
			lastUpdText->SetString(paf::wstring(L"-"));

		paf::ui::Text *hotHeader =
			FindTypedChild<paf::ui::Text>(m_page, paf::IDParam(kNearRcoHotGamesHeaderText));
		if (hotHeader != NULL) {
			const wchar_t *str =
				m_plugin->GetString(paf::IDParam(kNearRcoStrHotGamesHeader));
			hotHeader->SetString(paf::wstring(str));
		}

		for (int i = 1; i <= kNearMaxGames; ++i) {
			sce_paf_snprintf(nameBuf, sizeof(nameBuf), "pp_gamethumbnail0%d", i);
			paf::ui::Plane *thumb = FindTypedChildByName<paf::ui::Plane>(m_page, nameBuf);
			if (thumb != NULL) {
				paf::graph::DrawObj *drawObj = thumb->GetDrawObj(0);
				if (drawObj != NULL) {
					paf::intrusive_ptr<paf::graph::Surface> maskTex =
						m_plugin->GetTexture(
							paf::IDParam(kNearRcoTexThumbMask));
					drawObj->SetTexture(maskTex, 1);
				}
			}

			sce_paf_snprintf(nameBuf, sizeof(nameBuf), "pp_gametitle_text0%d", i);
			paf::ui::Text *titleW = FindTypedChildByName<paf::ui::Text>(m_page, nameBuf);
			if (titleW != NULL)
				titleW->SetString(paf::wstring(L"-"));

			sce_paf_snprintf(nameBuf, sizeof(nameBuf), "pp_hot_text0%d", i);
			paf::ui::Text *hotW = FindTypedChildByName<paf::ui::Text>(m_page, nameBuf);
			if (hotW != NULL)
				hotW->SetString(paf::wstring(L"-"));
		}

		float time = ScePafCommon_6CF3A3C8(
			0.0f, m_page, static_cast<paf::common::transition::Type>(22), false, false);
		m_page->SetTimerListener(
			0x01000001, time, new paf::ui::EventCBListener(NULL, this));
		ScePafMisc_CAABF0B0(127, time);
	}

	/* 0x81027b24 */
	__attribute__((noinline)) void StartProfileJob(const SceNpId *npId)
	{
		if (m_jobQueue == NULL)
			return;
		m_profileJob = paf::common::SharedPtr<SceNearUserProfileJob>(
			new SceNearUserProfileJob(npId, &m_selfProfile, &m_otherProfile));
		paf::common::SharedPtr<paf::job::JobItem> baseJob(m_profileJob);
		m_jobQueue->Enqueue(baseJob);
	}

	/* 0x81027cf2 */
	__attribute__((noinline)) void Open(const SubPluginHostArg *arg)
	{
		m_npId = arg->m_npId;
		paf::string handleStr(arg->m_npId.handle.data);
		paf::ui::Text *userIdText =
			FindTypedChild<paf::ui::Text>(m_page, paf::IDParam(kNearRcoUserIdText));
		if (userIdText != NULL && !handleStr.empty()) {
			paf::wstring wideHandle;
			paf::common::Utf8ToUtf16(handleStr, &wideHandle, 0);
			userIdText->SetString(wideHandle);
			userIdText->Show(0xff, NULL, NULL, 0.0f);
		}
		StartProfileJob(&m_npId);
		m_state = 6;
	}

	/* 0x8102820a: Populate self or other player Near profile UI widgets */
	__attribute__((noinline)) void ApplyProfileData(SceInt32 jobResult, bool isSelf)
	{
		(void)jobResult;
		char nameBuf[128];
		wchar_t wideBuf[256];

		if (isSelf) {
			paf::ui::Text *hdr = FindTypedChild<paf::ui::Text>(
				m_page, paf::IDParam(kNearRcoSelfHeaderText));
			if (hdr != NULL) {
				hdr->SetString(paf::wstring(
					m_plugin->GetString(paf::IDParam(kNearRcoStrSelfHeader))));
				hdr->Show(0xff, NULL, NULL, 0.0f);
			}

			paf::ui::Plane *statPlaneFirst = FindTypedChild<paf::ui::Plane>(
				m_page, paf::IDParam(kNearRcoSelfStatPlane1));
			if (statPlaneFirst != NULL)
				statPlaneFirst->Show(0xff, NULL, NULL, 0.0f);
			paf::ui::Text *timesFirst = FindTypedChild<paf::ui::Text>(
				m_page, paf::IDParam(kNearRcoSelfTimesFirst));
			if (timesFirst != NULL) {
				timesFirst->SetString(paf::wstring(L"\x00d7"));
				timesFirst->Show(0xff, NULL, NULL, 0.0f);
			}
			paf::ui::Text *countFirst = FindTypedChild<paf::ui::Text>(
				m_page, paf::IDParam(kNearRcoSelfCountFirst));
			if (countFirst != NULL) {
				SceInt32 clampedFirst = m_selfProfile.statCount1;
				if (clampedFirst >= 10000)
					clampedFirst = 9999;
				else if (clampedFirst < 0)
					clampedFirst = 0;
				countFirst->SetString(FormatNearNumber(clampedFirst));
				countFirst->Show(0xff, NULL, NULL, 0.0f);
			}

			paf::ui::Plane *statPlaneSecond = FindTypedChild<paf::ui::Plane>(
				m_page, paf::IDParam(kNearRcoSelfStatPlane2));
			if (statPlaneSecond != NULL)
				statPlaneSecond->Show(0xff, NULL, NULL, 0.0f);
			paf::ui::Text *timesSecond = FindTypedChild<paf::ui::Text>(
				m_page, paf::IDParam(kNearRcoSelfTimesSecond));
			if (timesSecond != NULL) {
				timesSecond->SetString(paf::wstring(L"\x00d7"));
				timesSecond->Show(0xff, NULL, NULL, 0.0f);
			}
			paf::ui::Text *countSecond = FindTypedChild<paf::ui::Text>(
				m_page, paf::IDParam(kNearRcoSelfCountSecond));
			if (countSecond != NULL) {
				SceInt32 clampedSecond = m_selfProfile.statCount2;
				if (clampedSecond >= 10000)
					clampedSecond = 9999;
				else if (clampedSecond < 0)
					clampedSecond = 0;
				countSecond->SetString(FormatNearNumber(clampedSecond));
				countSecond->Show(0xff, NULL, NULL, 0.0f);
			}

			paf::ui::Plane *statPlaneThird = FindTypedChild<paf::ui::Plane>(
				m_page, paf::IDParam(kNearRcoSelfStatPlane3));
			if (statPlaneThird != NULL)
				statPlaneThird->Show(0xff, NULL, NULL, 0.0f);
			paf::ui::Text *timesThird = FindTypedChild<paf::ui::Text>(
				m_page, paf::IDParam(kNearRcoSelfTimesThird));
			if (timesThird != NULL) {
				timesThird->SetString(paf::wstring(L"\x00d7"));
				timesThird->Show(0xff, NULL, NULL, 0.0f);
			}
			paf::ui::Text *countThird = FindTypedChild<paf::ui::Text>(
				m_page, paf::IDParam(kNearRcoSelfCountThird));
			if (countThird != NULL) {
				SceInt32 clampedThird = m_selfProfile.statCount3;
				if (clampedThird >= 10000)
					clampedThird = 9999;
				else if (clampedThird < 0)
					clampedThird = 0;
				countThird->SetString(FormatNearNumber(clampedThird));
				countThird->Show(0xff, NULL, NULL, 0.0f);
			}

			paf::ui::Plane *statPlaneFourth = FindTypedChild<paf::ui::Plane>(
				m_page, paf::IDParam(kNearRcoSelfStatPlane4));
			if (statPlaneFourth != NULL)
				statPlaneFourth->Show(0xff, NULL, NULL, 0.0f);

			SceInt32 distVal = m_selfProfile.distanceMeters;
			paf::ui::Text *distText = FindTypedChild<paf::ui::Text>(
				m_page, paf::IDParam(kNearRcoDistanceValText));
			if (distText != NULL) {
				if (m_selfProfile.distanceUnit == 0)
					distVal = static_cast<SceInt32>(
						static_cast<float>(distVal) * 0.001f);
				else if (m_selfProfile.distanceUnit == 1)
					distVal = static_cast<SceInt32>(
						static_cast<float>(distVal) * 0.00062f);
				else
					distVal = 0;
				if (distVal >= 1000000)
					distVal = 999999;
				else if (distVal < 0)
					distVal = 0;
				distText->SetString(FormatNearNumber(distVal));
				distText->Show(0xff, NULL, NULL, 0.0f);
			}

			paf::ui::Text *unitText = FindTypedChild<paf::ui::Text>(
				m_page, paf::IDParam(kNearRcoDistanceUnitText));
			if (unitText != NULL) {
				paf::wstring unitStr;
				if (m_selfProfile.distanceUnit == 0) {
					unitStr = m_plugin->GetString(
						paf::IDParam(kNearRcoStrUnitKm));
				} else if (m_selfProfile.distanceUnit == 1) {
					SceUInt32 uHash = (distVal == 1)
						? static_cast<SceUInt32>(kNearRcoStrUnitMile)
						: static_cast<SceUInt32>(kNearRcoStrUnitMiles);
					unitStr = m_plugin->GetString(paf::IDParam(uHash));
				} else {
					unitStr = L"";
				}
				unitText->SetString(unitStr);
				unitText->Show(0xff, NULL, NULL, 0.0f);
			}

			if (m_selfProfile.isPrivate != 0) {
				paf::ui::Text *privText = FindTypedChild<paf::ui::Text>(
					m_page, paf::IDParam(kNearRcoPrivateNoticeText));
				if (privText != NULL) {
					privText->SetString(paf::wstring(m_plugin->GetString(
						paf::IDParam(kNearRcoStrPrivateNotice))));
					privText->Show(0xff, NULL, NULL, 0.0f);
				}
				paf::ui::Text *hotHdr = FindTypedChild<paf::ui::Text>(
					m_page, paf::IDParam(kNearRcoHotGamesHeaderText));
				if (hotHdr != NULL)
					hotHdr->Hide(0xff, NULL, NULL, 0.0f);
				for (int i = 1; i <= kNearMaxGames; ++i) {
					sce_paf_snprintf(nameBuf, sizeof(nameBuf),
							 "pp_gamethumbnail0%d", i);
					paf::ui::Plane *th =
						FindTypedChildByName<paf::ui::Plane>(m_page, nameBuf);
					if (th != NULL)
						th->Hide(0xff, NULL, NULL, 0.0f);
					sce_paf_snprintf(nameBuf, sizeof(nameBuf),
							 "pp_gametitle_text0%d", i);
					paf::ui::Text *tt =
						FindTypedChildByName<paf::ui::Text>(m_page, nameBuf);
					if (tt != NULL)
						tt->Hide(0xff, NULL, NULL, 0.0f);
					sce_paf_snprintf(nameBuf, sizeof(nameBuf),
							 "pp_hot_text0%d", i);
					paf::ui::Text *ht =
						FindTypedChildByName<paf::ui::Text>(m_page, nameBuf);
					if (ht != NULL)
						ht->Hide(0xff, NULL, NULL, 0.0f);
				}
				paf::ui::Plane *cBg = FindTypedChild<paf::ui::Plane>(
					m_page, paf::IDParam(kNearRcoCommentBgPlane));
				if (cBg != NULL)
					cBg->Hide(0xff, NULL, NULL, 0.0f);
				paf::ui::Text *cTxt = FindTypedChild<paf::ui::Text>(
					m_page, paf::IDParam(kNearRcoCommentText));
				if (cTxt != NULL)
					cTxt->Hide(0xff, NULL, NULL, 0.0f);
				paf::ui::Plane *dIcon = FindTypedChild<paf::ui::Plane>(
					m_page, paf::IDParam(kNearRcoDateIconPlane));
				if (dIcon != NULL)
					dIcon->Hide(0xff, NULL, NULL, 0.0f);
				paf::ui::Text *dTxt = FindTypedChild<paf::ui::Text>(
					m_page, paf::IDParam(kNearRcoLastUpdateText));
				if (dTxt != NULL)
					dTxt->Hide(0xff, NULL, NULL, 0.0f);
				return;
			}

			paf::ui::Text *secHdr = FindTypedChild<paf::ui::Text>(
				m_page, paf::IDParam(kNearRcoSectionTitleText));
			if (secHdr != NULL) {
				secHdr->SetString(paf::wstring(
					m_plugin->GetString(paf::IDParam(kNearRcoStrSelfSection))));
				secHdr->Show(0xff, NULL, NULL, 0.0f);
			}
		} else {
			paf::ui::Text *matchTitle = FindTypedChild<paf::ui::Text>(
				m_page, paf::IDParam(kNearRcoMatchingTitleText));
			if (matchTitle != NULL) {
				matchTitle->SetString(paf::wstring(m_plugin->GetString(
					paf::IDParam(kNearRcoStrMatchingTitle))));
				matchTitle->Show(0xff, NULL, NULL, 0.0f);
			}

			SceInt32 score = m_otherProfile.matchingScore;
			if (score >= 0) {
				for (int i = 1; i <= kNearMaxMatchingSlots; ++i) {
					sce_paf_snprintf(nameBuf, sizeof(nameBuf),
							 "pp_matching_default_color0%d", i);
					paf::ui::Plane *defCol =
						FindTypedChildByName<paf::ui::Plane>(m_page, nameBuf);
					if (defCol != NULL)
						defCol->Show(0xff, NULL, NULL, 0.0f);
					sce_paf_snprintf(nameBuf, sizeof(nameBuf),
							 "pp_matching_frame0%d", i);
					paf::ui::Plane *frm =
						FindTypedChildByName<paf::ui::Plane>(m_page, nameBuf);
					if (frm != NULL)
						frm->Show(0xff, NULL, NULL, 0.0f);
				}

				if (score > 0) {
					if (score > 50)
						score = 50;
					int fullSlots = score / 10;
					if (fullSlots < kNearMaxMatchingSlots) {
						sce_paf_snprintf(nameBuf, sizeof(nameBuf),
								 "pp_matching_fill_color0%d",
								 fullSlots + 1);
						paf::ui::Plane *partFill =
							FindTypedChildByName<paf::ui::Plane>(
								m_page, nameBuf);
						if (partFill != NULL) {
							int rem = score % 10;
							if (rem != 0) {
								int texIdx = (rem <= 2) ? 1
									: (rem <= 4) ? 2
									: (rem <= 6) ? 3
									: (rem <= 8) ? 4
									: 5;
								sce_paf_snprintf(
									nameBuf, sizeof(nameBuf),
									"playersprofile_pp_matching_fill_color0%d_tex",
									texIdx);
								paf::intrusive_ptr<paf::graph::Surface> tex =
									m_plugin->GetTexture(
										paf::IDParam(nameBuf));
								static_cast<paf::ui::Widget *>(partFill)->SetTexture(tex);
								partFill->Show(0xff, NULL, NULL, 0.0f);
							} else {
								partFill->Hide(0xff, NULL, NULL, 0.0f);
							}
						}
					}
					for (int j = 1; j <= fullSlots; ++j) {
						sce_paf_snprintf(nameBuf, sizeof(nameBuf),
								 "pp_matching_fill_color0%d", j);
						paf::ui::Plane *fillW =
							FindTypedChildByName<paf::ui::Plane>(
								m_page, nameBuf);
						if (fillW != NULL) {
							paf::intrusive_ptr<paf::graph::Surface> fullTex =
								m_plugin->GetTexture(paf::IDParam(
									kNearRcoTexMatchingFull));
							static_cast<paf::ui::Widget *>(fillW)->SetTexture(fullTex);
							fillW->Show(0xff, NULL, NULL, 0.0f);
						}
					}
				}
			} else {
				for (int k = 1; k <= kNearMaxMatchingSlots; ++k) {
					sce_paf_snprintf(nameBuf, sizeof(nameBuf),
							 "pp_matching_frame0%d", k);
					paf::ui::Plane *frm =
						FindTypedChildByName<paf::ui::Plane>(m_page, nameBuf);
					if (frm != NULL) {
						frm->Show(0xff, NULL, NULL, 0.0f);
						paf::intrusive_ptr<paf::graph::Surface> emptyTex =
							m_plugin->GetTexture(paf::IDParam(
								kNearRcoTexMatchingEmpty));
						static_cast<paf::ui::Widget *>(frm)->SetTexture(emptyTex);
					}
				}
			}

			paf::ui::Text *encTitle = FindTypedChild<paf::ui::Text>(
				m_page, paf::IDParam(kNearRcoEncounterTitleText));
			if (encTitle != NULL) {
				encTitle->SetString(paf::wstring(m_plugin->GetString(
					paf::IDParam(kNearRcoStrEncounterTitle))));
				encTitle->Show(0xff, NULL, NULL, 0.0f);
			}
			paf::ui::Plane *encIcon = FindTypedChild<paf::ui::Plane>(
				m_page, paf::IDParam(kNearRcoEncounterIconPlane));
			if (encIcon != NULL)
				encIcon->Show(0xff, NULL, NULL, 0.0f);

			paf::ui::Text *encCount = FindTypedChild<paf::ui::Text>(
				m_page, paf::IDParam(kNearRcoEncounterCountText));
			if (encCount != NULL) {
				SceInt32 ec = m_otherProfile.encounterCount;
				if (ec >= 100)
					ec = 99;
				else if (ec < 0)
					ec = 0;
				sce_paf_swprintf(wideBuf, 256, L"%d", ec);
				encCount->SetString(paf::wstring(wideBuf));
				encCount->Show(0xff, NULL, NULL, 0.0f);
			}
			if (m_otherProfile.encounterCount > 99) {
				paf::ui::Plane *encPlus = FindTypedChild<paf::ui::Plane>(
					m_page, paf::IDParam(kNearRcoEncounterPlusPlane));
				if (encPlus != NULL)
					encPlus->Show(0xff, NULL, NULL, 0.0f);
			}

			paf::ui::Text *encUnit = FindTypedChild<paf::ui::Text>(
				m_page, paf::IDParam(kNearRcoEncounterUnitText));
			if (encUnit != NULL) {
				encUnit->Show(0xff, NULL, NULL, 0.0f);
				SceUInt32 uHash = (m_otherProfile.encounterCount == 1)
					? static_cast<SceUInt32>(kNearRcoStrEncounterSingular)
					: static_cast<SceUInt32>(kNearRcoStrEncounterPlural);
				encUnit->SetString(paf::wstring(
					m_plugin->GetString(paf::IDParam(uHash))));
			}

			paf::ui::Text *secHdr = FindTypedChild<paf::ui::Text>(
				m_page, paf::IDParam(kNearRcoSectionTitleText));
			if (secHdr != NULL) {
				secHdr->SetString(paf::wstring(m_plugin->GetString(
					paf::IDParam(kNearRcoStrOtherSection))));
				secHdr->Show(0xff, NULL, NULL, 0.0f);
			}
		}

		paf::wstring formattedDate;
		paf::ui::Text *dateText = FindTypedChild<paf::ui::Text>(
			m_page, paf::IDParam(kNearRcoLastUpdateText));
		if (dateText != NULL) {
			paf::rtc::Tick rawTick = isSelf ? m_selfProfile.lastUpdateTick
							: m_otherProfile.lastEncounterTick;
			if (isSelf || m_otherProfile.encounterCount > 0) {
				formattedDate = FormatNearRtcDateTime(&rawTick);
			} else {
				paf::rtc::Tick zeroTick = 0;
				formattedDate = FormatNearRtcDateTime(&zeroTick);
			}
			dateText->SetString(formattedDate);
		}

		if (isSelf || m_otherProfile.encounterCount > 0) {
			paf::ui::Text *commentW = FindTypedChild<paf::ui::Text>(
				m_page, paf::IDParam(kNearRcoCommentText));
			if (commentW != NULL) {
				paf::string commentUtf8(isSelf ? m_selfProfile.comment
							       : m_otherProfile.comment);
				if (!commentUtf8.empty()) {
					commentW->SetString(NearUtf8ToUtf16(commentUtf8, 0));
				} else if (!formattedDate.empty()) {
					paf::wstring tmpl(m_plugin->GetString(
						paf::IDParam(kNearRcoStrCommentFallback)));
					size_t pos = tmpl.find(L"%1");
					if (pos != paf::wstring::npos) {
						paf::wstring prefix = tmpl.substr(0, pos);
						paf::wstring suffix =
							tmpl.substr(pos + 2, paf::wstring::npos);
						paf::wstring combined = prefix + formattedDate + suffix;
						commentW->SetString(combined);
					} else {
						commentW->SetString(tmpl);
					}
					paf::ui::Text *dTxt = FindTypedChild<paf::ui::Text>(
						m_page, paf::IDParam(kNearRcoLastUpdateText));
					if (dTxt != NULL)
						dTxt->Hide(0xff, NULL, NULL, 0.0f);
					paf::ui::Plane *dIcon = FindTypedChild<paf::ui::Plane>(
						m_page, paf::IDParam(kNearRcoDateIconPlane));
					if (dIcon != NULL)
						dIcon->Hide(0xff, NULL, NULL, 0.0f);

					if (dTxt != NULL) {
						paf::math::v4 zeroOff(0.0f, 0.0f, 0.0f, 0.0f);
						paf::math::v4 cPos =
							commentW->GetPos(0, NULL, zeroOff);
						paf::math::v4 *cSize = commentW->GetSize(0);
						paf::math::v4 dPos =
							dTxt->GetPos(0, NULL, zeroOff);
						paf::math::v4 *dSize = dTxt->GetSize(0);
						float avgY =
							(cPos.extract_y() * cSize->extract_y() +
							 dPos.extract_y() * dSize->extract_y()) /
							(dSize->extract_y() + cSize->extract_y());
						paf::math::v4 newCPos(
							cPos.extract_x(), avgY,
							cPos.extract_z(), cPos.extract_w());
						commentW->SetPos(newCPos, NULL,
								 paf::ui::Widget::ANIM_MOVE, 0,
								 0.0f, NULL, NULL);

						paf::ui::Widget *bgW = m_page->FindChild(
							paf::IDParam(kNearRcoCommentBgPlane), 0);
						if (bgW != NULL) {
							paf::math::v4 bgPos =
								bgW->GetPos(0, NULL, zeroOff);
							paf::math::v4 newBgPos(
								bgPos.extract_x(), avgY,
								bgPos.extract_z(),
								bgPos.extract_w());
							bgW->SetPos(newBgPos, NULL,
								    paf::ui::Widget::ANIM_MOVE, 0,
								    0.0f, NULL, NULL);
						}
					}
				}
			}
		}

		SceInt32 gameCount = isSelf ? m_selfProfile.gameCount : m_otherProfile.gameCount;
		NearProfileGameEntry *games = isSelf ? m_selfProfile.games : m_otherProfile.games;
		for (int i = 0; i < gameCount; ++i) {
			int slot = i + 1;
			if (m_jobQueue != NULL) {
				sce_paf_snprintf(nameBuf, sizeof(nameBuf),
						 "pp_gamethumbnail0%d", slot);
				paf::intrusive_ptr<paf::graph::Surface> emptyMask;
				m_imageJobs[i] = paf::common::SharedPtr<NearJobImageLoad>(
					new NearJobImageLoad(games[i].thumbnailUrl, m_page,
							     paf::IDParam(nameBuf), emptyMask));
				paf::common::SharedPtr<paf::job::JobItem> baseImgJob(m_imageJobs[i]);
				m_jobQueue->Enqueue(baseImgJob);
			}

			sce_paf_snprintf(nameBuf, sizeof(nameBuf), "pp_gametitle_text0%d", slot);
			paf::ui::Text *titleW = FindTypedChildByName<paf::ui::Text>(m_page, nameBuf);
			if (titleW != NULL) {
				if (sce_paf_strlen(games[i].titleName) != 0) {
					paf::string titleUtf8(games[i].titleName);
					titleW->SetString(NearUtf8ToUtf16(titleUtf8, 0));
				} else {
					titleW->SetString(paf::wstring(L"---"));
				}
			}

			sce_paf_snprintf(nameBuf, sizeof(nameBuf), "pp_hot_text0%d", slot);
			paf::ui::Text *hotW = FindTypedChildByName<paf::ui::Text>(m_page, nameBuf);
			if (hotW != NULL) {
				paf::wstring hotLabel(m_plugin->GetString(
					paf::IDParam(kNearRcoStrHotLabel)));
				sce_paf_swprintf(wideBuf, 256, L"  %d", games[i].hotCount);
				hotLabel = hotLabel + wideBuf;
				hotW->SetString(hotLabel);
			}
		}
	}

	/* 0x8102a446: MainThreadCallList per-frame state machine */
	__attribute__((noinline)) void Update()
	{
		switch (m_state) {
		case 3: {
			paf::ui::Widget *panel =
				m_page->FindChild(paf::IDParam(kNearRcoRootPanel), 0);
			if (panel != NULL) {
				if (panel->m_show_alpha < 0.02f) {
					for (int i = 0; i < kNearMaxGames; ++i) {
						if (m_imageJobs[i].get() != NULL)
							m_imageJobs[i]->Cancel();
					}
					if (m_profileJob.get() != NULL)
						m_profileJob->Cancel();
					m_state = 7;
				}
			} else {
				m_state = 9;
			}
			break;
		}
		case 6: {
			if (m_profileJob.get() != NULL && m_profileJob->m_finished) {
				SceInt32 jobResult = m_profileJob->m_result;
				bool isSelf = m_profileJob->m_isSelf;
				m_profileJob.reset();
				ApplyProfileData(jobResult, isSelf);
				m_state = 0;
			}
			break;
		}
		case 7: {
			bool allDone = true;
			if (m_profileJob.get() != NULL) {
				if (m_profileJob->m_finished)
					m_profileJob.reset();
				else
					allDone = false;
			}
			for (int i = 0; i < kNearMaxGames; ++i) {
				if (m_imageJobs[i].get() != NULL) {
					if (m_imageJobs[i]->m_finished)
						m_imageJobs[i].reset();
					else
						allDone = false;
				}
			}
			if (allDone)
				m_state = 8;
			break;
		}
		case 8: {
			m_state = 9;
			if (m_closeAction == 1)
				SubPluginNotifyBack();
			else if (m_closeAction == 2)
				SubPluginNotifyClose();
			break;
		}
		default:
			break;
		}
	}

	/* 0x8102a708 */
	__attribute__((noinline)) void Stop()
	{
	}

	/* 0x8102a70a */
	__attribute__((noinline)) void Finalize()
	{
		if (m_jobQueue != NULL) {
			if (m_jobQueue->NumItems() != 0) {
				m_jobQueue->CancelAllItems();
				m_jobQueue->WaitEmpty();
			}
			delete m_jobQueue;
			m_jobQueue = NULL;
		}
		for (int i = 0; i < kNearMaxGames; ++i)
			m_imageJobs[i].reset();
		m_profileJob.reset();
	}

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_page;
	paf::job::JobQueue *m_jobQueue;
	NearSelfProfileInfo m_selfProfile;
	NearOtherProfileInfo m_otherProfile;
	SceNpId m_npId;
	paf::common::SharedPtr<SceNearUserProfileJob> m_profileJob;
	paf::common::SharedPtr<NearJobImageLoad> m_imageJobs[kNearMaxGames];
	SceInt32 m_state;
	SceInt32 m_closeAction;
	SceInt32 m_reserved;
};
typedef char NearProfileViewSize[sizeof(NearProfileView) == 3680 ? 1 : -1];

/* 0x810260a0: Static trampoline for AppIconSimple decide event */
static void OnNearIconDecideStatic(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userdata)
{
	NearProfileView *view = static_cast<NearProfileView *>(userdata);
	if (view != NULL)
		view->OnNearIconDecide(type, self, e);
}

/* 0x810262c0: Static trampoline for close animation timer */
static void OnNearCloseTimerStatic(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userdata)
{
	NearProfileView *view = static_cast<NearProfileView *>(userdata);
	if (view != NULL)
		view->OnCloseTimer(type, self, e);
}

/* ---------------- Plugin Callbacks & Interface (0x81025e44..0x810260a0) ---------------- */

/* 0x81025e44 */
static void OnNearHeaderBackDecide(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (s_nearView != NULL)
		s_nearView->BeginBackClose();
}

/* 0x81025e58 */
static void OnNearHeaderBackInit(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	self->AddEventCallback(0x10000008, OnNearHeaderBackDecide, NULL);
}

/* 0x81025ea4 */
static void OnNearPageBackDecide(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	SubPluginOnVisibleChanged(false);
	if (s_nearView != NULL)
		s_nearView->RequestClose(true);
}

/* 0x81025ec0 */
static void OnNearPageBackInit(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	if (self != NULL)
		self->AddEventCallback(0x10000008, OnNearPageBackDecide, NULL);
}

/* 0x81025f0e */
static void OnNearViewUpdate(void *userData)
{
	(void)userData;
	if (s_nearView != NULL)
		s_nearView->Update();
}

/* 0x81025f22 */
static int NearInterfaceOpenView(const SubPluginHostArg *arg)
{
	if (s_nearPlugin == NULL)
		return -1;
	if (sce_paf_strncmp(arg->m_viewName, "near_view", sce_paf_strlen("near_view")) == 0) {
		paf::Plugin::PageOpenParam openParam;
		if (s_nearPlugin != NULL)
			s_nearPlugin->PageOpen(paf::IDParam(kNearRcoPageMain), openParam);
	}
	if (s_nearView != NULL)
		s_nearView->Open(arg);
	return 0;
}

/* 0x81026012 */
static int NearInterfaceCloseView(const char *viewName, int flags)
{
	(void)viewName;
	(void)flags;
	SubPluginOnVisibleChanged(false);
	if (s_nearView != NULL)
		s_nearView->RequestClose(false);
	return 0;
}

/* 0x8108f0b0 (static init 0x81026064, atexit dtor 0x81026030) */
static paf::InitEventFunctionEntry s_nearInitEventHandlers[] = {
	{ paf::IDParam(kNearRcoBtnBack), OnNearPageBackInit },
	{ paf::IDParam(0u), NULL }
};

/* 0x8108f0d8 */
static ContactsNearInterface s_nearInterface = {
	NearInterfaceOpenView,
	NearInterfaceCloseView
};

} /* namespace */

/* ---------------- FriendsImageCacheManager (0x8102b128..0x8102b3e8) ---------------- */

/* 0x8102b128 */
__attribute__((noinline)) FriendsImageCacheManager::FriendsImageCacheManager(
	paf::memory::HeapAllocator *instantHeap,
	paf::memory::HeapAllocator *longlifeHeap,
	paf::memory::HeapAllocator *instanceHeap,
	paf::graph::SurfacePool *pool)
	: m_cacheManager(NULL),
	  m_instantHeap(instantHeap),
	  m_longlifeHeap(longlifeHeap),
	  m_instanceHeap(instanceHeap),
	  m_surfacePool(pool)
{
	paf::cache::CacheManager::Params params;
	params.cache_longlife_heap = false;
	params.longlife_heap = m_longlifeHeap;
	params.instant_heap = m_instantHeap;
	params.cache_instance_heap = m_instanceHeap;
	params.name = kCacheManagerName;
	params.surface_pool = m_surfacePool;
	params.finish_func = OnJobFinish;
	m_cacheManager = new FriendsCacheManager(&params);
}

FriendsImageCacheManager::~FriendsImageCacheManager()
{
	if (m_cacheManager != NULL) {
		delete m_cacheManager;
		m_cacheManager = NULL;
	}
}

/* 0x8102b208 */
SceInt32 FriendsImageCacheManager::Initialize(
	paf::memory::HeapAllocator *instantHeap,
	paf::memory::HeapAllocator *longlifeHeap,
	paf::memory::HeapAllocator *instanceHeap,
	paf::graph::SurfacePool *pool)
{
	if (pool == NULL)
		return kErrImgCacheNotInit;
	if (s_friendsImageCache != NULL)
		return kErrImgCacheBusy;
	s_friendsImageCache =
		new FriendsImageCacheManager(instantHeap, longlifeHeap, instanceHeap, pool);
	if (s_friendsImageCache == NULL)
		return kErrImgCacheInvalid;
	s_friendsCacheInitialized = 1;
	return SCE_OK;
}

/* 0x8102b28a */
SceInt32 FriendsImageCacheManager::Terminate()
{
	if (s_friendsCacheInitialized == 0)
		return kErrImgCacheAlreadyTerm;
	s_friendsCacheTerminating = true;
	if (s_friendsImageCache != NULL) {
		if (s_friendsImageCache->m_cacheManager != NULL) {
			s_friendsImageCache->m_cacheManager->RequestShutdown();
			while (s_friendsImageCache->m_cacheManager->GetJobCount() > 0)
				paf::thread::Sleep(500);
		}
		delete s_friendsImageCache;
		s_friendsImageCache = NULL;
		s_friendsCacheInitialized = 0;
	}
	return SCE_OK;
}

/* 0x8102b308 */
paf::cache::CacheManager *FriendsImageCacheManager::GetCacheManager()
{
	if (s_friendsCacheInitialized == 0 || s_friendsImageCache == NULL)
		return NULL;
	return s_friendsImageCache->m_cacheManager;
}

/* 0x8102b32a */
void FriendsImageCacheManager::OnJobFinish(int32_t result, const paf::string &path, void *userdata)
{
	(void)userdata;
	paf::cache::CacheManager *mgr = GetCacheManager();
	if (result != 0)
		s_friendsImageCache->m_cacheManager->ClearCache(path);
	if (mgr != NULL && mgr->IsRequestedShutdown() &&
	    paf::cache::CacheManager::GetQueuedJobCount() == 0) {
		if (s_friendsImageCache != NULL &&
		    s_friendsImageCache->m_cacheManager != NULL &&
		    !s_friendsCacheTerminating) {
			s_friendsImageCache->m_cacheManager->RequestShutdown();
			if (s_friendsImageCache->m_cacheManager->GetJobCount() == 0) {
				delete s_friendsImageCache;
				s_friendsImageCache = NULL;
				s_friendsCacheInitialized = 0;
			}
		}
	}
}

/* ---------------- contacts_near_plugin Entry Points (0x81025cc8..0x81025e44) ---------------- */

/* 0x81025cc8 */
void ContactsNearSetParam(paf::Plugin::InitParam2 *param)
{
	(void)param;
}

/* 0x81025cca */
void ContactsNearInit(paf::Plugin *plugin)
{
	plugin->SetInitEventHandler(s_nearInitEventHandlers);
	plugin->SetInterface(1, &s_nearInterface);
	SubPluginSetBackButtonCallback(0x10000008, OnNearHeaderBackInit, NULL);
}

/* 0x81025d00 */
void ContactsNearStart(paf::Plugin *plugin)
{
	paf::Plugin::PageOpenParam openParam;
	if (plugin != NULL) {
		paf::ui::Widget *page =
			plugin->PageOpen(paf::IDParam(kNearRcoPageMain), openParam);
		if (page != NULL)
			s_nearPlugin = plugin;
		s_nearView = new NearProfileView(plugin, page);
	}
	paf::common::MainThreadCallList::Register(OnNearViewUpdate, NULL);
}

/* 0x81025de0 */
void ContactsNearStop(paf::Plugin *plugin)
{
	(void)plugin;
	SubPluginDeleteBackButtonCallback(0x10000008, NULL, NULL);
	paf::common::MainThreadCallList::Unregister(OnNearViewUpdate, NULL);
	if (s_nearView != NULL)
		s_nearView->Stop();
}

/* 0x81025e10 */
void ContactsNearExit(paf::Plugin *plugin)
{
	(void)plugin;
	if (s_nearView != NULL) {
		s_nearView->Finalize();
		delete s_nearView;
		s_nearView = NULL;
	}
}

} /* namespace npp2 */
