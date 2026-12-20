#include <gxm.h>
#include <kernel.h>
#include <new>
#include <stdint.h>
#include <sceavplayer.h>
#include <string.h>

#include "app_scene.h"
#include "chara.h"
#include "clear_obj.h"
#include "display_buffers_psp2.h"
#include "model_resources.h"
#include "sh_heap.h"
#include "sh_log.h"
#include "shd_patcher.h"
#include "touch_sys.h"
#include "topmenu2_seq.h"
#include "wp_fade.h"

#define AVPLAYER_SEQ_SOURCE_FILE "d:/sce_prj/psp2/wp/prog/app/avplayer/src/avplayer_seq.cpp"

extern SceUID g_charaOpenedFileHandle;
SceAvPlayerHandle g_avPlayerHandle;
extern TouchSys g_touchSys;
extern unsigned char g_charaDisplayStorage[];
struct CharaCtrlSample;
extern CharaCtrlSample g_charaCtrlSample;
unsigned int g_avPlayerVprogId;
unsigned int g_avPlayerFprogId;

extern void *wpCharaAllocateAlignedHeap4(unsigned int unused, unsigned int align, unsigned int size);
extern void wpCharaFreeHeapObject(unsigned int unused, void *ptr);
extern void *wpCharaAllocateDisplayMemory(unsigned int unused, unsigned int align, unsigned int size);
extern int wpCharaFreeDisplayMemory(unsigned int unused, void *addr);
extern int wpCharaOpenFile(unsigned int unused, const char *filename);
extern int wpCharaCloseFile();
extern int wpCharaOpenBgmPort();
extern int wpCharaCloseBgmPort();
extern int wpCharaOutputBgm(const void *buf, uint32_t sampleRate, uint16_t channelCount);
struct CharaCtrlSample {
	unsigned int isTriggered(unsigned int mask) const;
};
struct CharaCtrlSample;
extern CharaCtrlSample g_charaCtrlSample;

static SceGxmVertexProgram *s_avPlayerVertexProgram = NULL;
static SceGxmFragmentProgram *s_avPlayerFragmentProgram = NULL;

class CAvPlayerSeq : public WpAppSceneBase {
public:
	CAvPlayerSeq()
		: m_exiting(0)
		, m_audioThreadId(-1)
		, m_videoData(NULL)
	{
	}
	virtual ~CAvPlayerSeq();
	virtual void onEnter();
	virtual void onPause();
	virtual WpAppSceneBase *update();
	virtual int render();

private:
	uint8_t m_exiting;
	uint8_t m_exitingPad[3];
	SceAvPlayerFrameInfo m_videoInfo;
	SceUID m_audioThreadId;
	void *m_videoData;
	WpVertexBuffer m_quad;
	WpFadeState m_fade;
};

int wpAvPlayerReadFile(void *arg, uint8_t *buffer, uint64_t offset, uint32_t length)
{
	(void)arg;
	SceOff seekRet = sceIoLseek(g_charaOpenedFileHandle, static_cast<SceOff>(offset), SCE_SEEK_SET);
	if (seekRet < 0)
		return -1;
	SceOff readRet = static_cast<SceOff>(sceIoRead(g_charaOpenedFileHandle, buffer, length));
	if (readRet < 0)
		return -1;
	if (readRet == static_cast<SceOff>(length))
		return static_cast<int>(readRet);
	return 0;
}

uint64_t wpAvPlayerFileSize(void *arg)
{
	(void)arg;
	if (sceIoLseek(g_charaOpenedFileHandle, 0, SCE_SEEK_SET) < 0)
		return 0;
	SceOff endPos = sceIoLseek(g_charaOpenedFileHandle, 0, SCE_SEEK_END);
	if (endPos < 0)
		return 0;
	if (sceIoLseek(g_charaOpenedFileHandle, 0, SCE_SEEK_SET) < 0)
		return 0;
	return static_cast<uint64_t>(endPos);
}

