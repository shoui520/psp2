/* The PREMO client: what its parts share. */
#ifndef REMOTEPLAY_PRECLI_PRECLI_H
#define REMOTEPLAY_PRECLI_PRECLI_H

#include <stdint.h>
#include <scetypes.h>
#include "sa.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PRECLI_BUFFER_SIZE	0x800

/* the PS3's search answer is at least this large */
#define PRECLI_SEARCH_ANSWER_MIN	156
#define PRECLI_SEARCH_ANSWER_MAX	1500

/* how the PS3 is reached */
enum {
	PRECLI_CONNECT_DIRECT = 1,
	PRECLI_CONNECT_ACCESS_POINT,
	PRECLI_CONNECT_INTERNET,
	PRECLI_CONNECT_INTERNET_GUEST
};

/* what a client is */
enum {
	PRECLI_CLIENT_PHONE,
	PRECLI_CLIENT_PC,
	PRECLI_CLIENT_VITA
};

/* PrecliInfo.videoCodec */
enum {
	PRECLI_VIDEO_M4V,
	PRECLI_VIDEO_AVC,
	PRECLI_VIDEO_AVC_CAVLC,
	PRECLI_VIDEO_M4HD
};

/* PrecliInfo.audioCodec */
enum {
	PRECLI_AUDIO_ATRAC,
	PRECLI_AUDIO_M4A
};

/* PrecliInfo.execMode */
enum {
	PRECLI_EXEC_VSH,
	PRECLI_EXEC_GAME,
	PRECLI_EXEC_PS1,
	PRECLI_EXEC_SUBDISPLAY
};

/* what the callback reports and why a session ended */
enum {
	PRECLI_EVENT_NONE,
	PRECLI_EVENT_CONNECTING,
	PRECLI_EVENT_CONNECTED,
	PRECLI_EVENT_RECONNECT,
	PRECLI_EVENT_RETRY,
	PRECLI_EVENT_FINISHED,
	PRECLI_EVENT_EXEC_MODE
};

/* PrecliStream.packetType's values that end the stream */
#define PRECLI_PACKET_FINISH	1
#define PRECLI_PACKET_RECONNECT	125

/* the registration with a PS3, as savedata0:remoteplay.dat keeps it */
typedef struct PrecliRecord {
	uint8_t apSsid[33];
	uint8_t apKey[64];
	char apName[61];
	char psnLoginId[65];
	uint8_t ps3Mac[6];
	char ps3Nickname[125];
	uint8_t keyType;
	uint8_t key[16];
} PrecliRecord;

/* this system, as the PS3 knows it, and how it plays */
typedef struct PrecliClient {
	uint8_t id[16];
	uint8_t mac[6];
	const char *type;
	char mode;
	char audioDelay;
	char hdEnabled;
} PrecliClient;

/* what authorizes a session's connections and encrypts them */
typedef struct PrecliAuth {
	uint8_t nonce[16];
	uint8_t iv[16];
	uint8_t key[16];
	char header[28];
	uint8_t encrypted;
} PrecliAuth;

/* the PS3's answers and the session's settings */
typedef struct PrecliInfo {
	int bitrateLevel;
	unsigned int width;
	unsigned int height;
	char nickname[125];
	char host[32];
	uint16_t port;
	char sessionId[25];
	SceNetSockaddrIn addr;
	uint32_t flags;
	uint16_t videoPort;
	uint16_t audioPort;
	uint8_t videoCodec;
	uint8_t audioCodec;
	char connectType;
	char execMode;
	char touchEnabled;
} PrecliInfo;

typedef void (*PrecliCallback)(int event, int value, void *arg);

typedef struct PrecliConfig {
	PrecliRecord record;
	PrecliClient client;
	PrecliAuth auth;
	PrecliInfo info;
	PrecliCallback callback;
	void *callbackArg;
} PrecliConfig;

/* reads a connection's lines */
typedef struct PrecliReader {
	SaSocket *sock;
	char buf[1024];
	unsigned int pos;
	unsigned int size;
} PrecliReader;

/* what is in front of a packet's data */
typedef struct PrecliPacket {
	uint8_t version;
	uint8_t type;
	uint16_t sequence;
	uint32_t timestamp;
	uint32_t source;
	uint8_t flags[20];
	uint8_t data[1];
} PrecliPacket;

