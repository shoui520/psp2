/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * FriendsImageCacheManager & FriendsCacheImage (paf::cache::CacheImage subclass)
 * (0x81000dd0..0x810024ea) - friends_image_cacheman, MD5 disk cache under /cache/friends/.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <file/localfile.h>
#include <file/httpfile.h>
#include <cache/cache_image.h>
#include <cache/cache_manager.h>
#include <graphics/surface/surface.h>
#include "fl_common.h"

namespace fl_dlg {

namespace {

static const char kCacheManagerName[] = "friends_image_cacheman";
static const char kCacheSubDir[]      = "/cache/friends/";
static const char kHttpPrefix[]       = "http://";

static SceInt32 FormatMd5Hex(const char *url, char outHex[33])
{
	if (url == NULL || url[0] == '\0')
		return kErrCacheParam;

	SceUInt8 digest[16];
	sce_paf_memset(digest, 0, sizeof(digest));
	SceInt32 ret = sceMd5Digest(url, sce_paf_strlen(url), digest);
	if (ret < 0)
		return kErrCacheIo;

	sce_paf_snprintf(
		outHex, 33,
		"%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
		digest[0], digest[1], digest[2], digest[3],
		digest[4], digest[5], digest[6], digest[7],
		digest[8], digest[9], digest[10], digest[11],
		digest[12], digest[13], digest[14], digest[15]);
	return SCE_OK;
}

/* Custom CacheImage subclass matching Sony vtable 0x810669d0 (JobRun=0x81001238, JobFinish=0x810019a2) */
class FriendsCacheImage : public paf::cache::CacheImage {
public:
	FriendsCacheImage(paf::cache::CacheManagerImpl *manager,
			  const paf::cache::CacheImage::Option *option,
			  const char *diskCachePath)
		: paf::cache::CacheImage(manager, option),
		  m_diskCachePath(diskCachePath != NULL ? diskCachePath : "")
	{
	}

	virtual ~FriendsCacheImage() {}

	virtual int32_t JobRun()
	{
		if (m_diskCachePath.empty())
			return kErrCacheParam;
		if (paf::LocalFile::Exists(m_diskCachePath.c_str()))
			return SCE_OK;
		return kErrCacheNotFound;
	}

