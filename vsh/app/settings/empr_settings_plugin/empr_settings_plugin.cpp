/*
 * EMPR settings plugin — TOOL-only USB mass storage / MagicGate video export
 * (0x8104e48c..0x81051a20 TOOL).
 */
#if FW_TYPE_TOOL

#include "empr_settings_plugin.h"
#include "../common/storage_util.h"
#include <std/stdlib.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/string>
#include <plugin.h>
#include <framework.h>
#include <job/job.h>
#include <thread/thread.h>
#include <common/shared_ptr.h>
#include <common/encoded_string.h>
#include <widget/w_button.h>
#include <widget/w_progress_bar.h>
#include <widget/w_text.h>
#include <ui_manager.h>
#include <element.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <kernel/iofilemgr.h>
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include <rtc.h>
#include <shell_util.h>
#include <driver/udcd_user.h>
#include <vshbridge.h>
#include <driver/mgvideo.h>
#include <libc/include/fios2/fios2_api.h>
#include <vsh/app/videoplayer/utility/video_export/video_export_internal.h>

extern "C" {
#include <driver/mtpif.h>
#include <fat_format_internal.h>
int sceUsbstorVStorSetDeviceInfo(const char *product, const char *revision);
int sceUsbstorVStorSetImgFilePath(const char *path);
int sceUsbstorVStorStart(int type);
int sceUsbstorVStorStop(void);
void sceFiosOpDelete(SceFiosOp op);
SceInt32 SceVideoExportEmpr_8493BF31(const VideoExportEmprInput *pInput,
				     VideoExportEmprOutput *pOutput);
}

#define EMPR_TEMPLATE_PROGRESS         0x87261476u
#define EMPR_WIDGET_PROGRESSBAR        0x0B3E885Au
#define EMPR_WIDGET_PROGRESS_TEXT      0x15D4FD70u
#define EMPR_WIDGET_STATUS_TEXT        0xFA3688ABu
#define EMPR_SOUND_BUTTON_CANCEL       0xC17D7980u

#define EMPR_ERROR_INVALID_ARG         ((SceInt32)0x80100801)
#define EMPR_RESERVE_MIN_BYTES         0x2000000LL
#define EMPR_BYTES_TO_GB               (1.0f / (1024.0f * 1024.0f * 1024.0f))

#define EMPR_SHELL_LOCK_PS_AND_USB     0x11

struct EmprPartitionInfo {
	SceInt64 size;
	SceInt64 remain;
	SceUInt8 hasSpace;
	SceUInt8 reserved[7];
};

struct EmprPartitionRatios {
	float ratio[3];

	EmprPartitionRatios()
	{
		ratio[0] = 0.3f;
		ratio[1] = 0.6f;
		ratio[2] = 0.9f;
	}

	~EmprPartitionRatios()
	{
	}
};

struct EmprFormatContext {
	float ratio[3];
	paf::job::JobQueue *jobQueue;
};

struct EmprMscContext {
	paf::Plugin *plugin;
	paf::ui::Widget *rootWidget;
	paf::ui::ProgressBar *progressBar;
	float progressValue;
	paf::ui::Text *progressText;
	paf::ui::Text *statusText;
};

struct EmprCreateContext {
	paf::Plugin *plugin;
	paf::ui::Widget *rootWidget;
	paf::ui::ProgressBar *progressBar;
	paf::ui::Text *progressText;
	SceInt64 partitionSize;
};

struct EmprDeleteContext {
	paf::Plugin *plugin;
	paf::ui::Widget *rootWidget;
	paf::ui::ProgressBar *progressBar;
	paf::ui::Text *progressText;
};

static EmprPartitionRatios s_partitionRatios;
static EmprPartitionInfo *s_partitionInfos = NULL;
static char s_imgFilePath[0x80] = "ux0:/umass/fat.img";
static SceInt32 s_waitTicks = 10;
static Locale s_savedCommonLocale = (Locale)-1;
static SceUInt8 s_useAppUtil = 0;
static char s_mediaIdHex[0x21];
static SceInt32 s_productId = 0;

static EmprMscContext s_mscCtx;
static SceInt32 s_cancelRequested = 0;
static SceInt32 s_waitCounter = 0;
static SceInt32 s_renderState = 0;
static SceInt32 s_mscState = 0;
static paf::job::JobQueue *s_renderJobQueue = NULL;
static bool s_renderStopped = true;
static paf::job::JobQueue *s_mscJobQueue = NULL;

static EmprCreateContext s_createCtx;
static EmprDeleteContext s_deleteCtx;

static SceUInt32 *s_formatTotalPtr = NULL;
static SceUInt32 *s_formatWrittenPtr = NULL;
static SceUInt32 s_truncateStep = 0;
static SceInt32 s_formatPhase = 0;

struct EmprEncodedString {
	paf::common::EncodedString str;

	EmprEncodedString(const char *s)
	{
		ScePafMisc_C11CB5E4(&str, s, 1);
	}

	~EmprEncodedString()
	{
		ScePafMisc_B45A7521(&str);
	}

	const char *c_str()
	{
		return ScePafMisc_A7C6AF5C(&str);
	}

	const wchar_t *w_str()
	{
		return ScePafMisc_53948F03(&str);
	}
};

static SceInt32 emprExportCancelCb(void *)
{
	return 0;
}

static void emprExportDummyProgressCb(void *, SceInt32, ...)
{
}

static void emprNotAllowedDialogCb(SceInt32 dialogId, SceInt32, void *)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
	UIManager::backToPage(NULL, false);
}

