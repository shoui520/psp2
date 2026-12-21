/*
 * musiccore_codecs.cpp: MusicCoreCodecBase, At9/Mp3/Mp4/Wav codec adapters,
 * and decoder command helpers (3.650.011-CEX: 0x811E9ED0..0x811EA893,
 * 0x811F60E4, 0x811F7164..0x811F7290, 0x811F7860, 0x81209704).
 */
#include "musiccore_codec_helper.h"
#include "musiccore_heap.h"
#include <std/new>
#include <stddef.h>

#define MUSICCORE_ERR_INTERNAL		((int)0x8FFF0002)
#define MUSICCORE_ERR_NO_MEM		((int)0x8FFF0004)
#define MUSICCORE_ERR_PARAM		((int)0x8FFF0005)
#define MUSICCORE_ERR_INVALID_STATE	((int)0x8FFF0007)
#define MUSICCORE_ERR_BAD_SPEED		((int)0x8FFF0008)
#define MUSICCORE_ERR_BAD_CODEC		((int)0x8FFF0009)
#define MUSICCORE_ERR_BAD_SOURCE	((int)0x8FFF000A)
#define MUSICCORE_ERR_OPEN_FAIL		((int)0x8FFF000B)

extern void *musicCoreCreateAtracDecoder(void *factory, int srcMode,
					 void *cbOpen, void *cbClose, void *cbError,
					 void *cbEnd, void *cbUserArg, void *extraParam);
extern void *musicCoreCreateMp4Decoder(void *factory, int srcMode,
				       void *cbOpen, void *cbClose, void *cbError,
				       void *cbEnd, void *cbUserArg);
extern void *musicCoreCreateMp3Decoder(void *factory, int srcMode,
				       void *cbOpen, void *cbClose, void *cbError,
				       void *cbEnd, void *cbUserArg);
extern void *musicCoreCreateWavDecoder(void *factory,
				       void *cbOpen, void *cbClose, void *cbError,
				       void *cbEnd, void *cbUserArg);
extern int musicCoreDestroyWavDecoder(void *factory, void *decoder);

class MusicCoreVirtualDestroyable {
public:
	virtual ~MusicCoreVirtualDestroyable() {}
};

/* 0x81209704 */
void MusicCoreDecoderBase::SetListener(MusicCoreCodecListenerBase *listener)
{
	m_listener = listener;
}

/* 0x811F7164 */
int MusicCoreDecoderBase::PostStart(MusicCoreParserBase *parser,
				    uint32_t startMs, uint32_t endMs, int speed)
{
	if (parser == NULL || speed == 0)
		return 241;
	if (speed <= -200 || speed >= 200)
		return 241;
	m_sema.Lock();
	m_cmdParser = parser;
	m_cmdStartMs = startMs;
	m_cmd = 0x10001;
	m_cmdEndMs = endMs;
	m_cmdSpeed = speed;
	m_evf.Set(1u);
	m_sema.Unlock();
	return 0;
}

/* 0x811F71C6 */
int MusicCoreDecoderBase::PostStop()
{
	m_sema.Lock();
	m_cmd = 0x10002;
	m_evf.Set(1u);
	m_sema.Unlock();
	return 0;
}

/* 0x811F71F0 */
int MusicCoreDecoderBase::PostSeek(int speed)
{
	if (speed == 0)
		return 241;
	if (speed <= -200 || speed >= 200)
		return 241;
	m_sema.Lock();
	m_cmdSeekSpeed = speed;
	m_cmd = 0x10004;
	m_evf.Set(1u);
	m_sema.Unlock();
	return 0;
}

/* 0x811F7234 */
int MusicCoreDecoderBase::PostPause(int param)
{
	if (param == 0)
		return 241;
	m_sema.Lock();
	m_cmdPauseParam = param;
	m_cmd = 0x10003;
	m_evf.Set(1u);
	m_sema.Unlock();
	return 0;
}

