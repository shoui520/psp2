#include <apputil.h>
#include <new>
#include <stdio.h>
#include "render_queue.h"
#include <stdlib.h>
#include <string.h>
#include <libsysmodule.h>

#include "app_scene.h"
#include "chara.h"
#include "display_buffers_psp2.h"
#include "menu.h"
#include "sh_heap.h"
#include "shd_patcher.h"
#include "snd_sys.h"
#include "topmenu2_seq.h"
#include "touch_sys.h"

extern TouchSys g_touchSys;
extern SndSys g_charaSndSysStorage;
extern CharaInputState g_charaInputStateStorage;
extern CharaSavedataState g_charaSavedataState;
extern CharaTrophyRequestState g_trophyDialogState;
extern unsigned char g_charaDisplayStorage[];
extern unsigned char g_hintAppState[];

extern "C" {
void sceGxmFinish(void *context);
}

extern int wpDisplayAllocateMemoryBlock(int type, unsigned int size, unsigned int align,
					unsigned int flags, int *outUid);
extern void wpCharaInputReadSystemParam(CharaInputState *state);
extern void wpCharaSetupResourceRoots(const char *root);
extern int wpShaderPatcherCreate(SceGxmShaderPatcher **out);
extern void wpCharaInitShaderPatcher(SceGxmShaderPatcher *patcher);
extern int wpDisplayInitCmdBuffer(unsigned int *display, int arg);
extern void wpCharaSetupScreenShot();
extern void wpCharaInitNpActivity();
extern void wpCharaSetBasePathStorages(const char *soundPath, const char *basePath);
extern void wpCharaSetSrgbEnabled(bool enabled);
extern "C" int wpCharaTrophyInvoke(CharaTrophyRequestState *state);
extern void wpCharaStopNarrationSound();
struct CharaCtrlSample;
extern int wpCharaReadControllerState(CharaCtrlSample *ctrl);

static const ShHeapDesc s_wpHeapDescs[3] = {
	{ NULL, 0x06000000u, 0x04800000u, 0x01800000u, "host" },
	{ NULL, 0x06000000u, 0x04800000u, 0x01800000u, "lcl" },
	{ NULL, 0x06000000u, 0x05000000u, 0x01000000u, "main" },
};

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);

	sceSysmoduleLoadModule(SCE_SYSMODULE_SHUTTER_SOUND);
	display->initializeGxm();

	ShHeapDesc descs[3];
	memcpy(descs, s_wpHeapDescs, sizeof(descs));
	int blockUidA = 0;
	int blockUidB = 0;
	descs[0].mBase = reinterpret_cast<void *>(
		wpDisplayAllocateMemoryBlock(0, descs[0].mTotalSize, 4u, 3u, &blockUidA));
	descs[1].mBase = reinterpret_cast<void *>(
		wpDisplayAllocateMemoryBlock(1, descs[1].mTotalSize, 0x80u, 3u, &blockUidB));
	descs[2].mBase = memalign(32, descs[2].mTotalSize);
	wpInitHeaps(g_wpHeaps, descs);

	display->initializeContext();
	sceSysmoduleLoadModule(SCE_SYSMODULE_APPUTIL);

	SceAppUtilInitParam initParam;
	SceAppUtilBootParam bootParam;
	memset(&initParam, 0, sizeof(initParam));
	memset(&bootParam, 0, sizeof(bootParam));
	int err = sceAppUtilInit(&initParam, &bootParam);
	if (err < 0) {
		printf("ERROR: sceAppUtilInit = %08x\n", err);
		return -1;
	}

	wpCharaInputReadSystemParam(&g_charaInputStateStorage);
	wpCharaSetupResourceRoots("app0:");

	SceGxmShaderPatcher *patcher = NULL;
	wpShaderPatcherCreate(&patcher);
	wpCharaInitShaderPatcher(patcher);

	DisplayCreateParams displayCfg = { 960u, 544u, 0u, 3u };
	display->createBuffers(&displayCfg);

	g_touchSys.initialize();
	wpCharaInitManagerShaders(&g_charaHeapManager);
	wpDisplayInitCmdBuffer(reinterpret_cast<unsigned int *>(display),
			       reinterpret_cast<int>(patcher));

	sceSysmoduleLoadModule(SCE_SYSMODULE_PGF);
	g_charaSndSysStorage.initialize("numInstances=256");
	g_charaSndSysStorage.getVolume(0.8f);
	wpCharaSetupScreenShot();
	wpCharaSetupCommonDialog();
	wpCharaNpInitialize(&g_trophyDialogState);
	wpCharaInitNpActivity();
	wpCharaSavedataInit(&g_charaSavedataState);
	wpCharaSetBasePathStorages("sound/", "");
	g_charaSndSysStorage.loadResource("WP_COM_SE.sxd", 0);
	wpCharaSetupNarrationSound();
	wpCharaInitSavedataState(&g_charaInputStateStorage, 0);
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->init(&g_touchSys);

	WpAppSceneBase *scene = NULL;
	void *bootMem = g_wpHeaps[4].mHeap.allocate(sizeof(WpAppBootScene), false);
	if (bootMem != NULL)
		scene = new (bootMem) WpAppBootScene();

	wpCharaSetSrgbEnabled(false);
	if (scene != NULL)
		scene->onEnter();

	for (;;) {
		WpAppSceneBase *next = scene->update();
		if (next == NULL)
			scene->render();

		g_charaSndSysStorage.update();
		wpCharaTrophyInvoke(&g_trophyDialogState);
		wpCharaStopNarrationSound();

		if (next == NULL)
			display->submit(0, 0, -1);
		scene->isFinished();

		if (next != NULL) {
			sceGxmFinish(display->getContext());
			scene->onPause();
			delete scene;
			if (next == reinterpret_cast<WpAppSceneBase *>(1)) {
				void *menuMem = g_wpHeaps[4].mHeap.allocate(sizeof(CTopMenu2Seq), false);
				scene = (menuMem != NULL) ? new (menuMem) CTopMenu2Seq() : NULL;
				display->setUseShadowSurfaces(0);
			} else {
				scene = next;
			}
			scene->onEnter();
		}

		wpCharaReadControllerState(NULL);
	}

	return 0;
}
