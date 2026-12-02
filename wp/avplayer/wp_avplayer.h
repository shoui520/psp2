#ifndef WP_AVPLAYER_WP_AVPLAYER_H
#define WP_AVPLAYER_WP_AVPLAYER_H

#include "wp_sdk.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void *WpAvPlayerHandle;

typedef enum WpAvPlayerEvents {
	WP_AVPLAYER_STATE_STOP  = 0x01,
	WP_AVPLAYER_STATE_READY = 0x02,
	WP_AVPLAYER_STATE_PLAY  = 0x03,
	WP_AVPLAYER_STATE_PAUSE = 0x04,
	WP_AVPLAYER_STATE_BUFFERING = 0x05,
	WP_AVPLAYER_STATE_TIMED_TEXT_DELIVERY = 0x10,
	WP_AVPLAYER_STATE_WARNING_ID = 0x20,
	WP_AVPLAYER_STATE_ENCRYPTION = 0x30
} WpAvPlayerEvents;

typedef enum WpAvPlayerStreamType {
	WP_AVPLAYER_VIDEO = 0,
	WP_AVPLAYER_AUDIO = 1,
	WP_AVPLAYER_TIMEDTEXT = 2,
	WP_AVPLAYER_UNKNOWN = 3
} WpAvPlayerStreamType;

typedef struct WpAvPlayerMemAllocator {
	void *objectPointer;
	void *(*allocate)(void *arg, uint32_t alignment, uint32_t size);
	void (*deallocate)(void *arg, void *memory);
	void *(*allocateTexture)(void *arg, uint32_t alignment, uint32_t size);
	void (*deallocateTexture)(void *arg, void *memory);
} WpAvPlayerMemAllocator;

typedef struct WpAvPlayerFileReplacement {
	void *objectPointer;
	int (*open)(void *arg, const char *filename);
	int (*close)(void *arg);
	int (*readOffset)(void *arg, uint8_t *buffer, uint64_t position, uint32_t length);
	uint64_t (*size)(void *arg);
} WpAvPlayerFileReplacement;

typedef struct WpAvPlayerEventReplacement {
	void *objectPointer;
	void (*eventCallback)(void *arg, int32_t argEventId, int32_t argSourceId, void *argEventData);
} WpAvPlayerEventReplacement;

/* Exact 0.996.070 SceAvPlayerInitData (68 bytes = 17 uint32s) */
typedef struct WpAvPlayerInitData {
	WpAvPlayerMemAllocator memoryReplacement;
	WpAvPlayerFileReplacement fileReplacement;
	WpAvPlayerEventReplacement eventReplacement;
	int32_t debugLevel;
	uint32_t basePriority;
	int32_t numOutputVideoFrameBuffers;
	uint8_t autoStart;
	uint8_t reserved[3];
	const char *defaultLanguage;
} WpAvPlayerInitData;

typedef struct WpAvPlayerAudioInfo {
	uint16_t channelCount;
	uint8_t reserved[2];
	uint32_t sampleRate;
	uint32_t size;
	uint8_t languageCode[4];
} WpAvPlayerAudioInfo;

typedef struct WpAvPlayerVideoInfo {
	uint32_t width;
	uint32_t height;
	float aspectRatio;
	uint8_t languageCode[4];
} WpAvPlayerVideoInfo;

typedef struct WpAvPlayerStreamInfo {
	uint32_t type;
	uint32_t reserved;
	union {
		WpAvPlayerAudioInfo audio;
		WpAvPlayerVideoInfo video;
	} details;
	uint32_t duration;
	uint32_t startTime;
} WpAvPlayerStreamInfo;

typedef struct WpAvPlayerFrameInfo {
	uint8_t *pData;
	uint32_t reserved;
	uint64_t timeStamp;
	union {
		WpAvPlayerAudioInfo audio;
		WpAvPlayerVideoInfo video;
	} details;
} WpAvPlayerFrameInfo;

WpAvPlayerHandle sceAvPlayerInit(WpAvPlayerInitData *init);
int32_t sceAvPlayerClose(WpAvPlayerHandle handle);
int32_t sceAvPlayerAddSource(WpAvPlayerHandle handle, const char *filename);
int32_t sceAvPlayerSetLooping(WpAvPlayerHandle handle, SceBool loop);
int32_t sceAvPlayerStreamCount(WpAvPlayerHandle handle);
int32_t sceAvPlayerGetStreamInfo(WpAvPlayerHandle handle, uint32_t streamId, WpAvPlayerStreamInfo *info);
int32_t sceAvPlayerEnableStream(WpAvPlayerHandle handle, uint32_t streamId);
int32_t sceAvPlayerStart(WpAvPlayerHandle handle);
int32_t sceAvPlayerStop(WpAvPlayerHandle handle);
SceBool sceAvPlayerIsActive(WpAvPlayerHandle handle);
SceBool sceAvPlayerGetAudioData(WpAvPlayerHandle handle, WpAvPlayerFrameInfo *audioInfo);
SceBool sceAvPlayerGetVideoData(WpAvPlayerHandle handle, WpAvPlayerFrameInfo *videoInfo);

#ifdef __cplusplus
}
#endif

#endif
