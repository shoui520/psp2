/*
 * avplayer_plugin/avplayer_plugin.cpp: first-boot guide movie player plugin
 * (0x8104584e..0x81046ce0).
 */
#include "initialsetup_plugin/initialsetup_plugin.h"

#include <audioout.h>
#include <common/main_thread_call_list.h>
#include <graphics/surface/surface.h>
#include <gxm.h>
#include <image/image_types.h>
#include <kernel/iofilemgr.h>
#include <kernel/processmgr.h>
#include <kernel/sysmem.h>
#include <sceavplayer.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <job/job.h>
#include <timer/timer.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>

extern "C" {
int32_t sceAppMgrGameDataMount(const char *appPath, const char *patchPath, const char *rifPath,
			       char *mountPoint);
int32_t sceAppMgrUmount(const char *mountPoint);
int32_t SceShellUtil_9B0EE918(void);
}

typedef void (*AvPlayerEventCallback)(int32_t event, void *userdata);

struct AvPlayerPluginInterface {
	void (*play)(AvPlayerEventCallback callback, void *userdata);
};

class AvPlayerFileBuffer {
public:
	AvPlayerFileBuffer();
	~AvPlayerFileBuffer();

	int32_t Reset();
	void StartLoad(int32_t movieId);
	int32_t Stop();
	void NotifyPlaybackDone();
	int32_t GetLoadState();
	const char *GetFilePath();
	int32_t MountAndStat(const char *appPath, const char *relPath);
	void LoadFile();

	int32_t FileOpen(const char *path);
	int32_t FileClose();
	int32_t FileReadOffset(uint8_t *dst, uint64_t offset, uint32_t len);
	uint64_t FileSize();
	void *AllocTexture(uint32_t align, uint32_t size);
	void DeallocTexture(void *ptr);

	friend class AvPlayerFileBufferJob;

private:
	int32_t m_movieId;
	paf::string m_filePath;
	void *m_buffer;
	uint32_t m_fileSize;
	uint32_t m_bytesRead;
	bool m_loadFinished;
	bool m_playbackDone;
	paf::job::JobQueue *m_queue;
	paf::string m_mountedPath;
	paf::string m_mountPoint;
};

class AvPlayerFileBufferJob : public paf::job::JobItem {
public:
	explicit AvPlayerFileBufferJob(AvPlayerFileBuffer *owner)
		: paf::job::JobItem("SceAvPlayerFileBuffer", NULL),
		  m_jobType(0),
		  m_owner(owner)
	{
	}
	virtual ~AvPlayerFileBufferJob()
	{
	}
	virtual int32_t Run()
	{
		if (m_jobType == 0)
			m_owner->LoadFile();
		return 0;
	}
	virtual void Finish(int32_t result)
	{
		(void)result;
		if (m_jobType == 0) {
			m_owner->m_loadFinished = true;
			if (m_owner->m_playbackDone)
				SceShellUtil_9B0EE918();
		}
	}

private:
	int32_t m_jobType;
	AvPlayerFileBuffer *m_owner;
};

class AvPlayerController {
public:
	AvPlayerController();
	~AvPlayerController();

	void InitAudio();
	void InitPlayer();
	void StartBuffer(int32_t movieId);
	void StartPlayback(paf::ui::Plane *screen, AvPlayerEventCallback callback, void *userdata);
	void SetPlayReady();
	void TermPlayer();
	static void OnAvPlayerEvent(void *p, int32_t eventId, int32_t srcId, void *eventData);
	void EnqueueAudioJob();
	void EnqueuePrepareJob();
	int32_t UpdateFrame();
	static void MainThreadTick(void *userdata);
	int32_t OutputAudio(void *buf, int32_t sampleRate, int32_t channels);

	friend class AvPlayerPrepareJob;
	friend class AvPlayerAudioJob;

private:
	static void *AllocThunk(void *p, uint32_t align, uint32_t size);
	static void DeallocThunk(void *p, void *ptr);
	static void *AllocTexThunk(void *p, uint32_t align, uint32_t size);
	static void DeallocTexThunk(void *p, void *ptr);
	static int32_t FileOpenThunk(void *p, const char *path);
	static int32_t FileCloseThunk(void *p);
	static int32_t FileReadOffsetThunk(void *p, uint8_t *dst, uint64_t offset, uint32_t len);
	static uint64_t FileSizeThunk(void *p);

