#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <std/string>
#include <std/string.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <livespace_db/lsdb_keys.h>

#include "gamedata_jobs.h"

extern "C" {
int sceNpDrmGetRifInfo(const void *license, SceSize licenseSize, int checkSign,
		       char *contentId, SceUInt64 *accountId, int *licenseVersion,
		       int *drmType, int *flags, unsigned int *skuFlags,
		       SceUInt64 *startTime, SceUInt64 *expirationTime,
		       SceUInt64 *extendedFlags);
int sceNpDrmGetRifName(char *rifName, SceUInt64 accountId);
int sceNpDrmGetFixedRifName(char *rifName, SceUInt64 accountId);
}

static const int32_t kErrLicenseAllocFail = (int32_t)0x80104802;
static const int32_t kErrLicenseReadFail  = (int32_t)0x80104804;
static const int32_t kErrLicenseInvalid   = (int32_t)0x8010480B;

static int32_t buildFixedRifPath(const paf::string &devPrefix,
				 const paf::string &subDir,
				 uint64_t accountId,
				 paf::string *outPath)
{
	char rifName[48];
	int32_t ret = sceNpDrmGetFixedRifName(rifName, accountId);
	if (ret < 0)
		return ret;

	*outPath = devPrefix + paf::string("license/addcont/") + subDir + paf::string("/") + paf::string(rifName);
	return 0;
}

static int32_t buildAccountRifPath(const paf::string &devPrefix,
				   const paf::string &subDir,
				   const uint64_t *accountId,
				   paf::string *outPath)
{
	char rifName[48];
	int32_t ret = sceNpDrmGetRifName(rifName, *accountId);
	if (ret < 0)
		return ret;

	*outPath = paf::string(rifName);
	*outPath = devPrefix + paf::string("license/addcont/") + subDir + paf::string("/") + paf::string(rifName);
	return 0;
}

static int32_t extractDevicePrefix(const paf::string &path, paf::string *outPrefix)
{
	size_t pos = path.find(':');
	if (pos == paf::string::npos)
		return kErrLicenseInvalid;

	*outPrefix = path.substr(0, pos + 1);
	return 0;
}

static int32_t buildAddcontLicenseDir(const paf::string &contentPath, paf::string *outDir)
{
	paf::string devPrefix;
	int32_t ret = extractDevicePrefix(contentPath, &devPrefix);
	if (ret < 0)
		return ret;

	paf::string tailDir;
	size_t lastSlash = contentPath.rfind("/", paf::string::npos, sce_paf_strlen("/"));
	size_t prevSlash = contentPath.rfind("/", lastSlash - 1, sce_paf_strlen("/"));
	if (prevSlash == paf::string::npos)
		return kErrLicenseInvalid;

	tailDir = contentPath.substr(prevSlash + 1, contentPath.size() - prevSlash);
	*outDir = devPrefix + paf::string("license/addcont/") + tailDir;
	return 0;
}

GameDataLicenseInfo::GameDataLicenseInfo()
{
	m_accountId = 0;
	m_isValid = false;
	m_contentSize = 0;
	m_lastError = 0;
	sce_paf_memset(&m_startTick, 0, sizeof(m_startTick));
	sce_paf_memset(&m_endTick, 0, sizeof(m_endTick));
}

GameDataLicenseInfo::~GameDataLicenseInfo()
{
}

void GameDataLicenseInfo::Reset()
{
}

