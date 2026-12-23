/*
 * IDU settings plugin — memory card check, cleanup, and format jobs
 * (0x8104d442..0x8104f678 CEX).
 */
#include "idu_mc_jobs.h"
#include "idu_id_dat.h"
#include "../common/storage_util.h"
#include <std/stdlib.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/string>
#include <sceerror.h>
#include <kernel/iofilemgr.h>
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include <rtc.h>
#include <power.h>
#include <shell_util.h>
#include <vshbridge.h>
#include <driver/mbr.h>
extern "C" {
#include <fat_format_internal.h>
}
#include <plugin.h>
#include <thread/thread.h>
#include <common/char_encoding.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <widget/w_button_base.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

extern "C" {
extern int SceShellUtil_636544FB(int type);
extern int scePowerCancelRequest(void);
}

#define RCO_ID_MSG_WAIT 0x632B6733u

#define IDU_VSH_MOUNT_UX0   0x800
#define IDU_VSH_MOUNT_XMC0  0xE00
#define IDU_SHELL_LOCK_ALL  0x7FF

namespace {

struct IduWhitelistEntry {
	const char *path;
	uint8_t allowChildren;
	uint8_t iduOnly;
	uint8_t reserved[2];
};

static const IduWhitelistEntry s_allowedDirs[] = {
	{ "xmc0:/SceIoTrash", 0, 0, { 0, 0 } },
	{ "xmc0:/appmeta",    1, 0, { 0, 0 } },
	{ "xmc0:/app",        1, 0, { 0, 0 } },
	{ "xmc0:/license",    1, 0, { 0, 0 } },
	{ "xmc0:/patch",      1, 0, { 0, 0 } },
	{ "xmc0:/picture",    1, 1, { 0, 0 } },
	{ "xmc0:/video",      1, 1, { 0, 0 } },
	{ "xmc0:/mms",        0, 1, { 0, 0 } },
	{ "xmc0:/mms/photo",  1, 1, { 0, 0 } },
	{ "xmc0:/mms/video",  1, 1, { 0, 0 } },
	{ NULL,               0, 0, { 0, 0 } },
};

static const IduWhitelistEntry s_allowedFiles[] = {
	{ "xmc0:/data/PSP2/UPDATE/PSP2UPDAT.PUP", 0, 0, { 0, 0 } },
	{ "xmc0:/id.dat",                         0, 0, { 0, 0 } },
	{ "xmc0:/shell/applayout.ald",            0, 1, { 0, 0 } },
	{ "xmc0:/shell/bgimage.bgd",              0, 1, { 0, 0 } },
	{ NULL,                                   0, 0, { 0, 0 } },
};

static const char *s_cleanupIduKeepList[11] = {
	"SceIoTrash",
	"data",
	"appmeta",
	"app",
	"license",
	"patch",
	"id.dat",
	"picture",
	"video",
	"mms",
	"shell",
};

struct IduUmountEntry {
	const char *name;
	int id;
	int force;
	int umountOpt;
	int umountFlags;
};

struct ScePupHeader {
	char magic[5];
	uint8_t padMagic[2];
	uint8_t formatVersion;
	uint64_t packageVersion;
	SceUInt32 firmwareVersion;
	uint8_t body[108];
};

static const IduUmountEntry s_umountTable[1] = {
	{ "ux0", IDU_VSH_MOUNT_UX0, 1, 0, 0 },
};

struct IduFormatPartConfig {
	uint8_t code;
	uint8_t type;
	uint8_t pad[2];
	uint32_t clusterSize;
	uint8_t flags[4];
};

static const IduFormatPartConfig s_iduFormatPartConfigs[13] = {
	{ 0x01, 0xDA, { 0, 0 }, 0x0000, { 0, 0, 0, 0 } },
	{ 0x02, 0xDA, { 0, 0 }, 0x0000, { 0, 0, 0, 0 } },
	{ 0x02, 0xDA, { 0, 0 }, 0x0000, { 0, 0, 0, 0 } },
	{ 0x03, 0x06, { 0, 0 }, 0x1000, { 0, 0, 0, 0 } },
	{ 0x03, 0x06, { 0, 0 }, 0x1000, { 0, 0, 0, 0 } },
	{ 0x0C, 0x06, { 0, 0 }, 0x4000, { 0, 0, 0, 0 } },
	{ 0x06, 0x06, { 0, 0 }, 0x1000, { 1, 0, 0, 1 } },
	{ 0x04, 0x06, { 0, 0 }, 0x1000, { 1, 0, 0, 0 } },
	{ 0x05, 0x06, { 0, 0 }, 0x1000, { 1, 1, 0, 1 } },
	{ 0x0B, 0x06, { 0, 0 }, 0x4000, { 1, 1, 0, 1 } },
	{ 0x0E, 0x06, { 0, 0 }, 0x4000, { 0, 0, 0, 0 } },
	{ 0x07, 0x07, { 0, 0 }, 0x8000, { 1, 1, 0, 1 } },
	{ 0x08, 0x07, { 0, 0 }, 0x8000, { 0, 0, 1, 0 } },
};

static const uint64_t s_iduXmcVolumeThresholds[6] = {
	0x00000000E6668000ULL,
	0x00000001CCCD0000ULL,
	0x00000003999A0000ULL,
	0x0000000733338000ULL,
	0x0000000E66666600ULL,
	0xFFFFFFFFFFFFFFFFULL,
};

static const SceMbrPartitionEntry s_iduXmcPartitions[16] = {
	{ 0x8000, 0x8000, 13, 0xDA, 1, 0xFFF, 0 },
	{ 0x10000, 0, 8, 7, 1, 0xFFF, 0 },
};

typedef void (*IduFormatProgressCallback)(SceUInt32 percent, void *arg);
static IduFormatProgressCallback s_formatProgressCb = NULL;
static void *s_formatProgressArg = NULL;

class IduCheckDialogHandler : public CommonGuiDialogHandler {
public:
	explicit IduCheckDialogHandler(bool restartOnClose) : m_restartOnClose(restartOnClose) {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
		if (m_restartOnClose) {
			SceShellUtil_636544FB(0);
			scePowerCancelRequest();
			sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
		}
	}

private:
	bool m_restartOnClose;
};

class IduCleanupDialogHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

class IduFormatRestartHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
		SceShellUtil_636544FB(0);
		scePowerCancelRequest();
		sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
	}
};

