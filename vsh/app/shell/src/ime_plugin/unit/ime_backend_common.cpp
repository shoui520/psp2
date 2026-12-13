#include "ime_backend_common.h"
#include <std/ctype.h>

namespace {

static const uint16_t kAccentA[] = {
	0x00E0, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x0105, 0x00E6, 0
};
static const uint16_t kAccentC[] = {
	0x00E7, 0x0107, 0
};
static const uint16_t kAccentE[] = {
	0x00E8, 0x00E9, 0x00EA, 0x00EB, 0x0119, 0
};
static const uint16_t kAccentI[] = {
	0x00EC, 0x00ED, 0x00EE, 0x00EF, 0
};
static const uint16_t kAccentL[] = {
	0x0142, 0
};
static const uint16_t kAccentN[] = {
	0x00F1, 0x0144, 0
};
static const uint16_t kAccentO[] = {
	0x00F2, 0x00F3, 0x00F4, 0x00F5, 0x00F6, 0x00F8, 0x0153, 0
};
static const uint16_t kAccentS[] = {
	0x015B, 0x00FF, 0
};
static const uint16_t kAccentU[] = {
	0x00F9, 0x00FA, 0x00FB, 0x00FC, 0
};
static const uint16_t kAccentZ[] = {
	0x017A, 0x017C, 0
};

struct ImeFuzzyTable {
	uint16_t count;
	uint16_t reserved;
	uint16_t *from[20];
	uint16_t *to[20];
};

} // namespace

class ImeLatinFuzzyFilter : public ImeFuzzyCharFilter {
public:
	explicit ImeLatinFuzzyFilter(int layoutMode) : ImeFuzzyCharFilter(layoutMode)
	{
		m_table.count = 0;
	}

	virtual ~ImeLatinFuzzyFilter();

	virtual void BuildForPreedit(const ImeString &preedit);

	virtual void *GetTable()
	{
		return &m_table;
	}

	__attribute__((noinline)) void ClearPairs();
	__attribute__((noinline)) bool AddPair(uint16_t fromCh, uint16_t toCh);
	__attribute__((noinline)) void AddAccentPairs(uint16_t lastCh);

	ImeFuzzyTable m_table;
};

class ImeCyrillicFuzzyFilter : public ImeLatinFuzzyFilter {
public:
	explicit ImeCyrillicFuzzyFilter(int layoutMode) : ImeLatinFuzzyFilter(layoutMode)
	{
	}

	virtual void BuildForPreedit(const ImeString &preedit);
};

int ImeUnitKeyHandlerBase::MapBackendToDicId(int backendId)
{
	switch (backendId) {
	case 0:
		return 10;
	case 1:
		return 4;
	case 3:
		return 5;
	case 4:
		return 3;
	case 5:
		return 1;
	case 6:
		return 2;
	case 7:
		return 9;
	case 8:
		return 7;
	case 9:
		return 0;
	case 10:
		return 12;
	case 11:
		return 11;
	case 12:
		return 8;
	case 13:
		return 14;
	case 14:
		return 15;
	case 15:
		return 16;
	case 16:
		return 17;
	case 17:
		return 18;
	case 18:
		return 19;
	case 19:
		return 20;
	case 20:
		return 21;
	case 21:
		return 6;
	case 22:
		return 22;
	default:
		return 13;
	}
}

ImeBackendCandidateStore::ImeBackendCandidateStore() : entries(NULL), maxCount(100), cursor(0)
{
}

void ImeBackendCandidateStore::Allocate()
{
	if (entries == NULL)
		entries = ImeAllocPodArray<IwnnWordResult>(100, ImeGetHeap());
}

void ImeBackendCandidateStore::Free()
{
	delete[] entries;
}

int ImeBackendCandidateStore::SetLimit(uint32_t limit)
{
	if (limit > 100u)
		return IME_BACKEND_ERR_LIMIT;
	maxCount = limit;
	return 0;
}

void ImeBackendCandidateStore::ResetCursor()
{
	cursor = 0;
}

IwnnWordResult *ImeBackendCandidateStore::NextSlot()
{
	if (entries != NULL && cursor < maxCount)
		return &entries[cursor];
	return NULL;
}

void ImeBackendCandidateStore::Advance()
{
	++cursor;
}

ImeFuzzyCharFilter *ImeCreateFuzzyFilter(int layoutMode)
{
	if (layoutMode == 3)
		return new (ImeGetHeap()) ImeCyrillicFuzzyFilter(3);
	return new (ImeGetHeap()) ImeLatinFuzzyFilter(layoutMode);
}

void ImeLatinFuzzyFilter::ClearPairs()
{
	for (int i = 0; i < m_table.count; ++i)
		delete[] m_table.from[i];
	m_table.count = 0;
}

ImeLatinFuzzyFilter::~ImeLatinFuzzyFilter()
{
	ClearPairs();
}

bool ImeLatinFuzzyFilter::AddPair(uint16_t fromCh, uint16_t toCh)
{
	uint16_t *pairBuf = ImeAllocPodArray<uint16_t>(4, ImeGetHeap());
	m_table.from[m_table.count] = pairBuf;
	m_table.to[m_table.count] = pairBuf + 2;
	struct Be16 {
		uint8_t hi;
		uint8_t lo;
	};
	union {
		uint16_t word;
		Be16 bytes;
	} u;
	u.bytes.hi = static_cast<uint8_t>(fromCh >> 8);
	u.bytes.lo = static_cast<uint8_t>(fromCh);
	pairBuf[0] = u.word;
	pairBuf[1] = 0;
	u.bytes.hi = static_cast<uint8_t>(toCh >> 8);
	u.bytes.lo = static_cast<uint8_t>(toCh);
	pairBuf[2] = u.word;
	pairBuf[3] = 0;
	++m_table.count;
	return true;
}