void wpAvPlayerEventCallback(void *userData, int32_t eventId, int32_t sourceId, void *eventData)
{
	(void)userData;
	(void)sourceId;
	(void)eventData;
	switch (eventId) {
	case SCE_AVPLAYER_STATE_STOP:
		break;
	case SCE_AVPLAYER_STATE_READY: {
		int32_t streamCount = sceAvPlayerStreamCount(g_avPlayerHandle);
		if (streamCount > 0) {
			for (int32_t i = 0; i < streamCount; ++i) {
				SceAvPlayerStreamInfo info;
				if (sceAvPlayerGetStreamInfo(g_avPlayerHandle, static_cast<uint32_t>(i), &info) != 0)
					wpHeapAssert("ret == 0", AVPLAYER_SEQ_SOURCE_FILE, 59);
				if (info.type == SCE_AVPLAYER_VIDEO) {
					if (sceAvPlayerEnableStream(g_avPlayerHandle, static_cast<uint32_t>(i)) != 0)
						wpHeapAssert("ret == 0", AVPLAYER_SEQ_SOURCE_FILE, 69);
				} else if (info.type == SCE_AVPLAYER_AUDIO) {
					if (sceAvPlayerEnableStream(g_avPlayerHandle, static_cast<uint32_t>(i)) != 0)
						wpHeapAssert("ret == 0", AVPLAYER_SEQ_SOURCE_FILE, 80);
				}
			}
			sceAvPlayerStart(g_avPlayerHandle);
		}
		break;
	}
	case SCE_AVPLAYER_STATE_PLAY:
		break;
	case SCE_AVPLAYER_STATE_PAUSE:
		break;
	case SCE_AVPLAYER_STATE_BUFFERING:
		break;
	default:
		break;
	}
}

int wpAvPlayerAudioThread(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	void *silenceBuf = g_wpHeaps[4].mHeap.allocateAligned(0x20u, 0x4000u);
	memset(silenceBuf, 0, 0x4000u);
	SceAvPlayerFrameInfo audioInfo;
	memset(&audioInfo, 0, sizeof(audioInfo));
	while (sceAvPlayerIsActive(g_avPlayerHandle)) {
		if (sceAvPlayerGetAudioData(g_avPlayerHandle, &audioInfo)) {
			if (wpCharaOutputBgm(audioInfo.pData, audioInfo.details.audio.sampleRate,
					     audioInfo.details.audio.channelCount) != 0)
				wpHeapAssert("ret == 0", AVPLAYER_SEQ_SOURCE_FILE, 129);
		} else {
			if (wpCharaOutputBgm(silenceBuf, 48000u, 2u) != 0)
				wpHeapAssert("ret == 0", AVPLAYER_SEQ_SOURCE_FILE, 135);
		}
	}
	void *ptr = silenceBuf;
	if (ptr != NULL) {
		ShHeap *heap = ShHeap::getMyHeap(ptr);
		heap->free(ptr);
	}
	return sceKernelExitThread(0);
}

CAvPlayerSeq::~CAvPlayerSeq()
{
}

void CAvPlayerSeq::onEnter()
{
	SceAvPlayerInitData initData;
	memset(&initData, 0, sizeof(initData));
	initData.memoryReplacement.allocate =
		reinterpret_cast<void *(*)(void *, uint32_t, uint32_t)>(wpCharaAllocateAlignedHeap4);
	initData.memoryReplacement.deallocate =
		reinterpret_cast<void (*)(void *, void *)>(wpCharaFreeHeapObject);
	initData.memoryReplacement.allocateTexture =
		reinterpret_cast<void *(*)(void *, uint32_t, uint32_t)>(wpCharaAllocateDisplayMemory);
	initData.memoryReplacement.deallocateTexture =
		reinterpret_cast<void (*)(void *, void *)>(wpCharaFreeDisplayMemory);
	initData.fileReplacement.open =
		reinterpret_cast<int (*)(void *, const char *)>(wpCharaOpenFile);
	initData.fileReplacement.close =
		reinterpret_cast<int (*)(void *)>(wpCharaCloseFile);
	initData.fileReplacement.readOffset = wpAvPlayerReadFile;
	initData.fileReplacement.size = wpAvPlayerFileSize;
	initData.eventReplacement.eventCallback = wpAvPlayerEventCallback;

	g_avPlayerHandle = sceAvPlayerInit(&initData);
	if (g_avPlayerHandle == 0)
		wpHeapAssert("m_player != NULL", AVPLAYER_SEQ_SOURCE_FILE, 170);
	int returnCode = sceAvPlayerAddSource(g_avPlayerHandle, "app0:data/guidemovie/movie.mp4");
	if (returnCode != 0)
		wpHeapAssert("SCE_OK == returnCode", AVPLAYER_SEQ_SOURCE_FILE, 175);
	returnCode = sceAvPlayerSetLooping(g_avPlayerHandle, false);
	if (returnCode != 0)
		wpHeapAssert("SCE_OK == returnCode", AVPLAYER_SEQ_SOURCE_FILE, 180);

	wpCharaOpenBgmPort();
	m_audioThreadId = sceKernelCreateThread("AudioOutput", wpAvPlayerAudioThread,
						0x100000F6, 0x4000u, 0, 0x70000, NULL);
	if (m_audioThreadId < 0)
		wpHeapAssert("m_audio_thread_id >= SCE_OK", AVPLAYER_SEQ_SOURCE_FILE, 188);
	returnCode = sceKernelStartThread(m_audioThreadId, 0, NULL);
	if (returnCode != 0)
		wpHeapAssert("SCE_OK == returnCode", AVPLAYER_SEQ_SOURCE_FILE, 190);

	m_quad.setupQuad(0xFFFFFFFFu, -1.0f, 1.0f, 1.0f, 2.0f, 2.0f);
	const WpVprogVattrInfo *vattr = m_quad.getVprogVattrInfo();
	if (s_avPlayerVertexProgram == NULL || s_avPlayerFragmentProgram == NULL) {
		wpCreateShaderPrograms(
			reinterpret_cast<SceGxmShaderPatcher **>(g_shaderPatcherObject), &s_avPlayerVertexProgram, &s_avPlayerFragmentProgram,
			reinterpret_cast<SceGxmRegisteredProgram *>(g_avPlayerVprogId),
			reinterpret_cast<SceGxmRegisteredProgram *>(g_avPlayerFprogId),
			vattr, NULL);
	}
	m_videoData = NULL;
	g_touchSys.setPanelEnabled(0, true);
	m_exiting = 0;
}