	int32_t m_readyToStart;
	int32_t m_state;
	paf::ui::Plane *m_screen;
	paf::job::JobQueue *m_audioQueue;
	int32_t m_audioPort;
	int32_t m_sampleRate;
	int32_t m_channels;
	void *m_silenceBuf;
	AvPlayerEventCallback m_callback;
	void *m_userdata;
	AvPlayerFileBuffer *m_fileBuffer;
};

class AvPlayerPrepareJob : public paf::job::JobItem {
public:
	explicit AvPlayerPrepareJob(AvPlayerController *owner)
		: paf::job::JobItem("SceAvPlayerPrepare", NULL),
		  m_owner(owner)
	{
	}
	virtual ~AvPlayerPrepareJob()
	{
	}
	virtual int32_t Run();
	virtual void Finish(int32_t result);

private:
	AvPlayerController *m_owner;
};

class AvPlayerAudioJob : public paf::job::JobItem {
public:
	explicit AvPlayerAudioJob(AvPlayerController *owner)
		: paf::job::JobItem("SceAvPlayerAudio", NULL),
		  m_owner(owner)
	{
	}
	virtual ~AvPlayerAudioJob()
	{
	}
	virtual int32_t Run();
	virtual void Finish(int32_t result);

private:
	AvPlayerController *m_owner;
};

static AvPlayerController *s_avPlayer = NULL;
static AvPlayerEventCallback s_userCallback = NULL;
static void *s_userData = NULL;
static SceAvPlayerHandle s_avPlayerHandle = 0;
static SceAvPlayerInitData s_avPlayerInitData;

static void onAvPlayerInternalEvent(int32_t event, void *userdata)
{
	paf::ui::Plane *screen = NULL;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(userdata);
	if (w != NULL && w->IsInherit(paf::ui::Plane::TypeName()))
		screen = static_cast<paf::ui::Plane *>(w);

	paf::ui::Plane *curtain = NULL;
	paf::ui::Widget *ud = static_cast<paf::ui::Widget *>(screen->m_user_data[0]);
	if (ud != NULL && ud->IsInherit(paf::ui::Plane::TypeName()))
		curtain = static_cast<paf::ui::Plane *>(screen->m_user_data[0]);

	if (event == 0) {
		screen->SetMetaAlpha(1.0f);
		paf::Timer *timer = new paf::Timer(167.0f, 0, 0, -1, NULL);
		curtain->SetMetaAlpha(0.0f, timer);
		if (s_userCallback != NULL)
			s_userCallback(0, s_userData);
	} else if (event == 1) {
		if (s_userCallback != NULL)
			s_userCallback(1, s_userData);
	}
}

static void onScreenTimer(int32_t eventId, paf::ui::Handler *handler, paf::ui::Event *event,
			  void *userdata)
{
	(void)event;
	(void)userdata;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(handler);
	paf::string name = w->m_name.GetID();
	if (name == "Screen" && eventId == 0x01000000)
		s_avPlayer->SetPlayReady();
}

