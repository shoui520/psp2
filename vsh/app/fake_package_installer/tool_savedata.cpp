/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): TOOL-only savedata
 * PARAM.SFO loader (0x81011DAC..0x81012304) and savedata-sharing DB lookup
 * (0x81019588..0x81019B8C).
 */
#include <scetypes.h>
#include "fpkg_common.h"

#if FW_TYPE_TOOL

#include <appmgr.h>
#include <buffer/buffer.h>
#include <common/shared_ptr.h>
#include <libkernel/libkernel.h>
#include <std/string>
#include <std/vector>
#include <livespace_db/appinfo_sclient_g.h>
#include "tool_savedata.h"

extern int sfoOpen(const void *sfo, SceSize size, SfoHandle **handle);
extern int sfoClose(SfoHandle *handle);
extern int sfoFindParam(SfoHandle *handle, const char *key, void **param);
extern int sfoGetParamInfo(SfoHandle *handle, void *param, const char **key,
			   SceSize *length, SceSize *areaLength);
extern int sfoGetParamValue(SfoHandle *handle, void *param, const void **value);

extern "C" {
int sceAppMgrLoadSaveDataSystemFile(const char *path, void *buf, SceSize size);
}

#define FPKG_SPSFO_MAGIC		0x53434500U
#define FPKG_SPSFO_CATEGORY		6
#define FPKG_SPSFO_MAX_BODY_SIZE	0x02000000U
#define FPKG_LSDB_KEY_MOUNT_POINT	0x9A9B3542U
#define FPKG_LSDB_KEY_FLAGS		0x19FAFFCFU

static uint32_t ReadBe32(uint32_t v)
{
	return ((v & 0x000000FFU) << 24) |
	       ((v & 0x0000FF00U) << 8) |
	       ((v & 0x00FF0000U) >> 8) |
	       ((v & 0xFF000000U) >> 24);
}

static int GetRawParamsfoOffsetFromSignedParamsfo(const char *path, const void *buf,
						  uint32_t *inOutSize)
{
	const uint32_t *words = static_cast<const uint32_t *>(buf);
	const uint8_t *bytes = static_cast<const uint8_t *>(buf);

	if (ReadBe32(words[0]) != FPKG_SPSFO_MAGIC) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) magic : 0x%x, 0x%x\n",
			      "FPKG", "COMMON", "GetRawParamsfoOffsetFromSignedParamsfo",
			      37, words[0], FPKG_SPSFO_MAGIC);
		return -1;
	}

	uint16_t category = *reinterpret_cast<const uint16_t *>(bytes + 0x0A);
	if (category != FPKG_SPSFO_CATEGORY) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) category : 0x%u, 0x%u\n",
			      "FPKG", "COMMON", "GetRawParamsfoOffsetFromSignedParamsfo",
			      43, category, FPKG_SPSFO_CATEGORY);
		return -1;
	}

	uint64_t hdrSize = *reinterpret_cast<const uint64_t *>(bytes + 0x10);
	uint32_t totalSize = *inOutSize;
	const uint8_t *subHdr = bytes + static_cast<uint32_t>(hdrSize);
	if (bytes + totalSize < subHdr) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) %p, %u, %p\n",
			      "FPKG", "COMMON", "GetRawParamsfoOffsetFromSignedParamsfo",
			      49, buf, totalSize, subHdr);
		return -1;
	}

	uint32_t subHdrSize = *reinterpret_cast<const uint32_t *>(subHdr + 4);
	uint32_t expectedBody = *reinterpret_cast<const uint32_t *>(subHdr + 8);
	uint32_t bodySize = totalSize - (static_cast<uint32_t>(hdrSize) + subHdrSize);
	if (bodySize > FPKG_SPSFO_MAX_BODY_SIZE || expectedBody != bodySize) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) body_size : %u, %u\n",
			      "FPKG", "COMMON", "GetRawParamsfoOffsetFromSignedParamsfo",
			      55, bodySize, expectedBody);
		return -1;
	}

	int ret = vshSblAuthMgrVerifySpsfo(path, buf, bodySize);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) vshSblAuthMgrVerifySpsfo : 0x%x(%s)\n",
			      "FPKG", "COMMON", "GetRawParamsfoOffsetFromSignedParamsfo",
			      64, ret, path);
		return ret;
	}

	*inOutSize = bodySize;
	return 0;
}