#define PRECLI_PACKET_HEADER_SIZE	32
#define PRECLI_PACKET_TYPE(packet)	((packet)->type & 0x7F)
#define PRECLI_PACKET_LAST(packet)	((packet)->type & 0x80)

/* PrecliPacket.flags */
#define PRECLI_FLAG_VIDEO_ENCRYPTED	10
#define PRECLI_FLAG_FRAME		11
#define PRECLI_FLAG_AUDIO_ENCRYPTED	14
#define PRECLI_FLAG_EXEC_MODE		14
/* flags[PRECLI_FLAG_FRAME] */
#define PRECLI_FRAME_TYPE_MASK		0x03
#define PRECLI_FRAME_HIDDEN		0x08

/* a stream of packets in an HTTP answer's chunks */
typedef struct PrecliStream {
	const PrecliConfig *config;
	PrecliReader reader;
	SaRing ring;
	int encryptedFlag;
	int packetMax;
	int chunkSize;
	int lineSize;
	int received;
	uint32_t keyTimestamp;
	uint32_t timestamp;
	PrecliPacket *packet;
	char buf[PRECLI_BUFFER_SIZE];
	uint8_t packetType;
	char state;
	char flush;
} PrecliStream;

/* wakes the PS3 on the home network and finds its address */
typedef struct PrecliSearch {
	SaSocket sock;
	char aborted;
} PrecliSearch;

typedef struct PrecliSession {
	PrecliConfig *config;
	SaSocket sock;
	char *buf;
	PrecliReader reader;
	uint16_t wakePort;
	char aborted;
} PrecliSession;

/* PrecliDecoder.initialized */
#define PRECLI_DECODER_LIBRARY_MEMORY	0x01
#define PRECLI_DECODER_LIBRARY		0x02
#define PRECLI_DECODER_DECODER		0x04
#define PRECLI_DECODER_FRAME_MEMORY	0x08

typedef struct PrecliDecoderCtrl {
	unsigned int handle;
	unsigned int frameBuf;
	unsigned int frameSize;
} PrecliDecoderCtrl;

typedef struct PrecliDecoder {
	int codec;
	unsigned int pitch;
	unsigned int width;
	unsigned int height;
	int initialized;
	unsigned int libraryMemory;
	unsigned int frameMemory;
	PrecliDecoderCtrl ctrl;
} PrecliDecoder;

typedef struct PrecliVideo {
	PrecliStream stream;
	const PrecliConfig *config;
	SaSocket sock;
	PrecliDecoder decoder;
	char aborted;
	uint8_t hidden;
	uint8_t execMode;
} PrecliVideo;

/* SceAudiocodec's work area for AAC */
typedef struct PrecliAudioDecoder {
	int error;
	void *work;
	int workSize;
	int reserved;
	const void *in;
	int inSize;
	void *out;
	int outSize;
	uint8_t inited;
	int frameSize;
	int sampleRate;
	uint8_t sbr;
	uint32_t param[12];
} PrecliAudioDecoder;

typedef struct PrecliAudio {
	PrecliStream stream;
	const PrecliConfig *config;
	SaSocket sock;
	int dropCount;
	int keepCount;
	int startCount;
	int delay;
	PrecliAudioDecoder decoder;
	uint16_t waitCount;
} PrecliAudio;

/* a pad report, as the PS3 takes it */
typedef struct PrecliPadValue {
	uint8_t high;
	uint8_t low;
} PrecliPadValue;

typedef struct PrecliPadTouch {
	uint8_t state;
	uint8_t force;
	uint8_t x[2];
	uint8_t y[2];
} PrecliPadTouch;

typedef struct PrecliPadData {
	uint8_t type;
	uint8_t status;
	PrecliPadValue size;
	PrecliPadValue buttons[2];
	/* the right stick, then the left */
	PrecliPadValue sticks[4];
	PrecliPadTouch touches[6];
} PrecliPadData;

typedef struct PrecliPad {
	const PrecliConfig *config;
	int index;
	SaSocket sock;
	PrecliReader reader;
	SaQueue queue;
	char buf[PRECLI_BUFFER_SIZE];
} PrecliPad;

/* PrecliCtrlRequest.type */
enum {
	PRECLI_CTRL_FINISH = 100,
	PRECLI_CTRL_CHANGE_BITRATE,
	PRECLI_CTRL_AV_START
};

typedef struct PrecliCtrlRequest {
	int type;
	int bitrate;
	int maxBitrate;
} PrecliCtrlRequest;