/* 0x811F7268 */
int MusicCoreDecoderBase::PostGetPos()
{
	m_sema.Lock();
	m_cmd = 0x10005;
	m_evf.Set(1u);
	m_sema.Unlock();
	return 0;
}

/* 0x811F7860 */
__attribute__((noinline)) int musicCoreDestroyDecoder(void *factory, void *decoderPtr)
{
	(void)factory;
	if (decoderPtr == NULL)
		return 241;
	MusicCoreDecoderBase *dec = static_cast<MusicCoreDecoderBase *>(decoderPtr);
	if (dec->m_parserCache != NULL)
		delete static_cast<MusicCoreVirtualDestroyable *>(dec->m_parserCache);
	if (dec->m_codecObj != NULL) {
		MusicCoreVirtualDestroyable *obj =
			static_cast<MusicCoreVirtualDestroyable *>(dec->m_codecObj);
		obj->~MusicCoreVirtualDestroyable();
		musicCoreFree(obj);
	}
	if (dec->m_ringBuf != NULL)
		delete static_cast<MusicCoreVirtualDestroyable *>(dec->m_ringBuf);
	if (dec->m_extraObj != NULL)
		delete static_cast<MusicCoreVirtualDestroyable *>(dec->m_extraObj);
	delete reinterpret_cast<MusicCoreVirtualDestroyable *>(dec);
	return 0;
}

/* =========================================================================
 * MusicCoreCodecAt9 (vtable 0x815332E8)
 * ========================================================================= */

/* 0x811EA348 */
MusicCoreCodecAt9::MusicCoreCodecAt9(const char *semaName, const char *evfName)
	: MusicCoreCodecBase(semaName, evfName)
{
}

/* 0x811EA360 / 0x811EA37C */
MusicCoreCodecAt9::~MusicCoreCodecAt9()
{
}

/* 0x811EA3B8 */
int MusicCoreCodecAt9::Open(void *paramA, void *paramB)
{
	if (m_decoder != NULL)
		return 0;
	int mode = (int)(uintptr_t)paramA;
	int srcMode;
	if (mode == 2)
		srcMode = 5;
	else if (mode == 3)
		srcMode = 16;
	else
		return MUSICCORE_ERR_BAD_SOURCE;

	void *factory = musicCoreCodecAtracGetFactory();
	if (factory == NULL)
		return MUSICCORE_ERR_NO_MEM;
	void *dec = musicCoreCreateAtracDecoder(factory, srcMode,
						m_cbOpen, m_cbClose, m_cbError,
						m_cbEnd, m_cbUserArg, paramB);
	m_decoder = dec;
	if (dec == NULL)
		return MUSICCORE_ERR_NO_MEM;
	static_cast<MusicCoreDecoderBase *>(dec)->SetListener(this);
	return 0;
}

/* 0x811EA42A */
int MusicCoreCodecAt9::Close()
{
	if (m_decoder == NULL)
		return 0;
	void *factory = musicCoreCodecAtracGetFactory();
	if (factory == NULL)
		return MUSICCORE_ERR_NO_MEM;
	m_sema.Lock();
	static_cast<MusicCoreDecoderBase *>(m_decoder)->PostStop();
	m_evf.WaitWithLock(&m_sema, 2u, NULL);
	int ret = musicCoreMapCodecError(m_lastErr);
	m_sema.Unlock();
	if (ret != 0)
		return ret;
	ret = musicCoreDestroyDecoder(factory, m_decoder);
	m_decoder = NULL;
	return ret;
}

/* 0x811EA48C */
int MusicCoreCodecAt9::IsCodecSupported(int codecType)
{
	MusicCoreParserBase *parser = reinterpret_cast<MusicCoreParserBase *>((uintptr_t)codecType);
	if (parser == NULL)
		return 0;
	static const char kAt9Tag[] = "9TA ";
	uint32_t tag = *reinterpret_cast<const uint32_t *>(kAt9Tag);
	return (parser->m_fourcc == tag) ? 1 : 0;
}