/* 0x8104dfec */
static SceInt32 readPupVersion(SceUInt32 *outVersion)
{
	SceInt32 err = 0;
	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open("xmc0:data/PSP2/UPDATE/PSP2UPDAT.PUP", 1, 0, &err);
	if (err != 0)
		return err;

	ScePupHeader header;
	err = file->Read(&header, sizeof(header));
	file->Close();
	if (err != (SceInt32)sizeof(header))
		return (SceInt32)0x80100801;
	if (header.formatVersion != 1)
		return (SceInt32)0x80100801;
	if (sce_paf_memcmp(header.magic, "SCEUF", 4) != 0)
		return (SceInt32)0x80100801;

	*outVersion = header.firmwareVersion;
	return 0;
}

/* 0x8104e222 */
static SceInt32 cleanupDir(const char *dirPath, const char **keepList, SceUInt32 keepCount)
{
	paf::Dir dir;
	SceInt32 ret = dir.Open(dirPath);
	if (ret < 0) {
		sce_paf_printf_dummy();
		if (ret == SCE_ERROR_ERRNO_ENOENT)
			return 0;
		return ret;
	}

	paf::DirEnt ent;
	while (1) {
		ret = dir.Read(&ent);
		if (ret == (SceInt32)0x80AF5902) {
			ret = 0;
			break;
		}
		if (ret < 0) {
			sce_paf_printf_dummy();
			break;
		}
		sce_paf_printf_dummy();

		bool keep = false;
		for (SceUInt32 i = 0; i < keepCount; ++i) {
			if (ent.name == keepList[i]) {
				keep = true;
				break;
			}
		}
		if (!keep) {
			paf::string fullPath(dirPath);
			fullPath += "/";
			fullPath.append(ent.name);
			sce_paf_printf_dummy();
			paf::Dir::RemoveRecursive(fullPath.c_str());
		}
	}

	dir.Close();
	return ret;
}