typedef struct PrecliCtrl {
	const PrecliConfig *config;
	PrecliAuth auth;
	SaSocket sock;
	PrecliReader reader;
	SaQueue queue;
	char buf[PRECLI_BUFFER_SIZE];
} PrecliCtrl;

typedef struct PrecliWork {
	PrecliSession session;
	PrecliVideo video;
	PrecliAudio audio;
	PrecliPad pad;
	PrecliCtrl ctrl;
	PrecliConfig config;
	SaQueue queue;
} PrecliWork;

/* Precli.state */
enum {
	PRECLI_STATE_IDLE,
	PRECLI_STATE_RUNNING,
	PRECLI_STATE_CONNECTED
};

typedef struct Precli {
	PrecliCallback callback;
	void *callbackArg;
	PrecliSearch search;
	PrecliWork work;
	char aborted;
	char state;
} Precli;

typedef struct PrecliRegist {
	SaSocket sock;
	char mode;
	char aborted;
} PrecliRegist;

/* precli.c */
int precliRecordHasMac(const PrecliRecord *record);
void precliClientInit(PrecliClient *client, char mode);
void precliAbort(Precli *precli);
void precliTerm(Precli *precli);
int precliInit(Precli *precli, const PrecliRecord *record, char mode, PrecliCallback callback,
	       void *callbackArg);
int precliRun(Precli *precli, const char *types, int num);
int precliSetBitrate(Precli *precli, int level);
int precliSendPad(Precli *precli, const PrecliPadData *data);
int precliSetAudioDelay(Precli *precli, char delay);
void precliSetHdEnabled(Precli *precli, char enabled);
void precliGetInfo(Precli *precli, unsigned int *width, unsigned int *height, const char **nickname,
		   uint8_t *touchEnabled);

/* precliAudio.c */
void precliAudioTerm(PrecliAudio *audio);
int precliAudioInit(PrecliAudio *audio, const PrecliConfig *config);
int precliAudioRun(PrecliAudio *audio, int *event);
int precliAudioAbort(PrecliAudio *audio);
void precliAudioSetDelay(PrecliAudio *audio, int delay);

/* precliAuth.c */
void precliAuthInit(PrecliAuth *auth, const PrecliRecord *record);
void precliAuthMakeHeaderWithIv(PrecliAuth *auth, const PrecliClient *client, const void *iv);
void precliAuthMakeHeader(PrecliAuth *auth, const PrecliClient *client);

/* precliCtrl.c */
int precliCtrlInit(PrecliCtrl *ctrl, const PrecliConfig *config);
void precliCtrlAbort(PrecliCtrl *ctrl);
void precliCtrlTerm(PrecliCtrl *ctrl);
int precliCtrlRun(PrecliCtrl *ctrl);
void precliCtrlSetBitrate(PrecliCtrl *ctrl, int bitrate, int maxBitrate);
void precliCtrlStartAv(PrecliCtrl *ctrl);

/* precliSearch.c */
int precliSearch(PrecliSearch *search, const PrecliRecord *record, const uint8_t *wakeMac,
		 unsigned int *addr);
int precliSearchAbort(PrecliSearch *search);

/* precliSession.c */
int precliSessionInit(PrecliSession *session, PrecliConfig *config, uint16_t wakePort);
void precliSessionTerm(PrecliSession *session);
int precliSessionConnect(PrecliSession *session);
void precliSessionAbort(PrecliSession *session);

/* precliRegist.c */
int precliRegistInit(PrecliRegist *regist, char mode);
int precliRegist(PrecliRegist *regist, unsigned int pin, PrecliRecord *record, uint8_t *mac);
int precliRegistAbort(PrecliRegist *regist);
void precliRegistTerm(PrecliRegist *regist);

/* precliPad.c */
int precliPadSend(PrecliPad *pad, const PrecliPadData *data);
void precliPadTerm(PrecliPad *pad);
int precliPadInit(PrecliPad *pad, const PrecliConfig *config);
int precliPadRun(PrecliPad *pad);
void precliPadAbort(PrecliPad *pad);

