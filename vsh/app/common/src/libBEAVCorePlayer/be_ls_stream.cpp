/*
 * BECore's bridge to the stream library.
 */
#include "be_log.h"
#include "be_ls_stream.h"
#include "be_param.h"
#include "ls_globals.h"
#include "ls_plugin.h"

#include "be_os.h"
#include "be_stream.h"
#include "be_ts_engine.h"
#include "ls_session.h"

#define BE_LS_LOG_INFO		1

#define BE_LS_INPUT_TIMEOUT_DEFAULT	4000

/* The player parameter holding the library threads' priority, and its default. */
#define BE_PARAM_LS_THREAD_PRIORITY	25
#define BE_LS_THREAD_PRIORITY_DEFAULT	160

/* Option bits the player adds to lsInitialize's defaults; ls_globals.h does not name them. */
#define BE_LS_INIT_FLAGS	0x8081

static SceUInt32 s_openTimeoutMs = BE_LS_INPUT_TIMEOUT_DEFAULT;
static SceUInt32 s_readTimeoutMs = BE_LS_INPUT_TIMEOUT_DEFAULT;

void beLsSetInputTimeout(SceUInt32 openTimeoutMs, SceUInt32 readTimeoutMs)
{
	s_openTimeoutMs = openTimeoutMs;
	s_readTimeoutMs = readTimeoutMs;
}

bool beLsInitialize(void)
{
	LsHttpPluginConfig httpConfig;
	LsInitParam param;
	int threadPriority;
	BeParam *priority;

	beLog(BE_LS_LOG_INFO, "[BECore] Init libLiveStream...\n");
	lsInitParamInit(&param);
	param.memPlugin = &g_lsOsMemPlugin;
	param.threadPlugin = &g_lsOsThreadPlugin;
	param.mutexPlugin = &g_lsOsMutexPlugin;
	param.semaPlugin = &g_lsOsSemaPlugin;
	threadPriority = BE_LS_THREAD_PRIORITY_DEFAULT;
	priority = beParamGet(BE_PARAM_LS_THREAD_PRIORITY);
	if (priority != 0)
		threadPriority = priority->value;
	param.version = LS_VERSION;
	param.threadPriority = threadPriority;
	param.flags |= BE_LS_INIT_FLAGS;
	beLog(BE_LS_LOG_INFO, "[BECore] lsInitialize option flag [%x]\n", param.flags);
	param.openTimeoutMs = s_openTimeoutMs;
	param.readTimeoutMs = s_readTimeoutMs;
	beLog(BE_LS_LOG_INFO, "[BECore] input timeout [open %u ms, read %u ms]\n", param.openTimeoutMs,
		param.readTimeoutMs);
	if (lsInitialize(&param) != 0)
		return false;
	lsHttpPluginInit(&httpConfig.flags);
	if (lsHttpPluginRegister(&httpConfig) != 0)
		return false;
	lsAesPluginRegister();
	return true;
}

int beLsTerminate(void)
{
	lsAesPluginUnregister();
	lsHttpPluginUnregister();
	return lsTerminate();
}

/* Interface and field names inferred from the live-stream vtables and library calls. */
class BeLivePlayback {
public:
	virtual ~BeLivePlayback() {}
	virtual int GetSpeed() = 0;
	virtual int GetDirection() = 0;
	virtual int GetMode() = 0;
	virtual bool RequestStart(int variant) = 0;
};

class BeLiveControl : public BeLivePlayback, public BeObject {
public:
	virtual ~BeLiveControl() {}
	static int GetVersion() { return 1; }
	static bool IsKindOf(int kind) { return kind == 10020000; }
	virtual bool GetInterface(BeInterface *iface)
	{
		if (!this || !iface)
			return false;
		iface->object = this;
		iface->kind = 10020000;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}
	virtual bool ResumePlayer() = 0;
	virtual bool PausePlayer() = 0;
	virtual int GetFirstSegment() = 0;
	virtual int GetBufferedSegments() = 0;
	virtual int GetLastSegment() = 0;
};

class BeLiveStats {
public:
	virtual ~BeLiveStats() {}
	virtual int GetAverageBufferPercent() = 0;
	virtual int GetSegmentStart() = 0;
};