/* =========================================================================
 * MusicCoreCodecMp3 (vtable 0x81533344)
 * ========================================================================= */

/* 0x811EA4A8 */
MusicCoreCodecMp3::MusicCoreCodecMp3(const char *semaName, const char *evfName)
	: MusicCoreCodecBase(semaName, evfName)
{
}

/* 0x811EA4C0 / 0x811EA4DC */
MusicCoreCodecMp3::~MusicCoreCodecMp3()
{
}

/* 0x811EA518 */
int MusicCoreCodecMp3::Open(void *paramA, void *paramB)
{
	(void)paramB;
	if (m_decoder != NULL)
		return 0;
	int mode = (int)(uintptr_t)paramA;
	int srcMode;
	if (mode == 2)
		srcMode = 5;
	else if (mode == 3)
		srcMode = 16;
	else
		return MUSICCORE_ERR_BAD_SOURCE;

	void *factory = musicCoreCodecMp4GetFactory();
	if (factory == NULL)
		return MUSICCORE_ERR_NO_MEM;
	void *dec = musicCoreCreateMp4Decoder(factory, srcMode,
					      m_cbOpen, m_cbClose, m_cbError,
					      m_cbEnd, m_cbUserArg);
	m_decoder = dec;
	if (dec == NULL)
		return MUSICCORE_ERR_NO_MEM;
	static_cast<MusicCoreDecoderBase *>(dec)->SetListener(this);
	return 0;
}

/* 0x811EA584 */
int MusicCoreCodecMp3::Close()
{
	if (m_decoder == NULL)
		return 0;
	void *factory = musicCoreCodecMp4GetFactory();
	if (factory == NULL)
		return MUSICCORE_ERR_NO_MEM;
	m_sema.Lock();
	static_cast<MusicCoreDecoderBase *>(m_decoder)->PostStop();
	m_evf.WaitWithLock(&m_sema, 2u, NULL);
	int ret = musicCoreMapCodecError(m_lastErr);
	m_sema.Unlock();
	if (ret != 0)
		return ret;
	ret = musicCoreDestroyDecoder(factory, m_decoder);
	m_decoder = NULL;
	return ret;
}

/* 0x811EA5E6 */
int MusicCoreCodecMp3::IsCodecSupported(int codecType)
{
	MusicCoreParserBase *parser = reinterpret_cast<MusicCoreParserBase *>((uintptr_t)codecType);
	if (parser == NULL)
		return 0;
	static const uint32_t kMp3Tag = 0x204D5033u;
	return (parser->m_fourcc == kMp3Tag) ? 1 : 0;
}

/* =========================================================================
 * MusicCoreCodecMp4 (vtable 0x815333A0)
 * ========================================================================= */

/* 0x811EA604 */
MusicCoreCodecMp4::MusicCoreCodecMp4(const char *semaName, const char *evfName)
	: MusicCoreCodecBase(semaName, evfName)
{
}

/* 0x811EA61C / 0x811EA638 */
MusicCoreCodecMp4::~MusicCoreCodecMp4()
{
}

/* 0x811EA674 */
int MusicCoreCodecMp4::Open(void *paramA, void *paramB)
{
	(void)paramB;
	if (m_decoder != NULL)
		return 0;
	int mode = (int)(uintptr_t)paramA;
	int srcMode;
	if (mode == 2)
		srcMode = 5;
	else if (mode == 3)
		srcMode = 16;
	else
		return MUSICCORE_ERR_BAD_SOURCE;

	void *factory = musicCoreCodecMp3GetFactory();
	if (factory == NULL)
		return MUSICCORE_ERR_NO_MEM;
	void *dec = musicCoreCreateMp3Decoder(factory, srcMode,
					      m_cbOpen, m_cbClose, m_cbError,
					      m_cbEnd, m_cbUserArg);
	m_decoder = dec;
	if (dec == NULL)
		return MUSICCORE_ERR_NO_MEM;
	static_cast<MusicCoreDecoderBase *>(dec)->SetListener(this);
	return 0;
}

