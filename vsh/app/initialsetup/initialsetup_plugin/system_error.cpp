/*
 * system_error: displays fatal/blue-screen system errors via SceShellUtil,
 * marshaling onto PAF's main thread when called from a worker thread
 * (0x8103a4c0..0x8103a544).
 */
#include <stdint.h>
#include <std/new>
#include <thread/thread.h>

extern "C" {
int32_t sceRegMgrIsBlueScreen(int32_t err);
int32_t SceShellUtil_BB54D049(int32_t type, int32_t err, int32_t arg);
}

struct SystemErrorArg {
	int32_t err;
	int32_t flag;
};

static int showSystemErrorCallback(void *userdata)
{
	SystemErrorArg *arg = static_cast<SystemErrorArg *>(userdata);
	int32_t type;

	if (sceRegMgrIsBlueScreen(arg->err) == 1) {
		type = 4;
	} else if (arg->flag == 1) {
		type = 5;
	} else {
		return 0;
	}
	SceShellUtil_BB54D049(type, arg->err, 0);
	return 0;
}

void showSystemError(int32_t err, int32_t flag)
{
	SystemErrorArg *arg = new SystemErrorArg;
	if (arg != NULL) {
		arg->err = err;
		arg->flag = flag;
	}

	if (!paf::thread::ThreadIDCache::Check(paf::thread::ThreadIDCache::Type_Main)) {
		paf::thread::SyncCall::main_thread_synccall.Call(showSystemErrorCallback, arg);
		return;
	}

	int32_t type;
	if (sceRegMgrIsBlueScreen(arg->err) == 1) {
		type = 4;
	} else if (arg->flag == 1) {
		type = 5;
	} else {
		return;
	}
	SceShellUtil_BB54D049(type, arg->err, 0);
}
