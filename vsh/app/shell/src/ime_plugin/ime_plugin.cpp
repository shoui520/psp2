#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <module/module.h>
#include <plugin.h>
#include "ime_unit.h"
#include "ime_framework.h"

extern "C" {
#include <src/std/stdc++/atexit.h>
extern void *__dso_handle;
void *__dso_handle;

extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
}

using namespace paf;

struct ImeModuleCallbacks {
	void (*setParam)(Plugin::InitParam2 *param);
	void (*init)(Plugin *plugin);
	void (*start)(Plugin *plugin);
	void (*stop)(Plugin *plugin);
	void (*exit)(Plugin *plugin);
};

static bool s_imeStarted = false;
ImeFramework *g_imeFramework = NULL;
paf::memory::HeapAllocator *g_imeHeap = NULL;
paf::memory::HeapAllocator *g_imeStringHeap = NULL;
uint8_t g_imeStringHeapBuffer[0x10000];

static int imeIsReady(void);
static void imeOpen(ImeServiceOpenParam *param);
static void imeClose(void);
static void imeUpdate(ImeServiceOpenParam *param);
static void imeSetCaret(int value);
static void imeSetText(int value);
static void imeSetEventListener(ImePluginEventListener *listener);
static void imeSetVisible(bool visible);
static int imeIsOpen(void);
static void imeSetConfig(ImeConfigInterface *config);
static void imeAbort(void);
static int imeGetDicWords(SceUInt32 languageLow, SceUInt32 languageHigh, void *outWords);
static int imeAddDicWord(SceUInt32 languageLow, SceUInt32 languageHigh, void *word);
static int imeDeleteDicWord(SceUInt32 languageLow, SceUInt32 languageHigh, void *word);
static int imeReplaceDicWord(SceUInt32 languageLow, SceUInt32 languageHigh, void *oldWord,
			      void *newWord);
static int imeClearLearningDic(void);
static int imeClearUserDic(void);
static void imeSetParam(Plugin::InitParam2 *param);
static void imeInit(Plugin *plugin);
static void imeStart(Plugin *plugin);
static void imeStop(Plugin *plugin);
static void imeExit(Plugin *plugin);
static void imeRegisterModule(Module *module);
static void imeRunInitArray(void);
static void imeRunFini(void);

static ImePluginInterface s_imePluginInterface = {
	imeIsReady,
	imeOpen,
	imeClose,
	imeUpdate,
	imeSetCaret,
	imeSetText,
	imeSetEventListener,
	imeSetVisible,
	imeIsOpen,
	imeSetConfig,
	imeAbort,
	imeGetDicWords,
	imeAddDicWord,
	imeDeleteDicWord,
	imeReplaceDicWord,
	imeClearLearningDic,
	imeClearUserDic
};

static ImeModuleCallbacks s_imeModuleCallbacks = {
	imeSetParam,
	imeInit,
	imeStart,
	imeStop,
	imeExit
};

extern "C" int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	imeRunInitArray();
	imeRegisterModule(*static_cast<Module *const *>(argp));
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	imeRunFini();
	return 0;
}

static void imeSetParam(Plugin::InitParam2 *param)
{
	param->draw_priority = 35;
	param->surface_pool_size = 0x12c000;
}

static void imeInit(Plugin *plugin)
{
	s_imeStarted = false;
	plugin->SetInterface(1, &s_imePluginInterface);
	ImeFramework::Initialize(plugin);
}

static void imeStart(Plugin *plugin)
{
	(void)plugin;
	ImeGetFramework()->Start();
	s_imeStarted = true;
}

static void imeStop(Plugin *plugin)
{
	plugin->SetInterface(1, NULL);
	ImeGetFramework()->Stop();
}

static void imeExit(Plugin *plugin)
{
	(void)plugin;
	ImeFramework *fw = ImeGetFramework();
	fw->GetFinalizeJobQueue()->WaitEmpty();
	delete fw->GetFinalizeJobQueue();
	fw->ClearFinalizeJobQueue();
	ImeGetFramework()->Destroy();
	ImeFramework::Terminate();
}

__attribute__((noinline))
static void imeRegisterModule(Module *module)
{
	s_imeStarted = false;
	module->SetInterface(1, &s_imeModuleCallbacks);
}