/* 0x8104eab8 */
static uint64_t calcXmcVolumeSize(uint64_t devSize, uint64_t clusterSize)
{
	uint64_t selected = (s_iduXmcVolumeThresholds[0] + clusterSize - 1ULL) & ~(clusterSize - 1ULL);
	for (uint32_t i = 0; i < 5; ++i) {
		if (devSize < s_iduXmcVolumeThresholds[i + 1]) {
			selected = (s_iduXmcVolumeThresholds[i] & ~(clusterSize - 1ULL)) -
				   (uint64_t)s_iduXmcPartitions[i].offset;
			break;
		}
	}
	return selected;
}

/* 0x8104eb40 */
static int buildPartitionDevicePath(uint8_t partCode, uint8_t active, char *dst, SceSize len)
{
	sce_paf_memset(dst, 0, len);
	const char *act = "ina-";
	if (active & 1)
		act = "act-";
	const char *fmt;
	const char *name;

	switch (partCode) {
	case 0x01:
		fmt = "sdstor0:int-lp-%s%s";
		name = "idstor";
		act = "ign-";
		break;
	case 0x02:
		fmt = "sdstor0:int-lp-%s%s";
		name = "sloader";
		break;
	case 0x03:
		fmt = "sdstor0:int-lp-%s%s";
		name = "os";
		break;
	case 0x04:
		fmt = "sdstor0:int-lp-%s%s";
		name = "vsh";
		act = "ign-";
		break;
	case 0x05:
		fmt = "sdstor0:int-lp-%s%s";
		name = "vshdata";
		act = "ign-";
		break;
	case 0x06:
		fmt = "sdstor0:int-lp-%s%s";
		name = "vtrm";
		act = "ign-";
		break;
	case 0x07:
		fmt = "sdstor0:int-lp-%s%s";
		name = "user";
		act = "ign-";
		break;
	case 0x08:
		fmt = "sdstor0:xmc-lp-%s%s";
		name = "userext";
		act = "ign-";
		break;
	case 0x09:
		fmt = "sdstor0:gcd-lp-%s%s";
		name = "gamero";
		act = "ign-";
		break;
	case 0x0A:
		fmt = "sdstor0:gcd-lp-%s%s";
		name = "gamerw";
		act = "ign-";
		break;
	case 0x0B:
		fmt = "sdstor0:int-lp-%s%s";
		name = "updater";
		act = "ign-";
		break;
	case 0x0C:
		fmt = "sdstor0:int-lp-%s%s";
		name = "sysdata";
		act = "ign-";
		break;
	case 0x0E:
		fmt = "sdstor0:int-lp-%s%s";
		name = "pidata";
		act = "ign-";
		break;
	case 0xFF:
		fmt = "sdstor0:int-lp-%s%s";
		name = "entire";
		break;
	default:
		return (int)0x800F0216;
	}

	sce_paf_snprintf(dst, len - 1, fmt, act, name);
	return 0;
}

static int erasePartitionDevice(SceUID fd, SceOff devSize, void *buf)
{
	if (buf == NULL)
		return (int)0x8001000C;

	SceOff seekRet = sceIoLseek(fd, 0, SCE_SEEK_SET);
	if (seekRet < 0) {
		sce_paf_printf_dummy();
		return (int)seekRet;
	}

	sce_paf_memset(buf, 0xFF, 0x100000u);
	sce_paf_printf_dummy();
	sce_paf_printf_dummy();

	SceUInt32 lastPct = 0;
	SceOff remain = devSize;
	while (remain > 0) {
		SceSize chunk = (remain > 0x100000) ? 0x100000u : (SceSize)remain;
		int written = sceIoWrite(fd, buf, chunk);
		if (written < 0) {
			sce_paf_printf_dummy();
			return written;
		}
		remain -= chunk;
		SceUInt32 pct = (SceUInt32)((100ULL * (uint64_t)(devSize - remain)) / (uint64_t)devSize);
		if (pct != lastPct) {
			sce_paf_printf_dummy();
			lastPct = pct;
			if (s_formatProgressCb != NULL)
				s_formatProgressCb(pct, s_formatProgressArg);
		}
	}

	sce_paf_printf_dummy();
	return 0;
}

