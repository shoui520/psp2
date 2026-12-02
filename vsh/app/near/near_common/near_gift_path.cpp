/*
 * Shared Near gift file path builders and TitleAppDataMount (mount id 104).
 */
#include "near_gift_path.h"
#include "near_common.h"
#include "near_db_helpers.h"

#include <std/stdio.h>
#include <std/string.h>
#include <appmgr/appmgr.h>
#include <file/localfile.h>

namespace near_common {

namespace {

static const char s_giftObfuscationSeed[17] = {
	0x19, 0x24, 0x03, 0x21, 0x29, 0x28, 0x3C, 0x0B,
	0x01, 0x39, 0x0E, 0x09, 0x1D, 0x23, 0x15, 0x33,
	0x00
};

/* Intentional Sony alphabet order ("abcdefghjiklmnopqrstuvwxyz"). */
static const char s_giftObfuscationAlphabet[] =
	"@-#ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghjiklmnopqrstuvwxyz0123456789";

} /* namespace */

TitleAppDataMount::TitleAppDataMount()
	: m_mounted(false)
{
	sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));
}

__attribute__((noinline))
TitleAppDataMount *TitleAppDataMount::GetInstance()
{
	static TitleAppDataMount s_instance;
	return &s_instance;
}

void TitleAppDataMount::ReleaseInstance()
{
}

int TitleAppDataMount::Mount(const char *titleId, char *outMountPoint)
{
	if (titleId == NULL)
		return -1;

	int ret = sceAppMgrAppDataMountById(104, titleId, (ScePfsRndDriveId *)m_mountPoint);
	if (outMountPoint != NULL)
		sce_paf_strncpy(outMountPoint, m_mountPoint, sizeof(m_mountPoint));
	if (!m_mounted && (ret == 0 || ret == NEAR_MOUNT_ERROR_ALREADY))
		m_mounted = true;
	return ret;
}

int TitleAppDataMount::Umount()
{
	int ret = sceAppMgrUmount(m_mountPoint);
	if (ret == 0)
		m_mounted = false;
	return ret;
}

int TitleAppDataMount::GetMountPoint(char *outMountPoint)
{
	if (outMountPoint == NULL)
		return NEAR_MOUNT_ERROR_INVALID_ARG;
	if (!m_mounted)
		return NEAR_MOUNT_ERROR_NOT_MOUNTED;

	sce_paf_strncpy(outMountPoint, m_mountPoint, sizeof(m_mountPoint));
	return 0;
}

TitleAppDataMount::~TitleAppDataMount()
{
	if (m_mounted) {
		if (sceAppMgrUmount(m_mountPoint) == 0)
			m_mounted = false;
	}
}

