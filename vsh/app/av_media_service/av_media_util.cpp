/*
 * av_media_util.cpp: UTF-8 path helpers, unique media path generation,
 * Marlin video DB lookup, database connection holder, and scoped memblock.
 */
#include "av_media_service.h"

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/path.h>
#include <datetime/datetime.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <kernel/sysmem.h>
extern "C" {
#include <libsfmt19937.h>
}
#include <ces/libces_ucs.h>
#include <dbutil/statement.h>

extern "C" {
int SceDbrecoveryUtility_4AB1DAA9(int errorCode, const char *dbPath, int flag);
}

#define SCE_MEMBLOCK_TYPE_USER_RW	0x0C20D060U
#define SCE_DBUTIL_OPEN_READWRITE	0x10000002
#define SCE_DBUTIL_SQLITE_ERR_MASK	0xFFFFFF00U
#define SCE_DBUTIL_SQLITE_ERR_BASE	0x80103200U

/* ---- AvMediaFileHelper ---- */

AvMediaFileHelper::AvMediaFileHelper()
{
}

AvMediaFileHelper::~AvMediaFileHelper()
{
}

paf::string AvMediaFileHelper::TruncateUtf8(paf::string str, int dropBytes)
{
	paf::string out(str);
	size_t len = out.size();
	if (len == 0)
		return out;

	size_t target = len - (size_t)dropBytes;
	size_t cut = 0;
	if (target != 0) {
		size_t pos = 0;
		size_t rem = len;
		while (true) {
			uint32_t charBytes = 0;
			if (sceCesUtf8CheckCode((const uint8_t *)(out.c_str() + pos),
						(uint32_t)rem, &charBytes) != 0) {
				cut = pos;
				break;
			}
			cut = pos;
			pos += charBytes;
			rem -= charBytes;
			if (pos >= target)
				break;
		}
	}
	out.erase(cut, paf::string::npos);
	return out;
}

int AvMediaFileHelper::CountUtf8Chars(const paf::string &str)
{
	size_t len = str.size();
	size_t pos = 0;
	size_t rem = len;
	int count = 0;

	while (pos < len) {
		uint32_t charBytes = 0;
		if (sceCesUtf8CheckCode((const uint8_t *)(str.c_str() + pos),
					(uint32_t)rem, &charBytes) != 0) {
			return -1;
		}
		++count;
		pos += charBytes;
		rem -= charBytes;
	}
	return count;
}

paf::string AvMediaFileHelper::GeneratePath(int category, paf::string srcPath,
					    bool resolveCollision)
{
	paf::string result;
	paf::string work(srcPath);

	size_t dotPos = work.rfind('.');
	if (dotPos == paf::string::npos)
		return result;

	paf::string ext = work.substr(dotPos, paf::string::npos);
	work.erase(dotPos, ext.size());

	size_t slashPos = work.rfind('/');
	if (slashPos == paf::string::npos)
		return result;

	paf::string baseName = work.substr(slashPos + 1, paf::string::npos);
	if (baseName.size() + ext.size() > 255) {
		int excess = (int)(baseName.size() + ext.size() - 255);
		baseName = TruncateUtf8(baseName, excess);
	}

	paf::string dir;
	switch (category) {
	case AV_PATH_PHOTO_ALL:
		dir = "photo0:/ALL/";
		break;
	case AV_PATH_PHOTO_CAMERA:
		dir = "photo0:/CAMERA/";
		break;
	case AV_PATH_PHOTO_SCREENSHOT:
		dir = "photo0:/SCREENSHOT";
		break;
	case AV_PATH_MUSIC:
		dir = "music0:/";
		break;
	case AV_PATH_VIDEO:
		dir = paf::string("ux0:/video/");
		break;
	default:
		return result;
	}

	char bucket[3];
	bucket[0] = '\0';
	bucket[1] = '\0';
	bucket[2] = '\0';

	paf::datetime::DateTime now = paf::datetime::DateTime::Now();
	SceSfmt19937Context rng;
	sceSfmt19937InitGenRand(&rng, now.m_microsecond);
	for (int i = 0; i < 2; ++i)
		bucket[i] = (char)('b' + (sceSfmt19937GenRand32(&rng) % 10U));
	bucket[2] = '\0';

	dir += bucket;
	dir += "/";

	if (!paf::Dir::IsExist(dir.c_str()) && paf::Dir::Create(dir.c_str(), 6) != 0)
		return result;

	int suffixNum = 0;
	while (true) {
		paf::string suffix;
		if (resolveCollision && suffixNum != 0) {
			char numBuf[64];
			sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", (long long)suffixNum);
			suffix = paf::string("_") + paf::string(numBuf);
		}

		size_t totalBytes = dir.size() + baseName.size() + suffix.size() + ext.size();
		if (totalBytes >= 1024) {
			int excess = (int)(totalBytes - 1024);
			baseName = TruncateUtf8(baseName, excess);
		}

		int charCount = CountUtf8Chars(baseName);
		size_t totalChars = dir.size() + (size_t)charCount + suffix.size() + ext.size();
		if (totalChars >= 1024) {
			int excess = (int)(totalChars - 1024);
			baseName = TruncateUtf8(baseName, excess);
		}

		result = dir + baseName + suffix + ext;
		if (!resolveCollision)
			break;
		if (!paf::LocalFile::IsFile(result.c_str()))
			break;
		result.clear();
		if (++suffixNum > 99999)
			break;
	}

	return result;
}