struct BeLsOption {
	int listenerId;
	LsEventListener *listener;
	BeTsEngine *engine;
	int readSize;
	int bandwidthLimit;
	int variantMode;
	int variantArg;
	SceUInt32 minimum;
	SceUInt32 maximum;
	SceSize chunkSize;
	SceUInt32 chunkCount;
	int variant;
	int mode;
	SceUInt32 flags;

	BeLsOption() : listenerId(0), listener(0), engine(0), readSize(192512),
		bandwidthLimit(0), variantMode(3), variantArg(320), minimum(10),
		maximum(3000), chunkSize(192512), chunkCount(4), variant(-1), mode(0), flags(0) {}
};

class BeLsStream : public BeStream, public BeLiveControl, public BeLiveStats {
public:
	BeLsStream();
	virtual ~BeLsStream();
	static bool Accepts(const char *url);
	virtual bool Open(const char *url, int perm, const BeStreamOption *option);
	virtual void Close();
	virtual bool IsOpen();	/* This slot reopens the last URL. */
	virtual SceInt64 Read(void *buffer, SceUInt32 size);
	virtual SceInt64 Write(const void *, SceUInt32);
	virtual SceInt64 GetSize();
	virtual SceInt64 GetPosition();
	virtual bool IsAvailable();
	virtual int Flush();
	virtual int Sync();
	virtual BeLiveControl *GetLiveControl() { return this; }
	virtual BeLiveStats *GetLiveStats() { return this; }
	virtual int ClosePlayer();
	virtual bool ResumePlayer();
	virtual bool PausePlayer();
	virtual int GetFirstSegment();
	virtual int GetBufferedSegments();
	virtual int GetLastSegment();
	virtual int GetSpeed();
	virtual int GetDirection();
	virtual int GetMode();
	virtual bool RequestStart(int variant);
	virtual int GetAverageBufferPercent();
	virtual int GetSegmentStart();

private:
	bool StartSession(const char *url, int threshold);
	BeLsOption m_option;
	bool m_opened;
	bool m_failed;
	SceUInt8 m_firstRead;
	LsSegmentInfo m_info;
	LsPlayer *m_player;
	LsStream *m_stream;
	LsSession *m_session;
	int m_buffered;
};

BeLsStream::BeLsStream()
{
	m_capabilities = 0x8101;
	m_opened = false;
	m_failed = false;
	m_buffered = 0;
}

void BeLsStream::Close()
{
	if (m_opened) {
		lsPlayerClose(m_player);
		lsStreamDestroy(&m_stream);
		lsPlayerDestroy(&m_player);
		m_opened = false;
	}
}

BeLsStream::~BeLsStream()
{
	Close();
}

bool BeLsStream::Accepts(const char *url)
{
	return g_beClibStrncmp(url, BE_LS_STREAM_SCHEME, BE_LS_STREAM_SCHEME_LENGTH) == 0;
}

inline bool BeLsStream::StartSession(const char *url, int threshold)
{
	if (lsPlayerCreate(&m_player))
		return false;
	if (lsPlayerSetBandwidthLimit(m_player, m_option.bandwidthLimit)) {
		lsPlayerDestroy(&m_player);
		return false;
	}
	if (lsPlayerSetVariantMode(m_player, m_option.variantMode, m_option.variantArg,
				   m_option.minimum, m_option.maximum)) {
		lsPlayerDestroy(&m_player);
		return false;
	}
	lsPlayerSetThresholds(m_player, threshold, threshold);
	if (lsStreamCreate(m_player, m_option.chunkSize, m_option.chunkCount, &m_stream)) {
		lsPlayerDestroy(&m_player);
		return false;
	}
	if (lsStreamOpenUrl(m_stream, url + BE_LS_STREAM_SCHEME_LENGTH, m_option.variant,
			    m_option.mode, m_option.flags, &m_session)) {
		lsStreamDestroy(&m_stream);
		lsPlayerDestroy(&m_player);
		return false;
	}
	m_firstRead = 1;
	m_opened = true;
	m_failed = false;
	m_info = LsSegmentInfo();
	return true;
}

bool BeLsStream::Open(const char *url, int perm, const BeStreamOption *option)
{
	int threshold = 2;
	BeParam *param = beParamGet(28);
	if (param)
		threshold = param->value;
	if (!Accepts(url))
		return false;
	if (option)
		g_beClibMemcpy(&m_option, option, sizeof(m_option));
	else
		m_option = BeLsOption();
	if (!StartSession(url, threshold))
		return false;
	m_openMode = perm;
	g_beClibStrncpy(m_url, url, sizeof(m_url));
	lsHttpSetEventListener(m_option.listener);
	return true;
}

