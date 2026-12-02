#ifndef WP_PROG_APP_CDIALOG_H
#define WP_PROG_APP_CDIALOG_H

#include "wp_sdk.h"
#include <stdint.h>

namespace wp {

struct WpSaveData {
	uint32_t magic;
	uint32_t version;
	uint32_t quickTouchBestMs[3];
	uint32_t skateLoopBestScore;
	uint32_t snapSlideBestMs[4]; /* 7, 8, 14, 15 piece */
	uint32_t loopItPlayCount;
	uint32_t helloFaceDiscoveries;
	uint32_t trophyBitmask;
};

class CommonDialogMgr {
public:
	CommonDialogMgr();
	~CommonDialogMgr();

	bool initialize(int32_t systemLanguage);
	void finalize();
	void update(const WpGxmColorSurface &colorSurf, SceGxmSyncObject *syncObj);

	bool loadSaveData();
	bool saveSaveDataAsync();
	WpSaveData &saveData() { return mSave; }
	const WpSaveData &saveData() const { return mSave; }

private:
	static int saveThreadEntry(SceSize args, void *argp);

	WpSaveData mSave;
	SceUID mSaveThread;
	volatile bool mSaveBusy;
	bool mInitialized;
};

CommonDialogMgr &getCommonDialogMgr();

} /* namespace wp */

#endif
