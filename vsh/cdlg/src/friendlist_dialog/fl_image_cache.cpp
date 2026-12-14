/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * FriendsImageCacheManager, FriendsCacheManager, and FriendsCacheImage
 * (0x81000dd0..0x8100244e) - friends_image_cacheman, MD5 disk cache under /cache/friends/.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/new>
#include <cache/cache_base.h>
#include <cache/cache_image.h>
#include <cache/cache_manager.h>
#include <cache/cache_manager_impl.h>
#include <common/shared_ptr.h>
#include <file/httpfile.h>
#include <file/localfile.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <image/image.h>
#include <job/job.h>
#include <allocator/heap_allocator.h>
#include <thread/thread.h>
#include "fl_common.h"

extern "C" {
void ScePafMisc_925B7948(paf::cache::CacheImage *cache);
paf::intrusive_ptr<paf::graph::Surface> ScePafGraphics_AD93FF1B(
	paf::graph::SurfacePool *pool, paf::common::SharedPtr<paf::File> fp,
	paf::graph::Surface::LoadOption *option);
paf::intrusive_ptr<paf::graph::Surface> ScePafGraphics_476AB004(
	paf::graph::SurfacePool *pool, void *buf, int64_t size,
	paf::graph::Surface::LoadOption *option);
}

namespace fl_dlg {

/* Global singleton state (0x8106800c / 0x81069114 / 0x81069118) */
SceInt32 g_friendsImageCacheInitialized = 0;

namespace {

static const char kCacheManagerName[] = "friends_image_cacheman";
static const char kCacheSubDir[]      = "/cache/friends/";
static const char kHttpPrefix[]       = "http://";

static const SceUInt32 kDiskCacheMagic   = 0x80101C00u;
static const SceUInt32 kDiskCacheVersion = 1u;

/* 24B: On-disk cache header validated by OpenCachedHttpFile (0x81001b9c) */
struct FriendsDiskCacheHeader {
	SceUInt32 magic;
	SceUInt32 version;
	SceInt64 dataSize;
	SceUInt32 urlLength;
	SceUInt32 reserved;
};
typedef char FriendsDiskCacheHeaderSize[sizeof(FriendsDiskCacheHeader) == 24 ? 1 : -1];

static bool s_friendsCacheTerminating = false;

/* 0x81001ab0: Resolve mounted friends disk cache directory */
__attribute__((noinline)) static paf::string BuildFriendsDiskCacheDir()
{
	paf::string mountPoint;
	if (GetFriendsDbMountPoint(mountPoint) < 0)
		return paf::string();
	mountPoint.append(kCacheSubDir);
	return mountPoint;
}

} /* namespace */

/* 0x81001b9c: Open HTTP image from disk cache if valid header matches, else HttpFile::Open */
__attribute__((noinline)) paf::common::SharedPtr<paf::File> OpenCachedHttpFile(
	const char *url, SceInt32 *outError)
{
	paf::string cachePath("");
	SceUInt8 digest[32];
	sce_paf_memset(digest, 0, sizeof(digest));

	if (url == NULL)
		return paf::HttpFile::Open(static_cast<const char *>(NULL), outError, 0);

	paf::string urlStr(url);
	if (urlStr.find(kHttpPrefix) == paf::string::npos)
		return paf::LocalFile::Open(url, 1, 0, outError);

	sceMd5Digest(url, sce_paf_strlen(url), digest);
	char hexName[64];
	sce_paf_memset(hexName, 0, sizeof(hexName));
	sce_paf_snprintf(
		hexName, sizeof(hexName),
		"%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
		digest[0], digest[1], digest[2], digest[3],
		digest[4], digest[5], digest[6], digest[7],
		digest[8], digest[9], digest[10], digest[11],
		digest[12], digest[13], digest[14], digest[15]);

	cachePath = BuildFriendsDiskCacheDir() + paf::string(hexName);
	paf::common::SharedPtr<paf::File> localFile =
		paf::LocalFile::Open(cachePath.c_str(), 1, 0, outError);
	if (localFile.get() != NULL && *outError >= 0) {
		FriendsDiskCacheHeader hdr;
		if (localFile->Read(&hdr, sizeof(hdr)) >=
		    static_cast<SceInt32>(sizeof(hdr)) &&
		    hdr.magic == kDiskCacheMagic && hdr.version == kDiskCacheVersion) {
			char *storedUrl = new char[hdr.urlLength + 1u];
			sce_paf_memset(storedUrl, 0, hdr.urlLength + 1u);
			SceInt32 nRead = localFile->Read(storedUrl, hdr.urlLength);
			if (nRead >= 0 && static_cast<SceUInt32>(nRead) >= hdr.urlLength) {
				SceInt64 totalSize = localFile->GetFileSize();
				SceInt64 payloadSize =
					totalSize -
					static_cast<SceInt64>(hdr.urlLength + sizeof(hdr));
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

	*outError = 0;
	return paf::HttpFile::Open(url, outError, 0);
}

namespace {

/* 0x810669d0 / 0x81066a18: Custom paf::cache::CacheImage subclass with disk cache lookup */
class FriendsCacheImage : public paf::cache::CacheImage {
public:
	/* 0x81001a64 */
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

	/* 0x81001238 */
	virtual int32_t JobRun()
	{
		int32_t ret = 0;
		if (m_job->IsCanceled() == true)
			return kErrCacheDecode;
		paf::cache::CacheManagerImpl *manager = m_manager;
		if (manager == NULL)
			return kErrCacheIo;
		if (manager->m_is_shutdown)
			return kErrCacheAbort;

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
				return kErrCacheDecode;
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

	/* 0x810019a2 */
	virtual int32_t JobFinish(int32_t result, bool &is_finished)
	{
		int32_t ret = 0;
		paf::cache::CacheManagerImpl::m_rmutex.Lock();
		if (m_manager == NULL) {
			ret = kErrCacheIo;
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
					ret = kErrCacheAbort;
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

/* 0x810011a0 / 0x810011b8: Custom CacheManager creating FriendsCacheImage instances */
class FriendsCacheManager : public paf::cache::CacheManager {
public:
	/* 0x810011a0 */
	__attribute__((noinline)) explicit FriendsCacheManager(
		const paf::cache::CacheManager::Params *params)
		: paf::cache::CacheManager(params)
	{
	}

	virtual ~FriendsCacheManager()
	{
	}

	/* 0x810011b8 */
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
			return kErrCacheTimeout;
		}
		if (m_impl->m_is_shutdown) {
			paf::cache::CacheManagerImpl::m_rmutex.Unlock();
			return kErrCacheAbort;
		}
		paf::job::JobQueue *queue = GetJobQueue(path, loadQueue);
		int32_t ret = m_impl->CreateCache<FriendsCacheImage,
						  paf::cache::CacheImageInterface>(
			path, ptr, option, queue, decodeQueue);
		paf::cache::CacheManagerImpl::m_rmutex.Unlock();
		return ret;
	}
};

} /* namespace */

FriendsImageCacheManager *FriendsImageCacheManager::s_instance = NULL;

/* 0x81000dd0 */
__attribute__((noinline)) FriendsImageCacheManager::FriendsImageCacheManager(
	paf::memory::HeapAllocator *instantHeap,
	paf::memory::HeapAllocator *longlifeHeap,
	paf::memory::HeapAllocator *instanceHeap,
	paf::graph::SurfacePool *pool)
	: m_instantHeap(instantHeap),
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

/* 0x81000eb0 */
SceInt32 FriendsImageCacheManager::Initialize(
	paf::memory::HeapAllocator *instantHeap,
	paf::memory::HeapAllocator *longlifeHeap,
	paf::memory::HeapAllocator *instanceHeap,
	paf::graph::SurfacePool *pool)
{
	if (pool == NULL)
		return kErrCacheInit;
	if (s_instance != NULL)
		return kErrCacheMemory;
	s_instance =
		new FriendsImageCacheManager(instantHeap, longlifeHeap, instanceHeap, pool);
	if (s_instance == NULL)
		return kErrCacheParam;
	g_friendsImageCacheInitialized = 1;
	return SCE_OK;
}

/* 0x81000f32 */
SceInt32 FriendsImageCacheManager::Terminate()
{
	if (g_friendsImageCacheInitialized == 0)
		return kErrCacheNotFound;
	s_friendsCacheTerminating = true;
	if (s_instance != NULL) {
		if (s_instance->m_cacheManager != NULL) {
			s_instance->m_cacheManager->RequestShutdown();
			while (s_instance->m_cacheManager->GetJobCount() > 0)
				paf::thread::Sleep(500);
		}
		delete s_instance;
		s_instance = NULL;
		g_friendsImageCacheInitialized = 0;
	}
	return SCE_OK;
}

paf::cache::CacheManager *FriendsImageCacheManager::GetCacheManager()
{
	if (g_friendsImageCacheInitialized == 0 || s_instance == NULL)
		return NULL;
	return s_instance->m_cacheManager;
}

/* 0x81000fb2 */
SceInt32 FriendsImageCacheManager::CreateCache(
	const paf::string &path,
	paf::intrusive_ptr<paf::cache::CacheImageInterface> &ptr,
	const paf::cache::CacheImage::Option *option)
{
	if (g_friendsImageCacheInitialized == 0)
		return kErrCacheParam;
	paf::cache::CacheManager *mgr = GetCacheManager();
	paf::string key(path.c_str());
	return mgr->CreateCache(key, ptr, option, NULL, NULL);
}

/* 0x81001056 */
SceInt32 FriendsImageCacheManager::CancelCache(const paf::string &path)
{
	if (g_friendsImageCacheInitialized == 0)
		return kErrCacheParam;
	paf::cache::CacheManager *mgr = GetCacheManager();
	paf::string key(path.c_str());
	return mgr->CancelCache(key);
}

/* 0x810010e2 */
void FriendsImageCacheManager::OnJobFinish(int32_t result, const paf::string &path, void *userdata)
{
	(void)userdata;
	paf::cache::CacheManager *mgr = GetCacheManager();
	if (result != 0)
		s_instance->m_cacheManager->ClearCache(path);
	if (mgr != NULL && mgr->IsRequestedShutdown() &&
	    paf::cache::CacheManager::GetQueuedJobCount() == 0) {
		if (s_instance != NULL &&
		    s_instance->m_cacheManager != NULL &&
		    !s_friendsCacheTerminating) {
			s_instance->m_cacheManager->RequestShutdown();
			if (s_instance->m_cacheManager->GetJobCount() == 0) {
				delete s_instance;
				s_instance = NULL;
				g_friendsImageCacheInitialized = 0;
			}
		}
	}
}

} /* namespace fl_dlg */
