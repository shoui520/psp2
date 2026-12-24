/*
 * AvatarCacheHelper: disk-backed HTTP avatar image cache (/grpmsg/cache/)
 * and system avatar stream callbacks (0x8103D09C..0x81040420).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_MANAGER_AVATAR_CACHE_HELPER_H
#define VSH_APP_MAIL_MAILCLIENTS_MANAGER_AVATAR_CACHE_HELPER_H

#include <stdint.h>
#include <scetypes.h>
#include <std/map>
#include <std/string>
#include <common/ref_obj.h>
#include <common/shared_ptr.h>
#include <file/file.h>

namespace mail {

struct AvatarCacheEntry {
	int64_t size;
	paf::string path;
};

class AvatarCacheHelper : public paf::common::RefObj {
public:
	AvatarCacheHelper();
	virtual ~AvatarCacheHelper();

	static int32_t CleanupLockAndFile(SceUID fd, const char *lockPath,
					  paf::common::SharedPtr<paf::File> &file);
	int32_t WriteCacheFile(paf::common::SharedPtr<paf::File> &srcFile,
			       const char *dstPath, const char *url);
	static paf::string GetCacheDir();
	static paf::string HashUrlMd5(const char *url);
	int32_t ScanCacheDir(paf::map<uint64_t, AvatarCacheEntry> &entries,
			     const paf::string &dirPath, int64_t *outTotalSize);
	int32_t TrimCacheIfNeeded();
	int32_t DownloadAndCacheUrl(const char *url);

	static void CloseAndFreeBuf(paf::common::SharedPtr<paf::File> &file,
				    int32_t *outErr, char *buf);
	static paf::common::SharedPtr<paf::File> OpenValidatedCacheFile(
		const char *url, const paf::string &cachePath, int32_t *outErr);

	static paf::common::SharedPtr<paf::File> OpenAvatarUrlCallback(
		const char *url, void *userData, int32_t *outErr);
	static paf::common::SharedPtr<paf::File> OpenSystemAvatarIconCallback(
		const char *cacheKey, void *userData, int32_t *outErr);
	static paf::common::SharedPtr<paf::File> OpenSystemAvatarPanelCallback(
		const char *cacheKey, void *userData, int32_t *outErr);

	uint32_t m_objectId;		/* +0x08 */
	int64_t m_cacheSize;		/* +0x10 */
	bool m_needsCleanup;		/* +0x18 */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_MANAGER_AVATAR_CACHE_HELPER_H */
