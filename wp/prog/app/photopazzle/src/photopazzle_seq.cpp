/*
 * Welcome Park Snap + Slide camera & sliding tile puzzle minigame
 * (wp/prog/app/photopazzle/src/photopazzle_seq.cpp).
 */
#include "photopazzle_seq.h"
#include "menu.h"
#include "snd_sys.h"
#include "trophy.h"
#include "cdialog.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace wp {

PhotoPazzleSeq::PhotoPazzleSeq()
	: mState(STATE_CAMERA), mCols(4), mRows(4), mEmptyPos(15),
	  mMoveCount(0U), mElapsedSec(0.0f), mNewRecord(false), mActive(false),
	  mCamThread(-1), mCamStop(false), mCamOpened(false),
	  mPhotoRgba(NULL), mCamYuvBuf(NULL)
{
	std::memset(mTiles, 0, sizeof(mTiles));
	std::memset(&mCamLock, 0, sizeof(mCamLock));
}

PhotoPazzleSeq::~PhotoPazzleSeq()
{
	leave();
}

void PhotoPazzleSeq::generateFallbackPhoto()
{
	if (!mPhotoRgba)
		return;
	for (uint32_t y = 0U; y < kCamH; ++y) {
		for (uint32_t x = 0U; x < kCamW; ++x) {
			uint32_t r = (x * 255U) / kCamW;
			uint32_t g = (y * 255U) / kCamH;
			uint32_t b = 180U - ((x + y) * 120U) / (kCamW + kCamH);
			mPhotoRgba[y * kCamW + x] = 0xFF000000U | (b << 16) | (g << 8) | r;
		}
	}
}

int PhotoPazzleSeq::cameraThreadEntry(SceSize args, void *argp)
{
	(void)args;
	PhotoPazzleSeq *self = *(PhotoPazzleSeq **)argp;
	WpCameraRead rd;
	std::memset(&rd, 0, sizeof(rd));
	rd.size = sizeof(rd);

	while (self && !self->mCamStop) {
		if (self->mCamOpened && self->mState == STATE_CAMERA && sceCameraIsActive(1) > 0) {
			if (sceCameraRead(1, &rd) >= 0 && self->mCamYuvBuf && self->mPhotoRgba) {
				wpLockLwMutex(&self->mCamLock);
				for (uint32_t i = 0U; i < kCamW * kCamH; ++i) {
					uint32_t lum = self->mCamYuvBuf[i];
					self->mPhotoRgba[i] = 0xFF000000U | (lum << 16) | (lum << 8) | lum;
				}
				wpUnlockLwMutex(&self->mCamLock);
			}
		}
		sceKernelDelayThread(33000U);
	}
	return sceKernelExitThread(0);
}

bool PhotoPazzleSeq::enter()
{
	leave();
	sceMt19937Init(&mRng, (uint32_t)sceKernelGetProcessTimeWide());
	WpKernelLwMutexOptParam opt;
	opt.size = sizeof(opt);
	sceKernelCreateLwMutex(&mCamLock, "WpPhotoCamLock", 2U, 0, &opt);

	mPhotoRgba = (uint32_t *)std::malloc(kCamW * kCamH * sizeof(uint32_t));
	mCamYuvBuf = (uint8_t *)std::malloc(kCamW * kCamH * 2U);
	generateFallbackPhoto();

	WpCameraInfo camInfo;
	std::memset(&camInfo, 0, sizeof(camInfo));
	camInfo.size = sizeof(camInfo);
	camInfo.format = 1U; /* YUV422 */
	camInfo.resolution = 2U; /* QVGA 320x240 */
	camInfo.framerate = 30U;
	camInfo.width = (uint16_t)kCamW;
	camInfo.height = (uint16_t)kCamH;
	camInfo.sizeIBase = kCamW * kCamH * 2U;
	camInfo.pIBase = mCamYuvBuf;

	if (mCamYuvBuf && sceCameraOpen(1, &camInfo) >= 0) {
		if (sceCameraStart(1) >= 0)
			mCamOpened = true;
	}

	mCamStop = false;
	mCamThread = sceKernelCreateThread("photopazzle_camera_thread", cameraThreadEntry, 0x10000100, 0x4000, 0, 0, NULL);
	if (mCamThread >= 0) {
		PhotoPazzleSeq *arg = this;
		sceKernelStartThread(mCamThread, sizeof(arg), &arg);
	}

	mState = STATE_CAMERA;
	mCols = 4;
	mRows = 4;
	mMoveCount = 0U;
	mElapsedSec = 0.0f;
	mNewRecord = false;
	mActive = true;

	getSndSys().loadBank(SND_BANK_MINIGAME, "sound/WP_15P_SE.sxd");
	getSndSys().loadBank(SND_BANK_BGM, "sound/BGM_InGame1.sxd");
	getSndSys().playBgm(SND_BANK_BGM, 0U, 0.7f);
	return true;
}