static int imeIsReady(void)
{
	return s_imeStarted;
}

static void imeOpen(ImeServiceOpenParam *param)
{
	ImeFramework *fw = ImeGetFramework();
	if (fw != NULL)
		fw->Open(param);
}

static void imeClose(void)
{
	ImeFramework *fw = ImeGetFramework();
	if (fw != NULL)
		fw->Close();
}

static void imeUpdate(ImeServiceOpenParam *param)
{
	ImeFramework *fw = ImeGetFramework();
	if (fw != NULL)
		fw->Update(param);
}

static void imeSetCaret(int value)
{
	ImeFramework *fw = ImeGetFramework();
	if (fw != NULL)
		fw->SetCaret(value);
}

static void imeSetText(int value)
{
	ImeFramework *fw = ImeGetFramework();
	if (fw != NULL)
		fw->SetText(value);
}

static void imeSetEventListener(ImePluginEventListener *listener)
{
	ImeFramework *fw = ImeGetFramework();
	if (fw != NULL)
		fw->SetEventListener(listener);
}

static void imeSetVisible(bool visible)
{
	ImeFramework *fw = ImeGetFramework();
	if (fw != NULL)
		fw->SetVisible(visible);
}

static int imeIsOpen(void)
{
	ImeFramework *fw = ImeGetFramework();
	return fw->IsOpen();
}

static void imeSetConfig(ImeConfigInterface *config)
{
	ImeFramework *fw = ImeGetFramework();
	if (fw != NULL)
		fw->SetConfig(config);
}

static void imeAbort(void)
{
	ImeFramework *fw = ImeGetFramework();
	if (fw != NULL)
		fw->SetAborted();
}

static int imeGetDicWords(SceUInt32 languageLow, SceUInt32 languageHigh, void *outWords)
{
	ImeFramework *fw = ImeGetFramework();
	if (fw != NULL) {
		SceUInt64 lang = ((SceUInt64)languageHigh << 32) | languageLow;
		return fw->GetDicWords(lang, outWords);
	}
	return 0;
}

static int imeAddDicWord(SceUInt32 languageLow, SceUInt32 languageHigh, void *word)
{
	ImeFramework *fw = ImeGetFramework();
	if (fw != NULL) {
		SceUInt64 lang = ((SceUInt64)languageHigh << 32) | languageLow;
		return fw->AddDicWord(lang, word);
	}
	return 0;
}

static int imeDeleteDicWord(SceUInt32 languageLow, SceUInt32 languageHigh, void *word)
{
	ImeFramework *fw = ImeGetFramework();
	if (fw != NULL) {
		SceUInt64 lang = ((SceUInt64)languageHigh << 32) | languageLow;
		return fw->DeleteDicWord(lang, word);
	}
	return 0;
}

static int imeReplaceDicWord(SceUInt32 languageLow, SceUInt32 languageHigh, void *oldWord,
			      void *newWord)
{
	ImeFramework *fw = ImeGetFramework();
	if (fw != NULL) {
		SceUInt64 lang = ((SceUInt64)languageHigh << 32) | languageLow;
		return fw->ReplaceDicWord(lang, oldWord, newWord);
	}
	return 0;
}

static int imeClearLearningDic(void)
{
	ImeFramework *fw = ImeGetFramework();
	if (fw != NULL)
		return fw->ClearLearningDic();
	return 0;
}

static int imeClearUserDic(void)
{
	ImeFramework *fw = ImeGetFramework();
	if (fw != NULL)
		return fw->ClearUserDic();
	return 0;
}

__attribute__((noinline)) memory::HeapAllocator *ImeGetHeap(void)
{
	return g_imeHeap;
}

__attribute__((noinline)) memory::HeapAllocator *ImeGetStringHeap(void)
{
	return g_imeStringHeap;
}

__attribute__((noinline)) ImeFramework *ImeGetFramework(void)
{
	return g_imeFramework;
}

__attribute__((noinline))
static void imeRunInitArray(void)
{
	void (**init)(void);

	__dso_handle = &__dso_handle;
	for (init = __start__Zpreinit_array; init < __stop__Zpreinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
	for (init = __start__Zinit_array; init < __stop__Zinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
}

__attribute__((noinline))
static void imeRunFini(void)
{
	__cxa_finalize(&__dso_handle);
}
