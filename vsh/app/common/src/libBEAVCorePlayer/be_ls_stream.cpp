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
	virtual int GetCurrentTime();
	virtual int GetDuration();
	virtual int GetTimeAtOffset(SceUInt64 offset);
	virtual int GetSpeed();
	virtual bool FastForward(int speed);
	virtual bool Rewind(int speed);
	virtual bool RequestStart(int position);
	virtual int GetAverageBufferPercent();
	virtual int GetSegmentStart();
	bool SwitchBandwidthDown();
	bool SwitchBandwidthUp();
	int GetNextSegmentStart();
	int GetPreviousSegmentStart();

private:
	bool StartSession(const char *url, int threshold);
	void EndSession();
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

/* Nothing calls it; the session ends with the player in Close. */
void BeLsStream::EndSession()
{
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

int BeLsStream::GetCurrentTime() { return -1; }

int BeLsStream::GetDuration()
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

int BeLsStream::GetTimeAtOffset(SceUInt64 offset) { return -1; }
int BeLsStream::GetSpeed() { return 100; }
bool BeLsStream::FastForward(int speed) { return false; }
bool BeLsStream::Rewind(int speed) { return false; }

bool BeLsStream::RequestStart(int position)
{
	if (m_failed)
		IsOpen();
	return lsPlayerRequestStart(m_player, position, 0) == 0;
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

/*
 * The variant switches the player never calls: each moves to the next lower or higher
 * bandwidth than the current variant's, or hands the choice back to the stream when there is
 * none.
 */
bool BeLsStream::SwitchBandwidthDown()
{
	if (m_opened) {
		SceUInt32 current = 0;
		if (lsStreamGetVariantBandwidth(m_stream, -1, &current) == 0) {
			SceUInt32 count = 0;
			SceUInt32 bandwidths[32];
			if (lsStreamGetVariantCount(m_stream, &count) == 0 &&
			    lsStreamGetVariantBandwidths(m_stream, bandwidths, sizeof(bandwidths)) == 0) {
				SceUInt32 target = current;
				for (int index = count - 1; index >= 0; index--) {
					if (current > bandwidths[index]) {
						target = bandwidths[index];
						break;
					}
				}
				if (target == current) {
					lsStreamSetVariant(m_stream, -1);
					lsStreamSetBandwidth(m_stream, 0);
					beLog(1, "[BECore] Bandwidth control restored to auto\n");
				} else if (lsStreamSetBandwidth(m_stream, target) == 0) {
					beLog(1, "[BECore] Bandwidth switched down to %6.2fKbps from %6.2fKbps\n",
					      (float)target, (float)current);
					return true;
				}
			}
		}
	}
	return false;
}

bool BeLsStream::SwitchBandwidthUp()
{
	if (m_opened) {
		SceUInt32 current = 0;
		if (lsStreamGetVariantBandwidth(m_stream, -1, &current) == 0) {
			SceUInt32 count = 0;
			SceUInt32 bandwidths[32];
			if (lsStreamGetVariantCount(m_stream, &count) == 0 &&
			    lsStreamGetVariantBandwidths(m_stream, bandwidths, sizeof(bandwidths)) == 0) {
				SceUInt32 target = current;
				for (SceUInt32 index = 0; index < count; index++) {
					if (current < bandwidths[index]) {
						target = bandwidths[index];
						break;
					}
				}
				if (target == current) {
					lsStreamSetVariant(m_stream, -1);
					lsStreamSetBandwidth(m_stream, 0);
					beLog(1, "[BECore] Bandwidth control restored to auto\n");
				} else if (lsStreamSetBandwidth(m_stream, target) == 0) {
					beLog(1, "[BECore] Bandwidth switched up to %6.2fKbps from %6.2fKbps\n",
					      (float)target, (float)current);
					return true;
				}
			}
		}
	}
	return false;
}

/* The start of the segment after or before the one playing, in milliseconds, or -1. */
int BeLsStream::GetNextSegmentStart()
{
	if (m_opened) {
		int number = 0;
		if (lsStreamGetSegmentNumber(m_stream, &number) == 0) {
			LsStreamSegment segment;
			SceSize size = sizeof(segment);
			number++;
			if (lsStreamDescribeSegment(m_stream, number, 0, &segment, &size) == 0)
				return segment.start;
		}
	}
	return -1;
}

int BeLsStream::GetPreviousSegmentStart()
{
	if (m_opened) {
		int number = 0;
		if (lsStreamGetSegmentNumber(m_stream, &number) == 0 && number != 0) {
			LsStreamSegment segment;
			number--;
			SceSize size = sizeof(segment);
			if (lsStreamDescribeSegment(m_stream, number, 0, &segment, &size) == 0)
				return segment.start;
		}
	}
	return -1;
}

BeStream *beLsStreamCreate(const char *url)
{
	return BeLsStream::Accepts(url) ? new BeLsStream : 0;
}
