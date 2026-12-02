#ifndef WP_PROG_APP_TOPMENU2_SEQ_H
#define WP_PROG_APP_TOPMENU2_SEQ_H

#include "graphics_sys.h"
#include "touch_sys.h"
#include "chara.h"
#include "firsttouch_seq.h"
#include "survival_seq.h"
#include "photopazzle_seq.h"
#include "boundwave_seq.h"
#include "hello_face_seq.h"
#include "avplayer_seq.h"
#include <stdint.h>

namespace wp {

enum WpAttractionId {
	WP_SEQ_TOP_MENU   = 0,
	WP_SEQ_FIRSTTOUCH = 1,
	WP_SEQ_SURVIVAL   = 2,
	WP_SEQ_PHOTOPAZZLE = 3,
	WP_SEQ_BOUNDWAVE  = 4,
	WP_SEQ_HELLOFACE  = 5,
	WP_SEQ_GUIDEMOVIE = 6
};

class PictTroupe {
public:
	static const uint32_t kPictCount = 6U;

	PictTroupe();
	~PictTroupe();

	void initialize();
	void finalize();
	void update(float dtSec, float globeAngle);
	void handleTouch(float tapX, float tapY);
	void draw(RenderSystem &render) const;

private:
	Chara mPicts[kPictCount];
	float mBaseAngles[kPictCount];
};

class TopMenu2Seq {
public:
	static const uint32_t kIconCount = 6U;

	TopMenu2Seq();
	~TopMenu2Seq();

	bool initialize();
	void finalize();

	void runMainLoop();

private:
	struct AttractionIcon {
		WpAttractionId seqId;
		const char *label;
		float angle;
		uint32_t colorAbgr;
	};

	void switchSequence(WpAttractionId nextSeq);
	void updateTopMenu(float dtSec);
	void renderTopMenu(RenderSystem &render);

	WpAttractionId mCurSeq;
	PictTroupe mPicts;
	AttractionIcon mIcons[kIconCount];
	float mGlobeAngle;
	float mGlobeSpinVel;

	FirstTouchSeq mFirstTouch;
	SurvivalSeq mSurvival;
	PhotoPazzleSeq mPhotoPazzle;
	BoundWaveSeq mBoundWave;
	HelloFaceSeq mHelloFace;
	AvPlayerSeq mAvPlayer;
	bool mRunning;
};

} /* namespace wp */

#endif
