#ifndef MANX_MEDIA_PLAYER_H
#define MANX_MEDIA_PLAYER_H

#include <stdint.h>

namespace Manx {

class MediaPlayerClient {
public:
	virtual ~MediaPlayerClient() {}

	virtual void mediaPlayerNetworkStateChanged() = 0;
	virtual void mediaPlayerReadyStateChanged() = 0;
	virtual void mediaPlayerVolumeChanged(float volume) = 0;
	virtual void mediaPlayerMuteChanged(bool mute) = 0;
	virtual void mediaPlayerTimeChanged() = 0;
	virtual void mediaPlayerDurationChanged() = 0;
	virtual void mediaPlayerRateChanged() = 0;
	virtual void mediaPlayerPlaybackStateChanged() = 0;
	virtual void mediaPlayerRepaint() = 0;
	virtual void mediaPlayerSizeChanged() = 0;
	virtual void mediaPlayerEngineUpdated() = 0;
	virtual void mediaPlayerFirstVideoFrameAvailable() = 0;
	virtual void mediaPlayerCharacteristicChanged() = 0;
	virtual void mediaPlayerUpdateCanvasHandle(bool isCanvasMode, uint32_t canvasHandle) = 0;
	virtual bool mediaPlayerIsPaused() const = 0;
	virtual bool mediaPlayerAcceleratedCompositingEnabled() = 0;
	virtual bool mediaPlayerIsActive() const = 0;
	virtual bool mediaPlayerIsVisible() const = 0;
};

class MediaPlayer {
public:
	enum PlayableStatus {
		PLAYABLE_STATUS_NOT_SUPPORTED = 0,
		PLAYABLE_STATUS_MAYBE = 1,
		PLAYABLE_STATUS_PROBABLY = 2,
	};

	enum NetworkState {
		Empty = 0,
		Idle = 1,
		Loading = 2,
		Loaded = 3,
		FormatError = 4,
		NetworkError = 5,
		DecodeError = 6,
	};

	enum ReadyState {
		HaveNothing = 0,
		HaveMetadata = 1,
		HaveCurrentData = 2,
		HaveFutureData = 3,
		HaveEnoughData = 4,
	};

	enum Preload {
		None = 0,
		MetaData = 1,
		Auto = 2,
	};

	enum MovieLoadType {
		MovieLoadTypeUnspecified = 0,
		Download = 1,
		StoredStream = 2,
		LiveStream = 3,
	};

	static MediaPlayer *create(MediaPlayerClient *client);
	static int supportsType(const char *type, const char *codecs);

	virtual ~MediaPlayer() {}

	virtual void clearTrack() = 0;
	virtual void addTrack(const char *src, const char *lang) = 0;
	virtual void load(const char *url, const char *type, const char *codecs) = 0;
	virtual void cancelLoad() = 0;
	virtual void prepareToPlay() = 0;
	virtual void play() = 0;
	virtual void pause() = 0;
	virtual void seek(float time) = 0;
	virtual void setRate(float rate) = 0;
	virtual void setVolume(float volume) = 0;
	virtual void setMuted(bool muted) = 0;
	virtual void setVisible(bool visible) = 0;
	virtual void setSize(int width, int height) = 0;
	virtual void setPreload(Preload preload) = 0;
	virtual void paint(void *context, int x, int y, int width, int height) = 0;
	virtual bool hasVideo() const = 0;
	virtual bool hasAudio() const = 0;
	virtual bool supportsMuting() const = 0;
	virtual void naturalSize(int &width, int &height) = 0;
	virtual float duration() const = 0;
	virtual float currentTime() const = 0;
	virtual float maxTimeSeekable() const = 0;
	virtual double minTimeSeekable() const = 0;
	virtual void buffered(float &start, float &end) const = 0;
	virtual bool didLoadingProgress() const = 0;
	virtual bool seeking() const = 0;
	virtual bool paused() const = 0;
	virtual NetworkState networkState() const = 0;
	virtual ReadyState readyState() const = 0;
	virtual MovieLoadType movieLoadType() const = 0;
	virtual void update(double interval) = 0;
};

} // namespace Manx

#endif /* MANX_MEDIA_PLAYER_H */
