#ifndef WP_PROG_APP_BOUNDWAVE_SEQ_H
#define WP_PROG_APP_BOUNDWAVE_SEQ_H

#include "graphics_sys.h"
#include "touch_sys.h"
#include "snd_sys.h"
#include <stdint.h>

namespace wp {

class BoundWaveSeq {
public:
	static const uint32_t kOrbCount = 3U;
	static const uint32_t kMicSamples = 16000U; /* 1 second at 16 kHz mono PCM16 */

	BoundWaveSeq();
	~BoundWaveSeq();

	bool enter();
	void leave();
	bool update(float dtSec);
	void render(RenderSystem &render);

private:
	struct SoundOrb {
		float angle;
		float radius;
		float pitch;
		bool recorded;
		bool playing;
		int16_t pcm[kMicSamples];
		uint32_t sampleCount;
	};

	static int micThreadEntry(SceSize args, void *argp);
	void rebuildDynamicSxdBank();
	void triggerOrb(uint32_t index);

	SoundOrb mOrbs[kOrbCount];
	uint8_t *mPackedSxdBuf;
	uint32_t mPackedSxdSize;
	SceUID mMicThread;
	volatile int32_t mRecordingOrb;
	volatile bool mMicStop;
	float mBeatPhase;
	uint32_t mLastStep;
	bool mActive;
};

} /* namespace wp */

#endif
