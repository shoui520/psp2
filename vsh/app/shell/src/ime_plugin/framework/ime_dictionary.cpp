#include "ime_framework.h"
#include "ime_resource.h"
#include "ime_iwnn_c_api.h"
#include <dir/dir.h>
#include <file/localfile.h>
#include <ime/ime.h>
#include <allocator/heap_allocator.h>
#include <std/ctype.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <thread/thread.h>

extern paf::memory::HeapAllocator *ImeGetHeap();

namespace {

struct ImeDicDescriptor {
	int dicId;
	const char *subDir;
	const char *conSubDir;
	const char *baseDic;
	const char *baseAddDic;
	const char *learnDic;
	const char *userDic;
	const char *predDic;
	const char *predAddDic;
	const char *symbolDic;
	const char *const *extDics;
	const char *const *extAddDics;
};

static const char *const s_extDaDics[4] = {
	"njubase1.a",
	"njubase2.a",
	"njubase3.a",
	NULL,
};

static const char *const s_extDeDics[4] = {
	"njubase1.a",
	"njubase2.a",
	"njubase3.a",
	NULL,
};

static const char *const s_extEnUsDics[5] = {
	"njubase1.a",
	"njubase2.a",
	"njubase3.a",
	"US/njubase1us.a",
	NULL,
};

static const char *const s_extEnGbDics[5] = {
	"njubase1.a",
	"njubase2.a",
	"njubase3.a",
	"GB/njubase1gb.a",
	NULL,
};

static const char *const s_extEsDics[4] = {
	"njubase1.a",
	"njubase2.a",
	"njubase3.a",
	NULL,
};

static const char *const s_extFrDics[4] = {
	"njubase1.a",
	"njubase2.a",
	"njubase3.a",
	NULL,
};

static const char *const s_extItDics[4] = {
	"njubase1.a",
	"njubase2.a",
	"njubase3.a",
	NULL,
};

static const char *const s_extNlDics[4] = {
	"njubase1.a",
	"njubase2.a",
	"njubase3.a",
	NULL,
};

static const char *const s_extNoDics[4] = {
	"njubase1.a",
	"njubase2.a",
	"njubase3.a",
	NULL,
};

static const char *const s_extPlDics[4] = {
	"njubase1.a",
	"njubase2.a",
	"njubase3.a",
	NULL,
};

static const char *const s_extPtDics[4] = {
	"njubase1.a",
	"njubase2.a",
	"njubase3.a",
	NULL,
};

static const char *const s_extPtBrDics[4] = {
	"njubase1.a",
	"njubase2.a",
	"njubase3.a",
	NULL,
};

static const char *const s_extFiDics[4] = {
	"njubase1.a",
	"njubase2.a",
	"njubase3.a",
	NULL,
};

static const char *const s_extSvDics[4] = {
	"njubase1.a",
	"njubase2.a",
	"njubase3.a",
	NULL,
};

static const char *const s_extRuDics[4] = {
	"njubase1.a",
	"njubase2.a",
	"njubase3.a",
	NULL,
};

static const char *const s_extKoDics[3] = {
	"njubase1.a",
	"njubase2.a",
	NULL,
};

static const char *const s_extJaDics[3] = {
	"njubase1.a",
	"njubase2.a",
	NULL,
};

static const char *const s_extZhCnPinyinDics[4] = {
	"njubase1.a",
	"njubase2.a",
	"njubase3.a",
	NULL,
};

static const char *const s_extZhCnPinyinAddDics[4] = {
	"njubase1.ad1.arz",
	"njubase2.ad1.arz",
	"njubase3.ad1.arz",
	NULL,
};

static const char *const s_extZhHkJyutpingDics[3] = {
	"njubase1.a",
	"njubase2.a",
	NULL,
};

static const char *const s_extZhHkJyutpingAddDics[3] = {
	"njubase1.ad1.arz",
	"njubase2.ad1.arz",
	NULL,
};

static const char *const s_extZhTwPinyinDics[3] = {
	"njubase1.a",
	"njubase2.a",
	NULL,
};

static const char *const s_extZhTwPinyinAddDics[3] = {
	"njubase1.ad1.arz",
	"njubase2.ad1.arz",
	NULL,
};

static const char *const s_extZhTwBopomofoDics[3] = {
	"njubase1.a",
	"njubase2.a",
	NULL,
};

static const char *const s_extZhTwBopomofoAddDics[3] = {
	"njubase1.ad1.arz",
	"njubase2.ad1.arz",
	NULL,
};

static const ImeDicDescriptor s_descDa = {
	10, "DA/DA/", "DA/", NULL, NULL, "njuserl_da.a", "njuserw_da.a",
	NULL, NULL, NULL, s_extDaDics, NULL
};
static const ImeDicDescriptor s_descDe = {
	4, "DE/regular/", "DE/", "njexyomi.a", NULL, "njuserl_de.a", "njuserw_de.a",
	NULL, NULL, NULL, s_extDeDics, NULL
};
static const ImeDicDescriptor s_descEnUs = {
	13, "EN/", "EN/", "njyomi.a", NULL, "njuserl_en_us.a", "njuserw_en_us.a",
	NULL, NULL, NULL, s_extEnUsDics, NULL
};
static const ImeDicDescriptor s_descEnGb = {
	22, "EN/", "EN/", "njyomi.a", NULL, "njuserl_en_gb.a", "njuserw_en_gb.a",
	NULL, NULL, NULL, s_extEnGbDics, NULL
};
static const ImeDicDescriptor s_descEs = {
	5, "ES/ES/", "ES/", "njexyomi.a", NULL, "njuserl_es.a", "njuserw_es.a",
	NULL, NULL, NULL, s_extEsDics, NULL
};
static const ImeDicDescriptor s_descFr = {
	3, "FR/FR/regular/", "FR/", "njexyomi.a", NULL, "njuserl_fr.a", "njuserw_fr.a",
	NULL, NULL, NULL, s_extFrDics, NULL
};
static const ImeDicDescriptor s_descIt = {
	1, "IT/IT/", "IT/", "njexyomi.a", NULL, "njuserl_it.a", "njuserw_it.a",
	NULL, NULL, NULL, s_extItDics, NULL
};
static const ImeDicDescriptor s_descNl = {
	2, "NL/NL/", "NL/", NULL, NULL, "njuserl_nl.a", "njuserw_nl.a",
	NULL, NULL, NULL, s_extNlDics, NULL
};
static const ImeDicDescriptor s_descNo = {
	9, "NO/NO/", "NO/", NULL, NULL, "njuserl_no.a", "njuserw_no.a",
	NULL, NULL, NULL, s_extNoDics, NULL
};
static const ImeDicDescriptor s_descPl = {
	7, "PL/PL/", "PL/", NULL, NULL, "njuserl_pl.a", "njuserw_pl.a",
	NULL, NULL, NULL, s_extPlDics, NULL
};
static const ImeDicDescriptor s_descPt = {
	0, "PT/PT/regular/", "PT/", "njexyomi.a", NULL, "njuserl_pt.a", "njuserw_pt.a",
	NULL, NULL, NULL, s_extPtDics, NULL
};
static const ImeDicDescriptor s_descPtBr = {
	6, "PT/BR/regular/", "PT/", "njexyomi.a", NULL, "njuserl_pt_br.a", "njuserw_pt_br.a",
	NULL, NULL, NULL, s_extPtBrDics, NULL
};
static const ImeDicDescriptor s_descFi = {
	11, "FI/FI/", "FI/", NULL, NULL, "njuserl_fi.a", "njuserw_fi.a",
	NULL, NULL, NULL, s_extFiDics, NULL
};
static const ImeDicDescriptor s_descSv = {
	8, "SV/SV/", "SV/", NULL, NULL, "njuserl_sv.a", "njuserw_sv.a",
	NULL, NULL, NULL, s_extSvDics, NULL
};
static const ImeDicDescriptor s_descTr = {
	16, "EN/", "EN/", "njyomi.a", NULL, "njuserl_tr.a", "njuserw_tr.a",
	NULL, NULL, NULL, s_extEnUsDics, NULL
};
static const ImeDicDescriptor s_descRu = {
	12, "RU/regular/", "RU/", "njexyomi.a", NULL, "njuserl_ru.a", "njuserw_ru.a",
	NULL, NULL, NULL, s_extRuDics, NULL
};
static const ImeDicDescriptor s_descJa = {
	14, "JA/16/", "JA/", "njexyomi.a", NULL, "njuserl_ja.a", "njuserw_ja.a",
	"njtan.a", NULL, "njfzk.a", s_extJaDics, NULL
};
static const ImeDicDescriptor s_descKo = {
	15, "KO/", "KO/", "njexyomi.a", NULL, "njuserl_ko.a", "njuserw_ko.a",
	NULL, NULL, NULL, s_extKoDics, NULL
};
static const ImeDicDescriptor s_descZhCnPinyin = {
	17, "ZH/CN/pinyin/GB18030/", "ZH/CN/", "njexyomi.a", "njexyomi.ad1",
	"njuserl_zh_cn_pinyin.a", NULL, "njtan.a", "njtan.ad1.arz", NULL,
	s_extZhCnPinyinDics, s_extZhCnPinyinAddDics
};
static const ImeDicDescriptor s_descZhTwPinyin = {
	18, "ZH/TW/pinyin/", "ZH/TW/", "njexyomi.a", "njexyomi.ad1",
	"njuserl_zh_tw_pinyin.a", NULL, "njtan.a", "njtan.ad1.arz", NULL,
	s_extZhTwPinyinDics, s_extZhTwPinyinAddDics
};
static const ImeDicDescriptor s_descZhHkJyutping = {
	21, "ZH/HK/jyutping/", "ZH/HK/", "njexyomi.a", "njexyomi.ad1",
	"njuserl_zh_hk_jyutping.a", NULL, "njtan.a", "njtan.ad1.arz", NULL,
	s_extZhHkJyutpingDics, s_extZhHkJyutpingAddDics
};
static const ImeDicDescriptor s_descZhTwBopomofo = {
	19, "ZH/TW/bopomofo/", "ZH/TW/", "njexyomi.a", "njexyomi.ad1",
	"njuserl_zh_tw_bopomofo.a", NULL, "njtan.a", "njtan.ad1.arz", NULL,
	s_extZhTwBopomofoDics, s_extZhTwBopomofoAddDics
};
static const ImeDicDescriptor s_descZhTwCangjie = {
	20, "ZH/TW/cangjie/", "ZH/TW/", NULL, NULL,
	"njuserl_zh_tw_cangjie.a", NULL, "njcangjie.a.arz", NULL, NULL,
	NULL, NULL
};

static const ImeDicDescriptor *const s_dicDescriptors[23] = {
	&s_descDa,
	&s_descDe,
	&s_descEnUs,
	&s_descEnGb,
	&s_descEs,
	&s_descFr,
	&s_descIt,
	&s_descNl,
	&s_descNo,
	&s_descPl,
	&s_descPt,
	&s_descPtBr,
	&s_descFi,
	&s_descSv,
	&s_descTr,
	&s_descRu,
	&s_descJa,
	&s_descKo,
	&s_descZhCnPinyin,
	&s_descZhTwPinyin,
	&s_descZhHkJyutping,
	&s_descZhTwBopomofo,
	&s_descZhTwCangjie,
};

static const IwnnDicFreq s_freqUser[3] = { { 0x019A, 0x019A }, { 0x019A, 0x019A }, { 10, 0 } };
static const IwnnDicFreq s_freqLearn[3] = { { 0x01F5, 0x03E8 }, { 0x01F5, 0x03E8 }, { 10, 0 } };
static const IwnnDicFreq s_freqCommon[3] = { { 100, 400 }, { 100, 35 }, { 10, 0 } };
static const IwnnDicFreq s_freqBase[3] = { { 10, 0 }, { 0, 100 }, { 10, 0 } };
static const IwnnDicFreq s_freqPredRaw[3] = { { 0, 10 }, { 10, 0 }, { 0, 10 } };
static const IwnnDicFreq s_freqPredArz[3] = { { 100, 400 }, { 100, 50 }, { 10, 0 } };
static const IwnnDicFreq s_freqPredAdd[3] = { { 100, 400 }, { 100, 50 }, { 10, 0 } };
static const IwnnDicFreq s_freqSymbol[3] = { { 400, 500 }, { 10, 0 }, { 400, 500 } };

static const uint16_t s_zhPredictTagB[4] = { 0x00ED, 0x10ED, 0x20ED, 0x30ED };
static const uint16_t s_zhPredictTagA[4] = { 0x01ED, 0x11ED, 0x21ED, 0x31ED };

static const uint8_t s_emptyByte = 0;

static const uint16_t s_allowedExtraLatinChars[12] = {
	0x2018, 0x2019, 0x201A, 0x201C, 0x201D, 0x201E,
	0x2039, 0x203A, 0x20A9, 0x20AC, 0x2116, 0x0000,
};

static const uint16_t s_allowedHiraganaChars[83] = {
	0x3042, 0x3044, 0x3046, 0x3048, 0x304A,
	0x304B, 0x304D, 0x304F, 0x3051, 0x3053,
	0x3055, 0x3057, 0x3059, 0x305B, 0x305D,
	0x305F, 0x3061, 0x3064, 0x3066, 0x3068,
	0x306A, 0x306B, 0x306C, 0x306D, 0x306E,
	0x306F, 0x3072, 0x3075, 0x3078, 0x307B,
	0x307E, 0x307F, 0x3080, 0x3081, 0x3082,
	0x3084, 0x3086, 0x3088,
	0x3089, 0x308A, 0x308B, 0x308C, 0x308D,
	0x308F, 0x3092, 0x3093, 0x30FC,
	0x3041, 0x3043, 0x3045, 0x3047, 0x3049,
	0x3063, 0x3083, 0x3085, 0x3087, 0x308E,
	0x304C, 0x304E, 0x3050, 0x3052, 0x3054,
	0x3056, 0x3058, 0x305A, 0x305C, 0x305E,
	0x3060, 0x3062, 0x3065, 0x3067, 0x3069,
	0x3070, 0x3073, 0x3076, 0x3079, 0x307C,
	0x3071, 0x3074, 0x3077, 0x307A, 0x307D,
	0x0000,
};

static const uint16_t s_allowedHangulChars[41] = {
	0x3131, 0x3132, 0x3134, 0x3137, 0x3138, 0x3139, 0x3141, 0x3142,
	0x3143, 0x3145, 0x3146, 0x3147, 0x3148, 0x3149, 0x314A, 0x314B,
	0x314C, 0x314D, 0x314E, 0x314F, 0x3151, 0x3153, 0x3155, 0x3157,
	0x315B, 0x315C, 0x3160, 0x3161, 0x3163,
	0x2018, 0x2019, 0x201A, 0x201C, 0x201D, 0x201E,
	0x2039, 0x203A, 0x20A9, 0x20AC, 0x2116, 0x0000,
};

static __attribute__((noinline)) void JoinPath3(char *dst, const char *dirPath, const char *fileName, const char *ext)
{
	sce_paf_strncpy(dst, dirPath, 128);
	sce_paf_strncat(dst, fileName, 128);
	sce_paf_strncat(dst, ext, 128);
}

static __attribute__((noinline)) void JoinPath2(char *dst, const char *dirPath, const char *fileName)
{
	sce_paf_strncpy(dst, dirPath, 128);
	sce_paf_strncat(dst, fileName, 128);
}

class ImeArzlDicReader {
public:
	ImeArzlDicReader(paf::memory::HeapAllocator *heap);
	~ImeArzlDicReader();

