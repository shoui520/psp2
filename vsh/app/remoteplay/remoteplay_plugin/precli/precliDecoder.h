/* What SceVideodecUser gives system software to decode AVC and MPEG-4 video with. */
#ifndef REMOTEPLAY_PRECLI_DECODER_H
#define REMOTEPLAY_PRECLI_DECODER_H

#include <avcdec.h>
#include <videodec.h>

#define VIDEODEC_TYPE_HW_M4VDEC		0x1002U
#define M4VDEC_ERROR_ES_BUFFER_FULL	((int)0x8062090A)

/* PrecliDecoder's memory, but for AVC's frames */
#define PRECLI_DECODER_MEMORY_ALIGN	0x40000

typedef struct M4vdecQueryDecoderInfo {
	SceUInt32 horizontal;
	SceUInt32 vertical;
	SceUInt32 maxStreamSize;
} M4vdecQueryDecoderInfo;

/* a decoded picture without AVC's stream information */
typedef struct M4vdecPicture {
	SceSize size;
	SceAvcdecFrame frame;
	SceUInt32 info[6];
} M4vdecPicture;

typedef struct M4vdecArrayPicture {
	SceUInt32 numOfOutput;
	SceUInt32 numOfElm;
	M4vdecPicture **pPicture;
} M4vdecArrayPicture;

int sceVideodecQueryMemSizeInternal(SceUInt32 codecType, const SceVideodecQueryInitInfo *initInfo,
				    SceVideodecMemInfo *memInfo);
int sceVideodecInitLibraryWithUnmapMemInternal(SceUInt32 codecType, SceVideodecCtrl *ctrl,
					       const SceVideodecQueryInitInfo *initInfo);
int sceAvcdecQueryDecoderMemSizeInternal(SceUInt32 codecType,
					 const SceAvcdecQueryDecoderInfo *decoderInfo,
					 SceAvcdecDecoderInfo *memInfo);
int sceAvcdecCreateDecoderInternal(SceUInt32 codecType, SceAvcdecCtrl *ctrl,
				   const SceAvcdecQueryDecoderInfo *decoderInfo);
int sceM4vdecQueryDecoderMemSize(SceUInt32 codecType, const M4vdecQueryDecoderInfo *decoderInfo,
				 SceAvcdecDecoderInfo *memInfo);
int sceM4vdecCreateDecoderInternal(SceUInt32 codecType, SceAvcdecCtrl *ctrl,
				   const M4vdecQueryDecoderInfo *decoderInfo);
int sceM4vdecDeleteDecoder(SceAvcdecCtrl *ctrl);
int sceM4vdecDecode(const SceAvcdecCtrl *ctrl, const SceAvcdecAu *au, M4vdecArrayPicture *array);
int sceM4vdecDecodeFlush(const SceAvcdecCtrl *ctrl);

#endif /* REMOTEPLAY_PRECLI_DECODER_H */