void ImeLatinFuzzyFilter::AddAccentPairs(uint16_t lastCh)
{
	if (lastCh > 0x7Fu)
		return;

	int upperMask = 0;
	if ((sce_paf_look_ctype_table(lastCh) & 1) != 0)
		upperMask = 32;
	int lowerCh = lastCh;
	if (upperMask != 0)
		lowerCh = lastCh + 32;
	const char *keys = "aceilnosuz";
	const char *match = sce_paf_strchr(keys, static_cast<signed char>(lowerCh));
	if (match == NULL)
		return;

	const uint16_t *variantTables[10] = {
		kAccentA, kAccentC, kAccentE, kAccentI, kAccentL,
		kAccentN, kAccentO, kAccentS, kAccentU, kAccentZ
	};
	for (const uint16_t *v = variantTables[match - keys]; *v != 0; ++v) {
		if (upperMask != 0) {
			int delta = (*v > 0xFF) ? 1 : upperMask;
			AddPair(lastCh, static_cast<uint16_t>(*v - delta));
		} else {
			AddPair(lastCh, *v);
		}
	}
}

void ImeLatinFuzzyFilter::BuildForPreedit(const ImeString &preedit)
{
	ClearPairs();
	if (preedit.IsEmpty())
		return;

	uint16_t lastCh = preedit.CharAt(preedit.Length() - 1);
	if (lastCh > 0x7Fu)
		return;

	signed char caseShift = 0;
	if ((sce_paf_look_ctype_table(lastCh) & 1) != 0)
		caseShift = -32;
	signed char lowerCh = static_cast<signed char>(caseShift != 0 ? lastCh + 32 : lastCh);
	unsigned int idx = static_cast<unsigned int>(lowerCh - 'a');
	if (idx >= 26u)
		return;

	const char *const neighborTables[3][26] = {
		{
			"qws", "vhn", "xfv", "serfx", "wrsd", "rtdgc", "tyfhv", "yugjb",
			"uojk", "uihkn", "iojlm", "opk", "kn", "jbm", "ipkl", "ol",
			"wa", "etdf", "weadz", "ryfg", "yihj", "gcb", "qeas", "dzc",
			"tugh", "sx"
		},
		{
			"zq", "jvn", "gxv", "esfw", "zrd", "rdgx", "tfhc", "ygjv",
			"uok", "uhkb", "ijln", "okm", "pl", "kb", "ipl", "om",
			"as", "etf", "zqd", "ryg", "yij", "hcb", "dx", "fwc",
			"tyu", "aes"
		},
		{
			"qws", "vhn", "xfv", "serfx", "wrsd", "rtdgc", "tzfhv", "zugjb",
			"uojk", "uihkn", "iojlm", "opk", "kn", "jbm", "ipkl", "ol",
			"wa", "etdf", "weady", "rzfg", "zihj", "gcb", "qeas", "dyc",
			"tugh", "tugh"
		}
	};
	for (const char *p = neighborTables[m_layoutMode][idx]; *p != 0; ++p)
		AddPair(lastCh, static_cast<uint16_t>(*p + caseShift));

	AddAccentPairs(lastCh);
}

void ImeCyrillicFuzzyFilter::BuildForPreedit(const ImeString &preedit)
{
	ClearPairs();
	if (preedit.IsEmpty())
		return;

	int lastCh = preedit.CharAt(preedit.Length() - 1);
	if (lastCh == 0x0401) {
		AddPair(lastCh, 0x0419);
		AddPair(lastCh, 0x0424);
	} else if (lastCh == 0x0451) {
		AddPair(lastCh, 0x0439);
		AddPair(lastCh, 0x0444);
	} else if (lastCh >= 0x0410 && lastCh <= 0x044F) {
		uint16_t off = static_cast<uint16_t>(lastCh - 0x0400);
		const char *neighborTables[32] = {
			"52?A<", ";4LN", ":K0GA", "=H@", "7;61N", ":=0", "E4MN", "IE4",
			"?@<B", "FQ", "C52", "I>4L1", "0?A8", "53?", "H@;BL", "=0@<8",
			"3?>8B", "20G<", "@>8L", "F:K", "FQKO", "7J6", "9CD", "K2OA",
			"3I>", "H7;", "EM", "CD2OG", ">;B1", "J6", "461", "DKG"
		};
		const char *neighbors;
		int caseOffset;
		if (off <= 47) {
			neighbors = neighborTables[static_cast<unsigned int>(off - 16)];
			caseOffset = 32;
		} else {
			neighbors = neighborTables[static_cast<unsigned int>(off - 48)];
			caseOffset = 0;
		}
		for (const char *p = neighbors; *p != 0; ++p) {
			uint16_t baseCh = static_cast<uint16_t>(off + 0x0400);
			if (*p == 'Q')
				AddPair(baseCh, (caseOffset != 0) ? 0x0401 : 0x0451);
			else
				AddPair(baseCh, static_cast<uint16_t>(*p - caseOffset + 0x0400));
		}
	}
}