	int Open(const char *path);
	int Decode(void **outBuf, SceSize *outSize, void *compBuf);

	paf::memory::HeapAllocator *m_heap;
	paf::common::SharedPtr<paf::File> m_file;
	void *m_destBuf;
	SceSize m_fileSize;
	SceSize m_uncompressedSize;
	uint32_t m_magic;
};

__attribute__((noinline)) ImeArzlDicReader::ImeArzlDicReader(paf::memory::HeapAllocator *heap)
	: m_heap(heap), m_destBuf(NULL)
{
}

ImeArzlDicReader::~ImeArzlDicReader()
{
	if (m_file.get() != NULL)
		m_file->Close();
}

int ImeArzlDicReader::Open(const char *path)
{
	if (path == NULL)
		return static_cast<int>(0x80100780u);

	int32_t err = 0;
	m_file = paf::LocalFile::Open(path, 1, 0, &err);
	if (err < 0)
		return static_cast<int>(0x801007A8u);

	struct ArzlHeader {
		uint32_t signature;
		uint32_t rawSize;
		uint32_t arzlMagic;
	} hdr;

	paf::common::SharedPtr<paf::File> file = m_file;
	int res;
	if (file->Read(&hdr, sizeof(hdr)) == static_cast<int32_t>(sizeof(hdr)) &&
	    hdr.signature == 0x10454353u &&
	    sce_paf_memcmp(&hdr.arzlMagic, "ARZL", 4) == 0) {
		m_fileSize = static_cast<SceSize>(file->GetFileSize());
		m_uncompressedSize = hdr.rawSize;
		m_magic = hdr.arzlMagic;
		res = 0;
	} else {
		file->Close();
		res = static_cast<int>(0x80100780u);
	}
	return res;
}

int ImeArzlDicReader::Decode(void **outBuf, SceSize *outSize, void *compBuf)
{
	if (outBuf == NULL || m_file.get() == NULL || m_heap == NULL)
		return static_cast<int>(0x80100780u);

	m_file->Seek(0, 0);
	void *dst = m_destBuf;
	if (dst == NULL) {
		dst = m_heap->sce_paf_malloc(m_uncompressedSize);
		if (dst == NULL)
			return static_cast<int>(0x801007A2u);
	}

	void *comp = compBuf;
	if (comp == NULL)
		comp = m_heap->sce_paf_memalign(0x40u, m_fileSize);
	if (comp == NULL) {
		if (m_destBuf == NULL)
			m_heap->sce_paf_free(dst);
		return static_cast<int>(0x801007A2u);
	}

	if (m_file->Read(comp, m_fileSize) != static_cast<int32_t>(m_fileSize)) {
		if (compBuf == NULL)
			m_heap->sce_paf_free(comp);
		if (m_destBuf == NULL)
			m_heap->sce_paf_free(dst);
		return static_cast<int>(0x80100780u);
	}

	const void *nextSrc = NULL;
	SceSSize decoded = sceArlzDecode(
		dst, m_uncompressedSize,
		static_cast<const uint8_t *>(comp) + 12, &nextSrc);
	if (compBuf == NULL)
		m_heap->sce_paf_free(comp);
	if (decoded == static_cast<SceSSize>(m_uncompressedSize)) {
		*outBuf = dst;
		if (outSize != NULL)
			*outSize = m_uncompressedSize;
		return 0;
	}
	if (m_destBuf == NULL)
		m_heap->sce_paf_free(dst);
	return static_cast<int>(0x80100780u);
}

struct ImeDictionary;

class ImePrefetchDicThread : public paf::thread::Thread {
public:
	ImePrefetchDicThread(ImeDictionary *owner)
		: paf::thread::Thread(0x100000FF, 2048, "SceImePrefetchDic", NULL),
		  m_owner(owner)
	{
	}

