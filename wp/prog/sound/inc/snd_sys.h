#ifndef WP_PROG_SOUND_SND_SYS_H
#define WP_PROG_SOUND_SND_SYS_H

#include "wp_sdk.h"
#include "wp_sndx.h"
#include "file_sys.h"
#include <stdint.h>

namespace wp {

enum SndBankSlot {
	SND_BANK_COMMON_SE = 0,
	SND_BANK_BGM       = 1,
	SND_BANK_MINIGAME  = 2,
	SND_BANK_DYNAMIC   = 3,
	SND_BANK_MAX       = 8
};

class SndSys {
public:
	SndSys();
	~SndSys();

	bool initialize();
	void finalize();
	void update();

	bool loadBank(SndBankSlot slot, const char *sxdRelPath);
	bool registerMemoryBank(SndBankSlot slot, const void *sxdData, size_t size);
	void unloadBank(SndBankSlot slot);

	bool setupBussFx(SndBankSlot slot, const char *patchName);

	WpSndxVoiceHandle playSe(uint32_t index, float volume = 1.0f, float pan = 0.0f, float pitch = 1.0f);
	WpSndxVoiceHandle playSeByName(SndBankSlot slot, const char *name, float volume = 1.0f, float pan = 0.0f, float pitch = 1.0f);
	WpSndxVoiceHandle playBgm(SndBankSlot slot, uint32_t index, float volume = 0.8f);
	void stopBgm();
	void stopAll();

private:
	bool mInitialized;
	bool mBgmPortOwned;
	uint64_t mLastUpdateUs;
	WpSndxResourceId mBanks[SND_BANK_MAX];
	FileBuffer mBankHeaders[SND_BANK_MAX];
	WpSndxVoiceHandle mBgmVoice;
	void *mFxBuffer;
};

SndSys &getSndSys();

} /* namespace wp */

#endif