int32_t GameDataLicenseInfo::LoadRifFile(const paf::string &rifPath,
					 uint64_t *outAccountId,
					 uint64_t *outStartTick,
					 uint64_t *outEndTick,
					 uint32_t *outSkuFlags,
					 int32_t *outContentSize,
					 paf::rtc::DateTime *outMtime)
{
	int32_t err = 0;
	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(rifPath.c_str(), 1, 0, &err);
	if (err < 0)
		return err;

	SceIoStat st;
	sce_paf_memset(&st, 0, sizeof(st));
	err = sceIoGetstat(rifPath.c_str(), &st);
	if (err < 0)
		return err;

	sce_paf_memcpy(outMtime, &st.st_mtime, sizeof(st.st_mtime));

	int32_t fileSize = (int32_t)file->GetFileSize();
	if (fileSize < 0) {
		file->Close();
		return fileSize;
	}

	*outContentSize = fileSize;
	uint8_t *buf = static_cast<uint8_t *>(::operator new(512));
	if (buf == NULL) {
		file->Close();
		return kErrLicenseAllocFail;
	}

	err = file->Read(buf, (uint32_t)fileSize);
	if (err < 0) {
		file->Close();
		::operator delete(buf);
		return err;
	}

	file->Close();
	if ((uint32_t)fileSize < 4)
		sce_paf_memset(buf + fileSize, 0, 4 - (uint32_t)fileSize);

	int32_t rifRet = sceNpDrmGetRifInfo(buf, (SceSize)fileSize, 1, NULL,
					    outAccountId, NULL, NULL, NULL,
					    outSkuFlags, outStartTick, outEndTick, NULL);
	m_lastError = rifRet;
	err = rifRet;
	::operator delete(buf);
	return 0;
}

int32_t GameDataLicenseInfo::Load(const paf::string &contentPath, const uint64_t *accountId)
{
	paf::string devPrefix;
	int32_t ret = extractDevicePrefix(contentPath, &devPrefix);
	if (ret < 0)
		return ret;

	paf::string subDir;
	size_t lastSlash = contentPath.rfind("/", paf::string::npos, sce_paf_strlen("/"));
	size_t prevSlash = contentPath.rfind("/", lastSlash - 1, sce_paf_strlen("/"));
	if (prevSlash == paf::string::npos)
		return kErrLicenseInvalid;

	subDir = contentPath.substr(prevSlash + 1, contentPath.size() - prevSlash);

	paf::string rifPath;
	uint32_t skuFlags = 0;
	int32_t loadRet = -1;

	if (*accountId != 0) {
		ret = buildAccountRifPath(devPrefix, subDir, accountId, &rifPath);
		if (ret < 0)
			return ret;
		loadRet = LoadRifFile(rifPath, &m_accountId, &m_startTick, &m_endTick,
				      &skuFlags, &m_contentSize, &m_purchaseDate);
	}

	if (*accountId == 0 || loadRet != 0) {
		ret = buildFixedRifPath(devPrefix, subDir, 1, &rifPath);
		if (ret < 0)
			return ret;
		loadRet = LoadRifFile(rifPath, &m_accountId, &m_startTick, &m_endTick,
				      &skuFlags, &m_contentSize, &m_purchaseDate);
		if (loadRet != 0) {
			ret = buildFixedRifPath(devPrefix, subDir, 0, &rifPath);
			if (ret < 0)
				return ret;
			loadRet = LoadRifFile(rifPath, &m_accountId, &m_startTick, &m_endTick,
					      &skuFlags, &m_contentSize, &m_purchaseDate);
		}
	}

	m_isValid = (loadRet == 0);
	m_lastError = loadRet;
	return 0;
}

int32_t GameDataLicenseInfo::CheckNotRequired(const paf::string &contentPath)
{
	paf::string dirPath;
	if (buildAddcontLicenseDir(contentPath, &dirPath) < 0)
		return 0;

	paf::Dir dir;
	paf::string ext(".rif");
	if (dir.Open(dirPath.c_str()) != 0)
		return 0;

	for (;;) {
		paf::DirEnt ent;
		if (dir.Read(&ent) != 0)
			break;
		if (ent.type != paf::DirEnt::Type_Dir) {
			if (ent.name.size() >= ext.size()) {
				paf::string tail = ent.name.substr(ent.name.size() - ext.size(), ext.size());
				if (sce_paf_strcmp(tail.c_str(), ext.c_str()) == 0)
					return 1;
			}
		}
	}

	return 0;
}

