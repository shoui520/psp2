/*
 * Welcome Park CommonDialog & savedata0:data.bin async manager
 * (wp/prog/app/cdialog/src/cdialog.cpp).
 */
#include "cdialog.h"

#include <cstring>

namespace wp {

static CommonDialogMgr sDialogMgr;
static const uint32_t kSaveMagic = 0x57505356U; /* 'WPSV' */

CommonDialogMgr::CommonDialogMgr()
	: mSaveThread(-1), mSaveBusy(false), mInitialized(false)
{
	std::memset(&mSave, 0, sizeof(mSave));
	mSave.magic = kSaveMagic;
	mSave.version = 1U;
}

CommonDialogMgr::~CommonDialogMgr()
{
	finalize();
}

bool CommonDialogMgr::initialize(int32_t systemLanguage)
{
	if (mInitialized)
		return true;

	WpCommonDialogConfigParam cfg;
	std::memset(&cfg, 0, sizeof(cfg));
	cfg.sdkVersion = 0x00996070U;
	cfg.language = systemLanguage;
	cfg.enterButtonAssign = 0;
	sceCommonDialogSetConfigParam(&cfg);

	loadSaveData();
	mInitialized = true;
	return true;
}

void CommonDialogMgr::finalize()
{
	if (!mInitialized)
		return;
	if (mSaveThread >= 0) {
		sceKernelWaitThreadEnd(mSaveThread, NULL, NULL);
		sceKernelDeleteThread(mSaveThread);
		mSaveThread = -1;
	}
	mInitialized = false;
}

void CommonDialogMgr::update(const WpGxmColorSurface &colorSurf, SceGxmSyncObject *syncObj)
{
	if (!mInitialized)
		return;
	WpCommonDialogUpdateParam up;
	std::memset(&up, 0, sizeof(up));
	up.renderTarget.colorSurfaceData = colorSurf;
	up.renderTarget.surfaceSyncObject = syncObj;
	up.displaySyncObject = syncObj;
	sceCommonDialogUpdate(&up);
}

bool CommonDialogMgr::loadSaveData()
{
	SceUID fd = sceIoOpen("savedata0:data.bin", WP_SCE_O_RDONLY, 0);
	if (fd < 0)
		return false;
	WpSaveData tmp;
	std::memset(&tmp, 0, sizeof(tmp));
	int32_t rd = sceIoRead(fd, &tmp, sizeof(tmp));
	sceIoClose(fd);
	if (rd == (int32_t)sizeof(tmp) && tmp.magic == kSaveMagic) {
		mSave = tmp;
		return true;
	}
	return false;
}

struct WpSaveDataSlot {
	uint32_t id;
	uint32_t status;
	uint32_t userParam;
	void *emptyParam;
};

struct WpSaveDataFile {
	const char *filePath;
	void *buf;
	SceSize bufSize;
	SceOff offset;
	uint32_t mode;
	uint32_t progTarget;
	uint8_t reserved[32];
};

struct WpSaveDataMountPoint {
	uint8_t data[16];
};

int CommonDialogMgr::saveThreadEntry(SceSize args, void *argp)
{
	(void)args;
	CommonDialogMgr *self = *(CommonDialogMgr **)argp;
	if (self) {
		WpSaveDataSlot slot;
		std::memset(&slot, 0, sizeof(slot));
		slot.id = 0U;

		WpSaveDataFile file;
		std::memset(&file, 0, sizeof(file));
		file.filePath = "data.bin";
		file.buf = &self->mSave;
		file.bufSize = sizeof(self->mSave);
		file.mode = 0U;

		WpSaveDataMountPoint mp;
		std::memset(&mp, 0, sizeof(mp));
		std::strcpy((char *)mp.data, "savedata0");

		SceSize reqKiB = 0U;
		sceAppUtilSaveDataDataSave(&slot, &file, 1U, &mp, &reqKiB);
		self->mSaveBusy = false;
	}
	return sceKernelExitDeleteThread(0);
}

bool CommonDialogMgr::saveSaveDataAsync()
{
	if (!mInitialized || mSaveBusy)
		return false;
	mSaveBusy = true;
	SceUID th = sceKernelCreateThread("savedata_sub_thr", saveThreadEntry, 0x10000100, 0x4000, 0, 0, NULL);
	if (th < 0) {
		mSaveBusy = false;
		return false;
	}
	CommonDialogMgr *arg = this;
	if (sceKernelStartThread(th, sizeof(arg), &arg) < 0) {
		sceKernelDeleteThread(th);
		mSaveBusy = false;
		return false;
	}
	return true;
}

CommonDialogMgr &getCommonDialogMgr()
{
	return sDialogMgr;
}

} /* namespace wp */
