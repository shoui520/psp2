#include <scetypes.h>
#include <file/localfile.h>
#include <std/new>
#include <std/stdlib.h>
#include <std/string.h>
#include "psp_license.h"

extern "C" {
int sceRegMgrGetKeyBin(const char *category, const char *name, void *data, int size);
int sceNpDrmGetRifInfo(const void *license, SceSize licenseSize, int checkSign, char *contentId,
		       SceUInt64 *accountId, int *licenseVersion, int *drmType, int *flags,
		       SceUInt32 *skuFlags, SceUInt64 *startTime, SceUInt64 *expirationTime,
		       SceUInt64 *licenseExtFlags);
int vshRtcGetCurrentSecureTick(SceUInt64 *tick);
}

using namespace paf;

#define MANUAL_ERROR_NO_MEMORY		((int32_t)0x80101102)
#define MANUAL_ERROR_BAD_PBP		((int32_t)0x80101122)
#define MANUAL_ERROR_BAD_PATH		((int32_t)0x80101126)
#define MANUAL_ERROR_LICENSE_EXPIRED	((int32_t)0x80800011)
#define MANUAL_ERROR_LICENSE_NOT_YET	((int32_t)0x80800018)

#define PSP_LICENSE_SIZE_MAX		512
#define PSP_LICENSE_NO_END		0x7FFFFFFFFFFFFFFFLL
#define PSP_LICENSE_DIR			"ux0:pspemu/PSP/LICENSE/"
/* paf's and the license's: there is none */
#define PSP_LICENSE_ERROR_NOT_FOUND	((int)0x80AF5022)

#define PSP_CONTENT_ID_SIZE		48
/* where the content ID is in the PSAR's NPUMDIMG or PSISOIMG header */
#define PBP_CONTENT_ID_OFFSET		0x560
#define PBP_READ_SIZE			512
#define PBP_DISC_SET_MAGIC		"PSTITLEIMG000000"

struct PbpHeader {
	uint8_t magic[4];
	uint32_t version;
	uint32_t offsets[6];
	uint32_t pspOffset;
	uint32_t psarOffset;
};

PspLicense::PspLicense() : m_result(0), m_licensed(false)
{
}

PspLicense::~PspLicense()
{
}

static inline int32_t GetAccountId(SceUInt64 *accountId)
{
	uint8_t account[8];

	int32_t ret = sceRegMgrGetKeyBin("/CONFIG/NP", "account_id", account, sizeof(account));
	if (ret < 0)
		return ret;
	sce_paf_memcpy(accountId, account, sizeof(*accountId));
	return 0;
}

static inline int32_t CheckTime(SceUInt64 start, SceUInt64 end)
{
	SceUInt64 now;

	if (end == PSP_LICENSE_NO_END)
		return 0;
	int32_t ret = vshRtcGetCurrentSecureTick(&now);
	if (ret < 0)
		return ret;
	if (now < start)
		return MANUAL_ERROR_LICENSE_NOT_YET;
	if (end <= now)
		return MANUAL_ERROR_LICENSE_EXPIRED;
	return 0;
}

/* the license read, and whether now is in its period */
int32_t PspLicense::CheckPeriod(const string &path)
{
	int32_t error = 0;
	SceUInt64 accountId = 0;

	error = GetAccountId(&accountId);
	if (error < 0)
		return error;
	common::SharedPtr<File> file = LocalFile::Open(path.c_str(), 1, 0, &error);
	if (error < 0)
		return error;
	int32_t size = file->GetFileSize();
	if (size < 0) {
		file->Close();
		return size;
	}
	void *license = operator new(PSP_LICENSE_SIZE_MAX);
	if (license == NULL) {
		file->Close();
		return MANUAL_ERROR_NO_MEMORY;
	}
	error = file->Read(license, size);
	if (error < 0) {
		file->Close();
		operator delete(license);
		return error;
	}
	file->Close();
	if ((uint32_t)size < sizeof(uint32_t))
		sce_paf_memset(static_cast<uint8_t *>(license) + size, 0, sizeof(uint32_t) - size);

	SceUInt64 start = 0;
	SceUInt64 end = 0;
	error = sceNpDrmGetRifInfo(license, size, 1, NULL, &accountId, NULL, NULL, NULL, NULL, &start,
				   &end, NULL);
	m_result = error;
	if ((error == 0 && accountId == 0) || error == PSP_LICENSE_ERROR_NOT_FOUND)
		m_licensed = false;
	else
		m_licensed = true;
	if (error == 0)
		m_result = CheckTime(start, end);
	operator delete(license);
	return 0;
}