	virtual ~ImePrefetchDicThread() {}
	virtual void EntryFunction();

	ImeDictionary *m_owner;
};

class ImeFlushDicThread : public paf::thread::Thread {
public:
	ImeFlushDicThread(ImeDictionary *owner)
		: paf::thread::Thread(0x100000FF, 2048, "SceImeFlushDic", NULL),
		  m_owner(owner)
	{
	}

	virtual ~ImeFlushDicThread() {}
	virtual void EntryFunction();

	ImeDictionary *m_owner;
};

struct ImeDictionary : public ImeDictionaryBase {
	__attribute__((noinline)) ImeDictionary(int dicId, paf::memory::HeapAllocator *heap, int mode)
		: m_learnDirty(false), m_userDirty(false), m_searchType(0x0303),
		  m_maxCandCount(100), m_maxWordLen(100), m_desc(NULL), m_activeMode(0),
		  m_statusCallback(NULL), m_heap(heap), m_mutex("SceImeDictionary", 0),
		  m_prefetchThread(NULL), m_flushThread(NULL), m_readingPtr(NULL), m_reading(41)
	{
		m_dicId = static_cast<uint32_t>(dicId);
		m_flags = static_cast<uint32_t>(mode);
		sce_paf_memset(&m_cursor, 0, sizeof(m_cursor));
		sce_paf_memset(&m_enumState, 0, sizeof(m_enumState));
		sce_paf_memset(&m_wordResult, 0, sizeof(m_wordResult));
		sce_paf_memset(&m_savedDicSet, 0, sizeof(m_savedDicSet));
	}

	virtual ~ImeDictionary();

	static int CharFilterTrampoline(void *work, void *item)
	{
		IwnnFilterPair *pair = static_cast<IwnnFilterPair *>(item);
		ImeDictionary *self = static_cast<ImeDictionary *>(pair->ctx);
		IwnnClassWork *dictionary = static_cast<IwnnClassWork *>(work);
		uint16_t surfaceBuf[41];
		sce_paf_memset(surfaceBuf, 0, sizeof(surfaceBuf));

		int len = ImeIwnnGetStroke(
			dictionary, pair->res,
			surfaceBuf, sizeof(surfaceBuf));
		if (len > 4) {
			uint16_t *tail = &surfaceBuf[len - 4];
			if (((self->m_activeMode & 0x10u) == 0 &&
			     sce_paf_memcmp(tail, s_zhPredictTagA, 8) == 0) ||
			    ((self->m_activeMode & 0x20u) == 0 &&
			     sce_paf_memcmp(tail, s_zhPredictTagB, 8) == 0)) {
				return 0;
			}
		}

		if ((self->m_activeMode & 0x20u) != 0) {
			ImeString tmp(41);
			if (ImeIwnnGetCandidateString(dictionary, pair->res, tmp.Data(),
					     static_cast<int>(2u * ((tmp.m_capacity + 1u) & 0x7FFFu))) < 0) {
				return 0;
			}
			tmp.SwapEndian();
			for (int i = 0; tmp.Data()[i] != 0; ++i) {
				if (tmp.Data()[i] < 0x20u || tmp.Data()[i] > 0x7Fu)
					return 0;
			}
		}
		return 1;
	}

	int OpenExtDictionaryFile(IwnnDicInfo *slot, const char *path)
	{
		int32_t err = 0;
		paf::common::SharedPtr<paf::File> f = paf::LocalFile::Open(path, 1, 0, &err);
		if (err < 0)
			return err;

		int fileSize = static_cast<int>(f->GetFileSize());
		f->Close();

		int handleSize = ImeIwnnFileGetHandleSize(path);
		if (handleSize < 0)
			return handleSize;

		void *handleMem = m_heap->sce_paf_memalign(0x40u, static_cast<size_t>(handleSize));
		if (handleMem == NULL)
			return static_cast<int>(0x801007A2u);

		ImeIwnnFileHandle *fh = ImeIwnnFileOpen(path, "r", handleMem);
		if (fh == NULL) {
			m_heap->sce_paf_free(handleMem);
			return static_cast<int>(0x801007A8u);
		}

		int hdrSize = ImeIwnnCalcExtHeaderSize(&m_iwnnWork, fh);
		if (hdrSize < 0) {
			ImeIwnnFileClose(fh);
			m_heap->sce_paf_free(handleMem);
			return hdrSize;
		}

		void *hdrBuf = m_heap->sce_paf_malloc(static_cast<size_t>(hdrSize));
		if (hdrBuf == NULL) {
			ImeIwnnFileClose(fh);
			m_heap->sce_paf_free(handleMem);
			return static_cast<int>(0x801007A2u);
		}

		IwnnDicFileHandle *dicHandle =
			static_cast<IwnnDicFileHandle *>(m_heap->sce_paf_malloc(0x40u));
		if (dicHandle == NULL) {
			ImeIwnnFileClose(fh);
			m_heap->sce_paf_free(hdrBuf);
			m_heap->sce_paf_free(handleMem);
			return static_cast<int>(0x801007A2u);
		}

		int initErr = ImeIwnnInitExtFileHandle(&m_iwnnWork, dicHandle, fh, hdrBuf, hdrSize);
		if (initErr < 0) {
			ImeIwnnFileClose(fh);
			m_heap->sce_paf_free(hdrBuf);
			m_heap->sce_paf_free(handleMem);
			m_heap->sce_paf_free(dicHandle);
			return initErr;
		}

		dicHandle->extBuf = hdrBuf;
		slot->handle = dicHandle;
		slot->type = 3;
		return ImeIwnnMountDictionary(&m_iwnnWork, 3, dicHandle, 0, fileSize);
	}

	int ReadFileBuffer(void **outBuf, const char *path, bool stripHeader)
	{
		int32_t err = 0;
		paf::common::SharedPtr<paf::File> f =
			paf::LocalFile::Open(path, 0x10001, 0, &err);
		if (err < 0)
			return err;

		SceSize fsize = static_cast<SceSize>(f->GetFileSize());
		uint8_t *buf = static_cast<uint8_t *>(m_heap->sce_paf_malloc(fsize));
		if (buf == NULL)
			return static_cast<int>(0x801007A2u);

		uint32_t magic = 0;
		if (f->Read(&magic, 4) != 4) {
			m_heap->sce_paf_free(buf);
			return static_cast<int>(0x80100780u);
		}

		int offset = 0;
		uint8_t *dstPtr = buf;
		if (!(magic == 0x01454353u && stripHeader)) {
			sce_paf_memcpy(buf, &magic, 4);
			dstPtr = buf + 4;
			offset = 4;
		}
		SceSize rem = fsize - 4;
		int32_t nread = f->Read(dstPtr, rem);
		f->Close();
		if (nread != static_cast<int32_t>(rem)) {
			m_heap->sce_paf_free(buf);
			return static_cast<int>(0x80100780u);
		}
		*outBuf = buf;
		return static_cast<int>(nread + offset);
	}

	__attribute__((noinline)) int ReadResourceBuffer(void **outBuf, uint32_t resId)
	{
		paf::common::SharedPtr<paf::MemFile> mf =
			ImeResource::GetInstance()->GetFile(resId);
		if (mf.get() == NULL)
			return static_cast<int>(0x80100780u);

		SceSize sz = static_cast<SceSize>(mf->GetFileSize());
		void *buf = m_heap->sce_paf_malloc(sz);
		if (buf == NULL) {
			mf->Close();
			return static_cast<int>(0x801007A2u);
		}

		mf->Read(buf, sz);
		mf->Close();
		*outBuf = buf;
		return static_cast<int>(sz);
	}

