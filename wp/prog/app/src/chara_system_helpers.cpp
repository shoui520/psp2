#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

#include "chara.h"
#include "display_buffers_psp2.h"
#include "sh_heap.h"

extern "C" {
int sceKernelAllocMemBlock(const char *name, unsigned int type, unsigned int size, void *opt);
int sceKernelGetMemBlockBase(int uid, void **base);
int sceKernelFreeMemBlock(int uid);
int sceKernelFindMemBlockByAddr(void *addr, unsigned int size);
int sceGxmMapMemory(void *ptr, unsigned int size, unsigned int attrib);
int sceGxmUnmapMemory(void *ptr);
int sceGxmFinish(void *context);
int sceIoOpen(const char *file, int flags, int mode);
int sceIoClose(int fd);
int sceAppMgrAcquireBgmPort();
int sceAppMgrReleaseBgmPort();
int sceAudioOutOpenPort(int portType, int len, int freq, int param);
int sceAudioOutReleasePort(int port);
int sceAudioOutOutput(int port, const void *buf);
}

struct SceCommonDialogConfigParam {
	unsigned int sdkVersion;
	unsigned int language;
	unsigned int enterButtonAssign;
	unsigned char reserved[32];
};

extern "C" int sceAppUtilSystemParamGetInt(unsigned int param, int *value);
extern "C" int sceCommonDialogSetConfigParam(
	const SceCommonDialogConfigParam *param);
extern "C" void *sceClibMemset(void *dst, int value, unsigned int size);
extern "C" int sceSysmoduleLoadModule(unsigned int id);
extern "C" int sceNpInit(const void *config, void *opt);
extern "C" int sceNpTrophyInit(void *opt);
extern "C" int sceNpTrophyTerm(void);
extern "C" int sceNpTrophyCreateContext(int *context, const void *commId,
					const void *commSign, unsigned long long options);

extern unsigned char g_charaDisplayStorage[];

int g_charaOpenedFileHandle;
unsigned int g_charaAudioSampleRate = 48000;
int g_charaAudioPort = -1;

void *wpCharaAllocateAlignedHeap4(unsigned int unused, unsigned int align,
				  unsigned int size)
{
	(void)unused;
	return g_wpHeaps[4].mHeap.allocateAligned(align, size);
}

void wpCharaFreeHeapObject(unsigned int unused, void *ptr)
{
	(void)unused;
	if (ptr != NULL) {
		void *tmp = ptr;
		ShHeap::getMyHeap(tmp)->free(tmp);
	}
}

void *wpCharaAllocateDisplayMemory(unsigned int unused, unsigned int align,
				   unsigned int size)
{
	(void)unused;
	void *base = NULL;
	if (align < 0x100000)
		align = 0x100000;
	unsigned int alignedSize = (align + size - 1) & ~(align - 1);
	int block = sceKernelAllocMemBlock("vdispGraphics", 0xD808060, alignedSize, NULL);
	sceKernelGetMemBlockBase(block, &base);
	sceGxmMapMemory(base, alignedSize, 3);
	return base;
}

int wpCharaFreeDisplayMemory(unsigned int unused, void *addr)
{
	(void)unused;
	int block = sceKernelFindMemBlockByAddr(addr, 0);
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	sceGxmFinish(display->m_context);
	sceGxmUnmapMemory(addr);
	return sceKernelFreeMemBlock(block);
}

int wpCharaOpenFile(unsigned int unused, const char *file)
{
	(void)unused;
	g_charaOpenedFileHandle = sceIoOpen(file, 1, 0);
	return g_charaOpenedFileHandle;
}

int wpCharaCloseFile()
{
	return sceIoClose(g_charaOpenedFileHandle);
}

int wpCharaOpenBgmPort()
{
	sceAppMgrAcquireBgmPort();
	g_charaAudioPort = sceAudioOutOpenPort(1, 0x400, (int)g_charaAudioSampleRate, 1);
	if (g_charaAudioPort >= 0)
		return 0;
	return -1;
}

