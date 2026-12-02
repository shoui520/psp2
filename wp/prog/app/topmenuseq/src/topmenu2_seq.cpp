/*
 * Welcome Park Top Menu rotating globe sequence & main application entry point
 * (wp/prog/app/topmenuseq/src/topmenu2_seq.cpp).
 */
#include "topmenu2_seq.h"
#include "file_sys.h"
#include "sh_heap.h"
#include "snd_sys.h"
#include "trophy.h"
#include "cdialog.h"
#include "menu.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace wp {

TopMenu2Seq::TopMenu2Seq()
	: mCurSeq(WP_SEQ_TOP_MENU), mGlobeAngle(0.0f), mGlobeSpinVel(0.18f), mRunning(false)
{
	mIcons[0].seqId = WP_SEQ_FIRSTTOUCH;  mIcons[0].label = "QUICK TOUCH"; mIcons[0].angle = 0.0f;       mIcons[0].colorAbgr = 0xFF30B860U;
	mIcons[1].seqId = WP_SEQ_SURVIVAL;    mIcons[1].label = "SKATE LOOP";  mIcons[1].angle = 1.0471975f; mIcons[1].colorAbgr = 0xFF3088E8U;
	mIcons[2].seqId = WP_SEQ_PHOTOPAZZLE; mIcons[2].label = "SNAP+SLIDE";  mIcons[2].angle = 2.0943951f; mIcons[2].colorAbgr = 0xFFE88028U;
	mIcons[3].seqId = WP_SEQ_BOUNDWAVE;   mIcons[3].label = "LOOP IT";     mIcons[3].angle = 3.1415926f; mIcons[3].colorAbgr = 0xFFD048D0U;
	mIcons[4].seqId = WP_SEQ_HELLOFACE;   mIcons[4].label = "HELLO FACE";  mIcons[4].angle = 4.1887902f; mIcons[4].colorAbgr = 0xFF28C0D0U;
	mIcons[5].seqId = WP_SEQ_GUIDEMOVIE;  mIcons[5].label = "GUIDE MOVIE"; mIcons[5].angle = 5.2359877f; mIcons[5].colorAbgr = 0xFF6070B8U;
}

TopMenu2Seq::~TopMenu2Seq()
{
	finalize();
}

bool TopMenu2Seq::initialize()
{
	/* Load Welcome Park required system modules matching original main() */
	sceSysmoduleLoadModule(0x0013U); /* SCE_SYSMODULE_SHUTTER_SOUND */
	sceSysmoduleLoadModule(0x0016U); /* SCE_SYSMODULE_APPUTIL */
	sceSysmoduleLoadModule(0x0002U); /* SCE_SYSMODULE_NP */
	sceSysmoduleLoadModule(0x0008U); /* SCE_SYSMODULE_NP_TROPHY */

	WpAppUtilInitParam initParam;
	WpAppUtilBootParam bootParam;
	std::memset(&initParam, 0, sizeof(initParam));
	std::memset(&bootParam, 0, sizeof(bootParam));
	sceAppUtilInit(&initParam, &bootParam);

	void *heapMem = std::malloc(8U * 1024U * 1024U);
	if (heapMem)
		getMainHeap().initialize("WpMainHeap", heapMem, 8U * 1024U * 1024U);

	getFileSys().initialize();
	getFileSys().mountPackage("topmenu2.tar");
	getFileSys().mountPackage("gamestart.tar");

	getTouchSys().initialize();
	getRenderSystem().initialize();
	getSndSys().initialize();
	getMenuSys().initialize();
	getCommonDialogMgr().initialize(getMenuSys().systemLanguage());
	getTrophySys().initialize();
	getTrophySys().requestRefresh();

	mPicts.initialize();
	getSndSys().loadBank(SND_BANK_BGM, "sound/BGM_TopMenu.sxd");
	getSndSys().playBgm(SND_BANK_BGM, 0U, 0.75f);

	mCurSeq = WP_SEQ_TOP_MENU;
	mRunning = true;
	return true;
}