	__attribute__((noinline)) int WriteUserDicFile(IwnnDicInfo *slot, const char *path, int size)
	{
		int32_t err = 0;
		paf::common::SharedPtr<paf::File> f =
			paf::LocalFile::Open(path, 0x10602, 0x186, &err);
		if (err < 0)
			return err;

		uint32_t magic = 0x01454353u;
		int32_t headerWritten = f->Write(&magic, 4);
		int32_t bodyWritten = f->Write(slot->handle, static_cast<size_t>(size));
		f->Close();
		if (headerWritten + bodyWritten != size + 4) {
			paf::LocalFile::RemoveFile(path);
			return static_cast<int>(0x80100780u);
		}
		return size;
	}

	__attribute__((noinline)) int UnloadAll()
	{
		m_mutex.Lock();
		m_heap->sce_paf_free(m_savedDicSet.rHandle[0]);

		for (int i = 0; i < 12; ++i) {
			IwnnDicInfo *slot = &m_savedDicSet.dic[i];
			if (slot->type == 0) {
				if (slot->handle != NULL)
					m_heap->sce_paf_free(slot->handle);
			} else if (slot->type == 3) {
				IwnnDicFileHandle *dh =
					static_cast<IwnnDicFileHandle *>(m_savedDicSet.dic[i].handle);
				if (dh != NULL) {
					void *closed = ImeIwnnFileClose(dh->file);
					m_heap->sce_paf_free(closed);
					m_heap->sce_paf_free(dh->extBuf);
					m_heap->sce_paf_free(dh);
				}
			}
			if (slot->addDicHeader != NULL)
				m_heap->sce_paf_free(slot->addDicHeader);
			if (slot->fileData != NULL)
				m_heap->sce_paf_free(slot->fileData);
		}

		sce_paf_memset(&m_iwnnWork, 0, sizeof(m_iwnnWork));
		sce_paf_memset(&m_savedDicSet, 0, sizeof(m_savedDicSet));
		m_mutex.Unlock();
		return 0;
	}

	int LoadAll(const ImeDicDescriptor *desc)
	{
		char path[128];
		int res;

		sce_paf_memset(&m_iwnnWork, 0, sizeof(m_iwnnWork));
		JoinPath3(path, "sa0:data/dic/utf16be/", desc->conSubDir, "njcon.a");
		res = ReadFileBuffer(&m_iwnnWork.dicSet.rHandle[0], path, false);
		m_iwnnWork.dicSet.rHandle[1] = m_iwnnWork.dicSet.rHandle[0];
		m_iwnnWork.dicSet.keyword = m_iwnnWork.dicSet.rHandle[0];
		if (res < 0)
			return res;
		res = ImeIwnnMountDictionary(&m_iwnnWork, 0, m_iwnnWork.dicSet.rHandle[0], 0, res);
		if (res < 0)
			return res;

		uint32_t flags = m_flags;
		if ((flags & 2u) != 0 && desc->baseDic != NULL) {
			IwnnDicInfo *baseDic = &m_iwnnWork.dicSet.dic[0];
			if (desc->baseAddDic != NULL) {
				JoinPath3(path, "sa0:data/dic/utf16be/", desc->subDir,
					  desc->baseAddDic);
				res = ReadFileBuffer(&baseDic->fileData, path, false);
				if (res < 0)
					return res;
			}
			JoinPath3(path, "sa0:data/dic/utf16be/", desc->subDir, desc->baseDic);
			res = ReadFileBuffer(&baseDic->handle, path, false);
			if (res >= 0) {
				baseDic->type = 0;
				res = ImeIwnnMountDictionary(&m_iwnnWork, 0,
							     baseDic->handle, 1,
							     res);
			}
			if (res < 0)
				return res;
			sce_paf_memcpy(baseDic->dicFreq, s_freqBase,
				       sizeof(s_freqBase));
			if ((m_flags & 0x80u) != 0)
				baseDic->addDicHeader =
					m_heap->sce_paf_malloc(0x504u);
			flags = m_flags;
		}

		if ((flags & 4u) != 0 && desc->learnDic != NULL) {
			JoinPath2(path, "ur0:ime/user_dic/", desc->learnDic);
			int lres = ReadFileBuffer(&m_iwnnWork.dicSet.dic[1].handle, path, true);
			if (lres >= 0) {
				m_iwnnWork.dicSet.dic[1].type = 0;
				lres = ImeIwnnMountDictionary(&m_iwnnWork, 0,
							      m_iwnnWork.dicSet.dic[1].handle, 1,
							      lres);
			}
			if (lres < 0) {
				m_iwnnWork.dicSet.dic[1].handle = m_heap->sce_paf_malloc(0x851Eu);
				if (m_iwnnWork.dicSet.dic[1].handle != NULL) {
					sce_paf_memset(m_iwnnWork.dicSet.dic[1].handle, 0, 0x851Eu);
					ImeIwnnCreateUserDictionary(&m_iwnnWork,
								    m_iwnnWork.dicSet.dic[1].handle,
								    2, 34078);
				}
			}
			sce_paf_memcpy(m_iwnnWork.dicSet.dic[1].dicFreq, s_freqLearn,
				       sizeof(s_freqLearn));
			if ((m_flags & 0x80u) != 0)
				m_iwnnWork.dicSet.dic[1].addDicHeader =
					m_heap->sce_paf_malloc(0x504u);
			flags = m_flags;
		}

		if ((flags & 8u) != 0 && desc->userDic != NULL) {
			JoinPath2(path, "ur0:ime/user_dic/", desc->userDic);
			int ures = ReadFileBuffer(&m_iwnnWork.dicSet.dic[2].handle, path, true);
			if (ures >= 0) {
				m_iwnnWork.dicSet.dic[2].type = 0;
				ures = ImeIwnnMountDictionary(&m_iwnnWork, 0,
							      m_iwnnWork.dicSet.dic[2].handle, 1,
							      ures);
			}
			if (ures < 0) {
				m_iwnnWork.dicSet.dic[2].handle = m_heap->sce_paf_malloc(0x2152u);
				if (m_iwnnWork.dicSet.dic[2].handle != NULL) {
					sce_paf_memset(m_iwnnWork.dicSet.dic[2].handle, 0, 0x2152u);
					ImeIwnnCreateUserDictionary(&m_iwnnWork,
								    m_iwnnWork.dicSet.dic[2].handle,
								    0, 8530);
				}
			}
			sce_paf_memcpy(m_iwnnWork.dicSet.dic[2].dicFreq, s_freqUser,
				       sizeof(s_freqUser));
			if ((m_flags & 0x80u) != 0)
				m_iwnnWork.dicSet.dic[2].addDicHeader =
					m_heap->sce_paf_malloc(0x504u);
			flags = m_flags;
		}

		if ((flags & 2u) != 0) {
			res = ReadResourceBuffer(&m_iwnnWork.dicSet.dic[3].handle, 0x9B53709Du);
			if (res >= 0) {
				m_iwnnWork.dicSet.dic[3].type = 0;
				res = ImeIwnnMountDictionary(&m_iwnnWork, 0,
							     m_iwnnWork.dicSet.dic[3].handle, 1,
							     res);
			}
			if (res < 0)
				return res;
			sce_paf_memcpy(m_iwnnWork.dicSet.dic[3].dicFreq, s_freqCommon,
				       sizeof(s_freqCommon));
			flags = m_flags;

			if ((flags & 2u) != 0) {
				int did = desc->dicId;
				if (did != 12 && did != 15 && did != 17 && did != 18 &&
				    did != 19 && did != 20 && did != 21) {
					if (did == 14) {
						res = ReadResourceBuffer(
							&m_iwnnWork.dicSet.dic[7].handle,
							0x99BCC32Fu);
						if (res >= 0) {
							m_iwnnWork.dicSet.dic[7].type = 0;
							res = ImeIwnnMountDictionary(
								&m_iwnnWork, 0,
								m_iwnnWork.dicSet.dic[7].handle, 1,
								res);
						}
					} else {
						res = ReadResourceBuffer(
							&m_iwnnWork.dicSet.dic[7].handle,
							0xF2B03F40u);
						if (res >= 0) {
							m_iwnnWork.dicSet.dic[7].type = 0;
							res = ImeIwnnMountDictionary(
								&m_iwnnWork, 0,
								m_iwnnWork.dicSet.dic[7].handle, 1,
								res);
						}
					}
					if (res < 0)
						return res;
					sce_paf_memcpy(m_iwnnWork.dicSet.dic[7].dicFreq,
						       s_freqCommon, sizeof(s_freqCommon));
					flags = m_flags;
				}

				if ((flags & 2u) != 0 && desc->predDic != NULL) {
					if (desc->predAddDic != NULL) {
						JoinPath3(path, "sa0:data/dic/utf16be/",
							  desc->subDir, desc->predAddDic);
						{
							ImeArzlDicReader reader(m_heap);
							res = reader.Open(path);
							if (res >= 0)
								res = reader.Decode(
									&m_iwnnWork.dicSet.dic[4].fileData,
									NULL, NULL);
						}
						if (res < 0)
							return res;

						JoinPath3(path, "sa0:data/dic/utf16be/",
							  desc->subDir, desc->predDic);
						res = OpenExtDictionaryFile(
							&m_iwnnWork.dicSet.dic[4], path);
						if (res < 0)
							return res;
						sce_paf_memcpy(m_iwnnWork.dicSet.dic[4].dicFreq,
							       s_freqPredAdd,
							       sizeof(s_freqPredAdd));
						flags = m_flags;
						if ((flags & 0x80u) != 0)
							m_iwnnWork.dicSet.dic[4].addDicHeader =
								m_heap->sce_paf_malloc(0x504u);
					} else {
						JoinPath3(path, "sa0:data/dic/utf16be/",
							  desc->subDir, desc->predDic);
						if (sce_paf_private_strtok(desc->predDic, ".arz") != NULL) {
							{
								ImeArzlDicReader reader(m_heap);
								res = reader.Open(path);
								if (res >= 0)
									res = reader.Decode(
										&m_iwnnWork.dicSet.dic[4].handle,
										NULL, NULL);
							}
							if (res < 0)
								return res;
							sce_paf_memcpy(m_iwnnWork.dicSet.dic[4].dicFreq,
								       s_freqPredArz,
								       sizeof(s_freqPredArz));
						} else {
							res = ReadFileBuffer(
								&m_iwnnWork.dicSet.dic[4].handle,
								path, true);
							if (res >= 0) {
								m_iwnnWork.dicSet.dic[4].type = 0;
								res = ImeIwnnMountDictionary(
									&m_iwnnWork, 0,
									m_iwnnWork.dicSet.dic[4].handle,
									1, res);
							}
							if (res < 0)
								return res;
							sce_paf_memcpy(m_iwnnWork.dicSet.dic[4].dicFreq,
								       s_freqPredRaw,
								       sizeof(s_freqPredRaw));
						}
					}
					flags = m_flags;
				}
			}
		}

		if ((flags & 2u) != 0 && desc->symbolDic != NULL) {
			JoinPath3(path, "sa0:data/dic/utf16be/", desc->subDir, desc->symbolDic);
			res = ReadFileBuffer(&m_iwnnWork.dicSet.dic[5].handle, path, true);
			if (res >= 0) {
				m_iwnnWork.dicSet.dic[5].type = 0;
				res = ImeIwnnMountDictionary(
					&m_iwnnWork, 0, m_iwnnWork.dicSet.dic[5].handle, 1, res);
			}
			if (res < 0)
				return res;
			sce_paf_memcpy(m_iwnnWork.dicSet.dic[5].dicFreq, s_freqSymbol,
				       sizeof(s_freqSymbol));
			flags = m_flags;
		}

		if ((flags & 2u) != 0 && desc->extDics != NULL) {
			for (int i = 0; desc->extDics[i] != NULL; ++i) {
				IwnnDicInfo *slot = &m_iwnnWork.dicSet.dic[8 + i];
				if (desc->extAddDics != NULL && desc->extAddDics[i] != NULL) {
					JoinPath3(path, "sa0:data/dic/utf16be/", desc->subDir,
						  desc->extAddDics[i]);
					{
						ImeArzlDicReader reader(m_heap);
						res = reader.Open(path);
						if (res >= 0)
							res = reader.Decode(&slot->fileData, NULL, NULL);
					}
					if (res < 0)
						return res;
				}
				JoinPath3(path, "sa0:data/dic/utf16be/", desc->subDir,
					  desc->extDics[i]);
				res = OpenExtDictionaryFile(slot, path);
				if (res < 0)
					return res;
				sce_paf_memcpy(slot->dicFreq, s_freqCommon, sizeof(s_freqCommon));
				if ((m_flags & 0x80u) != 0)
					slot->addDicHeader = m_heap->sce_paf_malloc(0x504u);
			}
		}

		IwnnFilterConfig initCfg;
		sce_paf_memset(&initCfg, 0, sizeof(initCfg));
		initCfg.charFilter = &ImeDictionary::CharFilterTrampoline;
		initCfg.charCtx = this;
		res = ImeIwnnInitClass(&m_iwnnWork, &initCfg);
		if (res >= 0) {
			m_desc = desc;
			return 0;
		}
		return res;
	}