/* 0x8104ed16 */
static int formatXmcPartition(uint8_t targetCode)
{
	int ret = 0;
	void *buf = sce_paf_memalign(0x1000u, 0x100000u);
	if (buf == NULL) {
		sce_paf_printf_dummy();
		return (int)0x800F020C;
	}

	for (int i = 0; i < 16; ++i) {
		const SceMbrPartitionEntry *ent = &s_iduXmcPartitions[i];
		if (ent->type != 6 && ent->type != 7 && ent->type != 11)
			continue;
		if (s_iduFormatPartConfigs[12].code != targetCode)
			continue;

		sce_paf_printf_dummy();
		char devPath[1024];
		ret = buildPartitionDevicePath(ent->code, ent->active, devPath, sizeof(devPath));
		if (ret != 0) {
			sce_paf_printf_dummy();
			break;
		}
		sce_paf_printf_dummy();

		char openPath[1024];
		sce_paf_memset(openPath, 0, sizeof(openPath));
		SceUID fd = buildPartitionDevicePath(ent->code, ent->active, openPath, sizeof(openPath));
		if (fd >= 0)
			fd = sceIoOpen(openPath, SCE_O_RDWR, 0);
		if (fd < 0 && s_iduFormatPartConfigs[12].flags[2] != 0) {
			sce_paf_printf_dummy();
			continue;
		}

		SceOff devSize = sceIoLseek(fd, 0, SCE_SEEK_END);
		uint64_t volumeSize = 0;
		if (devSize >= 0)
			volumeSize = calcXmcVolumeSize((uint64_t)devSize,
						       (uint64_t)s_iduFormatPartConfigs[12].clusterSize);

		ret = erasePartitionDevice(fd, devSize, buf);
		if (ret < 0) {
			sceIoClose(fd);
			sce_paf_printf_dummy();
			break;
		}

		sceIoClose(fd);
		sce_paf_printf_dummy();

		SceDateTime localTime;
		sce_paf_memset(&localTime, 0, sizeof(localTime));
		sceRtcGetCurrentClockLocalTime(&localTime);
		uint32_t serial = appmgrPackFatDateTime(&localTime);

		AppmgrFatFormatArguments args;
		args.volumeSize = volumeSize;
		args.deviceName = devPath;
		args.buffer = buf;
		args.bufferSize = 0x100000u;
		args.clusterSize = s_iduFormatPartConfigs[12].clusterSize;
		args.initialImageSize = 0;
		args.writtenDataSize = 0;
		args.serial = serial;
		args.volumeLabel = NULL;
		args.phase = 0;
		if (ent->type == 11)
			args.type = 3;
		else if (ent->type == 6)
			args.type = 2;
		else
			args.type = 4;

		ret = FatFormat(&args);
		if (ret < 0) {
			sce_paf_printf_dummy();
			break;
		}

		sceIoSync(args.deviceName, 0);
		ret = 0;
		sce_paf_printf_dummy();
	}

	if (buf != NULL)
		sce_paf_free(buf);
	return ret;
}

/* 0x8104f174 */
static int formatXmcAll(IduFormatProgressCallback cb, void *arg)
{
	s_formatProgressCb = cb;
	s_formatProgressArg = arg;
	int ret = 0;
	for (int i = 0; i < 16; ++i) {
		uint8_t type = s_iduXmcPartitions[i].type;
		switch (type) {
		case 6:
		case 7:
		case 11:
			ret = formatXmcPartition(s_iduFormatPartConfigs[12].code);
			if (ret < 0) {
				sce_paf_printf_dummy();
				return ret;
			}
			break;
		default:
			break;
		}
	}
	return ret;
}