paf::string AvMediaFileHelper::GeneratePathSimple(int category, paf::string srcPath)
{
	return GeneratePath(category, srcPath, false);
}

paf::string AvMediaFileHelper::FindMarlinVideoPath(int category, const paf::string &srcPath,
						   dbutil::Connection *conn)
{
	(void)category;
	paf::string result;
	paf::string dirPart, filePart, stem, ext;

	paf::common::path::Split(srcPath, dirPart, filePart);
	paf::common::path::SplitExt(filePart, stem, ext);

	dbutil::RefPtr<dbutil::Statement> stmt;
	result.clear();

	if (conn != NULL && !srcPath.empty()) {
		paf::string sql = paf::string("SELECT base_id FROM tbl_Video WHERE marlin_id like \"")
				  + stem + "%\"";
		if (conn->Prepare(sql, &stmt) == 0 && stmt->Step(1) == 0) {
			dbutil::Value val;
			if (stmt->GetValue(0, &val) == 0 && val.type == SQLITE_INTEGER) {
				char idBuf[64];
				sce_paf_snprintf(idBuf, sizeof(idBuf), "%lld", (long long)val.data.integer);
				paf::string sql2 =
					paf::string("SELECT content_path FROM tbl_VPContent WHERE mrid=")
					+ paf::string(idBuf);
				stmt->Reset();
				if (conn->Prepare(sql2, &stmt) == 0 && stmt->Step(1) == 0) {
					dbutil::Value pathVal;
					if (stmt->GetValue(0, &pathVal) == 0 &&
					    pathVal.type == SQLITE_TEXT &&
					    pathVal.data.text != NULL) {
						result.assign(pathVal.data.text,
							      sce_paf_strlen(pathVal.data.text));
					}
				}
			}
		}
	}

	if (stmt.m_ptr != NULL) {
		stmt->Finalize();
		stmt.Clear();
	}
	return result;
}

/* ---- AvMediaDbHolder ---- */

int AvMediaDbHolder::Create()
{
	connection = new dbutil::Connection();
	return (connection != NULL) ? 0 : AV_MEDIA_ERR_NO_MEMORY;
}

int AvMediaDbHolder::Destroy()
{
	if (connection != NULL) {
		delete connection;
		connection = NULL;
	}
	return 0;
}

void AvMediaDbHolder::OnError(void *userData, int errorCode)
{
	AvMediaDbHolder *self = static_cast<AvMediaDbHolder *>(userData);
	SceDbrecoveryUtility_4AB1DAA9(errorCode, self->dbPath.c_str(), 1);
}

int AvMediaDbHolder::Open()
{
	if (connection == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	if (dbType >= 3)
		return AV_MEDIA_ERR_INVALID_DB_TYPE;

	static const char *const kDbPaths[3] = {
		"ux0:/mms/photo/AVContent.db",
		"ux0:/mms/music/AVContent.db",
		"ux0:/mms/video/AVContent.db"
	};

	const char *path = kDbPaths[dbType];
	if (!paf::LocalFile::IsFile(path))
		return AV_MEDIA_ERR_DB_NOT_FOUND;

	dbPath.assign(path, sce_paf_strlen(path));

	paf::string pathStr(path);
	int err = connection->Open(pathStr, SCE_DBUTIL_OPEN_READWRITE);
	if (err != 0) {
		if (((uint32_t)err & SCE_DBUTIL_SQLITE_ERR_MASK) == SCE_DBUTIL_SQLITE_ERR_BASE)
			SceDbrecoveryUtility_4AB1DAA9((uint8_t)err, dbPath.c_str(), 1);
		delete connection;
		connection = NULL;
		return err;
	}

	isOpen = true;
	connection->SetBusyTimeout(30000);

	dbutil::Connection::ErrorHandler handler;
	handler.callback = AvMediaDbHolder::OnError;
	handler.arg = this;
	connection->SetErrorHandler(&handler);
	return 0;
}

int AvMediaDbHolder::Close()
{
	if (connection != NULL) {
		connection->Close();
		isOpen = false;
	}
	return 0;
}

/* ---- AvMediaMemBlock ---- */

AvMediaMemBlock::AvMediaMemBlock(const char *name)
	: m_uid(-1), m_base(NULL), m_size(0), m_name(name)
{
}

AvMediaMemBlock::~AvMediaMemBlock()
{
	Free();
}

int AvMediaMemBlock::Free()
{
	if (m_uid >= 0)
		sceKernelFreeMemBlock(m_uid);
	m_uid = -1;
	m_base = NULL;
	m_size = 0;
	return 0;
}

int AvMediaMemBlock::Alloc(SceSize size)
{
	SceUID uid = sceKernelAllocMemBlock(m_name, SCE_MEMBLOCK_TYPE_USER_RW, size, NULL);
	if (uid < 0)
		return uid;

	m_uid = uid;
	int ret = sceKernelGetMemBlockBase(uid, &m_base);
	if (ret < 0) {
		Free();
		return ret;
	}
	m_size = size;
	return 0;
}

void *AvMediaMemBlock::GetBase()
{
	return m_base;
}

SceSize AvMediaMemBlock::GetSize()
{
	return m_size;
}
