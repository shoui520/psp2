/*
 * SceMgVideo's calls from user mode: MagicGate video licences (the keyring and its records),
 * record streams and the cipher that decrypts protected MP4 files. Calls with more than four
 * arguments take the rest in an argument block; the stub library packs it.
 */
#ifndef _MGVIDEO_MGVIDEO_H
#define _MGVIDEO_MGVIDEO_H

#include <stdint.h>
#include <magicgate/magicgate.h>

#ifdef __cplusplus
extern "C" {
#endif

/* SceMgVideo results, inferred from the driver's control flow and parser mapping */
#define SCE_MGVIDEO_ERROR_NOT_SUPPORTED		-2142191615	/* 0x8050c001 */
#define SCE_MGVIDEO_ERROR_INVALID_ARGUMENT	-2142191614	/* 0x8050c002 */
#define SCE_MGVIDEO_ERROR_INVALID_DATA		-2142191613	/* 0x8050c003 */
#define SCE_MGVIDEO_ERROR_NO_MEMORY		-2142191612	/* 0x8050c004 */
#define SCE_MGVIDEO_ERROR_INTERNAL		-2142191611	/* 0x8050c005 */
#define SCE_MGVIDEO_ERROR_INVALID_HANDLE	-2142191599	/* 0x8050c011 */
#define SCE_MGVIDEO_ERROR_NOT_INITIALIZED	-2142191598	/* 0x8050c012 */
#define SCE_MGVIDEO_ERROR_INVALID_STATE		-2142191597	/* 0x8050c013 */
#define SCE_MGVIDEO_ERROR_AUTH_MISMATCH		-2142191596	/* 0x8050c014 */
#define SCE_MGVIDEO_ERROR_BUSY			-2142191595	/* 0x8050c015 */
#define SCE_MGVIDEO_ERROR_RECORD_ERROR		-2142191594	/* 0x8050c016 */
#define SCE_MGVIDEO_ERROR_NO_MEDIA		-2142191583	/* 0x8050c021 */
#define SCE_MGVIDEO_ERROR_MEDIA_CHANGED		-2142191582	/* 0x8050c022 */
#define SCE_MGVIDEO_ERROR_MEDIA_WRITE_ERROR	-2142191581	/* 0x8050c023 */
#define SCE_MGVIDEO_ERROR_MEDIA_READ_ERROR	-2142191580	/* 0x8050c024 */
#define SCE_MGVIDEO_ERROR_MEDIA_CORRUPT		-2142191579	/* 0x8050c025 */
#define SCE_MGVIDEO_ERROR_MEDIA_FULL		-2142191578	/* 0x8050c026 */
#define SCE_MGVIDEO_ERROR_MEDIA_NOT_SUPPORTED	-2142191577	/* 0x8050c027 */
#define SCE_MGVIDEO_ERROR_INVALID_RECORD	-2142191567	/* 0x8050c031 */
#define SCE_MGVIDEO_ERROR_REVOKED		-2142191566	/* 0x8050c032 */
#define SCE_MGVIDEO_ERROR_UNSUPPORTED_FORMAT	-2142191565	/* 0x8050c033 */
#define SCE_MGVIDEO_ERROR_POLICY_DENIED		-2142191551	/* 0x8050c041 */
#define SCE_MGVIDEO_ERROR_CLOCK_REQUIRED	-2142191550	/* 0x8050c042 */
#define SCE_MGVIDEO_ERROR_BEFORE_PLAY_PERIOD	-2142191549	/* 0x8050c043 */
#define SCE_MGVIDEO_ERROR_EXPIRED		-2142191548	/* 0x8050c044 */
#define SCE_MGVIDEO_ERROR_COUNT_EXCEEDED	-2142191547	/* 0x8050c045 */
#define SCE_MGVIDEO_ERROR_PLAYBACK_RESTRICTED	-2142191546	/* 0x8050c046 */
#define SCE_MGVIDEO_ERROR_DEVICE_MISMATCH	-2142191545	/* 0x8050c047 */
#define SCE_MGVIDEO_ERROR_EMPTY_KEY_BLOCK	-2142191544	/* 0x8050c048 */
#define SCE_MGVIDEO_ERROR_PERIOD_NOT_STARTED	-2142191538	/* 0x8050c04e */
#define SCE_MGVIDEO_ERROR_BUFFER_TOO_LARGE	-2142191535	/* 0x8050c051 */

typedef struct MgVideoUserBuffer {
	void *data;
	unsigned int size;
} MgVideoUserBuffer;

typedef struct MgVideoStreamOpenArguments {
	const MgVideoUserBuffer *keyring;
	const MgVideoUserBuffer *recordInput;
	const MgVideoUserBuffer *input;
	uint32_t uninterpretedMetadata;
} MgVideoStreamOpenArguments;

typedef struct MgVideoCipherOpenArguments {
	unsigned int copySize;
	uint32_t uninterpretedMetadata;
} MgVideoCipherOpenArguments;

typedef struct MgVideoCipherStreamArguments {
	unsigned int size;
	unsigned int totalSize;
	unsigned int *processed;
	uint32_t uninterpretedMetadata;
} MgVideoCipherStreamArguments;

typedef struct MgVideoCipherBufferArguments {
	unsigned int size;
	uint32_t blockIndex;
	uint8_t uninterpretedMetadata[8];
} MgVideoCipherBufferArguments;

typedef struct MgVideoCipherEncryptArguments {
	unsigned int size;
	unsigned int totalSize;
	unsigned int *processed;
	uint32_t blockIndex;
	uint8_t uninterpretedMetadata[8];
} MgVideoCipherEncryptArguments;

typedef struct MgVideoBlockRemoveArguments {
	const int16_t *blockNumbers;
	int blockCount;
	const MgVideoUserBuffer *input;
	unsigned int copySize;
	uint8_t uninterpretedMetadata[8];
} MgVideoBlockRemoveArguments;

typedef struct MgVideoPlaybackQueryArguments {
	const MgVideoUserBuffer *input;
	int mode;
	unsigned int copySize;
	uint32_t uninterpretedMetadata;
} MgVideoPlaybackQueryArguments;

typedef struct MgVideoKeyringReplaceArguments {
	const MgVideoUserBuffer *keyring;
	const MgVideoUserBuffer *input;
	const MgVideoUserBuffer *recordInput;
	const MgVideoUserBuffer *replacementInput;
	uint8_t uninterpretedMetadata[8];
} MgVideoKeyringReplaceArguments;

typedef struct MgVideoPlaybackUpdateArguments {
	const MgVideoUserBuffer *keyring;
	const MgVideoUserBuffer *input;
	const MgVideoUserBuffer *recordInput;
	const MgVideoUserBuffer *replacementInput;
	const MgVideoUserBuffer *optionInput;
	const void *extensionInput;
	uint8_t uninterpretedMetadata[8];
} MgVideoPlaybackUpdateArguments;

/* the memory card's file group */
typedef struct MgVideoFileGroupInfo {
	MagicGateFileIdentity identity;
	uint64_t creationTick;
	uint64_t modificationTick;
	uint32_t zeroTrailer[4];
} MgVideoFileGroupInfo;

struct MgVideoBoxHeader;

int SceMgVideo_C62CA5A7(int type, int flags, int options);
int SceMgVideo_D6EE7B53(int handle);
int SceMgVideo_4C014C4D(int handle, int index, int flags);
int SceMgVideo_8CDC8D33(int handle, int index);
int SceMgVideo_11FF1A1B(int handle);
int SceMgVideo_BCC6E991(int handle, unsigned int index, const MgVideoUserBuffer *recordInput,
			const MgVideoUserBuffer *input);
int SceMgVideo_E9367823(int handle, unsigned int index, int blockNumber,
			const MgVideoStreamOpenArguments *inputArguments);
int SceMgVideo_8A803FB4(int handle);
int SceMgVideo_3F3E3A8E(int handle, const struct MgVideoBoxHeader *input, int size,
			const MgVideoCipherOpenArguments *inputArguments);
int SceMgVideo_553C65CB(int handle);
int SceMgVideo_CD12E1AC(int handle, unsigned int selection);
int SceMgVideo_5A62101E(unsigned int handle, void *output, const void *input, unsigned int size);
int SceMgVideo_1F9409D1(unsigned int handle, void *output, const void *input,
			const MgVideoCipherStreamArguments *inputArguments);
int SceMgVideo_0F3F58E3(int handle, unsigned int index, const MgVideoUserBuffer *recordInput,
			const MgVideoBlockRemoveArguments *inputArguments);
int SceMgVideo_F46B72E6(int handle);
int SceMgVideo_A271BBED(int handle);
int SceMgVideo_0F6359B1(int handle, void *output, unsigned int outputSize,
			const MgVideoPlaybackQueryArguments *inputArguments);
int SceMgVideo_18D553EB(int handle, MgVideoFileGroupInfo *output, unsigned int size);
int SceMgVideo_FBF16BC5(int handle, const MgVideoUserBuffer *output);
int SceMgVideo_03F7BC67(int handle, unsigned int index, int blockNumber,
			const MgVideoPlaybackUpdateArguments *inputArguments);

/* the stub library's calls (names ours) */
int sceMgVideoWaitRecord(int handle, int index, int flags);
int sceMgVideoSignalRecord(int handle, int index);
int sceMgVideoInitializeKeyring(int handle);
int sceMgVideoLoadRecord(int handle, unsigned int index, const MgVideoUserBuffer *recordInput,
			 const MgVideoUserBuffer *input);
int sceMgVideoOpenRecordStream(int handle, unsigned int index, int blockNumber,
			       const MgVideoUserBuffer *keyring,
			       const MgVideoUserBuffer *recordInput, const MgVideoUserBuffer *input);
int sceMgVideoCloseRecordStream(int handle);
int sceMgVideoOpenCipher(int handle, const struct MgVideoBoxHeader *input, int size);
int sceMgVideoCloseCipher(int handle);
int sceMgVideoIsCipherKeySelected(int handle, unsigned int selection);
int sceMgVideoDecryptBuffer(unsigned int handle, void *output, const void *input,
			    unsigned int size);
int sceMgVideoDecryptStream(unsigned int handle, void *output, const void *input,
			    unsigned int size, unsigned int totalSize, unsigned int *processed);
int sceMgVideoRemoveBlocks(int handle, unsigned int index, const MgVideoUserBuffer *recordInput,
			   const int16_t *blockNumbers, int blockCount,
			   const MgVideoUserBuffer *input);
int sceMgVideoSaveKeyring(int handle);
int sceMgVideoResetKeyring(int handle);
int sceMgVideoQueryPlayback(int handle, void *output, unsigned int outputSize,
			    const MgVideoUserBuffer *input, int mode);
int sceMgVideoExportEkb2Record(int handle, const MgVideoUserBuffer *output);
int sceMgVideoUpdatePlayback(int handle, unsigned int index, int blockNumber,
			     const MgVideoUserBuffer *keyring, const MgVideoUserBuffer *input,
			     const MgVideoUserBuffer *recordInput,
			     const MgVideoUserBuffer *replacementInput,
			     const MgVideoUserBuffer *optionInput, const void *extensionInput);

#ifdef __cplusplus
}
#endif

#endif /* _MGVIDEO_MGVIDEO_H */