/* 0x811EA6E0 */
int MusicCoreCodecMp4::Close()
{
	if (m_decoder == NULL)
		return 0;
	void *factory = musicCoreCodecMp3GetFactory();
	if (factory == NULL)
		return MUSICCORE_ERR_NO_MEM;
	m_sema.Lock();
	static_cast<MusicCoreDecoderBase *>(m_decoder)->PostStop();
	m_evf.WaitWithLock(&m_sema, 2u, NULL);
	int ret = musicCoreMapCodecError(m_lastErr);
	m_sema.Unlock();
	if (ret != 0)
		return ret;
	ret = musicCoreDestroyDecoder(factory, m_decoder);
	m_decoder = NULL;
	return ret;
}

/* 0x811EA742 */
int MusicCoreCodecMp4::IsCodecSupported(int codecType)
{
	MusicCoreParserBase *parser = reinterpret_cast<MusicCoreParserBase *>((uintptr_t)codecType);
	if (parser == NULL)
		return 0;
	static const char kMp4Tag[] = "4PM soun@";
	uint32_t tag = *reinterpret_cast<const uint32_t *>(kMp4Tag);
	return (parser->m_fourcc == tag) ? 1 : 0;
}

/* =========================================================================
 * MusicCoreCodecWav (vtable 0x815333FC)
 * ========================================================================= */

/* 0x811EA760 */
MusicCoreCodecWav::MusicCoreCodecWav(const char *semaName, const char *evfName)
	: MusicCoreCodecBase(semaName, evfName)
{
}

/* 0x811EA778 / 0x811EA794 */
MusicCoreCodecWav::~MusicCoreCodecWav()
{
}

/* 0x811EA7C6 */
int MusicCoreCodecWav::Open(void *paramA, void *paramB)
{
	(void)paramA;
	(void)paramB;
	if (m_decoder != NULL)
		return 0;
	if (&g_musicCoreCodecWavFactory == NULL)
		return MUSICCORE_ERR_NO_MEM;
	void *dec = musicCoreCreateWavDecoder(&g_musicCoreCodecWavFactory,
					      m_cbOpen, m_cbClose, m_cbError,
					      m_cbEnd, m_cbUserArg);
	m_decoder = dec;
	if (dec == NULL)
		return MUSICCORE_ERR_NO_MEM;
	static_cast<MusicCoreDecoderBase *>(dec)->SetListener(this);
	return 0;
}

/* 0x811EA812 */
int MusicCoreCodecWav::Close()
{
	if (m_decoder == NULL)
		return 0;
	if (&g_musicCoreCodecWavFactory == NULL)
		return MUSICCORE_ERR_NO_MEM;
	m_sema.Lock();
	static_cast<MusicCoreDecoderBase *>(m_decoder)->PostStop();
	m_evf.WaitWithLock(&m_sema, 2u, NULL);
	int ret = musicCoreMapCodecError(m_lastErr);
	m_sema.Unlock();
	if (ret != 0)
		return ret;
	ret = musicCoreDestroyWavDecoder(&g_musicCoreCodecWavFactory, m_decoder);
	m_decoder = NULL;
	return ret;
}

/* 0x811EA876 */
int MusicCoreCodecWav::IsCodecSupported(int codecType)
{
	MusicCoreParserBase *parser = reinterpret_cast<MusicCoreParserBase *>((uintptr_t)codecType);
	if (parser == NULL)
		return 0;
	static const char kWavTag[] = "VAW RIFF";
	uint32_t tag = *reinterpret_cast<const uint32_t *>(kWavTag);
	return (parser->m_fourcc == tag) ? 1 : 0;
}