static void avplayerPlay(AvPlayerEventCallback callback, void *userdata)
{
	if (s_avPlayer == NULL)
		return;
	s_userCallback = callback;
	s_userData = userdata;

	paf::Plugin::PageOpenParam openParam;
	openParam.option = 1;
	paf::Plugin *plugin = paf::Plugin::Find("avplayer_plugin");
	paf::ui::Scene *scene = plugin->PageOpen(paf::IDParam("AvPlayerScreen"), openParam);

	paf::ui::Plane *curtain = new paf::ui::Plane(scene, NULL);
	curtain->SetName("Curtain");
	curtain->SetPos(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	curtain->SetSize(paf::math::v4(960.0f, 544.0f, 0.0f, 0.0f));
	curtain->SetColor(paf::math::v4(235.0f / 255.0f, 235.0f / 255.0f, 235.0f / 255.0f, 1.0f));
	curtain->SetMetaAlpha(0.0f);
	paf::Timer *fadeTimer = new paf::Timer(500.0f, 0, 0, -1, NULL);
	curtain->SetMetaAlpha(1.0f, fadeTimer);

	paf::ui::Plane *screen = new paf::ui::Plane(scene, NULL);
	screen->SetName("Screen");
	screen->SetPos(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	screen->SetSize(paf::math::v4(960.0f, 544.0f, 0.0f, 0.0f));
	screen->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));
	screen->SetMetaAlpha(0.0f);

	screen->m_user_data[0] = curtain;
	curtain->m_user_data[0] = screen;
	curtain->SetParent(curtain->m_parent, NULL, 6);

	s_avPlayer->StartPlayback(screen, onAvPlayerInternalEvent, screen);
	screen->SetTimerListener(0x01000000, 3000.0f,
				 new paf::ui::EventCBListener(onScreenTimer, NULL));
}

static AvPlayerPluginInterface s_avPlayerInterface = {
	avplayerPlay
};

/* --- Plugin entry points --- */

void avplayer_plugin_set_param(paf::Plugin::InitParam2 *param)
{
	(void)param;
}

void avplayer_plugin_init(paf::Plugin *plugin)
{
	if (s_avPlayer == NULL)
		s_avPlayer = new AvPlayerController();
	s_userCallback = NULL;
	s_userData = NULL;
	s_avPlayer->InitPlayer();
	plugin->SetInterface(1, &s_avPlayerInterface);
}

void avplayer_plugin_start(paf::Plugin *plugin)
{
	int32_t movieId = plugin->GetArg("movie", 0);
	s_avPlayer->StartBuffer(movieId);
}

void avplayer_plugin_stop(paf::Plugin *plugin)
{
	(void)plugin;
}

void avplayer_plugin_exit(paf::Plugin *plugin)
{
	(void)plugin;
	s_avPlayer->TermPlayer();
	if (s_avPlayer != NULL) {
		delete s_avPlayer;
		s_avPlayer = NULL;
	}
	s_userCallback = NULL;
	s_userData = NULL;
}

/* --- AvPlayerController --- */

void AvPlayerController::InitAudio()
{
	m_audioQueue = NULL;
	m_audioPort = -1;
	m_sampleRate = 48000;
	m_channels = 2;
	m_silenceBuf = sce_paf_memalign(0x20, 0x4000);
	sce_paf_memset(m_silenceBuf, 0, 0x4000);

	m_audioPort = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN,
					  (uint32_t)(4096 / m_channels) >> 1, m_sampleRate,
					  SCE_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
	if (m_audioPort >= 0) {
		paf::job::JobQueue::Option opt;
		opt.priority = 0x100000E7;
		opt.stackSize = 0x4000;
		opt.numThreads = 1;
		m_audioQueue = new paf::job::JobQueue("SceAvPlayerAudioThread", &opt);
	} else {
		sce_paf_printf_dummy();
		m_audioPort = -1;
	}
}

AvPlayerController::AvPlayerController()
	: m_readyToStart(0),
	  m_state(0),
	  m_screen(NULL),
	  m_callback(NULL),
	  m_userdata(NULL)
{
	m_fileBuffer = new AvPlayerFileBuffer();
	InitAudio();
}

AvPlayerController::~AvPlayerController()
{
	if (m_audioQueue != NULL) {
		delete m_audioQueue;
		m_audioQueue = NULL;
	}
	sceAudioOutReleasePort(m_audioPort);
	m_audioPort = -1;
	if (m_silenceBuf != NULL) {
		sce_paf_free(m_silenceBuf);
		m_silenceBuf = NULL;
	}
	if (m_fileBuffer != NULL)
		delete m_fileBuffer;
}