int FpkgParamSfoUtil::Load(const char *path, bool verifySigned)
{
	buf = paf::MallocBuffer::Allocate(4096);
	if (!buf) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) memalloc failed\n",
			      "FPKG", "COMMON", "Load", 85);
		return -1;
	}

	int readSize = sceAppMgrLoadSaveDataSystemFile(path, buf->GetAddr(), buf->GetSize());
	if (readSize < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceAppMgrLoadSaveDataSystemFile = 0x%08x, path = %s\n",
			      "FPKG", "COMMON", "Load", 91, readSize, path);
		return readSize;
	}

	if (verifySigned) {
		uint32_t sz = buf->GetSize();
		int vret = GetRawParamsfoOffsetFromSignedParamsfo(path, buf->GetAddr(), &sz);
		if (vret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) GetRawParamsfoOffsetFromSignedParamsfo = 0x%08x\n",
				      "FPKG", "COMMON", "Load", 130, vret);
		}
	}

	sceClibPrintf("[%4s/%6s: %-26s] read_size = %u\n",
		      "FPKG", "COMMON", "Load", readSize);

	int ret = sfoOpen(buf->GetAddr(), readSize, &sfoHandle);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceSystemFileLoadAll2 = 0x%08x, addr = 0x%08x, size = %u\n",
			      "FPKG", "COMMON", "Load", 140, ret, buf->GetAddr(), buf->GetSize());
		return ret;
	}
	return 0;
}

int FpkgParamSfoUtil::Unload(void)
{
	int ret = sfoClose(sfoHandle);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceSystemFileFree = 0x%08x\n",
			      "FPKG", "COMMON", "Unload", 155, ret);
	}
	return ret;
}

int FpkgParamSfoUtil::GetValue(const char *key, void *outValue)
{
	void *param = NULL;
	int ret = sfoFindParam(sfoHandle, key, &param);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceSystemFileGetIndex = 0x%08x\n",
			      "FPKG", "COMMON", "GetValue", 172, ret);
		return ret;
	}

	const char *foundKey = NULL;
	SceSize dataSize = 0;
	SceSize areaSize = 0;
	ret = sfoGetParamInfo(sfoHandle, param, &foundKey, &dataSize, &areaSize);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceSystemFileGetIndexInfo = 0x%08x, pKey = %s\n",
			      "FPKG", "COMMON", "GetValue", 182, ret, foundKey);
		return ret;
	}

	if (areaSize < dataSize) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) size = %u, area_size = %u\n",
			      "FPKG", "COMMON", "GetValue", 186, dataSize, areaSize);
		return -1;
	}

	ret = sfoGetParamValue(sfoHandle, param, static_cast<const void **>(outValue));
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceSystemFileGetValuePtr = 0x%08x\n",
			      "FPKG", "COMMON", "GetValue", 192, ret);
		return ret;
	}
	return 0;
}

static void FilterGameCardSharingApps(AppInfoSClientG *client,
				      paf::vector<paf::string> *titleIds)
{
	if (client == NULL || titleIds == NULL)
		return;

	LsdbValue value;
	paf::vector<paf::string>::iterator it = titleIds->begin();
	while (it != titleIds->end()) {
		if (client->GetAppInfoValue(&*it, FPKG_LSDB_KEY_MOUNT_POINT, &value) < 0) {
			it = titleIds->erase(it);
			continue;
		}
		if (value.type != LSDB_VALUE_TEXT) {
			it = titleIds->erase(it);
			continue;
		}
		paf::string mountPoint = value.text != NULL ? *value.text : paf::string("");
		if (mountPoint.substr(0, sce_paf_strlen("gro0:")) == paf::string("gro0:")) {
			if (client->GetAppInfoValue(&*it, FPKG_LSDB_KEY_FLAGS, &value) < 0) {
				it = titleIds->erase(it);
				continue;
			}
			if (value.type != LSDB_VALUE_INTEGER) {
				it = titleIds->erase(it);
				continue;
			}
			if ((value.integer & 1) == 0) {
				it = titleIds->erase(it);
				continue;
			}
		}
		++it;
	}
}

int FpkgToolGetSaveDataSharingAppInfoFromDB(const char *titleId, void *outMapPtr)
{
	AppInfoSClientG client;
	int ret = client.Initialize();
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Initialize : 0x%x\n",
			      "FPKG", "UTIL  ", "GetSaveDataSharingAppInfoFromDB", 176, ret);
		return ret;
	}

	LsdbQueryCondition cond;
	cond.key = FPKG_LSDB_KEY_SHARED_SAVEDATA;
	cond.values.push_back(LsdbValue(paf::string(titleId != NULL ? titleId : "")));
	cond.op = LSDB_QUERY_OP_EQUAL;
	cond.mask = 0;
	cond.next = NULL;

	paf::vector<paf::string> results;
	ret = client.FindTitles(&cond, &results, 0);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Search : 0x%x\n",
			      "FPKG", "UTIL  ", "GetSaveDataSharingAppInfoFromDB", 188, ret);
		return ret;
	}

	FilterGameCardSharingApps(&client, &results);
	if (results.empty()) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Search : not found\n",
			      "FPKG", "UTIL  ", "GetSaveDataSharingAppInfoFromDB", 194);
		return FPKG_ERROR_DB_NOT_FOUND;
	}

	ret = client.GetAppInfo(&results[0], static_cast<LsdbAppInfoPtr *>(outMapPtr));
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) GetAppInfo : 0x%x\n",
			      "FPKG", "UTIL  ", "GetSaveDataSharingAppInfoFromDB", 201, ret);
		return ret;
	}
	return 0;
}

#endif /* FW_TYPE_TOOL */
