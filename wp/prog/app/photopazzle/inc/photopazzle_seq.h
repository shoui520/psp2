#ifndef WP_PROG_APP_PHOTOPAZZLE_SEQ_H
#define WP_PROG_APP_PHOTOPAZZLE_SEQ_H

#include "graphics_sys.h"
#include "touch_sys.h"
#include "wp_mt19937.h"
#include <stdint.h>

namespace wp {

class PhotoPazzleSeq {
public:
	static const uint32_t kCamW = 320U;
	static const uint32_t kCamH = 240U;

	PhotoPazzleSeq();
	~PhotoPazzleSeq();

	bool enter();
	void leave();
	bool update(float dtSec);
	void render(RenderSystem &render);

private:
	enum State {
		STATE_CAMERA = 0,
		STATE_PLAYING = 1,
		STATE_SOLVED = 2
	};

	static int cameraThreadEntry(SceSize args, void *argp);
	void startPuzzle(int gridCols, int gridRows);
	void generateFallbackPhoto();
	bool trySlideTile(int col, int row);
	bool checkSolved() const;

	State mState;
	int mCols;
	int mRows;
	int mTiles[16]; /* 0 = empty space, 1..(N-1) = tile index */
	int mEmptyPos;
	uint32_t mMoveCount;
	float mElapsedSec;
	bool mNewRecord;
	bool mActive;

	WpMt19937Context mRng;
	SceUID mCamThread;
	volatile bool mCamStop;
	bool mCamOpened;
	uint32_t *mPhotoRgba;
	uint8_t *mCamYuvBuf;
	WpKernelLwMutexWork mCamLock;
};

} /* namespace wp */

#endif