void AvPlayerController::InitPlayer()
{
	sce_paf_memset(&s_avPlayerInitData, 0, sizeof(s_avPlayerInitData));
	s_avPlayerInitData.memoryReplacement.objectPointer = m_fileBuffer;
	s_avPlayerInitData.memoryReplacement.allocate = AllocThunk;
	s_avPlayerInitData.memoryReplacement.deallocate = DeallocThunk;
	s_avPlayerInitData.memoryReplacement.allocateTexture = AllocTexThunk;
	s_avPlayerInitData.memoryReplacement.deallocateTexture = DeallocTexThunk;
	s_avPlayerInitData.fileReplacement.objectPointer = m_fileBuffer;
	s_avPlayerInitData.fileReplacement.open = FileOpenThunk;
	s_avPlayerInitData.fileReplacement.close = FileCloseThunk;
	s_avPlayerInitData.fileReplacement.readOffset = FileReadOffsetThunk;
	s_avPlayerInitData.fileReplacement.size = FileSizeThunk;
	s_avPlayerInitData.eventReplacement.objectPointer = this;
	s_avPlayerInitData.eventReplacement.eventCallback = OnAvPlayerEvent;
	s_avPlayerInitData.basePriority = 1600;
	s_avPlayerInitData.numOutputVideoFrameBuffers = 2;
	s_avPlayerInitData.autoStart = false;
	s_avPlayerHandle = sceAvPlayerInit(&s_avPlayerInitData);
}

void AvPlayerController::StartBuffer(int32_t movieId)
{
	m_fileBuffer->StartLoad(movieId);
}

void AvPlayerController::StartPlayback(paf::ui::Plane *screen, AvPlayerEventCallback callback,
				       void *userdata)
{
	m_callback = callback;
	m_userdata = userdata;
	m_screen = screen;
	m_state = 0;
	m_readyToStart = 0;
	paf::common::MainThreadCallList::Register(MainThreadTick, this);
}

void AvPlayerController::SetPlayReady()
{
	m_readyToStart = 1;
}

void AvPlayerController::TermPlayer()
{
	if (s_avPlayerHandle != 0) {
		sceAvPlayerClose(s_avPlayerHandle);
		s_avPlayerHandle = 0;
	}
	m_fileBuffer->Stop();
}

void AvPlayerController::OnAvPlayerEvent(void *p, int32_t eventId, int32_t srcId, void *eventData)
{
	AvPlayerController *self = static_cast<AvPlayerController *>(p);
	(void)srcId;
	(void)eventData;
	if (eventId == 2) {
		int32_t count = sceAvPlayerStreamCount(s_avPlayerHandle);
		if (count > 0) {
			for (int32_t i = 0; i < count; ++i) {
				SceAvPlayerStreamInfo info;
				sceAvPlayerGetStreamInfo(s_avPlayerHandle, i, &info);
				if (info.type <= 1)
					sceAvPlayerEnableStream(s_avPlayerHandle, i);
			}
			self->m_state = 2;
		}
	}
}

void AvPlayerController::EnqueueAudioJob()
{
	if (m_audioQueue == NULL)
		return;
	paf::common::SharedPtr<paf::job::JobItem> item(new AvPlayerAudioJob(this));
	m_audioQueue->Enqueue(item);
}

void AvPlayerController::EnqueuePrepareJob()
{
	paf::common::SharedPtr<paf::job::JobItem> item(new AvPlayerPrepareJob(this));
	paf::job::JobQueue::default_queue->Enqueue(item);
}

int32_t AvPlayerController::UpdateFrame()
{
	if (m_state == 0) {
		int32_t loadState = m_fileBuffer->GetLoadState();
		if (loadState == 1)
			return 1;
		if (loadState == 2) {
			m_state = 1;
			EnqueuePrepareJob();
			return 1;
		}
		m_fileBuffer->NotifyPlaybackDone();
		m_state = 5;
		if (m_callback != NULL)
			m_callback(1, m_userdata);
		return 0;
	}
	if (m_state == 1)
		return 1;
	if (m_state == 2) {
		if (m_readyToStart == 1) {
			EnqueueAudioJob();
			sceAvPlayerStart(s_avPlayerHandle);
			m_state = 3;
			m_fileBuffer->NotifyPlaybackDone();
		}
		return 1;
	}
	if (!sceAvPlayerIsActive(s_avPlayerHandle))
		return 0;
	if (m_readyToStart == 0) {
		sceAvPlayerStop(s_avPlayerHandle);
		return 1;
	}
	SceAvPlayerFrameInfo frame;
	sce_paf_memset(&frame, 0, sizeof(frame));
	if (sceAvPlayerGetVideoData(s_avPlayerHandle, &frame)) {
		if (m_state == 3) {
			m_state = 4;
			if (m_callback != NULL)
				m_callback(0, m_userdata);
		}
		paf::intrusive_ptr<paf::graph::Surface> surf(new paf::graph::Surface(
			frame.details.video.width, frame.details.video.height,
			(ImageMode)27, (ImageOrder)1, 1, frame.pData, 0, 1, 0));
		m_screen->SetTexture(surf);
	}
	return 1;
}

