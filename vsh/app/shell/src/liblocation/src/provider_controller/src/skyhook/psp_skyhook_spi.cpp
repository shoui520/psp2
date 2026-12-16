#include "wps_spi.h"

#include <kernel/threadmgr.h>

extern "C" {
int sceLocationGetNetworkType(int *outType);
}

namespace WPS {
namespace SPI {

struct SkyhookTaskParam {
	void *(*entry)(void *);
	void *arg;
};

/* 0x81085008 */
int g_skyhookTaskPriority = 0x1000010a;
/* 0x810858f0 */
static int s_lastNetworkType = 0;

/* 0x81017e50 */
static Logger &getSpiLogger()
{
	static Logger logger("PspSkyhook_SPI");
	return logger;
}

/* 0x81018210 */
static int skyhook_task_entry(SceSize args, void *argp)
{
	(void)args;
	SkyhookTaskParam *param = static_cast<SkyhookTaskParam *>(argp);
	param->entry(param->arg);
	return 0;
}

/* 0x81017eb8 */
SceUID skyhook_task_create(const char *name, void *(*entry)(void *), void *arg)
{
	getSpiLogger().debug("skyhook_task_create: %s", name);

	std::string threadName = std::string("SceLocation") + name;
	SceSize stackSize = (arg != NULL) ? 0x3000 : 0x2000;
	SceUID thid = sceKernelCreateThread(
		threadName.c_str(),
		skyhook_task_entry,
		g_skyhookTaskPriority,
		stackSize,
		0,
		0,
		NULL);
	if (thid < 0) {
		getSpiLogger().error("sceKernelCreateThread failed: %lx", thid);
		return -1;
	}

	SkyhookTaskParam param;
	param.entry = entry;
	param.arg = arg;

	int ret = sceKernelStartThread(thid, sizeof(param), &param);
	if (ret < 0) {
		getSpiLogger().error("sceKernelStartThread failed: %x", ret);
		int delRet = sceKernelDeleteThread(thid);
		if (delRet < 0)
			getSpiLogger().error("sceKernelDeleteThread failed: %x", delRet);
		return -1;
	}

	getSpiLogger().debug("thread created: %lx", thid);
	return thid;
}

/* 0x81017ffa */
void skyhook_task_delete(SceUID thid)
{
	getSpiLogger().debug("skyhook_task_delete: %lx", thid);

	SceUID cur = sceKernelGetThreadId();
	if (cur < 0)
		getSpiLogger().error("sceKernelGetThreadId failed: %x", cur);

	if (cur == thid) {
		int ret = sceKernelExitDeleteThread(0);
		if (ret < 0)
			getSpiLogger().error("sceKernelExitDeleteThread failed: %x", ret);
	} else {
		int ret = sceKernelDeleteThread(thid);
		if (ret < 0)
			getSpiLogger().error("sceKernelDeleteThread failed: %x", ret);
	}
}

/* 0x81018070 */
void skyhook_task_wait(SceUID thid)
{
	getSpiLogger().debug("skyhook_task_wait: %lx", thid);

	SceUID cur = sceKernelGetThreadId();
	if (cur < 0)
		getSpiLogger().error("sceKernelGetThreadId failed: %x", cur);

	if (cur == thid) {
		getSpiLogger().error("wait called for current thread");
	} else {
		getSpiLogger().debug("waiting for thread to finish...");
		int ret = sceKernelWaitThreadEndCB(thid, NULL, NULL);
		if (ret < 0)
			getSpiLogger().error("sceKernelWaitThreadEndCB failed: %x", ret);
		getSpiLogger().debug("done waiting");
	}
}

/* 0x810180fc */
bool skyhook_network_allows_tiling(unsigned int tileCount, unsigned int maxTiles)
{
	int netType;
	int ret = sceLocationGetNetworkType(&netType);
	if (ret < 0) {
		getSpiLogger().warn("sceLocationGetNetworkType failed: %x", ret);
		netType = (ret == (int)0x80412108) ? s_lastNetworkType : 0;
	} else {
		s_lastNetworkType = netType;
	}

	switch (netType) {
	case 0:
		getSpiLogger().debug("no network type (%u/%u)", tileCount, maxTiles);
		return tileCount == 0;
	case 1:
		getSpiLogger().debug("using Wi-Fi network type (%u/%u)", tileCount, maxTiles);
		return true;
	case 2:
		getSpiLogger().debug("using cellular network type (%u/%u)", tileCount, maxTiles);
		return tileCount < 9;
	case 3:
		getSpiLogger().debug("using wired network type (%u/%u)", tileCount, maxTiles);
		return true;
	default:
		getSpiLogger().debug("using unknown network type (%u/%u)", tileCount, maxTiles);
		return tileCount == 0;
	}
}

} /* namespace SPI */
} /* namespace WPS */