int ensureSendingGiftDir(const char *npCommId)
{
	if (npCommId == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	paf::string dirPath;
	if (AppDataMount::GetInstance()->GetMountPoint(&dirPath) != 0)
		return -1;

	dirPath += "gift/sending/";
	dirPath += npCommId;

	int ret = 0;
	if (!paf::LocalFile::Exists(dirPath.c_str()))
		ret = createDirRecursiveWithPowerLock(dirPath.c_str());
	return ret;
}

int appendGiftIdHex(SceUInt32 giftId, paf::string *outPath)
{
	if (outPath == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	char hexBuf[10];
	sce_paf_snprintf(hexBuf, sizeof(hexBuf), "%0.8x", giftId);
	*outPath += hexBuf;
	return 0;
}

int getSendingGiftImagePath(const char *npCommId, SceUInt32 giftId, paf::string *outPath)
{
	if (npCommId == NULL || outPath == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	paf::string prefix;
	if (AppDataMount::GetInstance()->GetMountPoint(&prefix) != 0)
		return -1;

	int ret = appendGiftIdHex(giftId, outPath);
	prefix += "gift/sending/";
	prefix += npCommId;
	prefix += "/";
	outPath->insert(0, prefix.c_str(), prefix.size());
	*outPath += ".png";
	return ret;
}

int getSendingGiftDataPath(const char *npCommId, SceUInt32 giftId, paf::string *outPath)
{
	if (npCommId == NULL || outPath == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	paf::string prefix;
	if (AppDataMount::GetInstance()->GetMountPoint(&prefix) != 0)
		return -1;

	int ret = appendGiftIdHex(giftId, outPath);
	prefix += "gift/sending/";
	prefix += npCommId;
	prefix += "/";
	outPath->insert(0, prefix.c_str(), prefix.size());
	*outPath += ".gft";
	return ret;
}

int removeSendingGiftDir(const char *npCommId)
{
	if (npCommId == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	paf::string dirPath;
	if (AppDataMount::GetInstance()->GetMountPoint(&dirPath) != 0)
		return -1;

	dirPath += "gift/sending/";
	dirPath += npCommId;
	return removeDirRecursiveWithPowerLock(dirPath.c_str());
}

int buildReceivedGiftRelPath(const char *ownerJid, SceUInt32 giftId, paf::string *outPath)
{
	if (ownerJid == NULL || outPath == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	char obf[17];
	sce_paf_memcpy(obf, s_giftObfuscationSeed, sizeof(obf));

	SceNpId npId;
	int ret = jidStringToNpId(paf::string(ownerJid), &npId);
	if (ret != 0)
		return ret;

	for (int i = 0; i < 16; ++i) {
		char ch = npId.handle.data[i];
		if (ch == '\0') {
			obf[i] = '\0';
			continue;
		}
		int idx;
		if (ch == '-') {
			idx = 1;
		} else if (ch == '_') {
			idx = 2;
		} else if (ch >= 'A' && ch <= 'Z') {
			idx = (signed char)(ch - 62);
			if (idx == 0) {
				obf[i] = '\0';
				continue;
			}
		} else if (ch >= 'a' && ch <= 'z') {
			idx = (signed char)(ch - 68);
			if (idx == 0) {
				obf[i] = '\0';
				continue;
			}
		} else if (ch >= '0' && ch <= '9') {
			idx = (signed char)(ch + 7);
			if (idx == 0) {
				obf[i] = '\0';
				continue;
			}
		} else {
			return -1;
		}
		obf[i] = s_giftObfuscationAlphabet[(obf[i] + idx) % 65];
	}

	outPath->clear();
	*outPath += obf;

	char buf[10];
	sce_paf_snprintf(buf, sizeof(buf), "_%0.8x", giftId);
	*outPath += buf;

	int sum = 0;
	for (SceSize i = 0; i < outPath->size(); ++i)
		sum += (*outPath)[i];

	sce_paf_snprintf(buf, sizeof(buf), "%02d/", sum % 6);
	paf::string bucketPrefix(buf);
	outPath->insert(0, bucketPrefix.c_str(), bucketPrefix.size());
	return 0;
}

int buildReceivedGiftFullPath(const char *ownerJid, SceUInt32 giftId, paf::string *outPath)
{
	if (ownerJid == NULL || outPath == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	char mountPoint[16];
	if (TitleAppDataMount::GetInstance()->GetMountPoint(mountPoint) != 0)
		return -1;

	int ret = buildReceivedGiftRelPath(ownerJid, giftId, outPath);
	if (ret >= 0) {
		paf::string mountPrefix(mountPoint);
		outPath->insert(0, mountPrefix.c_str(), mountPrefix.size());
		SceSize dirLen = sce_paf_strlen(mountPoint) + 2;
		if (!paf::LocalFile::Exists(outPath->substr(0, dirLen).c_str()))
			ret = createDirWithPowerLock(outPath->substr(0, dirLen).c_str());
	}
	return ret;
}

int getReceivedGiftImagePath(const char *ownerJid, SceUInt32 giftId, paf::string *outPath)
{
	if (ownerJid == NULL || outPath == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	int ret = buildReceivedGiftFullPath(ownerJid, giftId, outPath);
	*outPath += ".png";
	return ret;
}

int getReceivedGiftDataPath(const char *ownerJid, SceUInt32 giftId, paf::string *outPath)
{
	int ret = buildReceivedGiftFullPath(ownerJid, giftId, outPath);
	*outPath += ".gft";
	return ret;
}

} /* namespace near_common */
