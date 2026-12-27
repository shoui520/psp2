#include <scetypes.h>
#include <file/localfile.h>
#include <libkernel/libkernel.h>
#include <livespace_db/appinfo_sclient_g.h>
#include "fpkg_common.h"

/* RIFDAT helpers (0x8101624E, 0x810164EC) */
int FpkgGetRifNameFromLocalPspEdat(const char *path, char *outName)
{
	paf::LocalFileStat st;
	int err = paf::LocalFile::Getstat(path, &st);
	if (err < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) LocalFile::Getstat : 0x%x\n",
			      "FPKG", "RIFDAT", "GetRifNameFromLocalPspEdat", 637, err);
		return err;
	}
	if (st.st_size < 0x40)
		return FPKG_ERROR_INVALID_FORMAT;

	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(path, 1, 0, &err);
	if (!file) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) file open error:%s\n",
			      "FPKG", "RIFDAT", "GetRifNameFromLocalPspEdat", 648, path);
		return err;
	}

	char contentId[48];
	file->Seek(0x10, 0);
	int readRet = file->Read(contentId, sizeof(contentId));
	if (readRet < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Read : 0x%08x\n",
			      "FPKG", "RIFDAT", "GetRifNameFromLocalPspEdat", 659, readRet);
		err = readRet;
	} else if (readRet != static_cast<int>(sizeof(contentId))) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) file read error:%s\n",
			      "FPKG", "RIFDAT", "GetRifNameFromLocalPspEdat", 664, path);
		err = FPKG_ERROR_INVALID_FORMAT;
	}

	file->Close();
	sce_paf_snprintf(outName, 0x34, "%s.rif", contentId);
	return err;
}

int FpkgGetRifNameFromLocalPbp(const char *path, char *outName)
{
	int err = 0;
	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(path, 1, 0, &err);
	if (!file) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) file open error:%s\n",
			      "FPKG", "RIFDAT", "GetRifNameFromLocalPbp", 692, path);
		return err;
	}

	uint32_t hdr[10];
	int readRet = file->Read(hdr, sizeof(hdr));
	if (readRet < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) file read error:%s ret:0x%08x\n",
			      "FPKG", "RIFDAT", "GetRifNameFromLocalPbp", 700, path, readRet);
		file->Close();
		return readRet;
	}
	if (readRet != static_cast<int>(sizeof(hdr))) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) file read error:%s\n",
			      "FPKG", "RIFDAT", "GetRifNameFromLocalPbp", 706, path);
		file->Close();
		return FPKG_ERROR_INVALID_FORMAT;
	}
	const uint8_t *magic = reinterpret_cast<const uint8_t *>(hdr);
	if (magic[0] != 0 || magic[1] != 'P' || magic[2] != 'B' || magic[3] != 'P') {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) magic error:%s\n",
			      "FPKG", "RIFDAT", "GetRifNameFromLocalPbp", 723, path);
		file->Close();
		return FPKG_ERROR_INVALID_FORMAT;
	}

	uint32_t psarOff = hdr[8];
	char contentId[48];
	file->Seek(static_cast<int64_t>(psarOff) + 0x560, 0);
	readRet = file->Read(contentId, sizeof(contentId));
	if (readRet < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) file read error:%s ret:0x%08x\n",
			      "FPKG", "RIFDAT", "GetRifNameFromLocalPbp", 736, path, readRet);
		err = readRet;
	} else if (readRet != static_cast<int>(sizeof(contentId))) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) file read error:%s\n",
			      "FPKG", "RIFDAT", "GetRifNameFromLocalPbp", 741, path);
		err = FPKG_ERROR_INVALID_FORMAT;
	}

	file->Close();
	sce_paf_snprintf(outName, 0x34, "%s.rif", contentId);
	return err;
}

int32_t gamedataGetPspLicenseName(const paf::string &path, char *outName)
{
	if (path.find("EBOOT.PBP") != paf::string::npos)
		return FpkgGetRifNameFromLocalPbp(path.c_str(), outName);
	if (path.find(".EDAT") != paf::string::npos ||
	    path.find(".edat") != paf::string::npos)
		return FpkgGetRifNameFromLocalPspEdat(path.c_str(), outName);
	return FPKG_ERROR_INVALID_FORMAT;
}