	virtual void BeginLookup(const ImeString &reading)
	{
		m_reading.Assign(reading.Data());
		m_reading.SwapEndian();
		m_readingPtr = m_reading.Data();
	}

	virtual int NextCandidate(void *outResult, ImeString *outStr, bool checkDup)
	{
		m_mutex.Lock();
		if ((m_activeMode & 1u) == 0) {
			m_mutex.Unlock();
			return static_cast<int>(0x801007A9u);
		}

		IwnnSearchOption opt;
		sce_paf_memset(&opt, 0, sizeof(opt));
		opt.mode = m_searchType;
		opt.maxCand = m_maxCandCount;
		opt.maxLen = m_maxWordLen;
		opt.minLen = 0;
		opt.maxLen2 = 40;

		uint16_t candBuf[41];
		IwnnWordResult *wr = static_cast<IwnnWordResult *>(outResult);
		for (;;) {
			int found = ImeIwnnSearchWord(&m_iwnnWork, m_statusCallback,
						      m_readingPtr, wr, &opt);
			if (found == 0) {
				m_mutex.Unlock();
				return 0;
			}
			if (found < 0) {
				m_mutex.Unlock();
				return found;
			}
			m_readingPtr = NULL;

			int lenRes = ImeIwnnGetCandidateString(
				&m_iwnnWork, wr, candBuf, sizeof(candBuf));
			if (lenRes < 0) {
				m_mutex.Unlock();
				return lenRes;
			}
			if (!checkDup ||
			    sce_paf_wcsncmp(reinterpret_cast<const wchar_t *>(candBuf),
					    reinterpret_cast<const wchar_t *>(m_reading.Data()),
					    41) != 0) {
				break;
			}
		}

		outStr->Assign(candBuf);
		outStr->SwapEndian();
		m_mutex.Unlock();
		return 1;
	}

	virtual int LearnWord(const ImeString &reading, const ImeString &surface, bool flag)
	{
		m_mutex.Lock();
		if ((m_activeMode & 4u) == 0) {
			m_mutex.Unlock();
			return static_cast<int>(0x801007A9u);
		}

		uint32_t readLen = reading.Length();
		if (readLen >= 41u || ((m_activeMode & 0x30u) != 0 && readLen >= 37u)) {
			m_mutex.Unlock();
			return static_cast<int>(0x801007ACu);
		}

		int err;
		{
			IwnnWordInfo info;
			sce_paf_memset(&info, 0, sizeof(info));

			ImeString stemStr(reading.Data(), 40);
			stemStr.SwapEndian();
			stemStr.CopyTo(info.stem, 40);

			const ImeString &surfSrc = (surface.Length() != 0) ? surface : reading;
			ImeString yomiStr(surfSrc.Data(), 40);
			yomiStr.SwapEndian();
			yomiStr.CopyTo(info.yomi, 40);

			if ((m_activeMode & 0x20u) != 0)
				sce_paf_wcsncat(reinterpret_cast<wchar_t *>(info.stem),
						reinterpret_cast<const wchar_t *>(s_zhPredictTagB), 4);
			else if ((m_activeMode & 0x10u) != 0)
				sce_paf_wcsncat(reinterpret_cast<wchar_t *>(info.stem),
						reinterpret_cast<const wchar_t *>(s_zhPredictTagA), 4);

			info.stemAttr = 2;
			err = ImeIwnnAddUserWord(&m_iwnnWork, &info, 1, flag);
			if (err >= 0)
				m_learnDirty = true;
		}

		m_mutex.Unlock();
		return err;
	}

	virtual int ConfirmCandidate(void *wordResult, bool learned)
	{
		m_mutex.Lock();
		IwnnWordResult *wr = static_cast<IwnnWordResult *>(wordResult);
		int err = ImeIwnnLearnWord(&m_iwnnWork, wr, wr, learned);
		if (err >= 0)
			m_learnDirty = true;
		m_mutex.Unlock();
		return err;
	}

	virtual int BeginGetWords()
	{
		m_mutex.Lock();
		sce_paf_memset(&m_cursor, 0, sizeof(m_cursor));
		sce_paf_memset(&m_enumState, 0, sizeof(m_enumState));
		sce_paf_memset(&m_wordResult, 0, sizeof(m_wordResult));

		IwnnDicSet *condDs = reinterpret_cast<IwnnDicSet *>(&m_cursor);
		condDs->dic[2] = m_savedDicSet.dic[2];
		m_enumState.dicSet = condDs;
		m_enumState.operation = 1;
		m_enumState.sortMode = 2;
		m_enumState.filterStr = &s_emptyByte;

		int res = ImeIwnnBeginEnumUserWords(&m_iwnnWork, &m_enumState);
		m_mutex.Unlock();
		if (res == 1)
			return 0;
		if (res == 0)
			return static_cast<int>(0x80100781u);
		return res;
	}