int wpCharaCloseBgmPort()
{
	sceAppMgrReleaseBgmPort();
	return sceAudioOutReleasePort(g_charaAudioPort);
}

int g_charaAudioMode = 1;

int wpCharaOutputBgm(const void *buf, uint32_t sampleRate, uint16_t channelCount)
{
	if (g_charaAudioPort < 0)
		return 0;
	if (sampleRate != g_charaAudioSampleRate || channelCount != 2) {
		if (sceAudioOutReleasePort(g_charaAudioPort) < 0)
			return -1;
		int portType = (sampleRate != 48000u) ? 1 : 0;
		if (channelCount == 1)
			g_charaAudioMode = 0;
		if (channelCount == 2)
			g_charaAudioMode = 1;
		unsigned int frames = 4096u / channelCount;
		g_charaAudioPort = sceAudioOutOpenPort(
			portType, static_cast<int>(frames >> 1), static_cast<int>(sampleRate),
			g_charaAudioMode);
		g_charaAudioSampleRate = sampleRate;
		printf("SAMPLE RATE CHANGED TO %d\n", static_cast<int>(sampleRate));
	}
	if (sceAudioOutOutput(g_charaAudioPort, buf) >= 0)
		return 0;
	return -1;
}

struct SceScreenShotParamLocal {
	const char *photoTitle;
	const char *gameTitle;
	const char *gameComment;
	void *reserved;
};

extern "C" int sceSysmoduleLoadModule(unsigned int id);
extern "C" int sceScreenShotSetParam(const SceScreenShotParamLocal *param);
extern "C" int sceScreenShotEnable();

extern const char g_charaEmptyScreenshotText[] = "";
extern const char g_charaGameCommentText[] = "Sony Computer Entertainment Inc.";

int wpCharaSetupScreenShot()
{
	sceSysmoduleLoadModule(0x1D);
	SceScreenShotParamLocal param;
	param.reserved = NULL;
	param.photoTitle = g_charaEmptyScreenshotText;
	param.gameTitle = g_charaEmptyScreenshotText;
	param.gameComment = g_charaGameCommentText;
	sceScreenShotSetParam(&param);
	return sceScreenShotEnable();
}

#include <string.h>
#include <stdlib.h>

extern "C" int sceNpActivityInit(unsigned int arg);
extern "C" int sceNpActivityPostStatus(const void *buffer, const void *action, void *option);

int *wpCharaStoreInt(int *out, int value)
{
	*out = value;
	return out;
}

int wpCharaTextIsEmpty(const char *const *text)
{
	return **text == 0;
}

int wpCharaStringOffset512(int *value)
{
	return *value + 512;
}

int wpCharaLoadInt(const int *value)
{
	return *value;
}

int wpCharaParseOctalField(const char **base)
{
	return (int)strtol(*base + 124, NULL, 8);
}

int wpCharaInitNpActivity()
{
	sceSysmoduleLoadModule(0x24);
	return sceNpActivityInit(0);
}

int wpCharaPostActivityStatus(char *buffer, const char *text)
{
	strncpy(buffer, text, 0x400);
	buffer[1024] = 0;
	return sceNpActivityPostStatus(buffer, NULL, NULL);
}

char *wpCharaAdvanceAlignedBuffer(char **base)
{
	char *buffer = *base;
	char first = *buffer;
	if (first == 0)
		return NULL;
	int value = (int)strtol(buffer + 124, NULL, 8) + 511;
	char *result = buffer + (value / 512) * 512 + 512;
	*base = result;
	return result;
}

int g_charaSysStateA;
int g_charaOptionSlotA;
int g_charaOptionSlotB;
int g_charaOptionSlotC;
float g_charaFloatGroupA[5];
float g_charaFloatGroupB[5];
float g_charaFloatGroupC[5];

int wpCharaReadSysStateA()
{
	return g_charaSysStateA;
}

int wpCharaReadOptionSlotA()
{
	return g_charaOptionSlotA;
}