void PhotoPazzleSeq::leave()
{
	mActive = false;
	mCamStop = true;
	if (mCamThread >= 0) {
		sceKernelWaitThreadEnd(mCamThread, NULL, NULL);
		sceKernelDeleteThread(mCamThread);
		mCamThread = -1;
	}
	if (mCamOpened) {
		sceCameraStop(1);
		sceCameraClose(1);
		mCamOpened = false;
	}
	if (mPhotoRgba) {
		std::free(mPhotoRgba);
		mPhotoRgba = NULL;
	}
	if (mCamYuvBuf) {
		std::free(mCamYuvBuf);
		mCamYuvBuf = NULL;
	}
	sceKernelDeleteLwMutex(&mCamLock);
	getSndSys().stopBgm();
}

void PhotoPazzleSeq::startPuzzle(int gridCols, int gridRows)
{
	mCols = gridCols;
	mRows = gridRows;
	int total = mCols * mRows;
	for (int i = 0; i < total - 1; ++i)
		mTiles[i] = i + 1;
	mTiles[total - 1] = 0;
	mEmptyPos = total - 1;

	/* Perform 80 random legal slides from the solved state so solvability is 100% guaranteed */
	for (int step = 0; step < 80; ++step) {
		int ec = mEmptyPos % mCols;
		int er = mEmptyPos / mCols;
		int dirs[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
		uint32_t pick = sceMt19937UInt(&mRng) % 4U;
		int nc = ec + dirs[pick][0];
		int nr = er + dirs[pick][1];
		if (nc >= 0 && nc < mCols && nr >= 0 && nr < mRows) {
			int nPos = nr * mCols + nc;
			mTiles[mEmptyPos] = mTiles[nPos];
			mTiles[nPos] = 0;
			mEmptyPos = nPos;
		}
	}

	mMoveCount = 0U;
	mElapsedSec = 0.0f;
	mNewRecord = false;
	mState = STATE_PLAYING;
}

bool PhotoPazzleSeq::trySlideTile(int col, int row)
{
	if (col < 0 || col >= mCols || row < 0 || row >= mRows)
		return false;
	int pos = row * mCols + col;
	int ec = mEmptyPos % mCols;
	int er = mEmptyPos / mCols;
	int dist = (col > ec ? col - ec : ec - col) + (row > er ? row - er : er - row);
	if (dist != 1)
		return false;
	mTiles[mEmptyPos] = mTiles[pos];
	mTiles[pos] = 0;
	mEmptyPos = pos;
	mMoveCount++;
	getSndSys().playSe(0U);
	return true;
}

bool PhotoPazzleSeq::checkSolved() const
{
	int total = mCols * mRows;
	for (int i = 0; i < total - 1; ++i) {
		if (mTiles[i] != i + 1)
			return false;
	}
	return mTiles[total - 1] == 0;
}

bool PhotoPazzleSeq::update(float dtSec)
{
	if (!mActive)
		return false;

	TouchSys &input = getTouchSys();
	float tapX = 0.0f, tapY = 0.0f;
	bool tapped = input.isTapped(WP_TOUCH_PORT_FRONT, &tapX, &tapY);

	if (tapped && getMenuSys().hitButton(tapX, tapY, 12.0f, 6.0f, 110.0f, 36.0f))
		return false;
	if (input.ctrlPressed() & 0x00002000U)
		return false;

	if (mState == STATE_CAMERA) {
		if (tapped) {
			if (getMenuSys().hitButton(tapX, tapY, 640.0f, 120.0f, 260.0f, 70.0f)) {
				sceShutterSoundPlay(0U);
				startPuzzle(4, 2); /* 7-piece */
			} else if (getMenuSys().hitButton(tapX, tapY, 640.0f, 210.0f, 260.0f, 70.0f)) {
				sceShutterSoundPlay(0U);
				startPuzzle(3, 3); /* 8-piece */
			} else if (getMenuSys().hitButton(tapX, tapY, 640.0f, 300.0f, 260.0f, 70.0f)) {
				sceShutterSoundPlay(0U);
				startPuzzle(4, 4); /* 15-piece */
			}
		}
		return true;
	}

	if (mState == STATE_SOLVED) {
		if (tapped) {
			if (getMenuSys().hitButton(tapX, tapY, 240.0f, 355.0f, 200.0f, 50.0f)) {
				mState = STATE_CAMERA;
				return true;
			}
			if (getMenuSys().hitButton(tapX, tapY, 500.0f, 355.0f, 200.0f, 50.0f))
				return false;
		}
		return true;
	}

	mElapsedSec += dtSec;
	if (tapped) {
		float boardX = 180.0f;
		float boardY = 72.0f;
		float boardW = 600.0f;
		float boardH = 440.0f;
		if (tapX >= boardX && tapX < boardX + boardW && tapY >= boardY && tapY < boardY + boardH) {
			int col = (int)(((tapX - boardX) / boardW) * (float)mCols);
			int row = (int)(((tapY - boardY) / boardH) * (float)mRows);
			if (trySlideTile(col, row) && checkSolved()) {
				mState = STATE_SOLVED;
				uint32_t ms = (uint32_t)(mElapsedSec * 1000.0f);
				WpSaveData &save = getCommonDialogMgr().saveData();
				int slot = (mCols * mRows <= 8) ? 0 : (mCols * mRows == 9 ? 1 : 3);
				if (save.snapSlideBestMs[slot] == 0U || ms < save.snapSlideBestMs[slot]) {
					save.snapSlideBestMs[slot] = ms;
					mNewRecord = true;
					getCommonDialogMgr().saveSaveDataAsync();
				}
				if (mCols * mRows == 8) getTrophySys().unlockTrophy(WP_TROPHY_SNAP_SLIDE_7);
				else if (mCols * mRows == 9) getTrophySys().unlockTrophy(WP_TROPHY_SNAP_SLIDE_8);
				else {
					getTrophySys().unlockTrophy(WP_TROPHY_SNAP_SLIDE_15);
					if (mElapsedSec <= 50.0f)
						getTrophySys().unlockTrophy(WP_TROPHY_SNAP_SLIDE_MASTER);
				}
			}
		}
	}

	return true;
}

void PhotoPazzleSeq::render(RenderSystem &render)
{
	char hud[64];
	std::snprintf(hud, sizeof(hud), "TIME %05.1fS  MOVES %u", mElapsedSec, mMoveCount);
	getMenuSys().drawHeaderBar(render, "SNAP + SLIDE", hud);

	if (mState == STATE_CAMERA) {
		if (mPhotoRgba) {
			wpLockLwMutex(&mCamLock);
			render.drawTexture2D(mPhotoRgba, kCamW, kCamH, 60.0f, 100.0f, 520.0f, 390.0f);
			wpUnlockLwMutex(&mCamLock);
		}
		getMenuSys().drawButton(render, 640.0f, 120.0f, 260.0f, 70.0f, 0xFF2888C8U, "SNAP 7-PIECE");
		getMenuSys().drawButton(render, 640.0f, 210.0f, 260.0f, 70.0f, 0xFF28A068U, "SNAP 8-PIECE");
		getMenuSys().drawButton(render, 640.0f, 300.0f, 260.0f, 70.0f, 0xFFD07028U, "SNAP 15-PIECE");
		return;
	}

	float boardX = 180.0f;
	float boardY = 72.0f;
	float tileW = 600.0f / (float)mCols;
	float tileH = 440.0f / (float)mRows;

	for (int r = 0; r < mRows; ++r) {
		for (int c = 0; c < mCols; ++c) {
			int val = mTiles[r * mCols + c];
			float tx = boardX + (float)c * tileW;
			float ty = boardY + (float)r * tileH;
			if (val == 0) {
				render.drawRect2D(tx + 2.0f, ty + 2.0f, tileW - 4.0f, tileH - 4.0f, 0xFF141C28U);
			} else {
				uint32_t hue = (uint32_t)(val * 37) & 0xFFU;
				uint32_t tileCol = 0xFF000000U | (((hue * 3U) & 0xFFU) << 16) | (((255U - hue) & 0xFFU) << 8) | (64U + (hue >> 1));
				render.drawRect2D(tx + 3.0f, ty + 3.0f, tileW - 6.0f, tileH - 6.0f, tileCol);
				char num[8];
				std::snprintf(num, sizeof(num), "%d", val);
				getMenuSys().drawText(render, tx + tileW * 0.42f, ty + tileH * 0.4f, 3.0f, 0xFFFFFFFFU, num);
			}
		}
	}

	if (mState == STATE_SOLVED) {
		char val[64];
		std::snprintf(val, sizeof(val), "%.2f SEC", mElapsedSec);
		getMenuSys().drawResultCard(render, "PUZZLE CLEAR!", "SOLVE TIME", val, mNewRecord);
	}
}

} /* namespace wp */