/* 0x8104f1d4 */
static int umountForFormat(void)
{
	for (int i = 0; i < (int)(sizeof(s_umountTable) / sizeof(s_umountTable[0])); ++i) {
		int ret = vshIoUmount(s_umountTable[i].id, s_umountTable[i].force,
				      s_umountTable[i].umountOpt, s_umountTable[i].umountFlags);
		if (ret != 0) {
			sce_paf_printf_dummy();
		} else {
			sce_paf_printf_dummy();
		}
	}
	return 0;
}

} /* namespace */

/* 0x8104d442 */
SceInt32 IduCheckMcJob::CheckDir(const char *path)
{
	paf::Dir dir;
	SceInt32 ret = dir.Open(path);
	if (ret < 0) {
		sce_paf_printf_dummy();
		dir.Close();
		return ret;
	}

	paf::DirEnt ent;
	while (1) {
		ret = dir.Read(&ent);
		if (ret == (SceInt32)0x80AF5902)
			break;
		if (ret < 0) {
			sce_paf_printf_dummy();
			break;
		}

		paf::string fullPath(path);
		fullPath += "/";
		fullPath.append(ent.name);
		sce_paf_printf_dummy();

		if (ent.type == paf::DirEnt::Type_Dir) {
			bool matched = false;
			bool allowChildren = false;
			for (int i = 0; s_allowedDirs[i].path != NULL; ++i) {
				if (!m_isIdu && s_allowedDirs[i].iduOnly == 1)
					continue;
				if (fullPath == s_allowedDirs[i].path) {
					matched = true;
					allowChildren = (s_allowedDirs[i].allowChildren != 0);
					break;
				}
			}
			if (!matched) {
				paf::string prefix = fullPath + "/";
				for (int i = 0; s_allowedFiles[i].path != NULL; ++i) {
					if (!m_isIdu && s_allowedFiles[i].iduOnly == 1)
						continue;
					if (sce_paf_strncmp(prefix.c_str(), s_allowedFiles[i].path,
							    fullPath.size() + 1) == 0) {
						matched = true;
						break;
					}
				}
			}
			if (!matched) {
				paf::wstring wpath;
				paf::common::Utf8ToUtf16(fullPath, &wpath);
				paf::wstring msg = paf::wstring(L"Unexpected directory found: ") + wpath;
				paf::thread::SyncCall::main_thread_synccall.Call(
					ShowMessageDialog, (void *)msg.c_str());
				dir.Close();
				return 1;
			}
			if (!allowChildren) {
				SceInt32 subRet = CheckDir(fullPath.c_str());
				if (subRet != 0) {
					dir.Close();
					return subRet;
				}
			}
		} else if (ent.type == paf::DirEnt::Type_File) {
			bool matched = false;
			for (int i = 0; s_allowedFiles[i].path != NULL; ++i) {
				if (!m_isIdu && s_allowedFiles[i].iduOnly == 1)
					continue;
				if (fullPath == s_allowedFiles[i].path) {
					matched = true;
					break;
				}
			}
			if (!matched) {
				paf::wstring wpath;
				paf::common::Utf8ToUtf16(fullPath, &wpath);
				paf::wstring msg = paf::wstring(L"Unexpected file found: ") + wpath;
				paf::thread::SyncCall::main_thread_synccall.Call(
					ShowMessageDialog, (void *)msg.c_str());
				dir.Close();
				return 1;
			}
		} else {
			paf::wstring wpath;
			paf::common::Utf8ToUtf16(fullPath, &wpath);
			paf::wstring msg = paf::wstring(L"Unexpected file found: ") + wpath;
			paf::thread::SyncCall::main_thread_synccall.Call(
				ShowMessageDialog, (void *)msg.c_str());
			dir.Close();
			return 1;
		}
	}

	dir.Close();
	return 0;
}

