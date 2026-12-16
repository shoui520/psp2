#include <manx/MediaPlayer.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <vector>

extern "C" {
char *getenv(const char *name);
uint64_t sceKernelGetProcessTimeWide(void);
int sceAppMgrWorkDirMount(int id, const char *mountPoint);
int sceAppMgrLaunchAppByUri2(const char *uri, const void *optParam);
}

struct SceAppMgrLaunchAppByUriOptParam {
	uint32_t size;
	uint32_t launchMode;
	uint32_t flags;
	int32_t launchCallbackId;
	int32_t paramCallbackId;
	int32_t creatorAppId;
	uint32_t evictionThresholdClass;
	uint32_t resumeCreatorOnLaunchFailure;
	uint8_t tailPadding[32];
};

static uint64_t s_lastLaunchTime = 0;
static char s_workDirMountPoint[16];

namespace Manx {

class MediaPlayerPsp2 : public MediaPlayer {
public:
	MediaPlayerPsp2(MediaPlayerClient *client);
	virtual ~MediaPlayerPsp2();

	static int supportsType(const char *type, const char *codecs);

	virtual void clearTrack();
	virtual void addTrack(const char *src, const char *lang);
	virtual void load(const char *url, const char *type, const char *codecs);
	virtual void cancelLoad() {}
	virtual void prepareToPlay() {}
	virtual void play();
	virtual void pause();
	virtual void seek(float) {}
	virtual void setRate(float) {}
	virtual void setVolume(float) {}
	virtual void setMuted(bool) {}
	virtual void setVisible(bool) {}
	virtual void setSize(int, int) {}
	virtual void setPreload(Preload) {}
	virtual void paint(void *, int, int, int, int) {}
	virtual bool hasVideo() const { return true; }
	virtual bool hasAudio() const { return true; }
	virtual bool supportsMuting() const { return false; }
	virtual void naturalSize(int &width, int &height);
	virtual float duration() const { return 0.0f; }
	virtual float currentTime() const { return 0.0f; }
	virtual float maxTimeSeekable() const { return 0.0f; }
	virtual double minTimeSeekable() const { return 0.0; }
	virtual void buffered(float &start, float &end) const { start = 0.0f; end = 0.0f; }
	virtual bool didLoadingProgress() const { return false; }
	virtual bool seeking() const { return false; }
	virtual bool paused() const { return m_paused; }
	virtual NetworkState networkState() const { return m_networkState; }
	virtual ReadyState readyState() const { return m_readyState; }
	virtual MovieLoadType movieLoadType() const { return static_cast<MovieLoadType>(0); }
	virtual void update(double) {}

private:
	MediaPlayerClient *m_client;
	char *m_url;
	std::vector<char *> m_tracks;
	std::vector<char *> m_trackLangs;
	bool m_paused;
	NetworkState m_networkState;
	ReadyState m_readyState;
	bool m_loading;
};

void MediaPlayerPsp2::clearTrack()
{
	m_tracks.clear();
	m_trackLangs.clear();
}

MediaPlayerPsp2::MediaPlayerPsp2(MediaPlayerClient *client)
	: m_client(client)
	, m_url(0)
	, m_paused(true)
	, m_loading(false)
{
}

MediaPlayer *MediaPlayer::create(MediaPlayerClient *client)
{
	return new MediaPlayerPsp2(client);
}

extern "C" int ScePsp2Compat_5E823096(const char *codecs)
{
	const char *avc = strstr(codecs, "avc1.");
	const char *cursor;
	if (avc != 0) {
		if (strlen(avc) <= 11)
			return MediaPlayer::PLAYABLE_STATUS_PROBABLY;
		cursor = avc + 11;
		while (*cursor != '\0' && (*cursor == ',' || *cursor == ' ' || *cursor == '\t' || *cursor == '\"'))
			++cursor;
	} else {
		cursor = codecs;
	}

	if (strlen(cursor) == 0)
		return MediaPlayer::PLAYABLE_STATUS_PROBABLY;
	if (strstr(cursor, "mp4a.40.2") != 0)
		return MediaPlayer::PLAYABLE_STATUS_PROBABLY;
	return MediaPlayer::PLAYABLE_STATUS_NOT_SUPPORTED;
}

extern "C" int ScePsp2Compat_0C5F9C06(const char *codecs)
{
	if (codecs == 0)
		return MediaPlayer::PLAYABLE_STATUS_PROBABLY;

	const char *avc = strstr(codecs, "avc1.");
	if (avc == 0)
		return MediaPlayer::PLAYABLE_STATUS_MAYBE;

	if (strlen(avc + 5) < 6)
		return MediaPlayer::PLAYABLE_STATUS_MAYBE;

	long level = strtol(avc + 9, 0, 16);
	if (level >= 10 && level <= 31)
		return MediaPlayer::PLAYABLE_STATUS_PROBABLY;
	return MediaPlayer::PLAYABLE_STATUS_NOT_SUPPORTED;
}

int MediaPlayerPsp2::supportsType(const char *type, const char *codecs)
{
	char *lowerCodecs = 0;
	int result = MediaPlayer::PLAYABLE_STATUS_NOT_SUPPORTED;

	if (codecs != 0) {
		size_t len = strlen(codecs) + 1;
		lowerCodecs = new char[len];
		strncpy(lowerCodecs, codecs, len);
		for (char *p = lowerCodecs; *p != '\0'; ++p) {
			if (*p >= 'A' && *p <= 'Z')
				*p = (char)(*p + ('a' - 'A'));
		}
	}

	if (type == 0 && codecs == 0) {
		result = MediaPlayer::PLAYABLE_STATUS_PROBABLY;
	} else if (strcasecmp(type, "application/x-mpegURL") == 0
		|| strcasecmp(type, "application/vnd.apple.mpegURL") == 0
		|| strcasecmp(type, "audio/mpegurl") == 0) {
		result = MediaPlayer::PLAYABLE_STATUS_PROBABLY;
	} else if (strcmp(type, "video/mp4") == 0) {
		int videoStatus = ScePsp2Compat_0C5F9C06(lowerCodecs);
		int audioStatus = ScePsp2Compat_5E823096(lowerCodecs);
		result = (audioStatus > videoStatus) ? videoStatus : audioStatus;
	}

	if (lowerCodecs != 0)
		delete[] lowerCodecs;
	return result;
}

int MediaPlayer::supportsType(const char *type, const char *codecs)
{
	return MediaPlayerPsp2::supportsType(type, codecs);
}

MediaPlayerPsp2::~MediaPlayerPsp2()
{
	if (m_url != 0)
		delete[] m_url;
	m_tracks.clear();
	m_trackLangs.clear();
}

void MediaPlayerPsp2::addTrack(const char *src, const char *lang)
{
	char *srcCopy = new char[strlen(src) + 1];
	strncpy(srcCopy, src, strlen(src) + 1);
	m_tracks.push_back(srcCopy);

	char *langCopy = new char[strlen(lang) + 1];
	strncpy(langCopy, lang, strlen(lang) + 1);
	m_trackLangs.push_back(langCopy);
}

void MediaPlayerPsp2::load(const char *url, const char *, const char *)
{
	if (strlen(url) < 6143) {
		if (m_url != 0)
			delete[] m_url;
		m_url = new char[strlen(url) + 1];
		strncpy(m_url, url, strlen(url) + 1);
	}
	m_loading = true;
	m_networkState = Loaded;
	m_readyState = HaveEnoughData;
	m_client->mediaPlayerNetworkStateChanged();
	m_client->mediaPlayerReadyStateChanged();
	m_loading = false;
}

void MediaPlayerPsp2::play()
{
	int parentAppId = -1;
	if (getenv("Parent_app_id") != 0) {
		char *endPtr = 0;
		parentAppId = (int)strtol(getenv("Parent_app_id"), &endPtr, 10);
	}

	SceAppMgrLaunchAppByUriOptParam optParam;
	memset(&optParam, 0, sizeof(optParam));
	optParam.launchMode = 0x00870000;
	optParam.launchCallbackId = -1;
	optParam.paramCallbackId = -1;
	optParam.creatorAppId = (parentAppId > 0) ? parentAppId : -1;

	uint64_t now = sceKernelGetProcessTimeWide();
	if (now - s_lastLaunchTime > 400000ULL) {
		s_lastLaunchTime = now;
		if (m_url != 0 && !m_loading) {
			char uriBuf[6180];
			strncpy(uriBuf, "videostreaming:play?", 21);

			size_t curLen = strlen(uriBuf);
			size_t urlLen = strlen(m_url);
			if ((int)(6143 - curLen) >= (int)(urlLen + 6)) {
				char *dst = uriBuf + curLen;
				strncpy(dst, "url=", 4);
				strncpy(dst + 4, "'", 1);
				dst += 5;
				strncpy(dst, m_url, urlLen);
				strncpy(dst + urlLen, "'", 2);
			}

			char keyBuf[14];
			memset(keyBuf, 0, sizeof(keyBuf));

			size_t count = m_tracks.size();
			if (count < m_trackLangs.size())
				count = m_trackLangs.size();

			for (int idx = 1; idx <= (int)count; ++idx) {
				snprintf(keyBuf, sizeof(keyBuf), "&sub%d=", idx);
				const char *trackSrc = m_tracks[idx - 1];
				size_t uriLen = strlen(uriBuf);
				size_t keyLen = strlen(keyBuf);
				size_t valLen = strlen(trackSrc);
				if ((int)(6143 - uriLen) >= (int)(keyLen + valLen + 2)) {
					char *dst = uriBuf + uriLen;
					strncpy(dst, keyBuf, keyLen);
					dst += keyLen;
					strncpy(dst, "'", 1);
					++dst;
					strncpy(dst, trackSrc, valLen);
					strncpy(dst + valLen, "'", 2);
				}

				memset(keyBuf, 0, sizeof(keyBuf));
				snprintf(keyBuf, sizeof(keyBuf), "&sub_lang%d=", idx);
				const char *trackLang = m_trackLangs[idx - 1];
				uriLen = strlen(uriBuf);
				keyLen = strlen(keyBuf);
				valLen = strlen(trackLang);
				if ((int)(6143 - uriLen) >= (int)(keyLen + valLen)) {
					char *dst = uriBuf + uriLen;
					strncpy(dst, keyBuf, keyLen);
					strncpy(dst + keyLen, trackLang, valLen + 1);
				}
			}

			int useArgFile = 1;
			sceAppMgrWorkDirMount(206, s_workDirMountPoint);
			char *argFilePath = new char[strlen(s_workDirMountPoint) + 10];
			snprintf(argFilePath, strlen(s_workDirMountPoint) + 10, "%svideo.txt", s_workDirMountPoint);
			FILE *fp = fopen(argFilePath, "w+");
			if (fp != 0) {
				size_t uriLen = strlen(uriBuf);
				if (fwrite(uriBuf, uriLen, 1, fp) != 1) {
					fclose(fp);
					useArgFile = 0;
				}
			} else {
				useArgFile = 0;
			}
			fclose(fp);

			if (useArgFile != 0)
				sceAppMgrLaunchAppByUri2("videostreaming:play?caller=webcore&arg_file='video.txt'", &optParam);
			else
				sceAppMgrLaunchAppByUri2(uriBuf, &optParam);

			delete[] argFilePath;
		}
	}

	m_paused = false;
}

void MediaPlayerPsp2::pause()
{
	m_paused = true;
}

void MediaPlayerPsp2::naturalSize(int &width, int &height)
{
	width = 0;
	height = 0;
}

} // namespace Manx