int32_t PspLicense::ReadPbpHeader(const char *path, PbpHeader *header, bool *isDiscSet)
{
	int32_t error = 0;
	uint8_t *data = static_cast<uint8_t *>(sce_paf_malloc(PBP_READ_SIZE));

	if (data == NULL)
		return MANUAL_ERROR_NO_MEMORY;
	common::SharedPtr<File> file = LocalFile::Open(path, 1, 0, &error);
	if (error != 0) {
		sce_paf_free(data);
		return error;
	}
	int64_t size = file->GetFileSize();
	if (size < 0) {
		sce_paf_free(data);
		return size;
	}
	error = file->Read(data, PBP_READ_SIZE);
	if (error < 0) {
		sce_paf_free(data);
		file->Close();
		return error;
	}
	if (data[0] != 0 || data[1] != 'P' || data[2] != 'B' || data[3] != 'P') {
		sce_paf_free(data);
		file->Close();
		return MANUAL_ERROR_BAD_PBP;
	}
	sce_paf_memcpy(header, data, sizeof(*header));
	if (isDiscSet != NULL) {
		char magic[17];

		if (size < header->psarOffset) {
			sce_paf_free(data);
			file->Close();
			return MANUAL_ERROR_BAD_PBP;
		}
		int64_t pos = file->Seek(header->psarOffset, 0);
		if (pos < 0) {
			sce_paf_free(data);
			file->Close();
			return pos;
		}
		error = file->Read(magic, sizeof(magic));
		if (error < 0) {
			sce_paf_free(data);
			file->Close();
			return error;
		}
		*isDiscSet = false;
		if (sce_paf_memcmp(magic, PBP_DISC_SET_MAGIC, sizeof(PBP_DISC_SET_MAGIC) - 1) == 0)
			*isDiscSet = true;
	}
	file->Close();
	sce_paf_free(data);
	return 0;
}

/* the license is named after the content ID in the title's EBOOT.PBP */
int32_t PspLicense::GetLicenseName(const string &path, string *name)
{
	int32_t error = 0;
	PbpHeader header;

	sce_paf_memset(&header, 0, sizeof(header));
	error = ReadPbpHeader(path.c_str(), &header, NULL);
	if (error < 0)
		return error;
	common::SharedPtr<File> file = LocalFile::Open(path.c_str(), 1, 0, &error);
	if (error != 0)
		return error;
	int64_t pos = file->Seek(header.pspOffset + PBP_CONTENT_ID_OFFSET, 0);
	if (pos < 0) {
		file->Close();
		return error;
	}

	char contentId[PSP_CONTENT_ID_SIZE];
	sce_paf_memset(contentId, 0, sizeof(contentId));
	error = file->Read(contentId, sizeof(contentId));
	if (error < 0) {
		file->Close();
		return error;
	}
	file->Close();
	*name = string(contentId) + string(".rif");
	if (name->size() > PSP_CONTENT_ID_SIZE)
		return MANUAL_ERROR_BAD_PATH;
	return 0;
}

int32_t PspLicense::Check(const string &titlePath)
{
	string name;
	string eboot = titlePath + string("/EBOOT.PBP");
	int32_t ret = GetLicenseName(eboot, &name);

	if (ret < 0)
		return ret;
	string path = string(PSP_LICENSE_DIR) + name;
	ret = CheckPeriod(path);
	if (ret >= 0)
		ret = 0;
	return ret;
}
