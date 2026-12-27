/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): TOOL-only PARAM.SFO
 * helper shared between tool_savedata.cpp and restore_savedata_job.cpp.
 */
#ifndef FPKG_TOOL_SAVEDATA_H
#define FPKG_TOOL_SAVEDATA_H

#if FW_TYPE_TOOL

#include <buffer/buffer.h>
#include <common/shared_ptr.h>

#define FPKG_LSDB_KEY_SHARED_SAVEDATA	0x10954174U

struct SfoHandle;

struct FpkgParamSfoUtil {
	paf::common::SharedPtr<paf::MallocBuffer> buf;
	SfoHandle *sfoHandle;

	FpkgParamSfoUtil() : sfoHandle(NULL) {}
	int Load(const char *path, bool verifySigned);
	int Unload(void);
	int GetValue(const char *key, void *outValue);
};

int FpkgToolGetSaveDataSharingAppInfoFromDB(const char *titleId, void *outMapPtr);

#endif /* FW_TYPE_TOOL */

#endif /* FPKG_TOOL_SAVEDATA_H */