/* 0x8104da5a */
SceInt32 IduCheckMcJob::Run()
{
	if (vshIoUmount(IDU_VSH_MOUNT_UX0, 0, 0, 0) != 0)
		vshIoUmount(IDU_VSH_MOUNT_UX0, 1, 0, 0);
	if (vshIoUmount(IDU_VSH_MOUNT_XMC0, 0, 0, 0) != 0)
		vshIoUmount(IDU_VSH_MOUNT_XMC0, 1, 0, 0);

	SceInt32 ret = vshIoMount(IDU_VSH_MOUNT_XMC0, NULL, 0, 0, 0, 0);
	if (ret < 0) {
		sce_paf_printf_dummy();
		return ret;
	}
	sce_paf_printf_dummy();

	SceUInt64 maxSize;
	SceUInt64 freeSize;
	ret = vshGetVolumeSize("xmc0:", &maxSize, &freeSize);
	if (ret != 0) {
		sce_paf_printf_dummy();
	} else {
		sce_paf_printf_dummy();
		SceUID fd = sceIoOpen("sdstor0:xmc-lp-ign-userext", SCE_O_RDONLY, 0);
		if (fd < 0) {
			sce_paf_printf_dummy();
			ret = fd;
		} else {
			SceOff devSize = sceIoLseek(fd, 0, SCE_SEEK_END);
			int closeRet = sceIoClose(fd);
			sce_paf_printf_dummy();
			uint64_t expectedMax = calcXmcVolumeSize((uint64_t)devSize,
								 (uint64_t)s_iduXmcPartitions[0].offset);
			if (expectedMax >= maxSize) {
				ret = 0;
			} else {
				wchar_t msg[128];
				sce_paf_swprintf(msg, 128, L"volume size is too large\n(%lld > %lld)",
						 maxSize, expectedMax);
				paf::thread::SyncCall::main_thread_synccall.Call(ShowMessageDialog, msg);
				ret = 1;
			}
		}
	}

	if (ret == 0) {
		ret = CheckDir("xmc0:");
		if (ret == 0) {
			SceUInt32 pupVer = 0xFFFFFFFFu;
			SceInt32 pupRet = readPupVersion(&pupVer);
			if (pupRet != 0) {
				ret = pupRet;
			} else {
				ret = iduCheckIdDat(pupVer) ? 0 : -1;
			}
		}
	}

	vshIoUmount(IDU_VSH_MOUNT_XMC0, 0, 0, 0);
	vshIoUmount(IDU_VSH_MOUNT_XMC0, 1, 0, 0);
	return ret;
}

/* 0x8104dbfc */
void IduCheckMcJob::Finish(SceInt32 result)
{
	SceCommonGuiDialog_BC311DC0(m_dialogId);
	if (result < 0) {
		CommonGuiMessageDialogParam param(result);
		param.resourcePlugin = paf::Plugin::Find("idu_settings_plugin");
		SceCommonGuiDialog_20B141F1(&param);
	} else if (result != 1) {
		sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
		sceShellUtilLock(IDU_SHELL_LOCK_ALL);

		CommonGuiLayoutDialogParam param;
		param.resourcePlugin = paf::Plugin::Find("idu_settings_plugin");
		param.text = L"Check succeeded.\nPlease remove memory card and press OK to restart this system.";
		param.layout = SceCommonGuiDialog_AF75CA6D;
		param.handler = new IduCheckDialogHandler(true);

		SceInt32 dlgId = SceCommonGuiDialog_CCFCD9A6(&param);
		paf::ui::Widget *okBtn = SceCommonGuiDialog_8947FC23(dlgId, 12);
		okBtn->SetTimeoutEvent(0, 16.0f, OnPollMcRemoved, NULL);
	}
}

/* 0x8104de62 */
SceInt32 IduCheckMcJob::ShowMessageDialog(void *arg)
{
	const wchar_t *msg = (const wchar_t *)arg;
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = paf::Plugin::Find("idu_settings_plugin");
	param.text = msg;
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new IduCheckDialogHandler(false);
	SceCommonGuiDialog_CCFCD9A6(&param);
	return 0;
}