static void emprBackToMainDialogCb(SceInt32 dialogId, SceInt32, void *)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
	UIManager::backToPage("empr_settings", false);
}

static void emprCreateErrorDialogCb(SceInt32 dialogId, SceInt32, void *)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
	UIManager::backToPage("empr_settings", false);
}

static void emprDeleteErrorDialogCb(SceInt32 dialogId, SceInt32, void *)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
	UIManager::backToPage("empr_settings", false);
}

SceInt32 emprCalcPartitionSizes(const float *ratios, EmprPartitionInfo **outInfos, SceInt32 count)
{
	if (count != 3)
		return -3;

	SceUInt64 maxSize = 0;
	SceUInt64 freeSize = 0;
	if (vshGetVolumeSize("ux0:", &maxSize, &freeSize) != 0)
		return -1;

	SceUInt64 used = maxSize - freeSize;
	EmprPartitionInfo *infos = *outInfos;
	for (SceInt32 i = 0; i < 3; i++) {
		SceUInt64 need = (SceUInt64)((float)used + (float)maxSize * ratios[i]);
		if (maxSize - EMPR_RESERVE_MIN_BYTES >= need) {
			infos[i].remain = (SceInt64)(maxSize - EMPR_RESERVE_MIN_BYTES - need);
			infos[i].hasSpace = 1;
		} else {
			infos[i].remain = 0;
			infos[i].hasSpace = 0;
		}
		infos[i].size = (SceInt64)((float)maxSize * ratios[i]);
	}
	return 0;
}

SceInt32 emprRemoveImageFile(void)
{
	sceIoRemove(s_imgFilePath);
	return 0;
}

SceBool emprImageFileExists(void)
{
	SceIoStat stat;
	return sceIoGetstat(s_imgFilePath, &stat) == 0;
}

SceInt32 emprTruncateImageFile(SceOff size)
{
	SceIoStat stat;
	s_truncateStep = 0;
	if (sceIoGetstat("ux0:/umass", &stat) != 0) {
		if (sceIoMkdir("ux0:/umass", 06) != 0)
			return -1;
	}

	SceUID fd = sceIoOpen(s_imgFilePath, SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC, 0606);
	if (fd < 0)
		return -1;

	SceIoStat chstat;
	sce_paf_memset(&chstat, 0, sizeof(chstat));
	chstat.st_size = size;
	if (sceIoChstatByFd(fd, &chstat, SCE_CST_SIZE) < 0)
		return -1;

	sceIoClose(fd);

	SceFiosOpAttr attr;
	sce_paf_memset(&attr, 0, sizeof(attr));
	SceFiosOp op = 0;
	for (SceInt32 i = 1; i <= 10; i++) {
		SceFiosSize curLen = (SceFiosSize)((float)size * ((float)i / 10.0f));
		op = (SceFiosOp)sceFiosFileTruncateSync(&attr, s_imgFilePath, curLen);
		if (op < 0)
			return -1;
		s_truncateStep++;
	}
	s_truncateStep++;
	sceFiosOpDelete(op);
	return 0;
}

class EmprFormatWorker : public paf::job::JobItem {
public:
	EmprFormatWorker(SceInt64 size)
		: paf::job::JobItem("EmprFormatWorker", NULL)
		, m_size(size)
	{
	}

	virtual ~EmprFormatWorker()
	{
	}

	virtual SceInt32 Run()
	{
		emprTruncateImageFile(m_size);
		s_formatPhase = 1;

		SceDateTime time;
		SceInt32 ret = sceRtcGetCurrentClockLocalTime(&time);
		if (ret < 0)
			return ret;

		unsigned int fatTime = appmgrPackFatDateTime(&time);
		void *buf = sce_paf_memalign(0x1000, 0x40000);
		if (buf != NULL) {
			AppmgrFatFormatArguments args;
			args.volumeSize = 0;
			args.deviceName = s_imgFilePath;
			args.buffer = buf;
			args.bufferSize = 0x40000;
			args.clusterSize = 0x8000;
			args.initialImageSize = 0;
			args.writtenDataSize = 0;
			args.serial = fatTime;
			args.volumeLabel = NULL;
			args.phase = 0;
			args.type = 3;
			s_formatTotalPtr = &args.initialImageSize;
			s_formatWrittenPtr = &args.writtenDataSize;
			if (FatFormat(&args) >= 0)
				sceIoSync(args.deviceName, 0);
			sce_paf_free(buf);
		}
		return 0;
	}

	virtual void Finish(SceInt32)
	{
		s_formatPhase = 2;
	}

private:
	SceInt64 m_size;
};

SceInt32 emprStartFormatJob(EmprFormatContext *ctx, SceInt64 size)
{
	s_formatPhase = 0;
	paf::job::JobQueue::Option opt;
	opt.priority = 0x10000100;
	opt.stackSize = 0x4000;
	opt.numThreads = 1;
	ctx->jobQueue = new paf::job::JobQueue("SceEmprFormatJob", &opt);

	paf::common::SharedPtr<paf::job::JobItem> job(new EmprFormatWorker(size));
	ctx->jobQueue->Enqueue(job);
	return 0;
}

SceInt32 emprGetFormatProgress(float *outProgress)
{
	float progress = (float)((double)(float)s_truncateStep * 50.0 / 10.0);
	*outProgress = progress;
	if (s_formatTotalPtr != NULL && s_formatWrittenPtr != NULL) {
		progress = (float)((double)progress +
				   (double)(float)(*s_formatWrittenPtr) * 50.0 /
				   (double)(float)(*s_formatTotalPtr));
		*outProgress = progress;
	}
	if (s_formatPhase == 2)
		*outProgress = 100.0f;
	return 0;
}