	virtual int32_t JobFinish(int32_t result, bool &is_finished)
	{
		is_finished = true;
		return result;
	}

private:
	paf::string m_diskCachePath;
};

} /* namespace */

FriendsImageCacheManager::FriendsImageCacheManager()
	: m_lock(kCacheManagerName, 0),
	  m_pool(NULL),
	  m_inited(false)
{
}

FriendsImageCacheManager::~FriendsImageCacheManager()
{
	Terminate();
}

SceInt32 FriendsImageCacheManager::Initialize(paf::graph::SurfacePool *pool,
					      const char *cacheRootDir)
{
	m_lock.Lock();
	if (m_inited) {
		m_lock.Unlock();
		return SCE_OK;
	}
	if (pool == NULL) {
		m_lock.Unlock();
		return kErrCacheParam;
	}
	m_pool = pool;
	m_cacheDir.clear();
	if (cacheRootDir != NULL && cacheRootDir[0] != '\0')
		m_cacheDir = cacheRootDir;
	m_cacheDir.append(kCacheSubDir);
	m_inited = true;
	m_lock.Unlock();
	return SCE_OK;
}

void FriendsImageCacheManager::Terminate()
{
	m_lock.Lock();
	m_cache.clear();
	m_pool = NULL;
	m_inited = false;
	m_lock.Unlock();
}

SceInt32 FriendsImageCacheManager::BuildCacheFilePath(const char *url, paf::string &outPath)
{
	outPath.clear();
	if (!m_inited)
		return kErrCacheInit;
	if (url == NULL || url[0] == '\0')
		return kErrCacheParam;

	char hexName[33];
	SceInt32 ret = FormatMd5Hex(url, hexName);
	if (ret < 0)
		return ret;

	outPath = m_cacheDir;
	outPath.append(hexName);
	return SCE_OK;
}

SceInt32 FriendsImageCacheManager::RequestImage(
	const char *url, paf::intrusive_ptr<paf::graph::Surface> *outSurf)
{
	if (outSurf == NULL || url == NULL || url[0] == '\0')
		return kErrCacheParam;

	m_lock.Lock();
	if (!m_inited || m_pool == NULL) {
		m_lock.Unlock();
		return kErrCacheInit;
	}

	paf::string key(url);
	paf::map<paf::string, paf::intrusive_ptr<paf::graph::Surface> >::iterator it =
		m_cache.find(key);
	if (it != m_cache.end() && it->second.get() != NULL) {
		*outSurf = it->second;
		m_lock.Unlock();
		return SCE_OK;
	}
	paf::graph::SurfacePool *pool = m_pool;
	m_lock.Unlock();

	paf::string cachePath;
	SceInt32 pathRet = BuildCacheFilePath(url, cachePath);
	paf::intrusive_ptr<paf::graph::Surface> loaded;

	if (pathRet == SCE_OK && paf::LocalFile::Exists(cachePath.c_str())) {
		int32_t openRet = 0;
		paf::common::SharedPtr<paf::File> lf =
			paf::LocalFile::Open(cachePath.c_str(), 0x0001, 0, &openRet);
		if (lf && openRet >= 0) {
			paf::graph::Surface::LoadOption opt;
			opt.keep_aspect = true;
			opt.resize_type = paf::image::ImageResizeType_Linear;
			loaded = paf::graph::Surface::Load(pool, lf, &opt);
			lf->Close();
			if (loaded.get() == NULL && opt.error < 0)
				return kErrCacheDecode;
		}
	} else if (sce_paf_strncmp(url, kHttpPrefix, 7) == 0) {
		paf::cache::CacheImage::Option ciOpt;
		sce_paf_memset(&ciOpt, 0, sizeof(ciOpt));
		FriendsCacheImage *cacheImg = new FriendsCacheImage(NULL, &ciOpt, cachePath.c_str());
		if (cacheImg != NULL) {
			cacheImg->JobRun();
			loaded = cacheImg->GetImage();
			cacheImg->DestroyInstance();
		}
		if (loaded.get() == NULL) {
			int32_t openRet = 0;
			paf::common::SharedPtr<paf::File> hf =
				paf::LocalFile::Open(url, 0x0001, 0, &openRet);
			if (openRet < 0 || !hf) {
				if (openRet == kErrCacheBusy)
					return kErrCacheBusy;
				if (openRet == kErrCacheTimeout)
					return kErrCacheTimeout;
				if (openRet == kErrCacheAbort)
					return kErrCacheAbort;
				if (openRet == kErrCacheMemory)
					return kErrCacheMemory;
				return kErrCacheIo;
			}
			paf::graph::Surface::LoadOption opt;
			opt.keep_aspect = true;
			opt.resize_type = paf::image::ImageResizeType_Linear;
			loaded = paf::graph::Surface::Load(pool, hf, &opt);
			hf->Close();
			if (loaded.get() == NULL)
				return kErrCacheDecode;
		}
	} else {
		return kErrCacheNotFound;
	}

	if (loaded.get() == NULL)
		return kErrCacheNotFound;

	m_lock.Lock();
	if (m_cache.size() >= 128u) {
		m_cache.clear();
		if (m_cache.size() >= 128u) {
			m_lock.Unlock();
			return kErrCacheLimit;
		}
	}
	m_cache[key] = loaded;
	m_lock.Unlock();

	*outSurf = loaded;
	return SCE_OK;
}

void FriendsImageCacheManager::ClearMemoryCache()
{
	m_lock.Lock();
	m_cache.clear();
	m_lock.Unlock();
}

} /* namespace fl_dlg */