/* 0x8104df82 */
void IduCheckMcJob::OnPollMcRemoved(SceInt32 eventId, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	paf::ui::ButtonBase *btn = (paf::ui::ButtonBase *)handler;
	if (vshCheckMemoryCard(2) != 0) {
		btn->Enable(false);
	} else {
		btn->Disable(false);
		btn->SetTimeoutEvent(0, 16.0f, OnPollMcRemoved, NULL);
	}
}

/* 0x8104e3f4 */
SceInt32 IduCleanupMcJob::Run()
{
	paf::thread::SyncCall::main_thread_synccall.Call(ShowWaitDialog, this);

	if (vshIoUmount(IDU_VSH_MOUNT_UX0, 0, 0, 0) != 0)
		vshIoUmount(IDU_VSH_MOUNT_UX0, 1, 0, 0);
	if (vshIoUmount(IDU_VSH_MOUNT_XMC0, 0, 0, 0) != 0)
		vshIoUmount(IDU_VSH_MOUNT_XMC0, 1, 0, 0);

	SceInt32 ret = vshIoMount(IDU_VSH_MOUNT_XMC0, NULL, 0, 0, 0, 0);
	if (ret < 0) {
		sce_paf_printf_dummy();
		return ret;
	}
	sce_paf_printf_dummy();

	const char *keepBasic[7] = {
		"SceIoTrash", "data", "appmeta", "app", "license", "patch", "id.dat"
	};
	const char *keepIdu[11] = {
		"SceIoTrash", "data", "appmeta", "app", "license", "patch",
		"id.dat", "picture", "video", "mms", "shell"
	};
	const char *keepMms[2] = { "photo", "video" };
	const char *keepShell[2] = { "applayout.ald", "bgimage.bgd" };

	SceUInt32 pupVer;
	SceInt32 pupRet = readPupVersion(&pupVer);
	if (pupRet != 0) {
		sce_paf_printf_dummy();
		ret = 1;
	} else {
		ret = iduCreateIdDat(pupVer);
		if (ret != 0) {
			sce_paf_printf_dummy();
		} else {
			do {
				if (m_isIdu) {
					ret = cleanupDir("xmc0:", keepIdu, 11);
					if (ret != 0)
						break;
				} else {
					ret = cleanupDir("xmc0:", keepBasic, 7);
					if (ret != 0)
						break;
				}

				ret = cleanupDir("xmc0:SceIoTrash", NULL, 0);
				if (ret != 0)
					break;
				{
					const char *keepPsp2 = "PSP2";
					ret = cleanupDir("xmc0:data", &keepPsp2, 1);
					if (ret != 0)
						break;
				}
				{
					const char *keepUpdate = "UPDATE";
					ret = cleanupDir("xmc0:data/PSP2", &keepUpdate, 1);
					if (ret != 0)
						break;
				}
				{
					const char *keepPup = "PSP2UPDAT.PUP";
					ret = cleanupDir("xmc0:data/PSP2/UPDATE", &keepPup, 1);
					if (ret != 0)
						break;
				}
				if (m_isIdu) {
					ret = cleanupDir("xmc0:mms", keepMms, 2);
					if (ret != 0)
						break;
					ret = cleanupDir("xmc0:shell", keepShell, 2);
				}
			} while (0);
		}
	}

	vshIoUmount(IDU_VSH_MOUNT_XMC0, 0, 0, 0);
	vshIoUmount(IDU_VSH_MOUNT_XMC0, 1, 0, 0);
	return ret;
}