void TopMenu2Seq::finalize()
{
	switchSequence(WP_SEQ_TOP_MENU);
	mPicts.finalize();
	getTrophySys().finalize();
	getCommonDialogMgr().finalize();
	getMenuSys().finalize();
	getSndSys().finalize();
	getRenderSystem().finalize();
	getTouchSys().finalize();
	getFileSys().finalize();
	mRunning = false;
}

void TopMenu2Seq::switchSequence(WpAttractionId nextSeq)
{
	if (mCurSeq == WP_SEQ_FIRSTTOUCH) mFirstTouch.leave();
	else if (mCurSeq == WP_SEQ_SURVIVAL) mSurvival.leave();
	else if (mCurSeq == WP_SEQ_PHOTOPAZZLE) mPhotoPazzle.leave();
	else if (mCurSeq == WP_SEQ_BOUNDWAVE) mBoundWave.leave();
	else if (mCurSeq == WP_SEQ_HELLOFACE) mHelloFace.leave();
	else if (mCurSeq == WP_SEQ_GUIDEMOVIE) mAvPlayer.leave();

	mCurSeq = nextSeq;
	if (nextSeq == WP_SEQ_TOP_MENU) {
		getSndSys().loadBank(SND_BANK_BGM, "sound/BGM_TopMenu.sxd");
		getSndSys().playBgm(SND_BANK_BGM, 0U, 0.75f);
	} else if (nextSeq == WP_SEQ_FIRSTTOUCH) {
		mFirstTouch.enter();
	} else if (nextSeq == WP_SEQ_SURVIVAL) {
		mSurvival.enter();
	} else if (nextSeq == WP_SEQ_PHOTOPAZZLE) {
		mPhotoPazzle.enter();
	} else if (nextSeq == WP_SEQ_BOUNDWAVE) {
		mBoundWave.enter();
	} else if (nextSeq == WP_SEQ_HELLOFACE) {
		mHelloFace.enter();
	} else if (nextSeq == WP_SEQ_GUIDEMOVIE) {
		mAvPlayer.enter();
	}
}

void TopMenu2Seq::updateTopMenu(float dtSec)
{
	TouchSys &input = getTouchSys();
	float fdx = 0.0f, fdy = 0.0f;
	if (input.isFlicked(WP_TOUCH_PORT_FRONT, &fdx, &fdy)) {
		mGlobeSpinVel = fdx * 0.012f;
		getSndSys().playSe(0U, 0.6f);
	}
	mGlobeAngle += mGlobeSpinVel * dtSec;
	/* Gentle idle orbit damping */
	mGlobeSpinVel = mGlobeSpinVel * 0.96f + 0.14f * 0.04f;
	mPicts.update(dtSec, mGlobeAngle);

	float tapX = 0.0f, tapY = 0.0f;
	if (input.isTapped(WP_TOUCH_PORT_FRONT, &tapX, &tapY)) {
		for (uint32_t i = 0U; i < kIconCount; ++i) {
			float ang = mIcons[i].angle + mGlobeAngle;
			float ix = 480.0f + std::cos(ang) * 320.0f;
			float iy = 290.0f + std::sin(ang) * 165.0f;
			float dx = tapX - ix;
			float dy = tapY - iy;
			if (dx * dx + dy * dy <= 64.0f * 64.0f) {
				getSndSys().playSe(1U);
				switchSequence(mIcons[i].seqId);
				return;
			}
		}
		mPicts.handleTouch(tapX, tapY);
	}
}