/* precliInfo.c */
int precliInfoInit(PrecliInfo *info);
int precliInfoSetHost(PrecliInfo *info, const char *host);
const char *precliInfoGetHost(const PrecliInfo *info);
int precliInfoSetPort(PrecliInfo *info, uint16_t port);
int precliInfoGetPort(const PrecliInfo *info);
int precliInfoSetSessionId(PrecliInfo *info, const char *sessionId);
const char *precliInfoGetSessionId(const PrecliInfo *info);
void precliInfoSetAddr(PrecliInfo *info, const SceNetSockaddrIn *addr);
const SceNetSockaddrIn *precliInfoGetAddr(const PrecliInfo *info);
void precliInfoSetAvPorts(PrecliInfo *info, uint16_t videoPort, uint16_t audioPort);
void precliInfoGetAvPorts(const PrecliInfo *info, uint16_t *videoPort, uint16_t *audioPort);
void precliInfoSetVideoCodec(PrecliInfo *info, char codec);
void precliInfoSetAudioCodec(PrecliInfo *info, char codec);
char precliInfoGetVideoCodec(const PrecliInfo *info);
char precliInfoGetAudioCodec(const PrecliInfo *info);
int precliInfoIsValid(const PrecliInfo *info);
int precliInfoGetBitrate(const PrecliInfo *info);
int precliInfoSetNickname(PrecliInfo *info, const char *nickname);

/* precliReader.c */
void precliReaderInit(PrecliReader *reader, SaSocket *sock);
int precliReaderGetLine(PrecliReader *reader, char *line, int size, int *length);

/* precliStream.c */
int precliStreamReceive(PrecliStream *stream, void *cipher, uint8_t keyFrame);

/* precliClock.c */
void precliClockSet(char stream, uint32_t timestamp);
uint32_t precliClockGet(char stream);
void precliClockGetTime(int *sec, int *usec);

/* precliVideo.c */
int precliVideoTerm(PrecliVideo *video);
int precliVideoInit(PrecliVideo *video, const PrecliConfig *config);
int precliVideoRun(PrecliVideo *video, int *event);
void precliVideoAbort(PrecliVideo *video);

/* the decoders */
int precliM4aStart(void);
void precliM4aStop(void);
void precliM4aTerm(PrecliAudioDecoder *decoder);
int precliM4aInit(PrecliAudioDecoder *decoder);
int precliM4aDecode(PrecliAudioDecoder *decoder, const void *in, int size, void *out);
int precliAtracStart(void);
void precliAtracStop(void);
int precliAtracInit(PrecliAudioDecoder *decoder, int frameSize);
void precliAtracTerm(PrecliAudioDecoder *decoder);
int precliAtracDecode(PrecliAudioDecoder *decoder, const void *in, int size, void *out);
int precliAvcStart(void);
void precliAvcStop(void);
int precliAvcTerm(PrecliDecoder *decoder);
int precliAvcInit(PrecliDecoder *decoder, int codec, unsigned int width, unsigned int height,
		  int streams);
int precliAvcDecode(PrecliDecoder *decoder, uint32_t timestamp, void *in, int size, int *used,
		    void *out, char *finished);
int precliAvcFlush(PrecliDecoder *decoder);
int precliM4vStart(void);
void precliM4vStop(void);
int precliM4vTerm(PrecliDecoder *decoder);
int precliM4vInit(PrecliDecoder *decoder, unsigned int width, unsigned int height, int streams);
int precliM4vDecode(PrecliDecoder *decoder, uint32_t timestamp, void *in, int size, int *used,
		    void *out, char *finished);
int precliM4vFlush(PrecliDecoder *decoder);

/* precliAvCommon.c: the decoders' memory */
extern SceUID g_precliCodecBlock;

void precliAvTerm(void);
int precliAvInit(void);
void precliAvTrace(void);

/* precliBase64.c */
int precliBase64Encode(const void *data, char *text, int size);
int precliBase64Decode(const char *text, int size, void *data, int max);

/* precliCipher.c: AES-128-CBC */
int precliCipherInit(void *cipher);
void precliCipherTerm(void *cipher);
void precliCipherEncryptTo(void *cipher, const void *in, void *out, SceSize size, const void *key,
			   const void *iv);
void precliCipherEncrypt(void *cipher, void *data, SceSize size, const void *key, const void *iv);
void precliCipherDecrypt(void *cipher, void *data, SceSize size, const void *key, const void *iv);
void precliRandomSeed(void);
int precliRandomGet(void);

#ifdef __cplusplus
}
#endif

#endif /* REMOTEPLAY_PRECLI_PRECLI_H */