void AvPlayerController::MainThreadTick(void *userdata)
{
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
	if (static_cast<AvPlayerController *>(userdata)->UpdateFrame() == 0)
		paf::common::MainThreadCallList::Unregister(MainThreadTick, userdata);
}

int32_t AvPlayerController::OutputAudio(void *buf, int32_t sampleRate, int32_t channels)
{
	if (m_audioPort < 0)
		return m_audioPort;
	if (sampleRate != m_sampleRate || channels != m_channels) {
		if (sceAudioOutReleasePort(m_audioPort) < 0) {
			sce_paf_printf_dummy();
			m_audioPort = -1;
			return -1;
		}
		m_audioPort = sceAudioOutOpenPort(
			(sampleRate != 48000) ? SCE_AUDIO_OUT_PORT_TYPE_BGM : SCE_AUDIO_OUT_PORT_TYPE_MAIN,
			(uint32_t)(4096 / channels) >> 1, sampleRate,
			(channels != 1) ? SCE_AUDIO_OUT_PARAM_FORMAT_S16_STEREO : SCE_AUDIO_OUT_PARAM_FORMAT_S16_MONO);
		if (m_audioPort < 0) {
			sce_paf_printf_dummy();
			m_audioPort = -1;
			return -1;
		}
		m_sampleRate = sampleRate;
	}
	int32_t ret = sceAudioOutOutput(m_audioPort, buf);
	if (ret < 0) {
		sce_paf_printf_dummy();
		return ret;
	}
	return ret;
}

int32_t AvPlayerPrepareJob::Run()
{
	sceAvPlayerAddSource(s_avPlayerHandle, m_owner->m_fileBuffer->GetFilePath());
	sceAvPlayerSetLooping(s_avPlayerHandle, false);
	return 0;
}

void AvPlayerPrepareJob::Finish(int32_t result)
{
	if (result != 0)
		sce_paf_printf_dummy();
}

int32_t AvPlayerAudioJob::Run()
{
	SceAvPlayerFrameInfo audio;
	sce_paf_memset(&audio, 0, sizeof(audio));
	while (sceAvPlayerIsActive(s_avPlayerHandle)) {
		if (sceAvPlayerGetAudioData(s_avPlayerHandle, &audio))
			m_owner->OutputAudio(audio.pData, audio.details.audio.sampleRate,
					     audio.details.audio.channelCount);
		else
			m_owner->OutputAudio(m_owner->m_silenceBuf, 48000, 2);
	}
	return 0;
}

void AvPlayerAudioJob::Finish(int32_t result)
{
	(void)result;
	m_owner->m_state = 5;
	if (m_owner->m_callback != NULL)
		m_owner->m_callback(1, m_owner->m_userdata);
}

void *AvPlayerController::AllocThunk(void *p, uint32_t align, uint32_t size)
{
	(void)p;
	return sce_paf_memalign(align, size);
}

void AvPlayerController::DeallocThunk(void *p, void *ptr)
{
	(void)p;
	sce_paf_free(ptr);
}

void *AvPlayerController::AllocTexThunk(void *p, uint32_t align, uint32_t size)
{
	return static_cast<AvPlayerFileBuffer *>(p)->AllocTexture(align, size);
}