void emprUpdateMediaIdPath(void)
{
	int handle = SceMgVideo_C62CA5A7(0, 0, 0);
	MgVideoFileGroupInfo info[4];
	SceMgVideo_18D553EB(handle, info, sizeof(info));

	char hex[0x21];
	sce_paf_memset(hex, 0, sizeof(hex));
	const SceUInt8 *raw = (const SceUInt8 *)info;
	for (int i = 0; i < 16; i++) {
		SceUInt8 hi = raw[i] >> 4;
		SceUInt8 lo = raw[i] & 0xF;
		hex[i * 2] = (char)(hi <= 9 ? hi + '0' : hi + '7');
		hex[i * 2 + 1] = (char)(lo <= 9 ? lo + '0' : lo + '7');
	}
	SceMgVideo_D6EE7B53(handle);

	sce_paf_snprintf(s_imgFilePath, sizeof(s_imgFilePath), "ux0:/umass/%s.img", hex);
	sce_paf_snprintf(s_mediaIdHex, sizeof(s_mediaIdHex), "%s", hex);
}

static void emprCancelButtonCb(int, paf::ui::Handler *, paf::ui::Event *, void *)
{
	s_cancelRequested = 1;
}

static void emprShellEventCb(int, int, int, void *)
{
	EmprEncodedString enc("Connect this system to a PC or a PS3\xe2\x84\xa2 system using a USB cable");
	paf::wstring text(enc.w_str());
	s_mscCtx.statusText->SetString(text);
	sceShellUtilRegisterEventHandler(NULL, NULL);
}

static void emprExportProgressCb(void *, SceInt32 progress, ...)
{
	s_renderState = 5;
	s_mscCtx.progressValue = (float)(SceUInt32)progress;
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
}

class EmprTuRenderingJob : public paf::job::JobItem {
public:
	EmprTuRenderingJob(EmprMscContext *ctx)
		: paf::job::JobItem("TuRenderingJob", NULL)
		, m_ctx(ctx)
	{
		if (s_renderState != 7)
			s_renderState = 0;
	}

	virtual ~EmprTuRenderingJob()
	{
	}

	virtual SceInt32 Run()
	{
		do {
			paf::thread::Sleep(100);
		} while (s_renderState == 0);
		return 0;
	}

	virtual void Finish(SceInt32)
	{
		if (s_renderState > 4) {
			if (s_renderState <= 5)
				s_mscCtx.progressBar->SetValue(s_mscCtx.progressValue, true, paf::ui::ProgressBar::BAR_FORE);
		} else if (s_renderState > 3) {
			s_mscCtx.progressBar->Show(0xff, NULL, NULL, 0.0f);
		}

		if (s_renderState == 7) {
			s_renderStopped = true;
			s_mscCtx.progressBar->DestroyWidget();
			s_mscCtx.progressBar = NULL;
		} else {
			paf::job::JobQueue::Option opt;
			opt.priority = 0x10000100;
			opt.stackSize = 0x4000;
			opt.numThreads = 1;
			if (s_renderJobQueue == NULL)
				s_renderJobQueue = new paf::job::JobQueue("SceEmprTuRenderingJob", &opt);

			paf::common::SharedPtr<paf::job::JobItem> job(new EmprTuRenderingJob(&s_mscCtx));
			s_renderJobQueue->Enqueue(job);
			s_renderStopped = false;
		}
	}

private:
	EmprMscContext *m_ctx;
};

void emprStartRenderJob(EmprMscContext *ctx)
{
	if (s_renderState == 7)
		return;

	paf::job::JobQueue::Option opt;
	opt.priority = 0x10000100;
	opt.stackSize = 0x4000;
	opt.numThreads = 1;
	if (s_renderJobQueue == NULL)
		s_renderJobQueue = new paf::job::JobQueue("SceEmprTuRenderingJob", &opt);

	paf::common::SharedPtr<paf::job::JobItem> job(new EmprTuRenderingJob(ctx));
	s_renderJobQueue->Enqueue(job);
	s_renderStopped = false;
}

class EmprConnectionStateJob : public paf::job::JobItem {
public:
	EmprConnectionStateJob(EmprMscContext *ctx)
		: paf::job::JobItem("EmprConnectionState", NULL)
		, m_state(0)
		, m_ctx(ctx)
	{
	}

	virtual ~EmprConnectionStateJob()
	{
	}

	SceInt32 HandleWaitConnect()
	{
		if (s_cancelRequested == 1) {
			s_mscState = 4;
			s_waitCounter = 0;
			return -2;
		}
		UdcdUserDeviceState state;
		sceUdcdGetDeviceState(&state);
		if (state.activation == SCE_UDCD_STATUS_ACTIVATED) {
			if (s_waitTicks == s_waitCounter) {
				EmprEncodedString enc("Please wait...");
				paf::wstring str(enc.w_str());
				m_ctx->statusText->SetString(str);
				s_mscState = 1;
				s_waitCounter = 0;
			} else {
				s_waitCounter++;
			}
		} else {
			s_waitCounter = 0;
		}
		return 0;
	}

