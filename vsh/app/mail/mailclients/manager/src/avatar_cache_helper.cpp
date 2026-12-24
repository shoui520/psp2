/*
 * AvatarCacheHelper implementation (0x8103D09C..0x81040420).
 */
#include "manager/include/avatar_cache_helper.h"

#include <sceerror.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <kernel/iofilemgr.h>
#include <rtc.h>
#include <dir/dir.h>
#include <file/httpfile.h>
#include <file/localfile.h>
#include <rtc/rtc.h>

#include "common/include/mail_types.h"
#include "controller/include/mail_plugin.h"
#include "data/include/message_info.h"
#include "manager/include/account.h"
#include "manager/include/mail_request_mgr.h"
#include "psn_mail_main/psn_mail_plugin.h"

extern "C" {
int32_t vshIoFlock(SceUID fd, int32_t cmd);
int32_t sceAppMgrGetUserDirPath(int32_t type, char *buf, SceSize bufSize);
int32_t sceMd5Digest(const void *plain, SceUInt32 len, uint8_t digest[16]);
}

namespace fl_dlg {
int GetFriendsDbMountPoint(paf::string &outMount);
}

namespace mail {

struct AvatarCacheFileHeader {
	uint32_t magic;		/* 0x80101C00 */
	uint32_t version;	/* 1 */
	int64_t dataSize;
	uint32_t urlLen;
	uint32_t reserved;
};

static const uint32_t AVATAR_CACHE_MAGIC = 0x80101C00u;
static const float AVATAR_CACHE_MAX_BYTES = 11796480.0f;
static const float AVATAR_CACHE_TRIM_BYTES = 2621439.8f;
static const uint64_t AVATAR_CACHE_TTL_US = 0x8CD0E3A000ULL;

AvatarCacheHelper::AvatarCacheHelper()
	: paf::common::RefObj()
	, m_objectId(0)
	, m_cacheSize(0)
	, m_needsCleanup(false)
{
}

AvatarCacheHelper::~AvatarCacheHelper()
{
}

int32_t AvatarCacheHelper::CleanupLockAndFile(SceUID fd, const char *lockPath,
					      paf::common::SharedPtr<paf::File> &file)
{
	if (file.get() != NULL) {
		if (file->IsOpened())
			file->Close();
		file = paf::common::SharedPtr<paf::File>();
	}
	if (vshIoFlock(fd, 16) >= 0)
		sceIoClose(fd);
	if (lockPath != NULL)
		sceIoRemove(lockPath);
	return 0;
}

int32_t AvatarCacheHelper::WriteCacheFile(paf::common::SharedPtr<paf::File> &srcFile,
					  const char *dstPath, const char *url)
{
	if (srcFile.get() == NULL || dstPath == NULL || url == NULL)
		return MAIL_ERROR_GENERIC;

	paf::string urlStr(url);
	if (urlStr.size() == 0)
		return MAIL_ERROR_GENERIC;

	int32_t openErr = 0;
	paf::common::SharedPtr<paf::File> dstFile =
		paf::LocalFile::Open(dstPath, 0x10602u, 0x1FFu, &openErr);
	if (dstFile.get() == NULL || openErr < 0)
		return MAIL_ERROR_GENERIC;

	AvatarCacheFileHeader hdr;
	hdr.magic = AVATAR_CACHE_MAGIC;
	hdr.version = 1;
	hdr.dataSize = srcFile->GetFileSize();
	hdr.urlLen = static_cast<uint32_t>(urlStr.size());
	hdr.reserved = 0;

	if (dstFile->Write(&hdr, sizeof(hdr)) != static_cast<int32_t>(sizeof(hdr))) {
		dstFile->Close();
		return MAIL_ERROR_GENERIC;
	}
	int32_t urlWritten = dstFile->Write(urlStr.c_str(), hdr.urlLen);
	if (urlWritten < 0 || static_cast<uint32_t>(urlWritten) != hdr.urlLen) {
		dstFile->Close();
		return MAIL_ERROR_GENERIC;
	}

	void *buf = sce_paf_malloc(0x10000u);
	if (buf == NULL) {
		dstFile->Close();
		return MAIL_ERROR_GENERIC;
	}

	int32_t totalWritten = 0;
	for (;;) {
		int32_t nread = srcFile->Read(buf, 0x10000u);
		if (nread < 0) {
			openErr = MAIL_ERROR_GENERIC;
			break;
		}
		if (nread == 0)
			break;
		int32_t nwritten = dstFile->Write(buf, static_cast<size_t>(nread));
		if (nwritten < 0) {
			openErr = MAIL_ERROR_GENERIC;
			break;
		}
		totalWritten += nwritten;
		if (nwritten == 0 || nread == 0x10000)
			break;
	}

	dstFile->Close();
	sce_paf_free(buf);
	if (openErr < 0)
		return MAIL_ERROR_GENERIC;

	m_cacheSize += totalWritten;
	if (static_cast<float>(m_cacheSize) > AVATAR_CACHE_MAX_BYTES)
		m_needsCleanup = true;
	return 0;
}

paf::string AvatarCacheHelper::GetCacheDir()
{
	paf::string dir;
	char buf[32];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (sceAppMgrGetUserDirPath(1, buf, sizeof(buf)) < 0)
		return paf::string();
	dir = buf;
	dir += "/grpmsg/cache/";
	return dir;
}

paf::string AvatarCacheHelper::HashUrlMd5(const char *url)
{
	if (url == NULL)
		return paf::string();
	uint8_t digest[16];
	sce_paf_memset(digest, 0, sizeof(digest));
	sceMd5Digest(url, static_cast<SceUInt32>(sce_paf_strlen(url)), digest);
	char hexBuf[64];
	sce_paf_memset(hexBuf, 0, sizeof(hexBuf));
	sce_paf_snprintf(
		hexBuf, sizeof(hexBuf),
		"%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
		digest[0], digest[1], digest[2], digest[3],
		digest[4], digest[5], digest[6], digest[7],
		digest[8], digest[9], digest[10], digest[11],
		digest[12], digest[13], digest[14], digest[15]);
	return paf::string(hexBuf);
}

int32_t AvatarCacheHelper::ScanCacheDir(paf::map<uint64_t, AvatarCacheEntry> &entries,
					const paf::string &dirPath, int64_t *outTotalSize)
{
	if (dirPath.size() == 0)
		return MAIL_ERROR_GENERIC;
	SceUID dfd = sceIoDopen(dirPath.c_str());
	if (dfd < 0)
		return MAIL_ERROR_GENERIC;

	for (;;) {
		SceIoDirent dirent;
		sce_paf_memset(&dirent, 0, sizeof(dirent));
		int32_t dres = sceIoDread(dfd, &dirent);
		if (dres <= 0)
			break;
		paf::string fullPath = dirPath;
		fullPath += dirent.d_name;
		if ((dirent.d_stat.st_mode & 0xF000) == 0x1000) {
			fullPath += "/";
			ScanCacheDir(entries, fullPath, outTotalSize);
		} else {
			AvatarCacheEntry entry;
			entry.size = dirent.d_stat.st_size;
			entry.path = fullPath;
			SceRtcTick tick;
			sceRtcGetTick(&dirent.d_stat.st_ctime, &tick);
			entries[tick.tick] = entry;
			*outTotalSize += dirent.d_stat.st_size;
		}
	}
	sceIoDclose(dfd);
	return 0;
}

int32_t AvatarCacheHelper::TrimCacheIfNeeded()
{
	paf::map<uint64_t, AvatarCacheEntry> entries;
	int64_t totalSize = 0;
	paf::string cacheDir = GetCacheDir();
	if (ScanCacheDir(entries, cacheDir, &totalSize) < 0)
		return MAIL_ERROR_GENERIC;

	int64_t freed = 0;
	if (static_cast<float>(totalSize) > AVATAR_CACHE_MAX_BYTES) {
		for (paf::map<uint64_t, AvatarCacheEntry>::iterator it = entries.begin();
		     it != entries.end(); ++it) {
			if (it->second.path.c_str() != NULL) {
				if (sceIoRemove(it->second.path.c_str()) >= 0)
					freed += it->second.size;
			}
			if (static_cast<float>(freed) > AVATAR_CACHE_TRIM_BYTES)
				break;
		}
	}
	m_cacheSize = totalSize - freed;
	return 0;
}

int32_t AvatarCacheHelper::DownloadAndCacheUrl(const char *url)
{
	if (url == NULL)
		return MAIL_ERROR_GENERIC;
	if (m_needsCleanup) {
		m_needsCleanup = false;
		TrimCacheIfNeeded();
	}

	paf::string hash = HashUrlMd5(url);
	if (hash.size() == 0)
		return MAIL_ERROR_GENERIC;

	paf::string subDir = GetCacheDir();
	subDir += hash.substr(0, 1).c_str();
	if (subDir.size() == 0)
		return MAIL_ERROR_GENERIC;
	if (!paf::Dir::IsExist(subDir.c_str()) &&
	    paf::Dir::CreateRecursive(subDir.c_str()) < 0) {
		return MAIL_ERROR_GENERIC;
	}

	paf::string cachePath = subDir;
	cachePath += "/";
	cachePath += hash.c_str();

	paf::string lockPath = cachePath;
	lockPath += ".lock";

	paf::string tmpPath = cachePath;
	tmpPath += ".tmp";

	SceIoStat st;
	sce_paf_memset(&st, 0, sizeof(st));
	int32_t sret = sceIoGetstat(cachePath.c_str(), &st);
	if (sret != SCE_ERROR_ERRNO_ENOENT) {
		if (sret < 0)
			return MAIL_ERROR_GENERIC;
		SceRtcTick fileTick;
		sceRtcGetTick(&st.st_ctime, &fileTick);
		uint64_t nowTick = 0;
		paf::rtc::GetCurrentTick(&nowTick);
		if (nowTick - fileTick.tick <= AVATAR_CACHE_TTL_US)
			return 0;
		if (sceIoRemove(cachePath.c_str()) < 0)
			return MAIL_ERROR_GENERIC;
	}

	SceUID lockFd = sceIoOpen(lockPath.c_str(), 0x10203, 0x186);
	if (lockFd < 0 || vshIoFlock(lockFd, 260) < 0) {
		if (lockFd >= 0)
			sceIoClose(lockFd);
		return MAIL_ERROR_GENERIC;
	}

	int32_t httpErr = 0;
	paf::common::SharedPtr<paf::File> httpFile =
		paf::HttpFile::Open(url, &httpErr, 0);
	if (httpFile.get() == NULL || httpErr < 0) {
		CleanupLockAndFile(lockFd, lockPath.c_str(), httpFile);
		return MAIL_ERROR_GENERIC;
	}

	int32_t wret = WriteCacheFile(httpFile, tmpPath.c_str(), url);
	CleanupLockAndFile(lockFd, lockPath.c_str(), httpFile);
	if (wret < 0) {
		sceIoRemove(tmpPath.c_str());
		return MAIL_ERROR_GENERIC;
	}

	if (sceIoRename(tmpPath.c_str(), cachePath.c_str()) < 0) {
		sceIoRemove(tmpPath.c_str());
		return MAIL_ERROR_GENERIC;
	}
	return 0;
}

void AvatarCacheHelper::CloseAndFreeBuf(paf::common::SharedPtr<paf::File> &file,
					int32_t *outErr, char *buf)
{
	if (file.get() != NULL) {
		if (file->IsOpened())
			file->Close();
		file = paf::common::SharedPtr<paf::File>();
	}
	*outErr = 0;
	if (buf != NULL)
		delete[] buf;
}

paf::common::SharedPtr<paf::File> AvatarCacheHelper::OpenValidatedCacheFile(
	const char *url, const paf::string &cachePath, int32_t *outErr)
{
	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open(cachePath.c_str(), 0x10001u, 0, outErr);
	if (file.get() == NULL || *outErr < 0) {
		CloseAndFreeBuf(file, outErr, NULL);
		return paf::common::SharedPtr<paf::File>();
	}

	AvatarCacheFileHeader hdr;
	int32_t nread = file->Read(&hdr, sizeof(hdr));
	if (nread < static_cast<int32_t>(sizeof(hdr))) {
		CloseAndFreeBuf(file, outErr, NULL);
		return paf::common::SharedPtr<paf::File>();
	}
	if (hdr.magic != AVATAR_CACHE_MAGIC || hdr.version != 1) {
		CloseAndFreeBuf(file, outErr, NULL);
		return paf::common::SharedPtr<paf::File>();
	}

	char *urlBuf = new char[hdr.urlLen + 1];
	sce_paf_memset(urlBuf, 0, hdr.urlLen + 1);
	int32_t uread = file->Read(urlBuf, hdr.urlLen);
	if (uread < 0 || static_cast<uint32_t>(uread) < hdr.urlLen) {
		CloseAndFreeBuf(file, outErr, urlBuf);
		return paf::common::SharedPtr<paf::File>();
	}

	int64_t payloadSize = file->GetFileSize() - static_cast<int64_t>(hdr.urlLen + sizeof(hdr));
	if (sce_paf_strcasecmp(url, urlBuf) != 0 || payloadSize != hdr.dataSize) {
		CloseAndFreeBuf(file, outErr, urlBuf);
		return paf::common::SharedPtr<paf::File>();
	}

	delete[] urlBuf;
	return file;
}

paf::common::SharedPtr<paf::File> AvatarCacheHelper::OpenAvatarUrlCallback(
	const char *url, void *userData, int32_t *outErr)
{
	if (url == NULL)
		return paf::HttpFile::Open(static_cast<const char *>(NULL), outErr, 0);

	paf::string urlStr(url);
	if (urlStr.find("http://") == paf::string::npos)
		return paf::LocalFile::Open(url, 0x10001u, 0, outErr);

	paf::string hash = HashUrlMd5(url);
	paf::string friendsPath;
	if (fl_dlg::GetFriendsDbMountPoint(friendsPath) == 0) {
		friendsPath += "/cache/friends/";
		friendsPath += hash.c_str();
		paf::common::SharedPtr<paf::File> friendsFile =
			OpenValidatedCacheFile(url, friendsPath, outErr);
		if (friendsFile.get() != NULL)
			return friendsFile;
	}

	paf::string cachePath = GetCacheDir();
	cachePath += hash.substr(0, 1).c_str();
	cachePath += "/";
	cachePath += hash.c_str();

	paf::common::SharedPtr<paf::File> localFile =
		OpenValidatedCacheFile(url, cachePath, outErr);
	if (localFile.get() != NULL)
		return localFile;

	if (userData != NULL) {
		PsnMailPlugin *plugin = PsnMailPlugin::GetInstance();
		if (plugin != NULL && plugin->m_avatarCacheHelper != NULL) {
			if (plugin->m_avatarCacheHelper->DownloadAndCacheUrl(url) == 0) {
				localFile = OpenValidatedCacheFile(url, cachePath, outErr);
				if (localFile.get() != NULL)
					return localFile;
			}
		}
	}
	return paf::HttpFile::Open(url, outErr, 0);
}

paf::common::SharedPtr<paf::File> AvatarCacheHelper::OpenSystemAvatarIconCallback(
	const char *cacheKey, void *userData, int32_t *outErr)
{
	(void)userData;
	(void)outErr;
	paf::common::SharedPtr<paf::File> file;
	paf::string key(cacheKey);
	key = key.substr(0, key.size() - 2);

	PsnMailPlugin *plugin = PsnMailPlugin::GetInstance();
	paf::intrusive_ptr<MessageInfo> msg = plugin->GetAccount()->FindMessage(key);
	if (msg.get() == NULL) {
		msg = plugin->GetAccount()->m_systemLatestMessage;
		if (msg.get() == NULL || msg->m_key != key)
			return paf::common::SharedPtr<paf::File>();
	}
	if (plugin->m_mailRequestMgr.OpenAvatarIcon(msg, &file) != 0)
		return paf::common::SharedPtr<paf::File>();
	return file;
}

paf::common::SharedPtr<paf::File> AvatarCacheHelper::OpenSystemAvatarPanelCallback(
	const char *cacheKey, void *userData, int32_t *outErr)
{
	(void)userData;
	(void)outErr;
	paf::common::SharedPtr<paf::File> file;
	paf::string key(cacheKey);
	key = key.substr(0, key.size() - 2);

	PsnMailPlugin *plugin = PsnMailPlugin::GetInstance();
	paf::intrusive_ptr<MessageInfo> msg = plugin->GetAccount()->FindMessage(key);
	if (plugin->m_mailRequestMgr.OpenAvatarPanel(msg, &file) != 0)
		return paf::common::SharedPtr<paf::File>();
	return file;
}

} /* namespace mail */