int wpCharaReadOptionSlotB()
{
	return g_charaOptionSlotB;
}

int wpCharaReadOptionSlotC()
{
	return g_charaOptionSlotC;
}

float *wpCharaCopyFloatGroupA(float *result)
{
	result[0] = g_charaFloatGroupA[0];
	result[1] = g_charaFloatGroupA[1];
	result[2] = g_charaFloatGroupA[2];
	result[3] = g_charaFloatGroupA[3];
	result[4] = g_charaFloatGroupA[4];
	return result;
}

float *wpCharaCopyFloatGroupB(float *result)
{
	result[0] = g_charaFloatGroupB[0];
	result[1] = g_charaFloatGroupB[1];
	result[2] = g_charaFloatGroupB[2];
	result[3] = g_charaFloatGroupB[3];
	result[4] = g_charaFloatGroupB[4];
	return result;
}

float *wpCharaCopyFloatGroupC(float *result)
{
	result[0] = g_charaFloatGroupC[0];
	result[1] = g_charaFloatGroupC[1];
	result[2] = g_charaFloatGroupC[2];
	result[3] = g_charaFloatGroupC[3];
	result[4] = g_charaFloatGroupC[4];
	return result;
}

__attribute__((constructor)) unsigned int *wpCharaClearFloatGroups()
{
	unsigned int *groupA = reinterpret_cast<unsigned int *>(g_charaFloatGroupA);
	unsigned int *groupB = reinterpret_cast<unsigned int *>(g_charaFloatGroupB);
	unsigned int *groupC = reinterpret_cast<unsigned int *>(g_charaFloatGroupC);
	groupA[0] = 0;
	groupA[1] = 0;
	groupA[2] = 0;
	groupA[3] = 0;
	groupA[4] = 0;
	groupB[0] = 0;
	groupB[1] = 0;
	groupB[2] = 0;
	groupB[3] = 0;
	groupB[4] = 0;
	groupC[0] = 0;
	groupC[1] = 0;
	groupC[2] = 0;
	groupC[3] = 0;
	groupC[4] = 0;
	return groupA;
}

#include <arm_neon.h>

union CharaNumericConstant {
	unsigned int m_bits;
	float m_value;
};
extern const CharaNumericConstant g_charaEffectVectorSource = { 0x7fffffffu };
float g_charaEffectVector[4];
extern const CharaNumericConstant g_charaEffectVectorSourceB = { 0x7fffffffu };
float g_charaEffectVectorB[4];

__attribute__((constructor)) float *wpCharaInitEffectVector()
{
	float32x4_t value = vdupq_n_f32(g_charaEffectVectorSource.m_value);
	vst1q_f32(g_charaEffectVector, value);
	return g_charaEffectVector;
}

__attribute__((constructor)) float *wpCharaInitEffectVectorB()
{
	float32x4_t value = vdupq_n_f32(g_charaEffectVectorSourceB.m_value);
	vst1q_f32(g_charaEffectVectorB, value);
	return g_charaEffectVectorB;
}

int wpCharaSetupCommonDialog()
{
	SceCommonDialogConfigParam config;
	sceClibMemset(&config, 0, sizeof(config));
	config.language = 0xffffffffu;
	config.enterButtonAssign = 0xffffffffu;
	config.sdkVersion = 0x00996070u;
	sceAppUtilSystemParamGetInt(1, reinterpret_cast<int *>(&config.language));
	sceAppUtilSystemParamGetInt(2,
		reinterpret_cast<int *>(&config.enterButtonAssign));
	return sceCommonDialogSetConfigParam(&config);
}

struct CharaNpCommunicationId {
	char m_data[9];
	char m_terminator;
	unsigned char m_number;
	char m_reserved;
};

int g_charaTrophyContext = -1;
unsigned int g_charaTrophyStateWords[7];
unsigned int g_charaTrophyStatusWords[4];
unsigned char g_charaTrophyDataBuffer[0x49C];