	SceInt32 HandleConnecting()
	{
		if (s_cancelRequested == 1) {
			s_mscState = 4;
			s_waitCounter = 0;
			return -2;
		}
		UdcdUserDeviceState state;
		sceUdcdGetDeviceState(&state);
		if (state.connection == SCE_UDCD_STATUS_CONNECTION_ESTABLISHED) {
			char prodBuf[0x20];
			if (s_productId == 0)
				sce_paf_snprintf(prodBuf, sizeof(prodBuf), "%s", "\"PS Vita\" MC");
			else if (s_productId == 1)
				sce_paf_snprintf(prodBuf, sizeof(prodBuf), "%s", "\"PSP\" MC");
			else
				sce_paf_snprintf(prodBuf, sizeof(prodBuf), "%s", "\"PSP\" SS");

			char msgBuf[0x200];
			sce_paf_snprintf(msgBuf, sizeof(msgBuf),
					 "USB Mode(product id:[%s] wait:[%2.2f sec]) \n img[%s]",
					 prodBuf,
					 (double)((float)(100 * s_waitTicks) / 1000.0f),
					 s_imgFilePath);
			EmprEncodedString enc(msgBuf);
			paf::wstring str(enc.w_str());
			m_ctx->statusText->SetString(str);
			s_mscState = 2;
		}
		return 0;
	}

	SceInt32 HandleConnected()
	{
		if (s_cancelRequested == 1) {
			UIManager::hideFooter();
			m_ctx->statusText->Hide(0xff, NULL, NULL, 0.0f);
			m_ctx->progressBar->Show(0xff, NULL, NULL, 0.0f);
			s_mscState = 3;
			s_waitCounter = 0;
			sceUsbstorVStorStop();
		}
		UdcdUserDeviceState state;
		sceUdcdGetDeviceState(&state);
		if (state.activation == SCE_UDCD_STATUS_ACTIVATED) {
			s_waitCounter = 0;
		} else if (s_waitTicks == s_waitCounter) {
			sceUsbstorVStorStop();
			UIManager::hideFooter();
			m_ctx->statusText->Hide(0xff, NULL, NULL, 0.0f);
			s_waitCounter = 0;
			s_renderState = 4;
			s_mscState = 3;
		} else {
			s_waitCounter++;
		}
		return 0;
	}

	SceInt32 HandleBuildDatabase()
	{
		int status = 0;
		SceUID modId = sceKernelLoadStartModule("vs0:sys/external/libSceVideoExport.suprx",
							0, NULL, 0, NULL, &status);

		VideoExportEmprOutput outParam;
		VideoExportEmprInput inParam;
		sce_paf_memset(&outParam, 0, sizeof(outParam));
		sce_paf_memset(inParam.reservedTail, 0, sizeof(inParam.reservedTail));
		sce_paf_memset(inParam.reserved, 0, sizeof(inParam.reserved));
		sce_paf_strncpy(inParam.path, "empr0:", sce_paf_strlen("empr0:"));
		inParam.mode = 1;
		inParam.workMemorySize = 0x10000;
		inParam.workMemory = sce_paf_malloc(0x10000);
		inParam.progressFunc = emprExportProgressCb;
		inParam.cancelFunc = emprExportCancelCb;

		SceVideoExportEmpr_8493BF31(&inParam, &outParam);
		if (modId >= 0)
			sceKernelStopUnloadModule(modId, 0, NULL, 0, NULL, &status);

		m_ctx->progressBar->SetValueAsync((SceInt32)100, true, paf::ui::ProgressBar::BAR_FORE);
		paf::thread::Sleep(100);
		s_mscState = 4;
		return status;
	}

	SceInt32 RunStateMachine()
	{
		SceInt32 res = 0;
		bool running = true;
		while (running) {
			paf::thread::Sleep(100);
			SceInt32 state = s_mscState;
			sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND |
					   SCE_KERNEL_POWER_TICK_DISABLE_OLED_OFF);
			switch (state) {
			case 0:
				res = HandleWaitConnect();
				break;
			case 1:
				res = HandleConnecting();
				break;
			case 2:
				res = HandleConnected();
				break;
			case 3:
				res = HandleBuildDatabase();
				break;
			case 4:
				running = false;
				break;
			default:
				break;
			}
			if (res != 0)
				break;
		}
		sceShellUtilUnlock(EMPR_SHELL_LOCK_PS_AND_USB);
		sceUsbstorVStorStop();
		sceMtpIfStartDriver(1);
		s_renderState = 7;
		while (!s_renderStopped)
			paf::thread::Sleep(100);
		if (s_renderJobQueue != NULL) {
			delete s_renderJobQueue;
			s_renderJobQueue = NULL;
		}
		return res;
	}

	virtual SceInt32 Run()
	{
		return RunStateMachine();
	}

	virtual void Finish(SceInt32 result)
	{
		if (result == 0) {
			paf::thread::Sleep(1000);
			UIManager::backToPage("empr_settings", false);
		} else if (result == -2) {
			s_cancelRequested = 0;
			UIManager::backToPage("empr_settings", false);
		} else {
			SceCommonGuiDialog_6CE14F66(m_ctx->plugin, paf::wstring(),
						    paf::wstring(L"An error occurred "),
						    &SceCommonGuiDialog_AF75CA6D,
						    emprBackToMainDialogCb, NULL);
		}
		s_mscState = 0;
		s_cancelRequested = 0;
	}

private:
	SceInt32 m_state;
	EmprMscContext *m_ctx;
};

