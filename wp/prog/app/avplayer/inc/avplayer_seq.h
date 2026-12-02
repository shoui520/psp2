#ifndef WP_PROG_APP_AVPLAYER_SEQ_H
#define WP_PROG_APP_AVPLAYER_SEQ_H

#include "wp_avplayer.h"
#include "graphics_sys.h"
#include "touch_sys.h"

namespace wp {

class AvPlayerSeq {
public:
	AvPlayerSeq();
	~AvPlayerSeq();

	bool enter();
	void leave();
	/* Returns true while playing, false when returning to Top Menu. */
	bool update(float dtSec);
	void render(RenderSystem &render);

private:
	static void eventCallback(void *arg, int32_t eventId, int32_t sourceId, void *eventData);
	static int audioThreadEntry(SceSize args, void *argp);
	static void *allocMem(void *arg, uint32_t align, uint32_t size);
	static void freeMem(void *arg, void *mem);
	static void *allocTex(void *arg, uint32_t align, uint32_t size);
	static void freeTex(void *arg, void *mem);

	WpAvPlayerHandle mPlayer;
	SceUID mAudioThread;
	SceUID mAudioPort;
	uint8_t *mCurVideoData;
	uint32_t mVideoW;
	uint32_t mVideoH;
	volatile bool mFinished;
	float mElapsed;
};

} /* namespace wp */

#endif