	virtual int GetNextWord(void *outWord)
	{
		paf::thread::RMutexLock lock(&m_mutex);
		int res = ImeIwnnNextUserWord(&m_iwnnWork, &m_enumState, &m_wordResult);
		if (res < 0)
			return res;
		if (res == 0)
			return static_cast<int>(0x80100781u);

		ImeString cand(26);
		ImeString stroke(41);
		int cErr = ImeIwnnGetCandidateString(&m_iwnnWork, &m_wordResult, cand.Data(), 52);
		if (cErr < 0)
			return cErr;
		int sErr = ImeIwnnGetStroke(&m_iwnnWork, &m_wordResult, stroke.Data(), 82);
		if (sErr < 0)
			return sErr;

		IwnnDicWordEntry *entry = static_cast<IwnnDicWordEntry *>(outWord);
		cand.SwapEndian();
		cand.CopyTo(entry->reading, 25);
		stroke.SwapEndian();
		stroke.CopyTo(entry->word, 25);
		return 0;
	}

	__attribute__((noinline)) int ValidateKoAddReading(const uint16_t *reading)
	{
		if (reading == NULL)
			return static_cast<int>(0x80100785u);
		size_t len = sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(reading), 41);
		if (len == 1)
			return static_cast<int>(0x80100784u);
		if (len < 2 || len > 40)
			return static_cast<int>(0x80100785u);

		uint16_t allowed[12] = {
			0x2018, 0x2019, 0x201A, 0x201C, 0x201D, 0x201E,
			0x2039, 0x203A, 0x20A9, 0x20AC, 0x2116, 0x0000,
		};
		int ret = 0;
		for (const uint16_t *p = reading; *p != 0; ++p) {
			int ch = *p;
			if (ch > 0xFF && (ch < 0x400 || ch > 0x4FF) &&
			    sce_paf_wcschr(reinterpret_cast<const wchar_t *>(allowed),
					   static_cast<wchar_t>(ch)) == NULL) {
				return static_cast<int>(0x80100785u);
			}
		}
		return ret;
	}

	inline int ValidateKoreanStem(const uint16_t *stem)
	{
		size_t len = sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(stem), 41);
		if (len == 1)
			return static_cast<int>(0x80100784u);
		if (len < 2 || len > 40)
			return static_cast<int>(0x80100785u);
		uint16_t allowedKo[41] = {
			0x3131, 0x3132, 0x3134, 0x3137, 0x3138, 0x3139, 0x3141, 0x3142,
			0x3143, 0x3145, 0x3146, 0x3147, 0x3148, 0x3149, 0x314A, 0x314B,
			0x314C, 0x314D, 0x314E, 0x314F, 0x3151, 0x3153, 0x3155, 0x3157,
			0x315B, 0x315C, 0x3160, 0x3161, 0x3163,
			0x2018, 0x2019, 0x201A, 0x201C, 0x201D, 0x201E,
			0x2039, 0x203A, 0x20A9, 0x20AC, 0x2116, 0x0000,
		};
		for (int i = 0; stem[i] != 0; ++i) {
			int ch = stem[i];
			if (ch > 0xFF &&
			    sce_paf_wcschr(reinterpret_cast<const wchar_t *>(allowedKo),
					   static_cast<wchar_t>(ch)) == NULL) {
				return static_cast<int>(0x80100785u);
			}
		}
		return 0;
	}

	inline int ValidateJpAddReading(const uint16_t *reading)
	{
		if (reading == NULL)
			return static_cast<int>(0x80100785u);
		int cnt = 0;
		for (; reading[cnt] != 0; ++cnt) {
			if (cnt >= 40)
				return static_cast<int>(0x80100785u);
			if (sce_paf_wcschr(reinterpret_cast<const wchar_t *>(
						   s_allowedHiraganaChars),
					   static_cast<wchar_t>(reading[cnt])) == NULL)
				return static_cast<int>(0x80100785u);
		}
		if (cnt == 0)
			return static_cast<int>(0x80100785u);
		return 0;
	}

	inline int ValidateLatinAddReading(const uint16_t *reading)
	{
		if (reading == NULL)
			return static_cast<int>(0x80100785u);
		size_t len = sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(reading), 41);
		if (len == 1)
			return static_cast<int>(0x80100784u);
		if (len < 2 || len > 40)
			return static_cast<int>(0x80100785u);
		uint16_t allowed[12] = {
			0x2018, 0x2019, 0x201A, 0x201C, 0x201D, 0x201E,
			0x2039, 0x203A, 0x20A9, 0x20AC, 0x2116, 0x0000,
		};
		for (int i = 0; reading[i] != 0; ++i) {
			int ch = reading[i];
			if (ch > 0x17F &&
			    sce_paf_wcschr(reinterpret_cast<const wchar_t *>(allowed),
					   static_cast<wchar_t>(ch)) == NULL) {
				return static_cast<int>(0x80100785u);
			}
		}
		return 0;
	}

	virtual int AddWord(void *word)
	{
		paf::thread::RMutexLock lock(&m_mutex);
		if ((m_activeMode & 8u) == 0)
			return static_cast<int>(0x801007A9u);

		const IwnnDicWordEntry *entry = static_cast<const IwnnDicWordEntry *>(word);
		IwnnWordInfo info;
		sce_paf_memset(&info, 0, sizeof(info));

		int dicId = m_desc->dicId;
		if (dicId == 15) {
			if (sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(entry->word), 26) == 1)
				return static_cast<int>(0x80100784u);
			int dRes = ImeKoDecomposeHangul(info.stem, 40, entry->word);
			if (dRes < 0 && dRes != static_cast<int>(0x801007A3u))
				return static_cast<int>(0x80100785u);
			int koErr = ValidateKoreanStem(info.stem);
			if (koErr != 0)
				return koErr;
			{
				ImeString stemStr(info.stem, 40);
				stemStr.SwapEndian();
				stemStr.CopyTo(info.stem, 40);
			}
		} else {
			int validErr = 0;
			if (dicId == 14) {
				SceImeFilterParam filterParam = { 0x2000u };
				uint32_t outLen;
				wchar_t filteredWord[26];
				size_t inLen = sce_paf_wcsnlen(
					reinterpret_cast<const wchar_t *>(entry->reading), 26);
				sceImeFilterText(filteredWord, &outLen, 26, &filterParam,
						 reinterpret_cast<const wchar_t *>(entry->reading),
						 static_cast<uint32_t>(inLen));
				if (outLen != inLen)
					return static_cast<int>(0x80100787u);

				validErr = ValidateJpAddReading(entry->word);
			} else if (dicId == 12) {
				validErr = ValidateKoAddReading(entry->word);
			} else {
				validErr = ValidateLatinAddReading(entry->word);
			}
			if (validErr != 0)
				return validErr;
			{
				ImeString stemStr(entry->word, 25);
				stemStr.SwapEndian();
				stemStr.CopyTo(info.stem, 40);
			}
		}

		ImeString yomiStr(entry->reading, 25);
		yomiStr.SwapEndian();
		yomiStr.CopyTo(info.yomi, 40);

		int addErr = ImeIwnnAddUserWord(&m_iwnnWork, &info, 0, 0);
		if (addErr >= 0) {
			m_userDirty = true;
			return 0;
		}
		if ((addErr & 0x7F00) == 0x2000)
			return static_cast<int>(0x80100782u);
		if ((addErr & 0x7F00) == 0x2100)
			return static_cast<int>(0x80100786u);
		return addErr;
	}

	virtual int DeleteWord(void *word)
	{
		m_mutex.Lock();
		if ((m_activeMode & 8u) == 0) {
			m_mutex.Unlock();
			return static_cast<int>(0x801007A9u);
		}

		const IwnnDicWordEntry *entry = static_cast<const IwnnDicWordEntry *>(word);
		IwnnDicWordEntry curWord;
		sce_paf_memset(&curWord, 0, sizeof(curWord));

		int res = BeginGetWords();
		if (res >= 0) {
			for (;;) {
				res = GetNextWord(&curWord);
				if (res < 0)
					break;
				if (sce_paf_wcsncmp(
					    reinterpret_cast<const wchar_t *>(entry->reading),
					    reinterpret_cast<const wchar_t *>(curWord.reading),
					    26) == 0 &&
				    (m_desc->dicId == 15 ||
				     sce_paf_wcsncmp(
					     reinterpret_cast<const wchar_t *>(entry->word),
					     reinterpret_cast<const wchar_t *>(curWord.word),
					     26) == 0)) {
					res = ImeIwnnDeleteUserWord(&m_iwnnWork, &m_wordResult);
					if (res >= 0)
						m_userDirty = true;
					break;
				}
			}
		}
		m_mutex.Unlock();
		return res;
	}

	virtual int ReplaceWord(void *oldWord, void *newWord)
	{
		m_mutex.Lock();
		bool prevDirty = m_userDirty;
		int err = DeleteWord(oldWord);
		if (err >= 0) {
			err = AddWord(newWord);
			if (err < 0) {
				AddWord(oldWord);
				m_userDirty = prevDirty;
			}
		}
		m_mutex.Unlock();
		return err;
	}

	__attribute__((noinline)) virtual int FlushSync()
	{
		char path[128];
		paf::thread::RMutexLock lock(&m_mutex);
		int err1 = 0;
		int err2 = 0;
		if (m_desc != NULL) {
			if (m_learnDirty) {
				if ((m_flags & 4u) != 0 && m_desc->learnDic != NULL) {
					JoinPath2(path, "ur0:ime/user_dic/", m_desc->learnDic);
					if (!paf::Dir::IsExist("ur0:ime/user_dic/") &&
					    (paf::Dir::IsExist("ur0:ime/") ||
					     paf::Dir::Create("ur0:ime/") >= 0)) {
						paf::Dir::Create("ur0:ime/user_dic/");
					}
					int werr = WriteUserDicFile(&m_savedDicSet.dic[1], path, 34078);
					if (werr < 0)
						err1 = werr;
				}
				if (err1 == 0)
					m_learnDirty = false;
			}

			if (m_userDirty && m_desc->userDic != NULL) {
				JoinPath2(path, "ur0:ime/user_dic/", m_desc->userDic);
				if (!paf::Dir::IsExist("ur0:ime/user_dic/") &&
				    (paf::Dir::IsExist("ur0:ime/") ||
				     paf::Dir::Create("ur0:ime/") >= 0)) {
					paf::Dir::Create("ur0:ime/user_dic/");
				}
				int werr = WriteUserDicFile(&m_savedDicSet.dic[2], path, 8530);
				if (werr < 0)
					err2 = werr;
				if (err2 == 0)
					m_userDirty = false;
			}
		}

		if (err1 != 0)
			return err1;
		if (err2 != 0)
			return err2;
		return 0;
	}

	virtual uint32_t GetActiveMode()
	{
		return m_activeMode;
	}

	virtual int SetMode(int mode)
	{
		m_mutex.Lock();
		if (m_activeMode != static_cast<uint32_t>(mode)) {
			if ((m_flags & static_cast<uint32_t>(mode)) != static_cast<uint32_t>(mode)) {
				m_mutex.Unlock();
				return 0;
			}
			m_activeMode = static_cast<uint32_t>(mode);
			sce_paf_memcpy(&m_iwnnWork.dicSet, &m_savedDicSet, sizeof(m_iwnnWork.dicSet));
			if ((m_activeMode & 4u) == 0)
				m_iwnnWork.dicSet.dic[1].handle = NULL;
			if ((m_activeMode & 8u) == 0)
				m_iwnnWork.dicSet.dic[2].handle = NULL;
			if ((m_activeMode & 0x30u) == 0)
				m_iwnnWork.dicSet.dic[3].handle = NULL;
			if ((m_activeMode & 2u) == 0) {
				m_iwnnWork.dicSet.dic[0].handle = NULL;
				m_iwnnWork.dicSet.dic[4].handle = NULL;
				m_iwnnWork.dicSet.dic[5].handle = NULL;
				m_iwnnWork.dicSet.dic[7].handle = NULL;
				m_iwnnWork.dicSet.dic[8].handle = NULL;
				m_iwnnWork.dicSet.dic[9].handle = NULL;
				m_iwnnWork.dicSet.dic[10].handle = NULL;
				m_iwnnWork.dicSet.dic[11].handle = NULL;
			}
		}
		m_mutex.Unlock();
		return 1;
	}

	virtual void *SetStatusCallback(void *cb)
	{
		ImeFuzzyCharFilter *filter = static_cast<ImeFuzzyCharFilter *>(cb);
		void *table = (filter != NULL) ? filter->GetTable() : NULL;
		m_statusCallback = table;
		return table;
	}

	virtual void SetSearchType(uint16_t type)
	{
		m_searchType = type;
	}

	virtual void SetLimits(uint16_t maxCand, uint16_t maxLen)
	{
		m_maxCandCount = maxCand;
		m_maxWordLen = maxLen;
	}

	virtual void ClearLearningFilter(uint16_t type)
	{
		IwnnFilterConfig cfg;
		sce_paf_memset(&cfg, 0, sizeof(cfg));
		cfg.operation = type;
		cfg.charFilter = &ImeDictionary::CharFilterTrampoline;
		cfg.charCtx = this;
		ImeIwnnSetFilterConfig(&m_iwnnWork, &cfg);
	}

	virtual void OnUpdate() {}

	virtual void Close()
	{
		if (!m_learnDirty)
			return;
		if (m_flushThread != NULL) {
			m_flushThread->Join();
			delete m_flushThread;
			m_flushThread = NULL;
		}
		m_flushThread = new (ImeGetHeap()) ImeFlushDicThread(this);
		m_flushThread->Start();
	}

	bool m_learnDirty;
	bool m_userDirty;
	uint16_t m_searchType;
	uint16_t m_maxCandCount;
	uint16_t m_maxWordLen;
	const ImeDicDescriptor *m_desc;
	uint32_t m_activeMode;
	IwnnDicSet m_savedDicSet;
	void *m_statusCallback;
	paf::memory::HeapAllocator *m_heap;
	paf::thread::RMutex m_mutex;
	ImePrefetchDicThread *m_prefetchThread;
	ImeFlushDicThread *m_flushThread;
	IwnnClassWork m_iwnnWork;
	const uint16_t *m_readingPtr;
	ImeString m_reading;
	uint8_t m_cursor[0x210];
	IwnnEnumState m_enumState;
	IwnnWordResult m_wordResult;
};

