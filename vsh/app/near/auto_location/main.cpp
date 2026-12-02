/*
 * SceNearAutoLocation (vs0:app/NPXS10024/eboot.bin): background location
 * recording utility for Near.
 */
#include <scetypes.h>
#include <liblocation.h>
#include <sysmodule/sysmodule.h>
#include <vshbridge/vshbridge.h>
#include <std/string>
#include <common/shared_ptr.h>
#include <file/localfile.h>
#include <memory/heap_allocator.h>
#include <vsh/app/common/src/dbutil/dcn_client.h>
#include <vsh/app/shell/src/liblocation/src/location_internal/src/location_internal.h>
#include "../near_common/near_common.h"
#include "../near_common/near_common_ext.h"
#include "location_recorder.h"
#include "trigger_util.h"

using namespace near_common;

extern "C" {
int vshSblQafMgrIsAllowNearTest(void);
}

namespace {

__attribute__((noinline))
static void writeAutoLocationLog(int err, int trial)
{
	if (vshSblQafMgrIsAllowNearTest() <= 0)
		return;

	int openErr = 0;
	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open("ux0:data/near_auto_location.log", 0x102, 6, &openErr);
	if (openErr != 0 || file.get() == NULL)
		return;

	paf::string timeStr;
	getCurrentNetworkTimeString(&timeStr, 0, 0);
	paf::string line = formatString("time=%s, error=0x%08x (trial=%d)\n",
					timeStr.c_str(), err, trial);

	int writeRet = writeFileWithPowerLock(file, line.c_str(), line.size());
	if (writeRet < 0)
		openErr = writeRet;
	openErr = file->Close();
}

__attribute__((noinline))
static int checkEulaApproved(bool *outApproved)
{
	if (outApproved == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	paf::vector<char> heapBuf(10240);
	paf::memory::HeapAllocator *heap =
		new paf::memory::HeapAllocator(&heapBuf[0], heapBuf.size(), "ScePafHeap", NULL);

	int ret = NEAR_COMMON_ERROR_OUT_OF_MEMORY;
	if (heap != NULL) {
		if (IniFileManager::s_instance == NULL)
			IniFileManager::s_instance = new IniFileManager();

		IniFileManager *mgr = IniFileManager::s_instance;
		if (mgr != NULL) {
			mgr->Initialize(heap, false);
			*outApproved = false;
			ret = IniFileManager::s_instance->m_systemIni->GetBool(
				"key_near_eula_approval", outApproved);
			mgr->Finalize();
			delete mgr;
		}
	}

	if (heap != NULL)
		delete heap;
	return ret;
}

__attribute__((noinline))
static int runAutoLocation()
{
	NearLocationRecorderInitParam param;
	paf::string mountPoint;

	int ret = AppDataMount::GetInstance()->GetMountPoint(&mountPoint);
	if (ret != 0)
		return ret;

	mountPoint += "db/near.db";
	param.dbPath = mountPoint;
	param.tableName = "tbl_location";
	param.mode = 1;

	NearLocationRecorder recorder;
	ret = recorder.Initialize(&param);
	if (ret != 0) {
		recorder.Finalize();
		return ret;
	}

	for (int trial = 1; trial <= 6; ++trial) {
		ret = recorder.MeasureAndRecord(true, 30, true, 1800.0, 1440, NULL);
		writeAutoLocationLog(ret, trial);
		if (ret != (int)0x80101200)
			break;
	}

	if (ret != 0 || (ret = recorder.Finalize()) != 0)
		recorder.Finalize();
	return ret;
}

} /* namespace */

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	bool initialized = false;
	bool formatting = false;
	int termErr = 0;
	bool eulaApproved = false;

	int ret = isFormatting(&formatting);
	if (ret != 0)
		return ret;
	if (formatting)
		return NEAR_COMMON_ERROR_TYPE_MISMATCH;

	paf::common::SharedPtr<NearWatchDogThread> watchdog(new NearWatchDogThread());
	int result = 0;
	if (watchdog.get() != NULL) {
		watchdog->Start();

		int initRet = sceSysmoduleLoadModuleInternal((SceSysmoduleInternalModuleId)0x20u);
		if (initRet == 0)
			initRet = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
		if (initRet == 0)
			initRet = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL);
		if (initRet == 0)
			initRet = sceSysmoduleLoadModule(SCE_SYSMODULE_LOCATION_EXTENSION);
		if (initRet == 0)
			initRet = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_LOCATION_INTERNAL);
		if (initRet == 0)
			initRet = SceLibLocationInternal_3500A98C(1, 0x10000);
		if (initRet == 0)
			initRet = dbutil::DCNClient::Initialize(NULL);
		if (initRet == 0)
			initRet = AppDataMount::GetInstance()->Mount(NULL);

		if (initRet == 0) {
			initialized = true;
			if (checkEulaApproved(&eulaApproved) == 0 && eulaApproved &&
			    runAutoLocation() == 0) {
				AutoLocationTrigger trigger;
				if (trigger.IsEnabled()) {
					int flag = trigger.GetFlag();
					int interval = trigger.GetInterval();
					int regRet = trigger.Register(flag, interval);
					if (regRet != 0)
						result = regRet;
				}
			}
		}
	}

	if (initialized) {
		int err = AppDataMount::GetInstance()->Umount();
		if (err != 0)
			termErr = err;
		err = dbutil::DCNClient::Finalize(false);
		if (err != 0)
			termErr = err;
		err = sceLocationTerm();
		if (err < 0)
			termErr = err;
		err = sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_LOCATION_INTERNAL);
		if (err < 0)
			termErr = err;
		err = sceSysmoduleUnloadModule(SCE_SYSMODULE_LOCATION_EXTENSION);
		if (err < 0)
			termErr = err;
		err = sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL);
		if (err < 0)
			termErr = err;
		err = sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
		if (err < 0)
			termErr = err;
		err = sceSysmoduleUnloadModuleInternal((SceSysmoduleInternalModuleId)0x20u);
		if (err < 0)
			termErr = err;
		result = termErr;
	}

	if (watchdog.get() != NULL) {
		watchdog->Cancel();
		watchdog->Join();
	}

	return result;
}
