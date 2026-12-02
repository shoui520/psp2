/*
 * Welcome Park HelloFace minigame sequence
 * (wp/prog/HelloFace_110511/src/hello_face_seq.cpp).
 */
#include "hello_face_seq.h"
#include "wp_png.h"
#include "menu.h"
#include "snd_sys.h"
#include "trophy.h"
#include "cdialog.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace wp {

HelloFaceSeq::HelloFaceSeq()
	: mState(STATE_FINDER), mFrameRgba(NULL), mCamYuvBuf(NULL), mCamOpened(false),
	  mTalkIdx(0U), mSpinAngle(0.0f), mSpinVel(0.0f), mMouthPhase(0.0f), mTalkTimer(0.0f), mActive(false)
{
	std::memset(&mFace, 0, sizeof(mFace));
}

HelloFaceSeq::~HelloFaceSeq()
{
	leave();
}

void HelloFaceSeq::loadDemoFace()
{
	if (!mFrameRgba)
		return;
	size_t pngSz = 0U;
	const uint8_t *pngData = mMainBpm.findFile("Face/DemoFace1.png", &pngSz);
	if (pngData && pngSz > 0U) {
		WpPngImage img;
		if (wpPngDecodeMemory(pngData, pngSz, &img) == 0 && img.rgba) {
			for (uint32_t y = 0U; y < kCamH; ++y) {
				uint32_t sy = (y * img.height) / kCamH;
				for (uint32_t x = 0U; x < kCamW; ++x) {
					uint32_t sx = (x * img.width) / kCamW;
					const uint8_t *px = img.rgba + (sy * img.width + sx) * 4U;
					mFrameRgba[y * kCamW + x] = ((uint32_t)px[3] << 24) |
						((uint32_t)px[2] << 16) | ((uint32_t)px[1] << 8) | px[0];
				}
			}
			wpPngFreeImage(&img);
			return;
		}
	}

	/* Procedural smiley backdrop when camera & demo asset are absent */
	for (uint32_t y = 0U; y < kCamH; ++y) {
		for (uint32_t x = 0U; x < kCamW; ++x) {
			float dx = (float)x - 160.0f;
			float dy = (float)y - 120.0f;
			bool inFace = (dx * dx + dy * dy) < (78.0f * 78.0f);
			mFrameRgba[y * kCamW + x] = inFace ? 0xFF70C8F8U : 0xFF403028U;
		}
	}
}

bool HelloFaceSeq::enter()
{
	leave();
	mFrameRgba = (uint32_t *)std::malloc(kCamW * kCamH * sizeof(uint32_t));
	mCamYuvBuf = (uint8_t *)std::malloc(kCamW * kCamH * 2U);

	mMainBpm.load("HelloFace/DATA_MAIN.BPM");
	mGraphBpm.load("HelloFace/DATA_GRAPH.BPM");

	size_t hfsSz = 0U;
	const uint8_t *hfsData = mMainBpm.findFile("TalkScript.hfs", &hfsSz);
	mTalkScript.parseHfs(hfsData, hfsSz);

	size_t dvsSz = 0U;
	const uint8_t *dvsData = mGraphBpm.findFile("Head/Head_Base01.dvs", &dvsSz);
	if (dvsData) mHeadModel.loadDvs(dvsData, dvsSz);

	size_t dakSz = 0U;
	const uint8_t *dakData = mGraphBpm.findFile("Head/Head_Talk.dak", &dakSz);
	if (dakData) mTalkAnim.loadDak(dakData, dakSz);

	mDetector.initialize(mMainBpm);
	loadDemoFace();

	WpCameraInfo camInfo;
	std::memset(&camInfo, 0, sizeof(camInfo));
	camInfo.size = sizeof(camInfo);
	camInfo.format = 1U;
	camInfo.resolution = 2U;
	camInfo.framerate = 30U;
	camInfo.width = (uint16_t)kCamW;
	camInfo.height = (uint16_t)kCamH;
	camInfo.sizeIBase = kCamW * kCamH * 2U;
	camInfo.pIBase = mCamYuvBuf;
	if (mCamYuvBuf && sceCameraOpen(1, &camInfo) >= 0) {
		if (sceCameraStart(1) >= 0)
			mCamOpened = true;
	}

	mState = STATE_FINDER;
	mTalkIdx = 0U;
	mSpinAngle = 0.0f;
	mSpinVel = 0.0f;
	mMouthPhase = 0.0f;
	mTalkTimer = 0.0f;
	mActive = true;

	getSndSys().loadBank(SND_BANK_BGM, "sound/BGM_InGame2.sxd");
	getSndSys().playBgm(SND_BANK_BGM, 0U, 0.7f);
	return true;
}

void HelloFaceSeq::leave()
{
	mActive = false;
	if (mCamOpened) {
		sceCameraStop(1);
		sceCameraClose(1);
		mCamOpened = false;
	}
	mDetector.finalize();
	mHeadModel.destroy();
	mTalkAnim.destroy();
	mMainBpm.unload();
	mGraphBpm.unload();
	if (mFrameRgba) {
		std::free(mFrameRgba);
		mFrameRgba = NULL;
	}
	if (mCamYuvBuf) {
		std::free(mCamYuvBuf);
		mCamYuvBuf = NULL;
	}
	getSndSys().stopBgm();
}