void AvPlayerController::DeallocTexThunk(void *p, void *ptr)
{
	static_cast<AvPlayerFileBuffer *>(p)->DeallocTexture(ptr);
}

int32_t AvPlayerController::FileOpenThunk(void *p, const char *path)
{
	return static_cast<AvPlayerFileBuffer *>(p)->FileOpen(path);
}

int32_t AvPlayerController::FileCloseThunk(void *p)
{
	return static_cast<AvPlayerFileBuffer *>(p)->FileClose();
}

int32_t AvPlayerController::FileReadOffsetThunk(void *p, uint8_t *dst, uint64_t offset,
						uint32_t len)
{
	return static_cast<AvPlayerFileBuffer *>(p)->FileReadOffset(dst, offset, len);
}

uint64_t AvPlayerController::FileSizeThunk(void *p)
{
	return static_cast<AvPlayerFileBuffer *>(p)->FileSize();
}

/* --- AvPlayerFileBuffer --- */

int32_t AvPlayerFileBuffer::Reset()
{
	if (m_buffer != NULL) {
		SceUID uid = sceKernelFindMemBlockByAddr(m_buffer, 0);
		if (uid <= 0)
			sce_paf_printf_dummy();
		sceKernelFreeMemBlock(uid);
		m_buffer = NULL;
	}
	if (m_queue != NULL)
		delete m_queue;
	m_filePath.clear();
	m_movieId = 0;
	m_buffer = NULL;
	m_fileSize = 0;
	m_bytesRead = 0;
	m_loadFinished = false;
	m_playbackDone = false;
	m_queue = NULL;
	return 0;
}

AvPlayerFileBuffer::AvPlayerFileBuffer()
	: m_buffer(NULL),
	  m_queue(NULL)
{
	Reset();
}

AvPlayerFileBuffer::~AvPlayerFileBuffer()
{
	Reset();
}

void AvPlayerFileBuffer::StartLoad(int32_t movieId)
{
	Reset();
	paf::job::JobQueue::Option opt;
	opt.priority = 0x10000104;
	opt.stackSize = 0x4000;
	opt.numThreads = 1;
	m_queue = new paf::job::JobQueue("SceAvPlayerBuffer", &opt);
	m_movieId = movieId;
	paf::common::SharedPtr<paf::job::JobItem> item(new AvPlayerFileBufferJob(this));
	m_queue->Enqueue(item);
}

int32_t AvPlayerFileBuffer::Stop()
{
	return Reset();
}

void AvPlayerFileBuffer::NotifyPlaybackDone()
{
	m_playbackDone = true;
	if (m_loadFinished)
		SceShellUtil_9B0EE918();
}

int32_t AvPlayerFileBuffer::GetLoadState()
{
	if (m_bytesRead == 0)
		return 0;
	if (m_bytesRead == m_fileSize)
		return 2;
	return m_loadFinished ? 0 : 1;
}

const char *AvPlayerFileBuffer::GetFilePath()
{
	return m_filePath.c_str();
}

int32_t AvPlayerFileBuffer::MountAndStat(const char *appPath, const char *relPath)
{
	char mountPoint[16];
	sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
	int32_t ret = sceAppMgrGameDataMount(appPath, NULL, NULL, mountPoint);
	if (ret != 0) {
		sce_paf_printf_dummy();
		return ret;
	}
	m_mountPoint = mountPoint;
	m_mountedPath = m_mountPoint;
	m_mountedPath += relPath;

	SceIoStat stat;
	if (sceIoGetstat(m_mountedPath.c_str(), &stat) != 0) {
		sce_paf_printf_dummy();
		if (!m_mountPoint.empty()) {
			char umountBuf[16];
			sce_paf_memset(umountBuf, 0, sizeof(umountBuf));
			sce_paf_strncpy(umountBuf, m_mountPoint.c_str(), sizeof(umountBuf));
			if (sceAppMgrUmount(umountBuf) != 0)
				sce_paf_printf_dummy();
		}
		m_mountPoint.clear();
		m_mountedPath.clear();
		return (int32_t)0x80AF5022;
	}
	return 0;
}