ImeDictionary::~ImeDictionary()
{
	m_mutex.Lock();
	if (m_prefetchThread != NULL) {
		m_prefetchThread->Cancel();
		if (m_prefetchThread != NULL) {
			m_prefetchThread->Join();
			delete m_prefetchThread;
			m_prefetchThread = NULL;
		}
	}
	if (m_flushThread != NULL) {
		m_flushThread->Join();
		delete m_flushThread;
		m_flushThread = NULL;
	}
	FlushSync();
	UnloadAll();
	m_mutex.Unlock();
}

struct ImeZhDictionary : public ImeDictionary {
	ImeZhDictionary(int dicId, paf::memory::HeapAllocator *heap, int mode)
		: ImeDictionary(dicId, heap, mode), m_filterDone(0)
	{
		m_maxCandCount = 50;
	}

	virtual ~ImeZhDictionary() {}

	static __attribute__((noinline)) void NormalizeReadingString(uint16_t *str, int maxLen)
	{
		for (int i = 0; *str != 0 && i < maxLen; ++i, ++str) {
			switch (*str) {
			case ' ':
				*str = '1';
				break;
			case 0x02CAu:
				*str = '2';
				break;
			case 0x02C7u:
				*str = '3';
				break;
			case 0x02CBu:
				*str = '4';
				break;
			case 0x02D9u:
				*str = '0';
				break;
			}
			*str = static_cast<uint16_t>(sce_paf_tolower(*str));
		}
	}

	static int ZhCandidateFilter(void *work, void *itemPtr)
	{
		IwnnWordFilterItem *item = static_cast<IwnnWordFilterItem *>(itemPtr);
		ImeZhDictionary *self = static_cast<ImeZhDictionary *>(item->ctx);
		if (work == NULL || item == NULL)
			return 1;
		int subLen = item->subInfoLen;
		if (subLen == 0)
			return 0;

		const uint16_t *strokeBe = item->subInfo;
		int16_t matched = 0;
		uint8_t strokeCount = 0;
		bool hasExactStroke = false;
		int candLen = item->candidateLen;

		for (int i = 0, cIdx = 0; i < subLen; ++i, ++strokeBe) {
			int isQuoteHi = ((self->m_reading.Data()[i] >> 8) == '\'');
			int isQuoteLo = ((self->m_reading.Data()[i] & 0xFFu) == 0);
			if ((isQuoteHi & isQuoteLo) != 0) {
				int st = *strokeBe;
				if (st < 0x3000 || st > 0x3600) {
					matched = 0;
					break;
				}
				++strokeCount;
				matched = 1;
			} else {
				uint8_t hi = static_cast<uint8_t>(self->m_reading.Data()[i] >> 8);
				int isDigitHi = (hi >= '0' &&
						 static_cast<uint8_t>(self->m_reading.Data()[i] >> 8) <= '6');
				int isDigitLo = ((self->m_reading.Data()[i] & 0xFFu) == 0);
				if ((isDigitHi & isDigitLo) != 0) {
					if (*strokeBe != self->m_reading.Data()[i]) {
						matched = 0;
						hasExactStroke = false;
						break;
					}
					hasExactStroke = true;
					++strokeCount;
					matched = 1;
				} else {
					if (item->yomi[cIdx] != self->m_reading.Data()[i]) {
						matched = 0;
						break;
					}
					++cIdx;
					matched = 1;
				}
			}
		}

		if (hasExactStroke) {
			if (candLen >= strokeCount)
				return matched;
			return 0;
		}
		if (candLen > strokeCount)
			return matched;
		return 0;
	}