void emprStartUsbJob(EmprMscContext *ctx)
{
	if (s_productId == 0)
		sceUsbstorVStorSetDeviceInfo("\"PS Vita\" MC", "1.00");
	else if (s_productId == 1)
		sceUsbstorVStorSetDeviceInfo("\"PSP\" MC", "1.00");
	else
		sceUsbstorVStorSetDeviceInfo("\"PSP\" SS", "1.00");

	sceUsbstorVStorSetImgFilePath(s_imgFilePath);
	sceUsbstorVStorStart(0);
	s_mscState = 0;
	s_cancelRequested = 0;
	s_waitCounter = 0;

	if (s_mscJobQueue == NULL) {
		paf::job::JobQueue::Option opt;
		opt.priority = 0x10000100;
		opt.stackSize = 0x8000;
		opt.numThreads = 1;
		s_mscJobQueue = new paf::job::JobQueue("SceEmprFormatJob", &opt);
	}

	paf::common::SharedPtr<paf::job::JobItem> job(new EmprConnectionStateJob(ctx));
	s_mscJobQueue->Enqueue(job);
}

void emprStartMscPage(paf::ui::Widget *widget)
{
	paf::Plugin *plugin = paf::Plugin::Find("empr_settings_plugin");
	s_mscCtx.plugin = plugin;
	s_mscCtx.rootWidget = widget;

	plugin->TemplateOpen(widget, paf::IDParam(EMPR_TEMPLATE_PROGRESS),
			     paf::Plugin::TemplateOpenParam());

	paf::ui::Widget *barWidget = widget->FindChild(paf::IDParam(EMPR_WIDGET_PROGRESSBAR), 0);
	s_mscCtx.progressBar = (barWidget != NULL && barWidget->IsInherit(paf::ui::ProgressBar::TypeName()))
		? static_cast<paf::ui::ProgressBar *>(widget->FindChild(paf::IDParam(EMPR_WIDGET_PROGRESSBAR), 0))
		: NULL;

	paf::ui::Widget *progText = widget->FindChild(paf::IDParam(EMPR_WIDGET_PROGRESS_TEXT), 0);
	s_mscCtx.progressText = (progText != NULL && progText->IsInherit(paf::ui::Text::TypeName()))
		? static_cast<paf::ui::Text *>(widget->FindChild(paf::IDParam(EMPR_WIDGET_PROGRESS_TEXT), 0))
		: NULL;

	paf::ui::Widget *statText = widget->FindChild(paf::IDParam(EMPR_WIDGET_STATUS_TEXT), 0);
	s_mscCtx.statusText = (statText != NULL && statText->IsInherit(paf::ui::Text::TypeName()))
		? static_cast<paf::ui::Text *>(widget->FindChild(paf::IDParam(EMPR_WIDGET_STATUS_TEXT), 0))
		: NULL;

	{
		EmprEncodedString enc("Building database...");
		paf::wstring str(enc.w_str());
		s_mscCtx.progressText->SetString(str);
	}

	s_mscCtx.progressBar->Hide(0xff, NULL, NULL, 0.0f);
	s_mscCtx.progressValue = 0.0f;
	sceMtpIfStopDriver(1);
	s_renderState = 0;
	sceShellUtilRegisterEventHandler(emprShellEventCb, NULL);
	sceShellUtilLock(EMPR_SHELL_LOCK_PS_AND_USB);
	emprStartUsbJob(&s_mscCtx);
	emprStartRenderJob(&s_mscCtx);
}

class EmprCreatePartitionJob : public paf::job::JobItem {
public:
	EmprCreatePartitionJob(EmprCreateContext *ctx)
		: paf::job::JobItem("EmprProgressBarBase", NULL)
		, m_ctx(ctx)
	{
	}

	virtual ~EmprCreatePartitionJob()
	{
	}

	SceInt32 DoCreate()
	{
		if (s_useAppUtil == 0) {
			EmprFormatContext fmtCtx;
			fmtCtx.ratio[0] = 0.3f;
			fmtCtx.ratio[1] = 0.6f;
			fmtCtx.ratio[2] = 0.9f;
			emprStartFormatJob(&fmtCtx, m_ctx->partitionSize);
			float progress;
			do {
				paf::thread::Sleep(100);
				emprGetFormatProgress(&progress);
				m_ctx->progressBar->SetValueAsync(progress, true, paf::ui::ProgressBar::BAR_FORE);
			} while (progress != 100.0f);
			m_ctx->progressBar->SetValueAsync((SceInt32)100, true, paf::ui::ProgressBar::BAR_FORE);
		}
		return 0;
	}

	virtual SceInt32 Run()
	{
		return DoCreate();
	}

	virtual void Finish(SceInt32 result)
	{
		if (result == 0) {
			paf::thread::Sleep(1000);
			UIManager::backToPage("empr_settings", false);
		} else {
			SceCommonGuiDialog_6CE14F66(m_ctx->plugin, paf::wstring(),
						    paf::wstring(L"An error occurred (xxxxxxxx)"),
						    &SceCommonGuiDialog_AF75CA6D,
						    emprCreateErrorDialogCb, NULL);
		}
	}

private:
	EmprCreateContext *m_ctx;
};

void emprEnqueueCreateJob(EmprCreateContext *ctx)
{
	paf::common::SharedPtr<paf::job::JobItem> job(new EmprCreatePartitionJob(ctx));
	paf::job::JobQueue::default_queue->Enqueue(job);
}

static void emprCreateConfirmCb(SceInt32 dialogId, SceInt32 buttonId, void *)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
	if (buttonId == 3)
		UIManager::backToPage("empr_settings", false);
	else
		emprEnqueueCreateJob(&s_createCtx);
}