void AvPlayerFileBuffer::LoadFile()
{
	m_mountPoint.clear();
	m_mountedPath.clear();
	MountAndStat("pd0:/app/NPXS10007", "data/guidemovie/movie.mp4");
	m_filePath = m_mountedPath.c_str();

	if (!m_filePath.empty()) {
		SceUID fd = sceIoOpen(m_filePath.c_str(), SCE_O_RDONLY, 0);
		if (fd < 0) {
			sce_paf_printf_dummy();
		} else {
			SceIoStat stat;
			if (sceIoGetstatByFd(fd, &stat) >= 0 && (uint32_t)stat.st_size != 0) {
				m_fileSize = (uint32_t)stat.st_size;
				void *base = NULL;
				m_buffer = NULL;
				SceUID uid = sceKernelAllocMemBlock(
					"SceAvPlayerFileBuf", 0x0C208060,
					(m_fileSize + 0xFFFFF) & 0xFFF00000, NULL);
				if (sceKernelGetMemBlockBase(uid, &base) != 0)
					sce_paf_printf_dummy();
				else
					m_buffer = base;
				if (m_buffer != NULL) {
					uint32_t remaining = m_fileSize;
					uint32_t offset = 0;
					while (true) {
						m_bytesRead = offset;
						if (remaining == 0)
							break;
						uint32_t chunk = (remaining < 0x10000) ? remaining : 0x10000;
						SceSSize n = sceIoRead(fd, (uint8_t *)m_buffer + offset, chunk);
						if (n < 0) {
							sce_paf_printf_dummy();
							break;
						}
						offset = m_bytesRead + (uint32_t)n;
						remaining = m_fileSize - offset;
					}
				}
			} else {
				sce_paf_printf_dummy();
				m_fileSize = 0;
			}
			if (fd != -1)
				sceIoClose(fd);
		}
	}

	if (!m_mountPoint.empty()) {
		char umountBuf[16];
		sce_paf_memset(umountBuf, 0, sizeof(umountBuf));
		sce_paf_strncpy(umountBuf, m_mountPoint.c_str(), sizeof(umountBuf));
		if (sceAppMgrUmount(umountBuf) != 0)
			sce_paf_printf_dummy();
	}
	m_mountPoint.clear();
	m_mountedPath.clear();
}

int32_t AvPlayerFileBuffer::FileOpen(const char *path)
{
	(void)path;
	return 0;
}

int32_t AvPlayerFileBuffer::FileClose()
{
	return 0;
}

int32_t AvPlayerFileBuffer::FileReadOffset(uint8_t *dst, uint64_t offset, uint32_t len)
{
	uint32_t off = (uint32_t)offset;
	if (m_buffer == NULL)
		return 0;
	if (m_bytesRead - off < len)
		return 0;
	sce_paf_memcpy(dst, (const uint8_t *)m_buffer + off, len);
	return (int32_t)len;
}

uint64_t AvPlayerFileBuffer::FileSize()
{
	return (uint64_t)m_fileSize;
}

void *AvPlayerFileBuffer::AllocTexture(uint32_t align, uint32_t size)
{
	void *base = NULL;
	if (align < 0x40000)
		align = 0x40000;
	SceSize allocSize = (align + size - 1) & ~(align - 1);
	SceKernelAllocMemBlockOpt opt;
	sce_paf_memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT;
	opt.alignment = align;
	SceUID uid = sceKernelAllocMemBlock("SceAvPlayerMem", 0x09408060, allocSize, &opt);
	if (sceKernelGetMemBlockBase(uid, &base) != 0 ||
	    sceGxmMapMemory(base, allocSize,
			    SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE) != 0) {
		sce_paf_printf_dummy();
		sceKernelFreeMemBlock(uid);
		return NULL;
	}
	return base;
}

void AvPlayerFileBuffer::DeallocTexture(void *ptr)
{
	sceGxmUnmapMemory(ptr);
	SceUID uid = sceKernelFindMemBlockByAddr(ptr, 0);
	if (uid > 0)
		sceKernelFreeMemBlock(uid);
	else
		sce_paf_printf_dummy();
}
