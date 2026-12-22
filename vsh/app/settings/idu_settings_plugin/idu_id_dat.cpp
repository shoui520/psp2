/*
 * IDU settings plugin — id.dat helper functions (0x81051e40..0x8105229c CEX).
 */
#include "idu_id_dat.h"
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <file/localfile.h>
#include <vsh/app/shell/src/dbsetup/dbsetup_internal.h>

/* 0x81051e40 */
int iduCreateIdDat(SceUInt32 svr)
{
	int ret = paf::LocalFile::RemoveFile("xmc0:id.dat");
	if (ret != 0 && ret != (int)0x80AF5022) {
		sce_paf_printf_dummy();
		return ret;
	}

	ShellActivationInfo info;
	info.did = "TBD";
	SceUInt32 mask = ID_DAT_FIELD_DID;
	if (svr != 0) {
		mask = ID_DAT_FIELD_DID | ID_DAT_FIELD_SVR;
		info.svr = svr;
	}

	ret = shellIdDatWrite(&info, mask, 1, "xmc0:");
	if (ret != 0) {
		sce_paf_printf_dummy();
		return ret;
	}

	sce_paf_printf_dummy();
	return 0;
}

/* 0x81051f88 */
bool iduCheckIdDat(SceUInt32 expectedSvr)
{
	ShellActivationInfo info;
	int ret = shellActivationRead(&info, "xmc0:");
	if (ret != 0) {
		sce_paf_printf_dummy();
		return false;
	}
	if (info.hasDigest) {
		sce_paf_printf_dummy();
		return false;
	}
	if (info.did != "TBD") {
		sce_paf_printf_dummy();
		return false;
	}
	if ((SceUInt32)info.svr != expectedSvr) {
		sce_paf_printf_dummy();
		return false;
	}
	if (info.mid.size() != 0) {
		sce_paf_printf_dummy();
		return false;
	}
	if (info.aid != 0) {
		sce_paf_printf_dummy();
		return false;
	}
	if (info.oid.size() != 0) {
		sce_paf_printf_dummy();
		return false;
	}

	sce_paf_printf_dummy();
	return true;
}