void emprCreatePartitionPage(paf::ui::Widget *widget, SceInt64 size)
{
	paf::Plugin *plugin = paf::Plugin::Find("empr_settings_plugin");
	s_createCtx.plugin = plugin;
	s_createCtx.rootWidget = widget;

	plugin->TemplateOpen(widget, paf::IDParam(EMPR_TEMPLATE_PROGRESS),
			     paf::Plugin::TemplateOpenParam());

	paf::ui::Widget *barWidget = widget->FindChild(paf::IDParam(EMPR_WIDGET_PROGRESSBAR), 0);
	s_createCtx.progressBar = (barWidget != NULL && barWidget->IsInherit(paf::ui::ProgressBar::TypeName()))
		? static_cast<paf::ui::ProgressBar *>(widget->FindChild(paf::IDParam(EMPR_WIDGET_PROGRESSBAR), 0))
		: NULL;

	paf::ui::Widget *progText = widget->FindChild(paf::IDParam(EMPR_WIDGET_PROGRESS_TEXT), 0);
	s_createCtx.progressText = (progText != NULL && progText->IsInherit(paf::ui::Text::TypeName()))
		? static_cast<paf::ui::Text *>(widget->FindChild(paf::IDParam(EMPR_WIDGET_PROGRESS_TEXT), 0))
		: NULL;

	{
		EmprEncodedString enc("Creating ...");
		paf::wstring str(enc.w_str());
		s_createCtx.progressText->SetString(str);
	}

	s_createCtx.partitionSize = size;
	paf::wstring msg(L"Are you sure you want to continue?");
	paf::wstring title;
	SceCommonGuiDialog_6CE14F66(s_createCtx.plugin, title, msg,
				    &SceCommonGuiDialog_92752DE2,
				    emprCreateConfirmCb, NULL);
}

class EmprDeletePartitionJob : public paf::job::JobItem {
public:
	EmprDeletePartitionJob(EmprDeleteContext *ctx)
		: paf::job::JobItem("EmprProgressBarBase", NULL)
		, m_ctx(ctx)
	{
	}

	virtual ~EmprDeletePartitionJob()
	{
	}

	SceInt32 DoDelete()
	{
		int status = 0;
		if (s_useAppUtil == 0)
			emprRemoveImageFile();

		SceUID modId = sceKernelLoadStartModule("vs0:sys/external/libSceVideoExport.suprx",
							0, NULL, 0, NULL, &status);

		VideoExportEmprOutput outParam;
		VideoExportEmprInput inParam;
		sce_paf_memset(&outParam, 0, sizeof(outParam));
		sce_paf_memset(inParam.reservedTail, 0, sizeof(inParam.reservedTail));
		sce_paf_memset(inParam.reserved, 0, sizeof(inParam.reserved));
		sce_paf_strncpy(inParam.path, "empr0:", sce_paf_strlen("empr0:"));
		inParam.mode = 1;
		inParam.workMemorySize = 0x10000;
		inParam.workMemory = sce_paf_malloc(0x10000);
		inParam.progressFunc = emprExportDummyProgressCb;
		inParam.cancelFunc = emprExportCancelCb;

		SceVideoExportEmpr_8493BF31(&inParam, &outParam);
		if (modId >= 0)
			sceKernelStopUnloadModule(modId, 0, NULL, 0, NULL, &status);
		return status;
	}

	virtual SceInt32 Run()
	{
		return DoDelete();
	}

	virtual void Finish(SceInt32 result)
	{
		if (result == 0) {
			paf::thread::Sleep(1000);
			UIManager::backToPage("empr_settings", false);
		} else {
			SceCommonGuiDialog_6CE14F66(m_ctx->plugin, paf::wstring(),
						    paf::wstring(L"An error occurred "),
						    &SceCommonGuiDialog_AF75CA6D,
						    emprDeleteErrorDialogCb, NULL);
		}
	}

private:
	EmprDeleteContext *m_ctx;
};

void emprEnqueueDeleteJob(EmprDeleteContext *ctx)
{
	paf::common::SharedPtr<paf::job::JobItem> job(new EmprDeletePartitionJob(ctx));
	paf::job::JobQueue::default_queue->Enqueue(job);
}

static void emprDeleteConfirmCb(SceInt32 dialogId, SceInt32 buttonId, void *)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
	if (buttonId == 3)
		UIManager::backToPage("empr_settings", false);
	else
		emprEnqueueDeleteJob(&s_deleteCtx);
}

void emprDeletePartitionPage(paf::ui::Widget *widget)
{
	paf::Plugin *plugin = paf::Plugin::Find("empr_settings_plugin");
	paf::Plugin *plugin2 = paf::Plugin::Find("empr_settings_plugin");
	s_deleteCtx.plugin = plugin2;
	s_deleteCtx.rootWidget = widget;

	plugin2->TemplateOpen(widget, paf::IDParam(EMPR_TEMPLATE_PROGRESS),
			      paf::Plugin::TemplateOpenParam());

	paf::ui::Widget *barWidget = widget->FindChild(paf::IDParam(EMPR_WIDGET_PROGRESSBAR), 0);
	s_deleteCtx.progressBar = (barWidget != NULL && barWidget->IsInherit(paf::ui::ProgressBar::TypeName()))
		? static_cast<paf::ui::ProgressBar *>(widget->FindChild(paf::IDParam(EMPR_WIDGET_PROGRESSBAR), 0))
		: NULL;

	paf::ui::Widget *progText = widget->FindChild(paf::IDParam(EMPR_WIDGET_PROGRESS_TEXT), 0);
	s_deleteCtx.progressText = (progText != NULL && progText->IsInherit(paf::ui::Text::TypeName()))
		? static_cast<paf::ui::Text *>(widget->FindChild(paf::IDParam(EMPR_WIDGET_PROGRESS_TEXT), 0))
		: NULL;

	{
		EmprEncodedString enc("Deleting..");
		paf::wstring str(enc.w_str());
		s_deleteCtx.progressText->SetString(str);
	}

	paf::wstring msg(L"If you delete this reserved area, all recorded video contents will be deleted. Are you sure you want to delete?");
	paf::wstring title;
	SceCommonGuiDialog_6CE14F66(plugin, title, msg,
				    &SceCommonGuiDialog_92752DE2,
				    emprDeleteConfirmCb, NULL);
}

