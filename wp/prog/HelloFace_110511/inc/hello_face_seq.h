#ifndef WP_PROG_HELLOFACE_HELLO_FACE_SEQ_H
#define WP_PROG_HELLOFACE_HELLO_FACE_SEQ_H

#include "bpm_archive.h"
#include "face_detector.h"
#include "wp_pk.h"
#include "graphics_sys.h"
#include "touch_sys.h"
#include <stdint.h>

namespace wp {

class HelloFaceSeq {
public:
	static const uint32_t kCamW = 320U;
	static const uint32_t kCamH = 240U;

	HelloFaceSeq();
	~HelloFaceSeq();

	bool enter();
	void leave();
	bool update(float dtSec);
	void render(RenderSystem &render);

private:
	enum State {
		STATE_FINDER = 0,
		STATE_PLAY_FACE = 1
	};

	void captureFaceFromFrame();
	void loadDemoFace();

	BpmArchive mMainBpm;
	BpmArchive mGraphBpm;
	TalkScript mTalkScript;
	FaceDetector mDetector;
	Pk::Model mHeadModel;
	Pk::Animation mTalkAnim;
	DetectedFace mFace;

	State mState;
	uint32_t *mFrameRgba;
	uint8_t *mCamYuvBuf;
	bool mCamOpened;
	uint32_t mTalkIdx;
	float mSpinAngle;
	float mSpinVel;
	float mMouthPhase;
	float mTalkTimer;
	bool mActive;
};

} /* namespace wp */

#endif