bool BeLsStream::IsOpen()
{
	Close();
	return StartSession(m_url, 2);
}

SceInt64 BeLsStream::Read(void *buffer, SceUInt32 size)
{
	SceSize count = 0;
	if (m_failed || !m_opened)
		return -1;
	int result = 0;
	if (!(m_info.flags & LS_SEGMENT_INFO_NEW)) {
		result = lsStreamPeekRead(m_stream, &m_info);
		if (m_info.flags & LS_SEGMENT_INFO_NEW) {
			if (m_option.engine)
				m_option.engine->QueueSequenceMark();
			return 0;
		}
	}
	if (!result)
		result = lsStreamRead(m_stream, buffer, size, &m_info, &count);
	if (result == LS_BUFFER_ERROR_EMPTY) {
		count = 0;
	} else if (result) {
		bool closePlayer = true;
		bool notify = true;
		if (result == LS_ERROR_END_OF_STREAM || result == LS_ERROR_NO_SESSION) {
			closePlayer = false;
			notify = false;
		} else if (result != LS_BUFFER_ERROR_ABORTED) {
			notify = false;
		}
		m_failed = true;
		if (closePlayer)
			Close();
		if (notify && m_option.listener) {
			LsEvent event;
			event.id = m_option.listenerId;
			event.type = 3;
			event.code = result;
			m_option.listener->OnEvent(&event);
		}
		return -1;
	} else {
		m_info.flags &= ~LS_SEGMENT_INFO_NEW;
	}
	if (m_firstRead == 1 && count)
		m_firstRead = 0;
	return count;
}

SceInt64 BeLsStream::Write(const void *, SceUInt32) { return -1; }

SceInt64 BeLsStream::GetSize()
{
	if (m_failed || !m_opened)
		return 0;
	char active = 0;
	if (lsStreamIsActive(m_stream, &active))
		return 0;
	if (active)
		return -1;
	SceUInt64 time = 0;
	if (lsStreamGetWaitTime(m_stream, &time))
		return 0;
	return time ? (SceInt64)time : -1;
}

SceInt64 BeLsStream::GetPosition() { return 0; }
bool BeLsStream::IsAvailable() { return m_opened; }
int BeLsStream::Flush() { return 0; }
int BeLsStream::Sync() { return m_option.readSize; }
int BeLsStream::ClosePlayer() { return lsPlayerClose(m_player); }
bool BeLsStream::ResumePlayer() { return lsPlayerResume(m_player) == 0; }

bool BeLsStream::PausePlayer()
{
	char active = 0;
	return lsStreamIsActive(m_stream, &active) != 0 || active != 1 || lsPlayerPause(m_player) == 0;
}

int BeLsStream::GetFirstSegment() { return -1; }

int BeLsStream::GetBufferedSegments()
{
	if (!m_opened)
		return -1;
	int segments = 0;
	int result = lsStreamGetBufferedSegments(m_stream, &segments);
	if (result == LS_ERROR_NO_SESSION)
		return m_buffered;
	if (result)
		return -1;
	char active = 0;
	if (lsStreamIsActive(m_stream, &active))
		return -1;
	if (active)
		return -1;
	m_buffered = segments;
	return segments;
}

int BeLsStream::GetLastSegment() { return -1; }
int BeLsStream::GetSpeed() { return 100; }
int BeLsStream::GetDirection() { return 0; }
int BeLsStream::GetMode() { return 0; }

bool BeLsStream::RequestStart(int variant)
{
	if (m_failed)
		IsOpen();
	return lsPlayerRequestStart(m_player, variant, 0) == 0;
}

int BeLsStream::GetAverageBufferPercent()
{
	LsStreamStats stats;
	return m_opened && !lsStreamGetStats(m_stream, &stats) ? (int)stats.bufferAveragePercent : 0;
}

int BeLsStream::GetSegmentStart()
{
	if (!m_opened)
		return -1;
	LsStreamSegment segment;
	SceSize size = sizeof(segment);
	int result = lsStreamDescribeSegment(m_stream, -1, 0, &segment, &size);
	if (!result)
		return segment.start;
	return result == LS_ERROR_NO_SESSION ? m_buffered : -1;
}

BeStream *beLsStreamCreate(const char *url)
{
	return BeLsStream::Accepts(url) ? new BeLsStream : 0;
}
