#ifndef GAIKAI_AVC_DECODER_VITA_H
#define GAIKAI_AVC_DECODER_VITA_H

#include <videodec.h>
#include <avcdec.h>
#include <scetypes.h>

struct AvcDecodeFrame {
	void *pBuffer;
	SceAvcdecPicture picture;
	SceAvcdecPicture *pPicturePtr;
	SceAvcdecArrayPicture arrayPicture;
};

int avcdecInit(int width, int height, int frameBufCount);
int avcdecTerm();
int avcdecSetupPicture(AvcDecodeFrame *frame);
int avcdecDecodeAu(void *esData, SceUInt32 esSize, int userdata);
int avcdecDecodeGetPicture(AvcDecodeFrame *frame, int userdata);
void avcdecLogError(const char *funcName, SceInt32 err);
void videodecLogError(const char *funcName, SceInt32 err);

#endif