static void onEmprPageInit(const char *pageId, SceInt32 flags, paf::ui::Scene *)
{
	if (sce_paf_strcmp(pageId, "create_partition_low") == 0 ||
	    sce_paf_strcmp(pageId, "create_partition_middle") == 0 ||
	    sce_paf_strcmp(pageId, "create_partition_high") == 0) {
		UIManager::hideBackButton();
	}
	if (sce_paf_strcmp(pageId, "delete_partition") == 0)
		UIManager::hideBackButton();
	if (sce_paf_strcmp(pageId, "start_msc") == 0)
		UIManager::hideBackButton();

	if (sce_paf_strcmp(pageId, "empr_settings") == 0 && flags == 0) {
		if (vshSblQafMgrIsAllowLoadMagicGate() == 1) {
			emprUpdateMediaIdPath();
		} else {
			paf::Plugin *plugin = paf::Plugin::Find("empr_settings_plugin");
			paf::wstring msg(L"This function is not allowed on this device.");
			paf::wstring title;
			SceCommonGuiDialog_6CE14F66(plugin, title, msg,
						    &SceCommonGuiDialog_AF75CA6D,
						    emprNotAllowedDialogCb, NULL);
		}
	}
}

static void onEmprPageActivate(const char *pageId, SceInt32 flags, paf::ui::Scene *)
{
	if (sce_paf_strcmp(pageId, "empr_settings") == 0 && flags == 1) {
		UIManager::reloadElement("id_delete_partition", false);
		UIManager::reloadElement("id_create_partition", false);
		UIManager::reloadElement("id_start_msc", false);
	}
}

static SceInt32 onEmprPreCreate(const char *elementId, bool *visible)
{
	*visible = true;
	if (sce_paf_strcmp(elementId, "id_delete_partition") == 0 && !emprImageFileExists()) {
		*visible = false;
	} else if (sce_paf_strcmp(elementId, "id_start_msc") == 0 && !emprImageFileExists()) {
		*visible = false;
	} else if (sce_paf_strcmp(elementId, "id_create_partition") == 0 && emprImageFileExists()) {
		*visible = false;
	}

	if (sce_paf_strcmp(elementId, "id_useapputil") == 0)
		*visible = false;

	return 0;
}

static void formatPartitionTitle(const EmprPartitionInfo &info, char *buf, SceSize bufSize)
{
	sce_paf_snprintf(buf, bufSize, "%d GByte", info.size);
	float sizeGb = (float)info.size * EMPR_BYTES_TO_GB;
	if (info.hasSpace == 1) {
		float remainGb = (float)info.remain * EMPR_BYTES_TO_GB;
		sce_paf_snprintf(buf, bufSize, "%2.1f GByte (remain %2.1f GByte)",
				 (double)sizeGb, (double)remainGb);
	} else {
		sce_paf_snprintf(buf, bufSize, "%2.1f GByte (not enough space)",
				 (double)sizeGb);
	}
}

static SceInt32 onEmprGetValue(const char *elementId, Element *element)
{
	if (s_partitionInfos == NULL)
		s_partitionInfos = (EmprPartitionInfo *)sce_paf_malloc(sizeof(EmprPartitionInfo) * 3);
	emprCalcPartitionSizes(s_partitionRatios.ratio, &s_partitionInfos, 3);

	if (sce_paf_strcmp(elementId, "id_create_partition_low") == 0) {
		char buf[0x100] = "";
		if (s_useAppUtil != 1)
			formatPartitionTitle(s_partitionInfos[0], buf, sizeof(buf));
		EmprEncodedString enc(buf);
		SceAppSettings_5FD4997E(element, "title", enc.c_str());
	}
	if (sce_paf_strcmp(elementId, "id_create_partition_middle") == 0) {
		char buf[0x100] = "";
		if (s_useAppUtil != 1)
			formatPartitionTitle(s_partitionInfos[1], buf, sizeof(buf));
		EmprEncodedString enc(buf);
		SceAppSettings_5FD4997E(element, "title", enc.c_str());
	}
	if (sce_paf_strcmp(elementId, "id_create_partition_high") == 0) {
		char buf[0x100] = "";
		if (s_useAppUtil != 1)
			formatPartitionTitle(s_partitionInfos[2], buf, sizeof(buf));
		EmprEncodedString enc(buf);
		SceAppSettings_5FD4997E(element, "title", enc.c_str());
	}
	if (sce_paf_strcmp(elementId, "id_start_msc") == 0) {
		EmprEncodedString enc("Start MSC");
		SceAppSettings_5FD4997E(element, "title", enc.c_str());
	}
	if (sce_paf_strcmp(elementId, "id_productid_str") == 0) {
		char buf[0x10];
		sce_paf_memset(buf, 0, sizeof(buf));
		sce_paf_snprintf(buf, sizeof(buf), "%d", s_productId);
		SceAppSettings_736A13B1(element, buf);
	}
	if (sce_paf_strcmp(elementId, "id_wait_str") == 0) {
		char buf[0x10];
		sce_paf_memset(buf, 0, sizeof(buf));
		sce_paf_snprintf(buf, sizeof(buf), "%2.1f [sec]",
				 (double)(((float)s_waitTicks * 100.0f) / 1000.0f));
		SceAppSettings_736A13B1(element, buf);
	}
	if (sce_paf_strcmp(elementId, "id_filename_str") == 0) {
		char buf[0x80] = "";
		sce_paf_snprintf(buf, sizeof(buf), "%s", s_imgFilePath);
		SceAppSettings_736A13B1(element, buf);
	}
	if (sce_paf_strcmp(elementId, "id_useapputil") == 0) {
		char buf[0x80] = "";
		if (s_useAppUtil == 1)
			sce_paf_snprintf(buf, sizeof(buf), "on");
		else
			sce_paf_snprintf(buf, sizeof(buf), "off");
		SceAppSettings_736A13B1(element, buf);
	}
	return 0;
}