void HelloFaceSeq::captureFaceFromFrame()
{
	sceShutterSoundPlay(0U);
	mFace = mDetector.detectInRgba(mFrameRgba, kCamW, kCamH);
	if (!mFace.found) {
		mFace.found = true;
		mFace.centerX = 160.0f;
		mFace.centerY = 120.0f;
		mFace.radius = 72.0f;
		mFace.templateId = 0;
		mFace.matchScore = 0.75f;
	}
	mState = STATE_PLAY_FACE;
	mTalkTimer = 3.0f;
	mSpinAngle = 0.0f;
	mSpinVel = 0.0f;
	getCommonDialogMgr().saveData().helloFaceDiscoveries++;
	getCommonDialogMgr().saveSaveDataAsync();
	getTrophySys().unlockTrophy(WP_TROPHY_HELLO_FACE_FRIEND);
}

bool HelloFaceSeq::update(float dtSec)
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

	if (mState == STATE_FINDER) {
		if (mCamOpened && sceCameraIsActive(1) > 0 && mCamYuvBuf && mFrameRgba) {
			WpCameraRead rd;
			std::memset(&rd, 0, sizeof(rd));
			rd.size = sizeof(rd);
			if (sceCameraRead(1, &rd) >= 0) {
				for (uint32_t i = 0U; i < kCamW * kCamH; ++i) {
					uint32_t lum = mCamYuvBuf[i];
					mFrameRgba[i] = 0xFF000000U | (lum << 16) | (lum << 8) | lum;
				}
			}
		}
		if (tapped && getMenuSys().hitButton(tapX, tapY, 680.0f, 200.0f, 220.0f, 90.0f))
			captureFaceFromFrame();
		if (input.ctrlPressed() & 0x00004000U)
			captureFaceFromFrame();
		return true;
	}

	/* STATE_PLAY_FACE: animate detected face character + touch/flick/talk reactions */
	mMouthPhase += dtSec * 8.0f;
	mSpinAngle += mSpinVel * dtSec;
	mSpinVel *= 0.94f;
	if (mTalkTimer > 0.0f)
		mTalkTimer -= dtSec;
	mHeadModel.applyAnimation(mTalkAnim, mMouthPhase * 0.1f);

	float fdx = 0.0f, fdy = 0.0f;
	if (input.isFlicked(WP_TOUCH_PORT_FRONT, &fdx, &fdy)) {
		mSpinVel = fdx * 0.08f;
		mTalkIdx++;
		mTalkTimer = 2.8f;
		getSndSys().playSe(0U);
	} else if (tapped) {
		if (getMenuSys().hitButton(tapX, tapY, 700.0f, 440.0f, 220.0f, 64.0f)) {
			mState = STATE_FINDER;
		} else {
			mTalkIdx++;
			mTalkTimer = 2.8f;
			getSndSys().playSe(1U);
		}
	}

	return true;
}

void HelloFaceSeq::render(RenderSystem &render)
{
	const char *sub = (mState == STATE_FINDER) ? "FIND A FACE!" : "TAP OR FLICK FACE!";
	getMenuSys().drawHeaderBar(render, "HELLO FACE", sub);

	if (mState == STATE_FINDER) {
		if (mFrameRgba)
			render.drawTexture2D(mFrameRgba, kCamW, kCamH, 70.0f, 90.0f, 560.0f, 420.0f);
		/* Viewfinder brackets */
		render.drawRect2D(210.0f, 150.0f, 280.0f, 4.0f, 0xFF40FF80U);
		render.drawRect2D(210.0f, 440.0f, 280.0f, 4.0f, 0xFF40FF80U);
		getMenuSys().drawButton(render, 680.0f, 200.0f, 220.0f, 90.0f, 0xFF28B060U, "SHUTTER");
		return;
	}

	/* Draw animated Mr. Face character */
	float cx = 460.0f + std::sin(mSpinAngle) * 28.0f;
	float cy = 270.0f + std::cos(mMouthPhase * 0.4f) * 8.0f;
	float rad = 110.0f;
	render.drawCircle2D(cx, cy, rad, 0xFF60D0FFU);
	/* Eyes */
	render.drawCircle2D(cx - 38.0f, cy - 22.0f, 18.0f, 0xFFFFFFFFU);
	render.drawCircle2D(cx + 38.0f, cy - 22.0f, 18.0f, 0xFFFFFFFFU);
	render.drawCircle2D(cx - 38.0f, cy - 22.0f, 8.0f, 0xFF181818U);
	render.drawCircle2D(cx + 38.0f, cy - 22.0f, 8.0f, 0xFF181818U);
	/* Animated talking mouth */
	float mouthH = mTalkTimer > 0.0f ? (10.0f + std::fabs(std::sin(mMouthPhase)) * 18.0f) : 8.0f;
	render.drawRect2D(cx - 32.0f, cy + 28.0f, 64.0f, mouthH, 0xFF3020B0U);

	/* Speech bubble */
	if (mTalkTimer > 0.0f) {
		render.drawRect2D(160.0f, 415.0f, 500.0f, 95.0f, 0xE01C283CU);
		getMenuSys().drawText(render, 182.0f, 448.0f, 2.2f, 0xFFFFFFFFU, mTalkScript.lineAt(mTalkIdx));
	}

	char scoreTxt[48];
	std::snprintf(scoreTxt, sizeof(scoreTxt), "SHAPE #%d  MATCH %d%%",
		mFace.templateId + 1, (int)(mFace.matchScore * 100.0f));
	getMenuSys().drawText(render, 40.0f, 70.0f, 2.2f, 0xFF90F0FFU, scoreTxt);

	getMenuSys().drawButton(render, 700.0f, 440.0f, 220.0f, 64.0f, 0xFF4068B0U, "NEW PHOTO");
}

} /* namespace wp */