#ifdef FW_TYPE_TOOL
int32_t GameDataLicenseInfo::CheckToolRifPresent(const paf::string &contentPath)
{
	paf::string dirPath;
	if (buildAddcontLicenseDir(contentPath, &dirPath) < 0)
		return 1;

	paf::Dir dir;
	paf::string ext(".rif");
	if (dir.Open(dirPath.c_str()) != 0)
		return 1;

	for (;;) {
		paf::DirEnt ent;
		if (dir.Read(&ent) != 0)
			break;
		if (ent.type != paf::DirEnt::Type_Dir && ent.name.size() >= ext.size()) {
			paf::string tail = ent.name.substr(ent.name.size() - ext.size(), ext.size());
			if (sce_paf_strcmp(tail.c_str(), ext.c_str()) == 0)
				return 0;
		}
	}
	return 1;
}

int32_t GameDataLicenseInfo::LoadToolRifInfo(const paf::string &contentPath)
{
	paf::string dirPath;
	if (buildAddcontLicenseDir(contentPath, &dirPath) < 0)
		return -1;
	if (CheckToolRifPresent(contentPath) != 0)
		return -1;
	paf::Dir dir;
	paf::string ext(".rif");
	if (dir.Open(dirPath.c_str()) != 0)
		return -1;
	for (;;) {
		paf::DirEnt ent;
		if (dir.Read(&ent) != 0)
			break;
		if (ent.type != paf::DirEnt::Type_Dir && ent.name.size() >= ext.size()) {
			paf::string tail = ent.name.substr(ent.name.size() - ext.size(), ext.size());
			if (sce_paf_strcmp(tail.c_str(), ext.c_str()) == 0) {
				paf::string fullPath = dirPath + "/" + ent.name;
				uint32_t skuFlags = 0;
				return LoadRifFile(fullPath, &m_accountId, &m_startTick, &m_endTick,
						   &skuFlags, &m_contentSize, &m_purchaseDate);
			}
		}
	}
	return -1;
}
#endif

static int32_t getEdatRifName(const char *path, char *outName)
{
	paf::LocalFileStat st;
	int32_t err = paf::LocalFile::Getstat(path, &st);
	if (err < 0)
		return err;
	if (st.st_size < 64)
		return kErrLicenseReadFail;

	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(path, 1, 0, &err);
	if (!file.get())
		return err;

	file->Seek(0x10, SCE_SEEK_SET);
	char contentId[48];
	int32_t readBytes = file->Read(contentId, sizeof(contentId));
	if (readBytes < 0) {
		err = readBytes;
	} else if (readBytes != (int32_t)sizeof(contentId)) {
		err = kErrLicenseReadFail;
	}
	file->Close();

	sce_paf_snprintf(outName, 0x34, "%s.rif", contentId);
	return err;
}

static int32_t getPbpRifName(const char *path, char *outName)
{
	int32_t err = 0;
	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(path, 1, 0, &err);
	if (!file.get())
		return err;

	struct PbpHeader {
		char magic[4];
		uint32_t version;
		uint32_t offsets[8];
	} hdr;

	int32_t readBytes = file->Read(&hdr, sizeof(hdr));
	if (readBytes < 0) {
		file->Close();
		return readBytes;
	}
	if (readBytes != (int32_t)sizeof(hdr)) {
		file->Close();
		return kErrLicenseReadFail;
	}
	if (hdr.magic[0] != '\0' || hdr.magic[1] != 'P' ||
	    hdr.magic[2] != 'B'  || hdr.magic[3] != 'P') {
		file->Close();
		return kErrLicenseReadFail;
	}

	file->Seek((int64_t)(hdr.offsets[6] + 0x560), SCE_SEEK_SET);
	char contentId[48];
	readBytes = file->Read(contentId, sizeof(contentId));
	if (readBytes < 0) {
		err = readBytes;
	} else if (readBytes != (int32_t)sizeof(contentId)) {
		err = kErrLicenseReadFail;
	}
	file->Close();

	sce_paf_snprintf(outName, 0x34, "%s.rif", contentId);
	return err;
}

int32_t gamedataGetPspLicenseName(const paf::string &path, char *outName)
{
	if (path.find("EBOOT.PBP") != paf::string::npos)
		return getPbpRifName(path.c_str(), outName);
	if (path.find(".EDAT") != paf::string::npos)
		return getEdatRifName(path.c_str(), outName);
	if (path.find(".edat") != paf::string::npos)
		return getEdatRifName(path.c_str(), outName);
	return kErrLicenseInvalid;
}
