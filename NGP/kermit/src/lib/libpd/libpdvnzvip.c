/*
 * NGP/kermit/src/lib/libpd/libpdvnzvip.c
 *
 * Factory VNZ-VIP (CodecEngine + AVC/MPEG-4 video + audio) hardware
 * multimedia pipeline controller used for power-consumption load tests.
 */

#include "libpd.h"

int pdVnzVideoDecodeInit(SceUInt32 codecType);
int pdVnzVideoDecodeTerm(SceUInt32 codecType);
int pdVnzM4vDecodeInit(void);
int pdVnzM4vDecodeTerm(void);
int pdVnzAudioInit(void);
int pdVnzAudioTerm(void);

static int       s_vnzInitialized = 0;
static SceUInt32 s_activeCodec = 0;

int pdLibVnzVipInit(void)
{
	if (s_vnzInitialized)
		return SCE_OK;
	pdVnzAudioInit();
	s_vnzInitialized = 1;
	return SCE_OK;
}

int pdLibVnzVipTerm(void)
{
	if (!s_vnzInitialized)
		return SCE_OK;
	pdLibVnzVipStopDecode();
	pdVnzAudioTerm();
	s_vnzInitialized = 0;
	return SCE_OK;
}

int pdLibVnzVipStartDecode(const char *filePath, int codecType)
{
	(void)filePath;
	if (!s_vnzInitialized)
		pdLibVnzVipInit();

	s_activeCodec = (SceUInt32)codecType;
	if (codecType == 1)
		return pdVnzM4vDecodeInit();
	return pdVnzVideoDecodeInit((SceUInt32)codecType);
}

int pdLibVnzVipStopDecode(void)
{
	if (s_activeCodec == 1)
		return pdVnzM4vDecodeTerm();
	return pdVnzVideoDecodeTerm(s_activeCodec);
}