void CAvPlayerSeq::onPause()
{
	int returnCode = sceKernelWaitThreadEnd(m_audioThreadId, NULL, NULL);
	if (returnCode != 0)
		wpHeapAssert("SCE_OK == returnCode", AVPLAYER_SEQ_SOURCE_FILE, 214);
	returnCode = sceKernelDeleteThread(m_audioThreadId);
	if (returnCode != 0)
		wpHeapAssert("SCE_OK == returnCode", AVPLAYER_SEQ_SOURCE_FILE, 216);
	returnCode = sceAvPlayerClose(g_avPlayerHandle);
	if (returnCode != 0)
		wpHeapAssert("SCE_OK == returnCode", AVPLAYER_SEQ_SOURCE_FILE, 219);
	returnCode = wpCharaCloseBgmPort();
	if (returnCode != 0)
		wpHeapAssert("SCE_OK == returnCode", AVPLAYER_SEQ_SOURCE_FILE, 222);
}

WpAppSceneBase *CAvPlayerSeq::update()
{
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
	g_touchSys.update();
	memset(&m_videoInfo, 0, sizeof(m_videoInfo));

	if (m_exiting != 0) {
		if (m_fade.isFinished())
			sceAvPlayerStop(g_avPlayerHandle);
		else
			m_fade.update(0.0f);
	} else {
		TouchPanel *panel = g_touchSys.getPanel(0);
		if (panel->isTouchInRect(0, 0, 1920, 1088) != 0 ||
		    g_charaCtrlSample.isTriggered(8u) != 0) {
			m_exiting = 1;
			m_fade.start(1, 0xFFFFFFu, 0.0f);
		}
	}

	if (sceAvPlayerIsActive(g_avPlayerHandle)) {
		if (sceAvPlayerGetVideoData(g_avPlayerHandle, &m_videoInfo))
			m_videoData = m_videoInfo.pData;
		return NULL;
	}

	void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CTopMenu2Seq), false);
	if (mem != NULL)
		return new (mem) CTopMenu2Seq();
	return NULL;
}

int CAvPlayerSeq::render()
{
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(g_charaDisplayStorage + 0x2c);

	display->beginScene(NULL, NULL, 1);
	wpDisplayFlushStream(reinterpret_cast<unsigned int *>(display));
	cmd->emit(16, 0x00C00000u);

	if (m_videoData != NULL) {
		SceGxmTexture texture;
		sceGxmTextureInitLinear(&texture, m_videoData, SCE_GXM_TEXTURE_FORMAT_YVU420P2_CSC1,
					960u, 544u, 0);
		wpCharaTextureSetMinFilterSafe(&texture, SCE_GXM_TEXTURE_FILTER_LINEAR);
		wpCharaTextureSetMagFilterSafe(&texture, SCE_GXM_TEXTURE_FILTER_LINEAR);
		wpCharaTextureSetUAddrModeSafe(&texture, 2);
		wpCharaTextureSetVAddrModeSafe(&texture, 2);
		cmd->setTexture(0, &texture);
		cmd->emit(64, reinterpret_cast<uint32_t>(s_avPlayerVertexProgram));
		cmd->emit(66, reinterpret_cast<uint32_t>(s_avPlayerFragmentProgram));
		m_quad.emitVertexData(cmd);
	}

	m_fade.draw(cmd);
	display->endScene(1);
	return 0;
}

WpAppSceneBase *wpCreateGuideSeq()
{
	void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CAvPlayerSeq), false);
	if (mem != NULL)
		return new (mem) CAvPlayerSeq();
	return NULL;
}