	__attribute__((noinline)) int PrepareCangjieFilter()
	{
		IwnnFilterConfig cfg;
		sce_paf_memset(&cfg, 0, sizeof(cfg));
		uint16_t tmpBuf[41];
		sce_paf_memset(tmpBuf, 0, sizeof(tmpBuf));

		const uint16_t *src = m_readingPtr;
		sce_paf_memset(m_filteredReading, 0, sizeof(m_filteredReading));
		m_filterDone = 0;

		if (m_desc->dicId != 20) {
			int len = static_cast<int>(sce_paf_wcsnlen(
				reinterpret_cast<const wchar_t *>(m_readingPtr), 40));
			uint16_t outIdx = 0;
			int hasTone = 0;
			for (uint16_t i = 0; i < len; ++i, ++src) {
				uint16_t ch = *src;
				if (ch == 0x2700u || ch == 0x3000u || ch == 0x3100u ||
				    ch == 0x3200u || ch == 0x3300u || ch == 0x3400u ||
				    ch == 0x3500u || ch == 0x3600u) {
					if (i + 1 <= len)
						hasTone = 1;
				} else {
					m_filteredReading[outIdx++] = ch;
				}
			}
			if (hasTone == 1) {
				cfg.wordFilter = &ImeZhDictionary::ZhCandidateFilter;
				cfg.wordCtx = this;
				m_filterDone = 16;
			}
		} else {
			sce_paf_wcsncpy(reinterpret_cast<wchar_t *>(m_filteredReading),
					reinterpret_cast<const wchar_t *>(m_readingPtr), 41);
		}

		cfg.operation = 100;
		cfg.mode = 2;
		cfg.charFilter = &ImeDictionary::CharFilterTrampoline;
		cfg.charCtx = this;
		ImeIwnnSetFilterConfig(&m_iwnnWork, &cfg);
		m_readingPtr = m_filteredReading;
		return 1;
	}

	virtual void BeginLookup(const ImeString &reading)
	{
		uint16_t normalized[42];
		sce_paf_wcsncpy(reinterpret_cast<wchar_t *>(normalized),
				reinterpret_cast<const wchar_t *>(reading.Data()), 41);
		NormalizeReadingString(normalized, 41);
		ImeDictionary::BeginLookup(ImeString(normalized, 41));
	}

	virtual int NextCandidate(void *outResult, ImeString *outStr, bool checkDup)
	{
		m_mutex.Lock();
		if ((m_activeMode & 1u) == 0) {
			m_mutex.Unlock();
			return static_cast<int>(0x801007A9u);
		}

		if (m_readingPtr != NULL)
			PrepareCangjieFilter();

		IwnnSearchOption opt;
		sce_paf_memset(&opt, 0, sizeof(opt));
		opt.mode = m_searchType | m_filterDone;
		opt.maxCand = m_maxCandCount;
		opt.maxLen = m_maxWordLen;
		opt.minLen = 0;
		opt.maxLen2 = 40;

		uint16_t candBuf[41];
		IwnnWordResult *wr = static_cast<IwnnWordResult *>(outResult);
		for (;;) {
			int found = ImeIwnnSearchWord(&m_iwnnWork, NULL, m_readingPtr, wr, &opt);
			if (found == 0) {
				m_mutex.Unlock();
				return 0;
			}
			if (found < 0) {
				m_mutex.Unlock();
				return found;
			}
			m_readingPtr = NULL;

			int lenRes = ImeIwnnGetCandidateString(
				&m_iwnnWork, wr, candBuf, sizeof(candBuf));
			if (lenRes < 0) {
				m_mutex.Unlock();
				return lenRes;
			}
			if (!checkDup ||
			    sce_paf_wcsncmp(reinterpret_cast<const wchar_t *>(candBuf),
					    reinterpret_cast<const wchar_t *>(m_reading.Data()),
					    41) != 0) {
				break;
			}
		}

		outStr->Assign(candBuf);
		outStr->SwapEndian();
		m_mutex.Unlock();
		return 1;
	}

	virtual void SetSearchType(uint16_t type)
	{
		if (m_desc->dicId == 20)
			type &= ~0x10u;
		m_searchType = type;
	}

	uint16_t m_filterDone;
	uint16_t m_filteredReading[41];
};

void ImePrefetchDicThread::EntryFunction()
{
	ImeDictionary *dic = m_owner;
	for (int i = 8; i < 12; ++i) {
		if (IsCanceled())
			break;
		IwnnDicFileHandle *dh =
			static_cast<IwnnDicFileHandle *>(dic->m_savedDicSet.dic[i].handle);
		if (dh != NULL && dh->file != NULL) {
			ImeIwnnPrefetchState state;
			sce_paf_memset(&state, 0, sizeof(state));
			state.file = dh->file;
			state.retryCount = 1000;
			while (ImeIwnnFilePrefetchBlock(&state) > 0 && !IsCanceled())
				;
		}
	}
}

void ImeFlushDicThread::EntryFunction()
{
	m_owner->FlushSync();
}

} /* namespace */

int ImeOpenDictionaryInstance(ImeDictionaryBase **outDic, paf::memory::HeapAllocator *heap,
			      int dicId, int unused, int reqFlags, int mode)
{
	(void)unused;

	unsigned int idx = 0;
	for (; idx < 23u; ++idx) {
		if (s_dicDescriptors[idx]->dicId == dicId)
			break;
	}
	if (idx == 23u) {
		*outDic = NULL;
		return static_cast<int>(0x801007A9u);
	}

	ImeDictionary *dic = NULL;
	switch (dicId) {
	case 17:
	case 18:
	case 19:
	case 20:
	case 21:
		dic = new (heap) ImeZhDictionary(dicId, heap, reqFlags);
		break;
	default:
		dic = new (heap) ImeDictionary(dicId, heap, reqFlags);
		break;
	}
	if (dic == NULL) {
		*outDic = NULL;
		return static_cast<int>(0x801007A2u);
	}

	int err = dic->LoadAll(s_dicDescriptors[idx]);
	if (err >= 0) {
		sce_paf_memcpy(&dic->m_savedDicSet, &dic->m_iwnnWork.dicSet,
			       sizeof(dic->m_savedDicSet));
		dic->m_prefetchThread = new (ImeGetHeap()) ImePrefetchDicThread(dic);
		dic->m_prefetchThread->Start();
		err = 0;
	} else {
		sce_paf_memcpy(&dic->m_savedDicSet, &dic->m_iwnnWork.dicSet,
			       sizeof(dic->m_savedDicSet));
	}

	if (err < 0) {
		delete dic;
		*outDic = NULL;
		return err;
	}

	dic->SetMode(mode);
	*outDic = dic;
	return 0;
}

int ImeResolveDictionaryId(int langId, int subMode)
{
	switch (langId) {
	case 1:
		return 10;
	case 2:
		return 4;
	case 3:
	case 16:
	case 17:
		return 13;
	case 4:
		return 5;
	case 5:
		return 3;
	case 6:
		return 1;
	case 7:
		return 2;
	case 8:
		return 9;
	case 9:
		return 7;
	case 10:
		return 0;
	case 11:
		return 12;
	case 12:
		return 11;
	case 13:
		return 8;
	case 14:
		return 14;
	case 15:
		return 15;
	case 18:
		return 6;
	case 19:
		return 22;
	case 20:
		return 16;
	default:
		return (subMode != 0) ? 13 : 13;
	}
}

int ImeClearLearningDictionary()
{
	char path[128];

	for (unsigned int i = 0; i < 23u; ++i) {
		JoinPath2(path, "ur0:ime/user_dic/", s_dicDescriptors[i]->learnDic);
		if (paf::LocalFile::Exists(path)) {
			int32_t err = paf::LocalFile::RemoveFile(path);
			if (err < 0)
				return err;
		}
	}

	JoinPath2(path, "ur0:ime/user_dic/", "symbols.dat");
	if (paf::LocalFile::Exists(path)) {
		int32_t err = paf::LocalFile::RemoveFile(path);
		if (err < 0)
			return err;
	}
	return 0;
}

int ImeClearUserDictionary()
{
	char path[128];

	for (unsigned int i = 0; i < 23u; ++i) {
		const char *userDic = s_dicDescriptors[i]->userDic;
		if (userDic != NULL) {
			JoinPath2(path, "ur0:ime/user_dic/", userDic);
			if (paf::LocalFile::Exists(path)) {
				int32_t err = paf::LocalFile::RemoveFile(path);
				if (err < 0)
					return err;
			}
		}
	}
	return 0;
}

void ImeDestroyDictionaryContext(void *context)
{
	(void)context;
}

int ImeEnsureUserDicDir()
{
	if (paf::Dir::IsExist("ur0:ime/user_dic/"))
		return 0;
	if (!paf::Dir::IsExist("ur0:ime/")) {
		int32_t err = paf::Dir::Create("ur0:ime/");
		if (err < 0)
			return err;
	}
	int32_t err = paf::Dir::Create("ur0:ime/user_dic/");
	return (err >= 0) ? 0 : err;
}