static const CharaNpCommunicationId g_charaTrophyCommunicationId = {
	{ 'N', 'P', 'W', 'R', '0', '2', '1', '7', '4' }, 0, 0, 0
};

static const unsigned char g_charaTrophyCommunicationSignature[160] = {
	0xb9, 0xdd, 0xe1, 0x3b, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x97, 0x2e, 0x16, 0x74,
	0xe0, 0x08, 0x50, 0xd6, 0xae, 0x7f, 0xdd, 0xfc, 0xcf, 0x09, 0xf9, 0x90, 0x62, 0x24, 0x45, 0xd1,
	0x10, 0xb7, 0x10, 0x60, 0xe7, 0x3e, 0x30, 0xcc, 0x8f, 0x2e, 0xe0, 0x50, 0xec, 0x88, 0x02, 0x02,
	0x0a, 0x38, 0x6f, 0xfc, 0x07, 0x0a, 0x64, 0x25, 0xb3, 0x79, 0xd2, 0xf8, 0xd1, 0xf8, 0x30, 0xbc,
	0x3a, 0xef, 0xfe, 0xe8, 0x8b, 0x97, 0x25, 0x6a, 0x8b, 0xc0, 0x82, 0x4a, 0xe9, 0x58, 0x36, 0x4e,
	0xf6, 0x66, 0xc8, 0x2b, 0xdb, 0x7e, 0xb7, 0x7a, 0x4b, 0xae, 0xb8, 0x84, 0xa1, 0xb8, 0x4a, 0x7b,
	0x82, 0xe2, 0xd3, 0x6b, 0x42, 0xce, 0xf7, 0x3a, 0xb2, 0xd8, 0x03, 0xf5, 0x49, 0x9f, 0x8a, 0x37,
	0x99, 0x26, 0xa2, 0x5e, 0x65, 0xcc, 0x27, 0xb3, 0x8b, 0x14, 0xb3, 0xa8, 0x40, 0x10, 0xf0, 0x62,
	0x12, 0xf6, 0x36, 0x6e, 0x63, 0xe4, 0x2b, 0x9b, 0x83, 0x8a, 0x2b, 0x08, 0x2e, 0xb4, 0xe1, 0xea,
	0xde, 0xde, 0xf7, 0xab, 0x63, 0x17, 0xff, 0x78, 0xaa, 0x9e, 0xc9, 0x7c, 0x40, 0xb5, 0x6e, 0x44,
};

int wpCharaTrophyInitialize(CharaTrophyRequestState *state)
{
	if (sceSysmoduleLoadModule(0x25) < 0)
		return 0;
	if (sceNpTrophyInit(NULL) < 0)
		return 0;
	g_charaTrophyContext = -1;
	if (sceNpTrophyCreateContext(&g_charaTrophyContext,
				     &g_charaTrophyCommunicationId,
				     g_charaTrophyCommunicationSignature, 0) < 0) {
		sceNpTrophyTerm();
		return 0;
	}
	g_charaTrophyStateWords[0] = 0;
	g_charaTrophyStateWords[1] = 0;
	g_charaTrophyStateWords[2] = 0;
	g_charaTrophyStateWords[3] = 0;
	g_charaTrophyStateWords[4] = 0;
	g_charaTrophyStateWords[5] = 0;
	g_charaTrophyStateWords[6] = 0;
	memset(g_charaTrophyDataBuffer, 0, 0x49C);
	g_charaTrophyStatusWords[0] = 0;
	g_charaTrophyStatusWords[1] = 0;
	g_charaTrophyStatusWords[2] = 0;
	g_charaTrophyStatusWords[3] = 0;
	state->m_queue.clear();
	return 1;
}

int wpCharaNpInitialize(CharaTrophyRequestState *state)
{
	if (sceSysmoduleLoadModule(0x15) < 0)
		return 0;
	if (sceNpInit(NULL, NULL) < 0)
		return 0;
	wpCharaTrophyInitialize(state);
	return 1;
}