static SceInt32 onEmprPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "create_partition_low") == 0)
		emprCreatePartitionPage(widget, s_partitionInfos[0].size);
	if (sce_paf_strcmp(elementId, "create_partition_middle") == 0)
		emprCreatePartitionPage(widget, s_partitionInfos[1].size);
	if (sce_paf_strcmp(elementId, "create_partition_high") == 0)
		emprCreatePartitionPage(widget, s_partitionInfos[2].size);
	if (sce_paf_strcmp(elementId, "delete_partition") == 0)
		emprDeletePartitionPage(widget);
	if (sce_paf_strcmp(elementId, "start_msc") == 0)
		emprStartMscPage(widget);

	if (sce_paf_strcmp(elementId, "set_manual_cancel_button") == 0) {
		paf::ui::Button *btn = NULL;
		if (widget != NULL && widget->IsInherit(paf::ui::Button::TypeName()))
			btn = static_cast<paf::ui::Button *>(widget);

		{
			EmprEncodedString enc("Cancel");
			paf::wstring str(enc.w_str());
			btn->SetString(str);
		}

		paf::ui::EventCBListener *listener =
			new paf::ui::EventCBListener(emprCancelButtonCb, NULL);
		btn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, listener, true);

		paf::ui::WidgetSoundParam::Sound *sounds = NULL;
		SceUInt32 soundNum = 0;
		paf::Plugin *plugin = paf::Plugin::Find("empr_settings_plugin");
		if (ScePafToplevel_DA3D4AF0(plugin, paf::IDParam(EMPR_SOUND_BUTTON_CANCEL),
					    &sounds, &soundNum) == SCE_OK) {
			btn->m_sound_num = (SceUInt8)soundNum;
			btn->m_sounds = sounds;
		}
	}
	return 0;
}

static SceInt32 onEmprSetValue(const char *elementId, const char *value, paf::ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL)
		return EMPR_ERROR_INVALID_ARG;

	if (sce_paf_strcmp(elementId, "id_productid_str") == 0) {
		SceInt32 val = 0;
		if (sce_paf_strcmp(value, "0") != 0) {
			if (sce_paf_strcmp(value, "1") == 0)
				val = 1;
			else
				val = 2;
		}
		s_productId = val;
	}
	if (sce_paf_strcmp(elementId, "id_wait_str") == 0) {
		SceInt32 val = 1;
		if (sce_paf_strcmp(value, "0") != 0) {
			if (sce_paf_strcmp(value, "1") == 0)
				val = 10;
			else if (sce_paf_strcmp(value, "2") == 0)
				val = 30;
			else if (sce_paf_strcmp(value, "3") == 0)
				val = 50;
			else if (sce_paf_strcmp(value, "4") == 0)
				val = 100;
		}
		s_waitTicks = val;
	}
	if (sce_paf_strcmp(elementId, "id_filename_str") == 0) {
		if (sce_paf_strcmp(value, "0") == 0)
			emprUpdateMediaIdPath();
		else if (sce_paf_strcmp(value, "1") == 0)
			sce_paf_snprintf(s_imgFilePath, sizeof(s_imgFilePath), "%s", "ux0:/umass/fat.img");
	}
	if (sce_paf_strcmp(elementId, "id_useapputil") == 0)
		s_useAppUtil = (SceUInt8)(sce_paf_strcmp(value, "0") != 0);

	return 0;
}

static UIManagerCallbacks s_emprCallbacks = {
	onEmprPageInit,
	onEmprPageActivate,
	NULL,
	onEmprPreCreate,
	onEmprGetValue,
	onEmprPostCreate,
	onEmprSetValue,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL
};

void emprSettingsPluginInit(paf::Plugin *plugin)
{
	plugin->SetInterface(1, &s_emprCallbacks);
}

void emprSettingsPluginStart(paf::Plugin *plugin)
{
	plugin->SetLocale(Locale_JP);
	s_savedCommonLocale = (Locale)paf::Framework::Instance()->GetCommonResourceLocale();
	paf::Framework::Instance()->SetCommonResourceLocale(Locale_JP);
}

void emprSettingsPluginStop(paf::Plugin *)
{
	paf::Framework::Instance()->SetCommonResourceLocale(s_savedCommonLocale);
}

void emprSettingsPluginExit(paf::Plugin *)
{
	if (s_partitionInfos != NULL) {
		sce_paf_free(s_partitionInfos);
		s_partitionInfos = NULL;
	}
}

#endif /* FW_TYPE_TOOL */
