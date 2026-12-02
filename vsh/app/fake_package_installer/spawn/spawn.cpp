/*
 * fake_package_installer_spa (vs0:app/NPXS10082/spawn.self): command-line launcher for the
 * Fake Package Installer (NPXS10031). Parses batch, list, uninstall, and savedata import/format
 * arguments, launches NPXS10031 with the encoded parameter string, and waits for completion.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <string>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <kernel/threadmgr.h>
#include <kernel/processmgr.h>

struct SceAppMgrAppEvent {
	SceInt32 event;
	SceUID appId;
	SceUInt8 param[56];
};

extern "C" {
int sceAppMgrLaunchAppByName(int flags, const char *name, const char *param);
int sceAppMgrReceiveEventNum(int *eventNum);
int sceAppMgrReceiveEvent(SceAppMgrAppEvent *event);
}

enum SpawnMode {
	SPAWN_MODE_NONE = 0,
	SPAWN_MODE_BATCH = 1,
	SPAWN_MODE_UNINSTALL = 2,
	SPAWN_MODE_LIST = 3,
	SPAWN_MODE_SD_IMPORT = 4,
	SPAWN_MODE_SD_FORMAT = 5,
	SPAWN_MODE_RAWSD_IMPORT = 6,
	SPAWN_MODE_RAWSD_FORMAT = 7
};

enum {
	SPAWN_LAUNCH_FLAGS = 0x60000,
	SPAWN_EVENT_SELF_EXIT = 0x10000003,
	SPAWN_EVENT_CHILD_FINISHED = 0x20000001,
	SPAWN_POLL_INTERVAL_US = 20000
};

static int g_mode;
static std::string g_pkgPath;
static std::string g_uid;

void spawnNoop(void)
{
}

static int LaunchFakePackageInstaller(void)
{
	std::string param("");

	if (g_mode != SPAWN_MODE_RAWSD_FORMAT && g_pkgPath.empty()) {
		sceClibPrintf("[%s%-26s] Finished!!\n", "SPAWN:", "LaunchFakePackageInstaller");
		return -1;
	}

	std::string uidPrefix;
	if (!g_uid.empty())
		uidPrefix.assign(std::string("(UID)") + g_uid);

	switch (g_mode) {
	case SPAWN_MODE_BATCH:
		param = "[BATCH]" + g_pkgPath;
		break;
	case SPAWN_MODE_UNINSTALL:
		param = "[UNINST]" + g_pkgPath;
		break;
	case SPAWN_MODE_LIST:
		param = "[LIST]" + g_pkgPath;
		break;
	case SPAWN_MODE_SD_IMPORT:
		param = uidPrefix + "[IMPS]" + g_pkgPath;
		break;
	case SPAWN_MODE_SD_FORMAT:
		param = uidPrefix + "[FMTS]" + g_pkgPath;
		break;
	case SPAWN_MODE_RAWSD_IMPORT:
		param = uidPrefix + "[IMPR]" + g_pkgPath;
		break;
	case SPAWN_MODE_RAWSD_FORMAT:
		param = "[FMTR]";
		break;
	default:
		break;
	}

	int ret = sceAppMgrLaunchAppByName(SPAWN_LAUNCH_FLAGS, "NPXS10031", param.c_str());
	sceClibPrintf("[%s%-26s] sceAppMgrLaunchAppByName [%s] Result:[0x%08x(%d)]\n",
		      "SPAWN:", "LaunchFakePackageInstaller", param.c_str(), ret, ret);
	return ret;
}

static void parseSdOptions(int *argc, char **argv)
{
	for (int i = 0; i < *argc; i++) {
		if (strncmp(argv[i], "-sd-import", strlen(argv[i])) == 0) {
			if (g_mode == SPAWN_MODE_NONE) {
				g_mode = SPAWN_MODE_SD_IMPORT;
				if (i + 1 < *argc)
					g_pkgPath = argv[i + 1];
			}
		} else if (strncmp(argv[i], "-sd-format", strlen(argv[i])) == 0) {
			if (g_mode == SPAWN_MODE_NONE) {
				g_mode = SPAWN_MODE_SD_FORMAT;
				if (i + 1 < *argc)
					g_pkgPath = argv[i + 1];
			}
		} else if (strncmp(argv[i], "-rawsd-import", strlen(argv[i])) == 0) {
			if (g_mode == SPAWN_MODE_NONE) {
				g_mode = SPAWN_MODE_RAWSD_IMPORT;
				if (i + 1 < *argc)
					g_pkgPath = argv[i + 1];
			}
		} else if (strncmp(argv[i], "-rawsd-format", strlen(argv[i])) == 0) {
			if (g_mode == SPAWN_MODE_NONE)
				g_mode = SPAWN_MODE_RAWSD_FORMAT;
		} else if (strncmp(argv[i], "-u", strlen(argv[i])) == 0) {
			if (i + 1 < *argc && g_uid.empty())
				g_uid = argv[i + 1];
		} else if (strncmp(argv[i], "-a", strlen(argv[i])) == 0) {
			if (g_uid.empty())
				g_uid = "ALLU";
		}
	}

	if (g_mode != SPAWN_MODE_SD_IMPORT && g_mode != SPAWN_MODE_SD_FORMAT &&
	    g_mode != SPAWN_MODE_RAWSD_IMPORT && g_mode != SPAWN_MODE_RAWSD_FORMAT) {
		g_pkgPath.clear();
		g_uid.clear();
	}
}

static inline void localRun(void)
{
	int eventNum = 0;

	if (LaunchFakePackageInstaller() != 0) {
		sceClibPrintf("[%s%-26s] Err(%d) Cannot Launch Fake Package Installer\n",
			      "SPAWN:", "localRun", 170);
		return;
	}

	int running = 1;
	do {
		sceAppMgrReceiveEventNum(&eventNum);
		for (int i = 0; i < eventNum; i++) {
			SceAppMgrAppEvent event;
			sceAppMgrReceiveEvent(&event);
			switch (event.event) {
			case SPAWN_EVENT_CHILD_FINISHED:
				g_pkgPath.clear();
				running = 0;
				break;
			case 0x10000001:
				break;
			case 0x10000002:
				break;
			case SPAWN_EVENT_SELF_EXIT:
				running = 0;
				break;
			default:
				break;
			}
			if (running == 0)
				break;
		}
		sceKernelDelayThread(SPAWN_POLL_INTERVAL_US);
	} while (running != 0);
}

int main(int argc, char *argv[])
{
	if (argc <= 1) {
		sceClibPrintf("[%s%-26s] Err(%d) NO ARGUMENT!!\n", "SPAWN:", "main", 315);
		return -1;
	}

	int argCount = argc - 1;
	char **args = argv + 1;

	if (argCount > 0) {
		parseSdOptions(&argCount, args);
		if (g_mode != SPAWN_MODE_NONE) {
			sceClibPrintf("[%s%-26s] mode = %u, PkgPath = %s, uid = %s\n",
				      "SPAWN:", "main", g_mode, g_pkgPath.c_str(), g_uid.c_str());
		} else {
			if (strncmp(argv[1], "-budget", strlen(argv[1])) == 0) {
				g_mode = SPAWN_MODE_BATCH;
				argCount -= 2;
				args += 2;
				if (argCount <= 0) {
					sceClibPrintf("[%s%-26s] Err(%d) INVALID ARGUMENT!!\n",
						      "SPAWN:", "main", 340);
					return -1;
				}
			}

			if (argCount >= 2 && strncmp(*args, "-l", strlen("-l")) == 0) {
				g_mode = SPAWN_MODE_LIST;
				argCount--;
				args++;
			}

			if (argCount >= 2 && strncmp(*args, "-uninstall", strlen("-uninstall")) == 0) {
				g_mode = SPAWN_MODE_UNINSTALL;
				argCount--;
				args++;
			}

			g_pkgPath.clear();
			if (g_mode == SPAWN_MODE_UNINSTALL || g_mode == SPAWN_MODE_LIST) {
				g_pkgPath = *args;
			} else {
				for (int i = 0; i < argCount; i++) {
					g_pkgPath.append(args[i]);
					if (i != argCount - 1)
						g_pkgPath.append("\n");
				}
			}
		}
	}

	localRun();
	sceKernelExitProcess(0);
	return 0;
}