void TopMenu2Seq::renderTopMenu(RenderSystem &render)
{
	char trophyHud[64];
	std::snprintf(trophyHud, sizeof(trophyHud), "TROPHIES %u/%u",
		getTrophySys().unlockedCount(), (uint32_t)WP_TROPHY_COUNT);
	render.drawRect2D(0.0f, 0.0f, 960.0f, 48.0f, 0xD01A2840U);
	getMenuSys().drawText(render, 24.0f, 14.0f, 3.0f, 0xFFFFFFFFU, "WELCOME PARK");
	getMenuSys().drawText(render, 660.0f, 14.0f, 2.5f, 0xFF80F0FFU, trophyHud);

	/* Rotating Welcome Park central globe */
	render.drawCircle2D(480.0f, 290.0f, 175.0f, 0xFF2878B8U);
	render.drawCircle2D(480.0f, 290.0f, 152.0f, 0xFF38A068U);
	mPicts.draw(render);

	/* 6 orbiting attraction icons */
	for (uint32_t i = 0U; i < kIconCount; ++i) {
		float ang = mIcons[i].angle + mGlobeAngle;
		float ix = 480.0f + std::cos(ang) * 320.0f;
		float iy = 290.0f + std::sin(ang) * 165.0f;
		render.drawCircle2D(ix, iy, 58.0f, mIcons[i].colorAbgr);
		render.drawCircle2D(ix, iy, 50.0f, 0xE0182434U);
		float lblW = (float)std::strlen(mIcons[i].label) * 6.0f * 1.6f;
		getMenuSys().drawText(render, ix - lblW * 0.5f, iy - 6.0f, 1.6f, 0xFFFFFFFFU, mIcons[i].label);
	}
}

void TopMenu2Seq::runMainLoop()
{
	uint64_t prevUs = sceKernelGetProcessTimeWide();
	while (mRunning) {
		uint64_t nowUs = sceKernelGetProcessTimeWide();
		float dtSec = (nowUs > prevUs) ? ((float)(nowUs - prevUs) * 1e-6f) : (1.0f / 60.0f);
		if (dtSec > 0.1f) dtSec = 0.1f;
		prevUs = nowUs;

		sceKernelPowerTick(0);
		getTouchSys().update();
		getSndSys().update();

		bool stayInSeq = true;
		if (mCurSeq == WP_SEQ_TOP_MENU) updateTopMenu(dtSec);
		else if (mCurSeq == WP_SEQ_FIRSTTOUCH) stayInSeq = mFirstTouch.update(dtSec);
		else if (mCurSeq == WP_SEQ_SURVIVAL) stayInSeq = mSurvival.update(dtSec);
		else if (mCurSeq == WP_SEQ_PHOTOPAZZLE) stayInSeq = mPhotoPazzle.update(dtSec);
		else if (mCurSeq == WP_SEQ_BOUNDWAVE) stayInSeq = mBoundWave.update(dtSec);
		else if (mCurSeq == WP_SEQ_HELLOFACE) stayInSeq = mHelloFace.update(dtSec);
		else if (mCurSeq == WP_SEQ_GUIDEMOVIE) stayInSeq = mAvPlayer.update(dtSec);

		if (!stayInSeq)
			switchSequence(WP_SEQ_TOP_MENU);

		RenderSystem &render = getRenderSystem();
		render.beginFrame(0.09f, 0.16f, 0.28f, 1.0f);
		if (mCurSeq == WP_SEQ_TOP_MENU) renderTopMenu(render);
		else if (mCurSeq == WP_SEQ_FIRSTTOUCH) mFirstTouch.render(render);
		else if (mCurSeq == WP_SEQ_SURVIVAL) mSurvival.render(render);
		else if (mCurSeq == WP_SEQ_PHOTOPAZZLE) mPhotoPazzle.render(render);
		else if (mCurSeq == WP_SEQ_BOUNDWAVE) mBoundWave.render(render);
		else if (mCurSeq == WP_SEQ_HELLOFACE) mHelloFace.render(render);
		else if (mCurSeq == WP_SEQ_GUIDEMOVIE) mAvPlayer.render(render);

		getCommonDialogMgr().update(
			render.display().backBuffer().gxmSurface(),
			render.display().backBuffer().syncObject());
		render.endFrame();
	}
}

} /* namespace wp */

extern "C" int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	wp::TopMenu2Seq app;
	if (!app.initialize())
		return -1;
	app.runMainLoop();
	app.finalize();
	return 0;
}