/* 0x8104e61c */
void IduCleanupMcJob::Finish(SceInt32 result)
{
	SceCommonGuiDialog_BC311DC0(m_dialogId);
	if (result < 0) {
		CommonGuiMessageDialogParam param(result);
		param.resourcePlugin = paf::Plugin::Find("idu_settings_plugin");
		SceCommonGuiDialog_20B141F1(&param);
	} else if (result == 1) {
		CommonGuiLayoutDialogParam param;
		param.resourcePlugin = paf::Plugin::Find("idu_settings_plugin");
		param.text = L"data/PSP2/UPDATE/PSP2UPDAT.PUP is missing.";
		param.layout = SceCommonGuiDialog_AF75CA6D;
		param.handler = new IduCleanupDialogHandler();
		SceCommonGuiDialog_CCFCD9A6(&param);
	} else {
		CommonGuiLayoutDialogParam param;
		param.resourcePlugin = paf::Plugin::Find("idu_settings_plugin");
		param.text = L"Cleanup succeeded.";
		param.layout = SceCommonGuiDialog_AF75CA6D;
		param.handler = new IduCleanupDialogHandler();
		SceCommonGuiDialog_CCFCD9A6(&param);
	}
}

/* 0x8104e8dc */
SceInt32 IduCleanupMcJob::ShowWaitDialog(void *arg)
{
	IduCleanupMcJob *self = (IduCleanupMcJob *)arg;
	CommonGuiLayoutDialogParam param;
	paf::Plugin *plugin = paf::Plugin::Find("idu_settings_plugin");
	param.resourcePlugin = plugin;
	param.text = plugin->GetString(paf::IDParam(RCO_ID_MSG_WAIT));
	param.layout = SceCommonGuiDialog_2A68B4A4;
	param.handler = new IduCleanupDialogHandler();
	param.waitTransition = true;

	self->m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (self->m_dialogId < 0)
		return self->m_dialogId;
	return 0;
}

/* 0x8104f22c */
SceInt32 IduFormatMcJob::Run()
{
	sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
	sceShellUtilLock(IDU_SHELL_LOCK_ALL);
	paf::thread::SyncCall::main_thread_synccall.Call(ShowWaitDialog, this);

	int ret = umountForFormat();
	if (ret != 0) {
		sce_paf_printf_dummy();
		return ret;
	}
	sce_paf_printf_dummy();

	ret = formatXmcAll(OnFormatProgress, this);
	if (ret != 0) {
		sce_paf_printf_dummy();
		return ret;
	}
	sce_paf_printf_dummy();
	return 0;
}

/* 0x8104f28a */
void IduFormatMcJob::Finish(SceInt32 result)
{
	SceCommonGuiDialog_BC311DC0(m_dialogId);
	if (result != 0) {
		CommonGuiMessageDialogParam param(result);
		param.resourcePlugin = paf::Plugin::Find("idu_settings_plugin");
		param.message = L"Could not format.\nPress OK to restart this system.";
		param.handler = new IduFormatRestartHandler();
		SceCommonGuiDialog_20B141F1(&param);
	} else {
		CommonGuiLayoutDialogParam param;
		param.resourcePlugin = paf::Plugin::Find("idu_settings_plugin");
		param.text = L"Formatting complete.\nPress OK to restart this system.";
		param.layout = SceCommonGuiDialog_AF75CA6D;
		param.handler = new IduFormatRestartHandler();
		SceCommonGuiDialog_CCFCD9A6(&param);
	}
}

/* 0x8104f49c */
SceInt32 IduFormatMcJob::ShowWaitDialog(void *arg)
{
	IduFormatMcJob *self = (IduFormatMcJob *)arg;
	CommonGuiLayoutDialogParam param;
	paf::Plugin *plugin = paf::Plugin::Find("idu_settings_plugin");
	param.resourcePlugin = plugin;
	param.text = plugin->GetString(paf::IDParam(RCO_ID_MSG_WAIT));
	param.layout = SceCommonGuiDialog_A0E0A437;
	param.waitTransition = true;

	self->m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	self->m_progressBar = (paf::ui::ProgressBar *)SceCommonGuiDialog_8947FC23(self->m_dialogId, 18);
	if (self->m_dialogId < 0)
		return self->m_dialogId;
	return 0;
}

/* 0x8104f660 */
void IduFormatMcJob::OnFormatProgress(SceUInt32 percent, void *arg)
{
	IduFormatMcJob *self = (IduFormatMcJob *)arg;
	self->m_progressBar->SetValueAsync((SceInt32)percent, true, paf::ui::ProgressBar::BAR_FORE);
}
