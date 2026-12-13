#include "ime_backend_common.h"
#include <std/ctype.h>
#include "ime_jp_romaji_table.h"

namespace {

static const uint16_t kSmallTsuStr[2] = { 0x3063, 0 };
static const uint16_t kSokuonOrNStr[2] = { 0x3093, 0 };

static const uint16_t kHalfAsciiPun[34] = {
	'!', '"', '#', '$', '%', '&', '\'', '(', ')', '=', '~', '|', '^', '\\',
	'@', '`', '[', ']', '{', '}', ';', ':', '+', '*', '<', '>', 0xFF65, '?',
	'_', '-', ',', '.', '/', 0
};

static const uint16_t kFullAsciiPun[34] = {
	0xFF01, 0x201D, 0xFF03, 0xFF04, 0xFF05, 0xFF06, 0x2019, 0xFF08, 0xFF09, 0xFF1D,
	0xFF5E, 0xFF5C, 0xFF3E, 0xFFE5, 0xFF20, 0xFF40, 0x300C, 0x300D, 0xFF5B, 0xFF5D,
	0xFF1B, 0xFF1A, 0xFF0B, 0xFF0A, 0xFF1C, 0xFF1E, 0x30FB, 0xFF1F, 0xFF3F, 0xFF0D,
	0xFF0C, 0xFF0E, 0xFF0F, 0
};

static uint16_t HiraToHalfKana(uint16_t ch, uint16_t *outModifier)
{
	*outModifier = 0;
	switch (ch) {
	case 0x3041: return 0xFF67;
	case 0x3042: return 0xFF71;
	case 0x3043: return 0xFF68;
	case 0x3044: return 0xFF72;
	case 0x3045: return 0xFF69;
	case 0x3046: return 0xFF73;
	case 0x3047: return 0xFF6A;
	case 0x3048: return 0xFF74;
	case 0x3049: return 0xFF6B;
	case 0x304A: return 0xFF75;
	case 0x304B: return 0xFF76;
	case 0x304C: *outModifier = 0xFF9E; return 0xFF76;
	case 0x304D: return 0xFF77;
	case 0x304E: *outModifier = 0xFF9E; return 0xFF77;
	case 0x304F: return 0xFF78;
	case 0x3050: *outModifier = 0xFF9E; return 0xFF78;
	case 0x3051: return 0xFF79;
	case 0x3052: *outModifier = 0xFF9E; return 0xFF79;
	case 0x3053: return 0xFF7A;
	case 0x3054: *outModifier = 0xFF9E; return 0xFF7A;
	case 0x3055: return 0xFF7B;
	case 0x3056: *outModifier = 0xFF9E; return 0xFF7B;
	case 0x3057: return 0xFF7C;
	case 0x3058: *outModifier = 0xFF9E; return 0xFF7C;
	case 0x3059: return 0xFF7D;
	case 0x305A: *outModifier = 0xFF9E; return 0xFF7D;
	case 0x305B: return 0xFF7E;
	case 0x305C: *outModifier = 0xFF9E; return 0xFF7E;
	case 0x305D: return 0xFF7F;
	case 0x305E: *outModifier = 0xFF9E; return 0xFF7F;
	case 0x305F: return 0xFF80;
	case 0x3060: *outModifier = 0xFF9E; return 0xFF80;
	case 0x3061: return 0xFF81;
	case 0x3062: *outModifier = 0xFF9E; return 0xFF81;
	case 0x3063: return 0xFF6F;
	case 0x3064: return 0xFF82;
	case 0x3065: *outModifier = 0xFF9E; return 0xFF82;
	case 0x3066: return 0xFF83;
	case 0x3067: *outModifier = 0xFF9E; return 0xFF83;
	case 0x3068: return 0xFF84;
	case 0x3069: *outModifier = 0xFF9E; return 0xFF84;
	case 0x306A: return 0xFF85;
	case 0x306B: return 0xFF86;
	case 0x306C: return 0xFF87;
	case 0x306D: return 0xFF88;
	case 0x306E: return 0xFF89;
	case 0x306F: return 0xFF8A;
	case 0x3070: *outModifier = 0xFF9E; return 0xFF8A;
	case 0x3071: *outModifier = 0xFF9F; return 0xFF8A;
	case 0x3072: return 0xFF8B;
	case 0x3073: *outModifier = 0xFF9E; return 0xFF8B;
	case 0x3074: *outModifier = 0xFF9F; return 0xFF8B;
	case 0x3075: return 0xFF8C;
	case 0x3076: *outModifier = 0xFF9E; return 0xFF8C;
	case 0x3077: *outModifier = 0xFF9F; return 0xFF8C;
	case 0x3078: return 0xFF8D;
	case 0x3079: *outModifier = 0xFF9E; return 0xFF8D;
	case 0x307A: *outModifier = 0xFF9F; return 0xFF8D;
	case 0x307B: return 0xFF8E;
	case 0x307C: *outModifier = 0xFF9E; return 0xFF8E;
	case 0x307D: *outModifier = 0xFF9F; return 0xFF8E;
	case 0x307E: return 0xFF8F;
	case 0x307F: return 0xFF90;
	case 0x3080: return 0xFF91;
	case 0x3081: return 0xFF92;
	case 0x3082: return 0xFF93;
	case 0x3083: return 0xFF6C;
	case 0x3084: return 0xFF94;
	case 0x3085: return 0xFF6D;
	case 0x3086: return 0xFF95;
	case 0x3087: return 0xFF6E;
	case 0x3088: return 0xFF96;
	case 0x3089: return 0xFF97;
	case 0x308A: return 0xFF98;
	case 0x308B: return 0xFF99;
	case 0x308C: return 0xFF9A;
	case 0x308D: return 0xFF9B;
	case 0x308E: return 0x308E;
	case 0x308F: return 0xFF9C;
	case 0x3090: return 0x3090;
	case 0x3091: return 0x3091;
	case 0x3092: return 0xFF66;
	case 0x3093: return 0xFF9D;
	case 0x3094:
	case 0x30F4: *outModifier = 0xFF9E; return 0xFF73;
	case 0x309B: return 0xFF9E;
	case 0x309C: return 0xFF9F;
	case 0x30FC: return 0xFF70;
	default:     return ch;
	}
}

} // namespace

struct ImeJpSegment {
	uint16_t romaji[6];
	uint16_t kana[3];
};

struct ImeJpKanaConverter {
	uint8_t cursorSeg;
	uint8_t segCount;
	ImeJpSegment segments[31];
	uint8_t pendingCaret;
	/* Sony's OpenBackend allocates 0x248 bytes and keeps the pending string at +0x238;
	 * no code in the module reads or writes the word at +0x234. */
	uint32_t reserved;
	ImeString pending;
	bool romajiEnabled;
	ImeFrameworkInterface *framework;

	void Init(ImeFrameworkInterface *fw)
	{
		cursorSeg = 0;
		segCount = 0;
		pendingCaret = 0;
		pending.Reserve(31);
		framework = fw;
		romajiEnabled = true;
		sce_paf_memset(segments, 0, sizeof(segments));
	}

	void ShiftRightForInsert(unsigned int pos)
	{
		for (unsigned int i = segCount; i > pos; --i)
			segments[i] = segments[i - 1u];
	}

	void DeleteSegmentAt(unsigned int pos)
	{
		if (pos >= segCount)
			return;
		for (unsigned int i = pos; i + 1u < segCount; ++i)
			segments[i] = segments[i + 1u];
		--segCount;
	}

	void InsertSimpleSegment(unsigned int pos, uint16_t ch)
	{
		ShiftRightForInsert(pos);
		segments[pos].romaji[0] = ch;
		segments[pos].romaji[1] = 0;
		segments[pos].kana[0] = ch;
		segments[pos].kana[1] = 0;
		++segCount;
	}

	void FlushPendingSegments()
	{
		unsigned int pendLen = pending.Length();
		for (unsigned int i = 0; i < pendLen; ++i)
			InsertSimpleSegment(static_cast<unsigned int>(cursorSeg) + i,
					    pending.CharAt(i));
		cursorSeg = static_cast<uint8_t>(cursorSeg + pendingCaret);
		pending.Truncate();
		pendingCaret = 0;
	}

	__attribute__((noinline)) int GetReadingLength() const
	{
		int len = 0;
		for (int i = 0; i < cursorSeg; ++i) {
			len += static_cast<int>(sce_paf_wcsnlen(
				reinterpret_cast<const wchar_t *>(segments[i].kana), 3));
		}
		return len + pendingCaret;
	}

	void MatchRomajiStep(ImeString *src, ImeString *dst)
	{
		ImeString upper(31);
		bool fwOpen = framework->IsKeyInputActive();
		uint32_t srcLen = src->Length();
		upper.Assign(src->Data());
		uint16_t *upBuf = upper.Data();
		for (uint32_t i = 0; i < srcLen; ++i)
			upBuf[i] = static_cast<uint16_t>(sce_paf_toupper(upBuf[i]));

		bool exactMatch = false;
		bool prefixMatch = false;
		bool sameFirstChar = false;
		bool doubleStartMatch = false;
		bool fullPrefixMatch = false;
		int ruleIdx = 0;

		for (; ruleIdx < 321; ++ruleIdx) {
			const char *ruleStr = kRomajiTable[ruleIdx].romaji;
			unsigned int rLen = 0;
			while (rLen < 6u && ruleStr[rLen] != 0)
				++rLen;

			if (rLen == srcLen) {
				int diff = 0;
				for (unsigned int k = 0; k < srcLen; ++k) {
					diff = static_cast<int>(static_cast<signed char>(ruleStr[k])) -
					       static_cast<int>(upBuf[k]);
					if (diff != 0)
						break;
				}
				if (diff == 0) {
					exactMatch = true;
					break;
				}
				if (static_cast<uint16_t>(ruleStr[0]) == upBuf[0])
					sameFirstChar = true;
			} else if (rLen > srcLen) {
				int diff = 0;
				for (unsigned int k = 0; k < srcLen; ++k) {
					diff = static_cast<int>(static_cast<signed char>(ruleStr[k])) -
					       static_cast<int>(upBuf[k]);
					if (diff != 0)
						break;
				}
				if (diff == 0)
					prefixMatch = true;
				else if (static_cast<uint16_t>(ruleStr[0]) == upBuf[0])
					sameFirstChar = true;
			} else {
				int diff = 0;
				for (unsigned int k = 0; k < rLen; ++k) {
					diff = static_cast<int>(static_cast<signed char>(ruleStr[k])) -
					       static_cast<int>(upBuf[k]);
					if (diff != 0)
						break;
				}
				if (diff == 0) {
					fullPrefixMatch = true;
					break;
				}
				if (srcLen >= 2u && upBuf[0] == upBuf[1] &&
				    static_cast<uint16_t>(ruleStr[0]) == upBuf[0]) {
					doubleStartMatch = true;
				}
			}
		}

		if (ruleIdx < 321 && kRomajiTable[ruleIdx].allowDirect == 1 && !fwOpen) {
			exactMatch = false;
			prefixMatch = false;
			fullPrefixMatch = false;
		}

		if (exactMatch) {
			for (int k = 0; k < 2 && kRomajiTable[ruleIdx].kana[k] != 0; ++k) {
				dst->InsertChar(static_cast<int>(dst->Length()),
						kRomajiTable[ruleIdx].kana[k]);
			}
			src->Truncate();
		} else if (fullPrefixMatch) {
			for (int k = 0; k < 2 && kRomajiTable[ruleIdx].kana[k] != 0; ++k) {
				dst->InsertChar(static_cast<int>(dst->Length()),
						kRomajiTable[ruleIdx].kana[k]);
			}
			unsigned int rLen = 0;
			const char *ruleStr = kRomajiTable[ruleIdx].romaji;
			while (rLen < 6u && ruleStr[rLen] != 0)
				++rLen;
			src->EraseRange(0, rLen);
		} else if (doubleStartMatch) {
			dst->Append(kSmallTsuStr);
			src->EraseRange(0, 1);
		} else {
			if (srcLen >= 2u) {
				if (upBuf[0] == upBuf[1] && sameFirstChar) {
					dst->Append(kSmallTsuStr);
					src->EraseRange(0, 1);
					fullPrefixMatch = true;
				} else if (upBuf[0] == 'N' && !prefixMatch) {
					dst->Append(kSokuonOrNStr);
					src->EraseRange(0, 1);
					fullPrefixMatch = true;
				}
			}
			if (!fullPrefixMatch && !prefixMatch) {
				dst->InsertChar(static_cast<int>(dst->Length()), src->CharAt(0));
				src->EraseRange(0, 1);
			}
		}
	}

	__attribute__((noinline)) int ProjectLength(uint16_t ch, bool pendingMode)
	{
		ImeString work(31);
		ImeString out(31);
		ImeString joined(90);

		if (cursorSeg != 0 && pending.Length() == 0u) {
			int segIdx = cursorSeg - 1;
			work.Assign(segments[cursorSeg - 1u].romaji);
			work.InsertChar(static_cast<int>(work.Length()), ch);
			if (pendingMode) {
				out.Truncate();
				MatchRomajiStep(&work, &out);
				if (work.IsEmpty()) {
					joined.Truncate();
					for (int i = 0; i < segCount; ++i) {
						if (i == segIdx) {
							joined.Assign(out.Data());
						} else {
							if (i == cursorSeg)
								joined.Append(work.Data());
							joined.Append(segments[i].kana);
						}
					}
					if (cursorSeg == segCount)
						joined.Append(out.Data());
					return static_cast<int>(joined.Length());
				}
			}
		}

		work.Assign(pending.Data());
		work.InsertChar(pendingCaret, ch);
		out.Truncate();
		uint32_t beforeLen;
		do {
			beforeLen = work.Length();
			MatchRomajiStep(&work, &out);
		} while (beforeLen != work.Length() && !work.IsEmpty());

		int total = 0;
		for (int i = 0; i < segCount; ++i) {
			total += static_cast<int>(sce_paf_wcsnlen(
				reinterpret_cast<const wchar_t *>(segments[i].kana), 3));
		}
		return total + static_cast<int>(out.Length()) + static_cast<int>(work.Length());
	}

	static bool IsSingleAsciiAlphaSeg(const ImeJpSegment &seg)
	{
		if (sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(seg.romaji), 2) != 1u)
			return false;
		if (sce_paf_wcsncmp(reinterpret_cast<const wchar_t *>(seg.romaji),
				    reinterpret_cast<const wchar_t *>(seg.kana), 2) != 0)
			return false;
		uint16_t c = seg.romaji[0];
		return c >= 'A' && c <= 'z';
	}

	void NormalizeTrailingAscii()
	{
		if (!romajiEnabled)
			return;
		if (!pending.IsEmpty())
			FlushPendingSegments();
		if (segCount == 0u)
			return;

		if (cursorSeg >= segCount ||
		    sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(segments[cursorSeg].kana), 2) != 1u) {
			if (cursorSeg != 0u && IsSingleAsciiAlphaSeg(segments[cursorSeg - 1u])) {
				pending.Assign(segments[cursorSeg - 1u].romaji);
				pendingCaret = static_cast<uint8_t>(pending.Length());
				--cursorSeg;
				DeleteSegmentAt(cursorSeg);
				return;
			}
		}
		if (segCount > cursorSeg && IsSingleAsciiAlphaSeg(segments[cursorSeg])) {
			pending.Assign(segments[cursorSeg].romaji);
			pendingCaret = 0;
			DeleteSegmentAt(cursorSeg);
		}
	}

	__attribute__((noinline)) int InsertChar(uint16_t ch)
	{
		ImeString work(31);
		ImeString out(31);
		ImeString joined(6);

		if (!romajiEnabled) {
			if (!pending.IsEmpty())
				FlushPendingSegments();
			if (ProjectLength(ch, false) > 30)
				return 0;
			if (ch != 0) {
				InsertSimpleSegment(cursorSeg, ch);
				++cursorSeg;
			}
			return 1;
		}

		if (ProjectLength(ch, true) > 30)
			return 0;

		if (cursorSeg != 0u) {
			if (pendingCaret == 1u) {
				out.Truncate();
				work.Assign(segments[cursorSeg - 1u].romaji);
				work.Append(pending.Data());
				work.InsertChar(static_cast<int>(work.Length()), ch);
				MatchRomajiStep(&work, &out);
				if (work.IsEmpty()) {
					joined.Assign(segments[cursorSeg - 1u].romaji);
					joined.Append(pending.Data());
					joined.InsertChar(static_cast<int>(joined.Length()), ch);
					joined.CopyTo(segments[cursorSeg - 1u].romaji, 5);
					out.CopyTo(segments[cursorSeg - 1u].kana, 2);
					pending.EraseRange(0, pendingCaret);
					pendingCaret = 0;
					return 1;
				}
			} else if (pendingCaret == 0u && cursorSeg > 1u &&
				   sce_paf_wcsncmp(
					   reinterpret_cast<const wchar_t *>(segments[cursorSeg - 1u].romaji),
					   reinterpret_cast<const wchar_t *>(segments[cursorSeg - 1u].kana), 3) == 0 &&
				   sce_paf_wcsncmp(
					   reinterpret_cast<const wchar_t *>(segments[cursorSeg - 2u].romaji),
					   reinterpret_cast<const wchar_t *>(segments[cursorSeg - 2u].kana), 3) == 0) {
				out.Truncate();
				work.Assign(segments[cursorSeg - 2u].romaji);
				work.Append(segments[cursorSeg - 1u].romaji);
				work.InsertChar(static_cast<int>(work.Length()), ch);
				MatchRomajiStep(&work, &out);
				if (work.IsEmpty()) {
					joined.Assign(segments[cursorSeg - 2u].romaji);
					joined.Append(segments[cursorSeg - 1u].romaji);
					joined.InsertChar(static_cast<int>(joined.Length()), ch);
					joined.CopyTo(segments[cursorSeg - 2u].romaji, 5);
					out.CopyTo(segments[cursorSeg - 2u].kana, 2);
					--cursorSeg;
					DeleteSegmentAt(cursorSeg);
					return 1;
				}
			}

			if (pendingCaret == 0u) {
				const ImeJpSegment &prev = segments[cursorSeg - 1u];
				if (sce_paf_wcsncmp(reinterpret_cast<const wchar_t *>(prev.romaji),
						    reinterpret_cast<const wchar_t *>(prev.kana), 3) == 0) {
					out.Truncate();
					work.Assign(prev.romaji);
					work.Append(pending.Data());
					work.InsertChar(static_cast<int>(work.Length()), ch);
					MatchRomajiStep(&work, &out);
					if (work.IsEmpty()) {
						joined.Assign(prev.romaji);
						joined.InsertChar(static_cast<int>(joined.Length()), ch);
						joined.CopyTo(segments[cursorSeg - 1u].romaji, 5);
						out.CopyTo(segments[cursorSeg - 1u].kana, 2);
						pending.EraseRange(0, pendingCaret);
						pendingCaret = 0;
						return 1;
					}
					if (!out.IsEmpty() && work.Length() == 1u && work.CharAt(0) == ch)
						out.CopyTo(segments[cursorSeg - 1u].kana, 2);
				}
			}
		}

		pending.InsertChar(pendingCaret, ch);
		++pendingCaret;
		work.Assign(pending.Data());
		out.Truncate();
		uint32_t beforeLen;
		do {
			beforeLen = work.Length();
			MatchRomajiStep(&work, &out);
		} while (beforeLen != work.Length() && work.Length() != 0u);

		int matchedLen = static_cast<int>(pending.Length() - work.Length());
		if (matchedLen != 0) {
			if (sce_paf_wcsncmp(reinterpret_cast<const wchar_t *>(pending.Data()),
					    reinterpret_cast<const wchar_t *>(out.Data()),
					    static_cast<size_t>(matchedLen)) != 0) {
				uint16_t romBuf[6];
				uint16_t kanaBuf[3];
				pending.CopyTo(romBuf, 5);
				romBuf[matchedLen] = 0;
				out.CopyTo(kanaBuf, 2);
				ShiftRightForInsert(cursorSeg);
				sce_paf_memcpy(segments[cursorSeg].romaji, romBuf, sizeof(romBuf));
				sce_paf_memcpy(segments[cursorSeg].kana, kanaBuf, sizeof(kanaBuf));
				++segCount;
				++cursorSeg;
			} else {
				const uint16_t *outBuf = out.Data();
				for (int i = 0; i < matchedLen; ++i) {
					InsertSimpleSegment(cursorSeg, outBuf[i]);
					++cursorSeg;
				}
			}
		}
		pendingCaret = static_cast<uint8_t>(pendingCaret - matchedLen);
		pending.Assign(work.Data());
		return 1;
	}

	void ApplyEditAction(int action)
	{
		switch (action) {
		case 0:
			if (!pending.IsEmpty())
				FlushPendingSegments();
			if (segCount != 0u && cursorSeg < segCount)
				DeleteSegmentAt(cursorSeg);
			break;
		case 1:
			if (!pending.IsEmpty() && pendingCaret != 0u) {
				pending.EraseRange(--pendingCaret, 1u);
			} else if (cursorSeg != 0u) {
				--cursorSeg;
				DeleteSegmentAt(cursorSeg);
			}
			break;
		case 2:
			if (cursorSeg != 0u) {
				if (segCount != 0u) {
					for (unsigned int i = cursorSeg; i < segCount; ++i)
						segments[i - cursorSeg] = segments[i];
					segCount = (segCount >= cursorSeg)
							   ? static_cast<uint8_t>(segCount - cursorSeg) : 0u;
				}
				cursorSeg = 0;
			}
			if (!pending.IsEmpty() && pendingCaret != 0u) {
				pending.EraseRange(0, pendingCaret);
				pendingCaret = 0;
			}
			break;
		case 3:
			if (cursorSeg != 0u) {
				if (segCount > cursorSeg)
					segCount = cursorSeg;
			} else {
				segCount = 0;
			}
			if (!pending.IsEmpty() && pendingCaret != 0u)
				pending.EraseRange(pendingCaret, pending.Length() - pendingCaret);
			break;
		case 4:
			pendingCaret = 0;
			cursorSeg = 0;
			segCount = 0;
			pending.Truncate();
			break;
		default:
			return;
		}
		NormalizeTrailingAscii();
	}

	__attribute__((noinline)) int MoveCaretTo(unsigned int targetPos)
	{
		if (!pending.IsEmpty()) {
			int cur = 0;
			for (int i = 0; i < cursorSeg && i < segCount + 1; ++i) {
				cur += static_cast<int>(sce_paf_wcsnlen(
					reinterpret_cast<const wchar_t *>(segments[i].kana), 3));
			}
			if (static_cast<int>(targetPos) < cur ||
			    targetPos > static_cast<unsigned int>(cur) + pending.Length()) {
				unsigned int pLen = pending.Length();
				for (unsigned int i = 0; i < pLen; ++i)
					InsertSimpleSegment(cursorSeg++, pending.CharAt(i));
				pending.Truncate();
				pendingCaret = 0;
			}
		}

		int scanPos = 0;
		for (int i = 0; i < segCount + 1; ++i) {
			if (i == cursorSeg) {
				if (static_cast<unsigned int>(scanPos) + pending.Length() >= targetPos) {
					pendingCaret = static_cast<uint8_t>(targetPos - scanPos);
					if (pendingCaret > pending.Length())
						pendingCaret = static_cast<uint8_t>(pending.Length());
					NormalizeTrailingAscii();
					return GetReadingLength();
				}
				scanPos += static_cast<int>(pending.Length());
			}
			if (i >= segCount)
				break;
			scanPos += static_cast<int>(sce_paf_wcsnlen(
				reinterpret_cast<const wchar_t *>(segments[i].kana), 3));
			if (static_cast<unsigned int>(scanPos) == targetPos) {
				if (i + 1 == cursorSeg)
					pendingCaret = 0;
				else
					pendingCaret = 0;
				cursorSeg = static_cast<uint8_t>(i + 1);
				NormalizeTrailingAscii();
				return GetReadingLength();
			}
			if (scanPos > static_cast<int>(targetPos)) {
				cursorSeg = static_cast<uint8_t>(i);
				NormalizeTrailingAscii();
				return GetReadingLength();
			}
		}
		NormalizeTrailingAscii();
		return GetReadingLength();
	}

	__attribute__((noinline)) int MoveCaretBy(int delta)
	{
		int newPos = GetReadingLength() + delta;
		if (newPos < 0) {
			newPos = 0;
		} else {
			int maxLen;
			{
				ImeString text(90);
				maxLen = BuildText(&text, 0);
			}
			if (newPos > maxLen) {
				ImeString text(90);
				newPos = BuildText(&text, 0);
			}
		}
		return MoveCaretTo(static_cast<unsigned int>(newPos));
	}

	void AppendFullWidthTransformed(ImeString *out, bool includePunctuation) const
	{
		uint16_t *buf = out->Data();
		uint32_t len = out->Length();
		for (uint32_t i = 0; i < len; ++i) {
			uint16_t c = buf[i];
			if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
				buf[i] = static_cast<uint16_t>(c - 288u);
			} else if (c == '!') {
				buf[i] = 0xFF01u;
			} else if (c == '?') {
				buf[i] = 0xFF1Fu;
			} else if (includePunctuation) {
				if (c >= '0' && c <= '9') {
					buf[i] = static_cast<uint16_t>(c - 288u);
				} else {
					for (int k = 0; kCompatFullCheck(kFullAsciiPun, kHalfAsciiPun, &buf[i], k); ++k)
						;
				}
			}
		}
	}

	static bool kCompatFullCheck(const uint16_t *full, const uint16_t *half,
				     uint16_t *slot, int idx)
	{
		if (half[idx] == 0)
			return false;
		if (half[idx] == *slot) {
			*slot = full[idx];
			return false;
		}
		return true;
	}

	void ConvertStringHiraToHalfKana(const ImeString &hira, ImeString *out) const
	{
		out->Truncate();
		uint16_t *outPtr = out->Data();
		uint32_t outPos = 0;
		for (uint32_t i = 0; i < hira.Length(); ++i) {
			uint16_t mod = 0;
			uint16_t base = HiraToHalfKana(hira.CharAt(i), &mod);
			outPtr[outPos++] = base;
			if (mod != 0)
				outPtr[outPos++] = mod;
		}
		outPtr[outPos] = 0;
	}

	void AppendSegmentsWithPending(ImeString *out, bool useRomajiSource, int sliceMode) const
	{
		// sliceMode: 0=all, 1=kanaBeforeCursor, 2=allBeforeCursorWithPending, 3=kanaOnlyAllSegments
		if (sliceMode == 3) {
			for (int i = 0; i < segCount; ++i)
				out->Append(useRomajiSource ? segments[i].romaji : segments[i].kana);
			return;
		}
		if (sliceMode == 1) {
			int i = 0;
			for (; i < segCount && i != cursorSeg; ++i)
				out->Append(useRomajiSource ? segments[i].romaji : segments[i].kana);
			if (i == cursorSeg && pendingCaret != 0u) {
				const uint16_t *p = pending.Data();
				if ((p[0] == 'n' || p[0] == 'N') && p[1] == 0)
					out->Append(kSokuonOrNStr);
			}
			return;
		}
		if (sliceMode == 2) {
			int i = 0;
			for (; i < segCount; ++i) {
				if (i == cursorSeg && pendingCaret != 0u) {
					const uint16_t *p = pending.Data();
					if ((p[0] == 'n' || p[0] == 'N') && p[1] == 0)
						out->Append(kSokuonOrNStr);
					else
						out->Append(p);
				}
				out->Append(useRomajiSource ? segments[i].romaji : segments[i].kana);
			}
			if (i == cursorSeg && pendingCaret != 0u) {
				const uint16_t *p = pending.Data();
				if ((p[0] == 'n' || p[0] == 'N') && p[1] == 0)
					out->Append(kSokuonOrNStr);
				else
					out->Append(p);
			}
			return;
		}
		for (int i = 0; i < segCount; ++i) {
			if (i == cursorSeg)
				out->Append(pending.Data());
			out->Append(useRomajiSource ? segments[i].romaji : segments[i].kana);
		}
		if (cursorSeg == segCount)
			out->Append(pending.Data());
	}

	int BuildText(ImeString *out, int mode) const
	{
		ImeString tmp(90);
		out->Truncate();

		switch (mode) {
		case 0:
			AppendSegmentsWithPending(out, false, 0);
			break;
		case 1:
			AppendSegmentsWithPending(out, false, 3);
			break;
		case 2:
			AppendSegmentsWithPending(out, false, 1);
			break;
		case 3:
			AppendSegmentsWithPending(out, false, 2);
			break;
		case 4:
		case 5:
		case 6:
		case 7: {
			static const int kSliceMap[4] = { 3, 1, 2, 0 };
			AppendSegmentsWithPending(out, false, kSliceMap[mode - 4]);
			uint16_t *buf = out->Data();
			for (uint32_t i = 0; i < out->Length(); ++i) {
				if (buf[i] > 0x3040u && buf[i] < 0x3097u)
					buf[i] = static_cast<uint16_t>(buf[i] + 96u);
			}
			break;
		}
		case 8:
		case 9:
		case 10:
		case 11: {
			static const int kHalfSliceMap[4] = { 3, 1, 2, 0 };
			tmp.ZeroBuffer();
			AppendSegmentsWithPending(&tmp, false, kHalfSliceMap[mode - 8]);
			ConvertStringHiraToHalfKana(tmp, out);
			break;
		}
		case 12:
		case 13: {
			AppendSegmentsWithPending(out, true, (mode == 12) ? 0 : 2);
			uint16_t *buf = out->Data();
			for (uint32_t i = 0; i < out->Length(); ++i) {
				if (buf[i] == 0x30FCu)
					buf[i] = '-';
			}
			break;
		}
		case 14:
		case 15:
			AppendSegmentsWithPending(out, true, (mode == 14) ? 0 : 2);
			AppendFullWidthTransformed(out, mode == 14);
			break;
		default:
			break;
		}
		return static_cast<int>(out->Length());
	}

	__attribute__((noinline)) int GetTextLength(int mode) const
	{
		ImeString text(90);
		return BuildText(&text, mode);
	}

	__attribute__((noinline)) int CountAvailableForms(bool includeLookupBeforeCursor) const
	{
		if (segCount == 0u && pending.Length() == 0u)
			return 0;

		int count = 5;
		ImeString hiraForm(90);
		ImeString kataForm(90);
		ImeString halfKataForm(90);
		ImeString romaForm(90);
		ImeString fullRomaForm(90);
		if (includeLookupBeforeCursor) {
			BuildText(&hiraForm, 3);
			BuildText(&kataForm, 6);
			BuildText(&halfKataForm, 10);
			BuildText(&romaForm, 13);
			BuildText(&fullRomaForm, 15);
		} else {
			BuildText(&hiraForm, 0);
			BuildText(&kataForm, 4);
			BuildText(&halfKataForm, 11);
			BuildText(&romaForm, 12);
			BuildText(&fullRomaForm, 14);
		}

		if (hiraForm.Equals(kataForm.Data()))
			--count;
		if (hiraForm.Equals(romaForm.Data()))
			--count;
		if (hiraForm.Equals(halfKataForm.Data()) || kataForm.Equals(halfKataForm.Data()))
			--count;
		if (romaForm.Equals(fullRomaForm.Data()) || !romajiEnabled)
			--count;
		return count;
	}

	__attribute__((noinline)) uint32_t GetFormMask(bool includeLookupBeforeCursor) const
	{
		if (segCount == 0u && pending.Length() == 0u)
			return 0;

		ImeString hiraForm(90);
		ImeString kataForm(90);
		ImeString halfKataForm(90);
		ImeString romaForm(90);
		ImeString fullRomaForm(90);
		if (includeLookupBeforeCursor) {
			BuildText(&hiraForm, 3);
			BuildText(&kataForm, 6);
			BuildText(&halfKataForm, 10);
			BuildText(&romaForm, 13);
			BuildText(&fullRomaForm, 15);
		} else {
			BuildText(&hiraForm, 0);
			BuildText(&kataForm, 4);
			BuildText(&halfKataForm, 11);
			BuildText(&romaForm, 12);
			BuildText(&fullRomaForm, 14);
		}

		uint32_t mask = 31u;
		if (hiraForm.Equals(kataForm.Data()))
			mask &= ~2u;
		if (hiraForm.Equals(romaForm.Data()))
			mask &= ~8u;
		if (hiraForm.Equals(halfKataForm.Data()) || kataForm.Equals(halfKataForm.Data()))
			mask &= ~4u;
		if (!romaForm.Equals(fullRomaForm.Data()) || !romajiEnabled)
			mask &= ~16u;
		return mask;
	}
};

__attribute__((noinline)) static int IsPureKana(const uint16_t *str, size_t maxLen)
{
	size_t len = sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(str), maxLen);
	bool hasKana = false;
	bool allKana = true;
	for (size_t i = 0; i < len; ++i) {
		uint16_t c = str[i];
		if ((c > 0x3040u && c < 0x309Bu) || c == 0x3001u || c == 0x3002u ||
		    c == 0x30FCu || c == 0x30F4u) {
			hasKana = true;
		} else {
			allKana = false;
		}
	}
	if (allKana && hasKana)
		return 0;
	if (!allKana && hasKana)
		return 2;
	return 1;
}

ImeJapaneseBackend::ImeJapaneseBackend()
	: m_maxCand(0),
	  m_isPredictionReady(false),
	  m_directMode(0),
	  m_hasConfirmed(false),
	  m_dic(NULL),
	  m_converter(NULL),
	  m_candStage(0),
	  m_candStageMask(0),
	  m_dictCandCount(0),
	  m_mutex("SceImeJapaneseBackendUnit", 0)
{
}

ImeJapaneseBackend::~ImeJapaneseBackend()
{
}

void ImeJapaneseBackend::OpenBackend()
{
	m_mutex.Lock();
	m_maxCand = 100;
	m_hasConfirmed = false;
	m_isPredictionReady = false;
	m_converter = new (ImeGetHeap()) ImeJpKanaConverter();
	if (m_converter != NULL)
		m_converter->Init(m_framework);

	SceUInt32 inputType = m_framework->GetInputType();
	if (inputType > 3 && inputType <= 5) {
		m_converter->romajiEnabled = false;
		m_directMode = 1;
	} else {
		m_converter->romajiEnabled = true;
		m_directMode = 0;
	}

	m_candStore.Allocate();
	int dicMode = ImeCalcDicModeForInputType(m_framework->GetInputType(), false, 13);
	m_framework->LoadUnitDictionary(&m_dic, 14, 63, dicMode);
	m_mutex.Unlock();
}

void ImeJapaneseBackend::CloseBackend()
{
	m_mutex.Lock();
	m_maxCand = 100;
	m_isPredictionReady = false;
	m_directMode = 0;
	if (m_converter != NULL) {
		m_converter->pending.Clear();
		delete m_converter;
		m_converter = NULL;
	}
	m_candStore.Free();
	m_dic = NULL;
	m_mutex.Unlock();
}

void ImeJapaneseBackend::OnKeyChar(uint16_t ch)
	{
		m_mutex.Lock();
		if (m_dic == NULL) {
			m_framework->OnInsertChar(ch);
			m_mutex.Unlock();
			return;
		}

		ImeString segText(90);
		ImeString fullText(90);
		SceUInt32 inputType = m_framework->GetInputType();
		if (m_directMode != 1 || inputType == 5 || inputType == 4) {
			if (ch == '.' && m_directMode == 1 && (inputType == 5 || inputType == 4)) {
				if (!m_framework->GetPreedit()->IsEmpty()) {
					int beforeLen = m_converter->GetReadingLength();
					int tail = m_converter->GetTextLength(0) - beforeLen;
					ImeString lookupStr(30);
					m_converter->BuildText(&lookupStr, 0);
					if (tail == 0) {
						m_dic->LearnWord(lookupStr, lookupStr, m_hasConfirmed);
						m_hasConfirmed = true;
					}
					m_framework->CommitCurrent();
					m_converter->ApplyEditAction(4);
				}
			}
			if (ch == ' ' && (m_directMode == 1 ||
					  (m_directMode == 0 &&
					   m_converter->GetTextLength(0) == 0))) {
				int beforeLen = m_converter->GetReadingLength();
				int tail = m_converter->GetTextLength(0) - beforeLen;
				ImeString lookupStr(30);
				m_converter->BuildText(&lookupStr, 0);
				if (tail == 0) {
					m_dic->LearnWord(lookupStr, lookupStr, m_hasConfirmed);
					m_hasConfirmed = true;
				}
				m_framework->CommitCurrent();
				m_converter->ApplyEditAction(4);
				m_framework->OnInsertChar(ch);
				m_mutex.Unlock();
				return;
			}

			m_converter->BuildText(&segText, 3);
			if (m_framework->QueryState(1) == 0 && m_directMode == 1) {
				m_framework->OnInsertChar(ch);
			} else if (AllowKanaPreedit(ch)) {
				m_converter->InsertChar(ch);
			} else {
				m_converter->BuildText(&segText, 0);
				int curPos = m_converter->GetReadingLength();
				uint32_t segLen = segText.Length();
				m_framework->SetPreedit(segText.Data());
				m_framework->CommitCurrent();
				if (curPos != static_cast<int>(segLen)) {
					for (int k = static_cast<int>(segLen) - curPos; k > 0; --k)
						m_framework->OnCaretMove(0);
				}
				m_converter->ApplyEditAction(4);
				m_framework->OnInsertChar(ch);
				m_hasConfirmed = false;
				m_isPredictionReady = true;
			}

			m_converter->BuildText(&fullText, 3);
			if (!segText.Equals(fullText.Data()))
				m_isPredictionReady = true;
			m_converter->BuildText(&fullText, 0);
			int caretPos = m_converter->GetReadingLength();
			m_framework->SetPreeditCaret(fullText.Data(), static_cast<unsigned int>(caretPos));
		} else {
			m_framework->OnInsertChar(ch);
		}
		m_mutex.Unlock();
	}

void ImeJapaneseBackend::OnEnterKey()
	{
		m_mutex.Lock();
		if (m_dic == NULL) {
			m_framework->OnEnterKey();
			m_mutex.Unlock();
			return;
		}
		ImeString emptyCheck(90);
		if (!m_framework->GetPreedit()->IsEmpty()) {
			m_framework->CommitCurrent();
			ImeString lookupStr(30);
			m_converter->BuildText(&lookupStr, 0);
			if (m_directMode != 0) {
				m_hasConfirmed = (m_dic->LearnWord(lookupStr, lookupStr, m_hasConfirmed) >= 0);
			} else if (IsPureKana(lookupStr.Data(), lookupStr.Length()) == 0) {
				m_hasConfirmed = (m_dic->LearnWord(lookupStr, lookupStr, m_hasConfirmed) >= 0);
			}
			m_isPredictionReady = true;
			m_converter->ApplyEditAction(4);
		} else {
			m_framework->OnEnterKey();
			m_hasConfirmed = false;
		}
		m_mutex.Unlock();
	}

void ImeJapaneseBackend::SetAutoCaps(bool enabled)
	{
		m_mutex.Lock();
		int mode = enabled ? 1 : 0;
		if (m_directMode != mode) {
			if (m_dic == NULL) {
				m_mutex.Unlock();
				return;
			}
			if (mode == 0) {
				m_directMode = 0;
				m_converter->romajiEnabled = true;
				m_dic->SetMode(15);
			} else if (mode == 1) {
				m_directMode = 1;
				m_converter->romajiEnabled = false;
				SceUInt32 inputType = m_framework->GetInputType();
				int dicMode = (inputType > 4) ? ((inputType <= 5) ? 45 : 15)
							      : ((inputType > 3) ? 29 : 15);
				m_dic->SetMode(dicMode);
			} else {
				m_directMode = 0;
				m_dic->SetMode(15);
				m_mutex.Unlock();
				return;
			}
		}
		if (!m_framework->GetPreedit()->IsEmpty())
			m_framework->CommitCurrent();
		m_converter->ApplyEditAction(4);
		m_mutex.Unlock();
	}

void ImeJapaneseBackend::OnSubmit()
	{
		m_mutex.Lock();
		if (!m_framework->GetPreedit()->IsEmpty())
			m_framework->CommitCurrent();
		m_converter->ApplyEditAction(3);
		m_framework->OnSubmit();
		m_mutex.Unlock();
	}

void ImeJapaneseBackend::OnAbort()
	{
		m_mutex.Lock();
		if (!m_framework->GetPreedit()->IsEmpty())
			m_framework->CommitCurrent();
		m_converter->ApplyEditAction(3);
		m_framework->Abort();
		m_mutex.Unlock();
	}

void ImeJapaneseBackend::OnCaretMove(int dir)
	{
		m_mutex.Lock();
		int oldCaret = m_converter->GetReadingLength();
		ImeString preStr(90);
		if (m_converter->BuildText(&preStr, 0) != 0) {
			if (dir == 0) {
				int newCaret = m_converter->MoveCaretBy(-1);
				if (newCaret != oldCaret && m_directMode == 0)
					m_isPredictionReady = true;
			} else if (dir == 1) {
				int newCaret = m_converter->MoveCaretBy(1);
				if (newCaret != oldCaret && m_directMode == 0)
					m_isPredictionReady = true;
			}
			int pos = m_converter->GetReadingLength();
			m_framework->SetPreeditCaret(preStr.Data(), static_cast<unsigned int>(pos));
		} else {
			if (m_hasConfirmed) {
				m_hasConfirmed = false;
				m_isPredictionReady = true;
			}
			ImeForwardCaretMove(m_framework, dir);
		}
		m_mutex.Unlock();
	}

void ImeJapaneseBackend::OnBackspace()
	{
		m_mutex.Lock();
		ImeString before(90);
		ImeString after(90);
		m_converter->BuildText(&before, 3);
		if (!before.IsEmpty()) {
			if (m_converter->GetTextLength(0) == 0 && m_hasConfirmed) {
				m_hasConfirmed = false;
				m_isPredictionReady = true;
			}
			m_converter->ApplyEditAction(1);
			m_converter->BuildText(&after, 2);
			if (!before.Equals(after.Data()))
				m_isPredictionReady = true;
			m_converter->BuildText(&after, 0);
			int pos = m_converter->GetReadingLength();
			m_framework->SetPreeditCaret(after.Data(), static_cast<unsigned int>(pos));
		} else {
			m_converter->BuildText(&after, 0);
			if (!after.IsEmpty()) {
				m_framework->OnBackspace();
				if (m_hasConfirmed) {
					m_hasConfirmed = false;
					m_isPredictionReady = true;
				}
			}
		}
		m_mutex.Unlock();
	}

void ImeJapaneseBackend::OnDelete()
	{
		m_mutex.Lock();
		ImeString before(90);
		ImeString after(90);
		m_converter->BuildText(&before, 0);
		if (before.IsEmpty()) {
			m_framework->OnDelete();
			if (m_hasConfirmed) {
				m_hasConfirmed = false;
				m_isPredictionReady = true;
			}
		} else {
			int curTotal = m_converter->GetTextLength(0);
			if (curTotal != m_converter->GetReadingLength()) {
				m_converter->ApplyEditAction(0);
				if (m_converter->GetTextLength(0) == 0 && m_hasConfirmed) {
					m_hasConfirmed = false;
					m_isPredictionReady = true;
				}
				m_converter->BuildText(&after, 2);
				if (!before.Equals(after.Data()))
					m_isPredictionReady = true;
				m_converter->BuildText(&after, 0);
				int pos = m_converter->GetReadingLength();
				m_framework->SetPreeditCaret(after.Data(),
							     static_cast<unsigned int>(pos));
			}
		}
		m_mutex.Unlock();
	}

void ImeJapaneseBackend::OnDeleteToStart()
	{
		m_mutex.Lock();
		ImeString before(90);
		ImeString after(90);
		m_converter->BuildText(&before, 3);
		if (!before.IsEmpty()) {
			m_converter->ApplyEditAction(4);
			if (m_converter->GetTextLength(0) == 0 && m_hasConfirmed) {
				m_hasConfirmed = false;
				m_isPredictionReady = true;
			}
			m_converter->BuildText(&after, 2);
			if (!before.Equals(after.Data()))
				m_isPredictionReady = true;
			m_converter->BuildText(&after, 0);
			int pos = m_converter->GetReadingLength();
			m_framework->SetPreeditCaret(after.Data(), static_cast<unsigned int>(pos));
		}
		m_mutex.Unlock();
	}

void ImeJapaneseBackend::OnCaretChanged(uint32_t caret)
	{
		m_mutex.Lock();
		ImeString before(90);
		ImeString after(90);
		m_converter->BuildText(&before, 3);
		m_converter->MoveCaretTo(caret);
		m_converter->BuildText(&after, 3);
		if (!before.Equals(after.Data()) && m_directMode == 0)
			m_isPredictionReady = true;
		ImeString disp(90);
		m_converter->BuildText(&disp, 0);
		int pos = m_converter->GetReadingLength();
		m_framework->SetPreeditCaret(disp.Data(), static_cast<unsigned int>(pos));
		m_mutex.Unlock();
	}

void ImeJapaneseBackend::OnCaretMoved()
	{
		m_mutex.Lock();
		m_hasConfirmed = false;
		m_mutex.Unlock();
	}

void ImeJapaneseBackend::OnClear()
	{
		m_mutex.Lock();
		ImeString a(90);
		ImeString b(90);
		m_converter->BuildText(&a, 2);
		m_converter->ApplyEditAction(4);
		m_converter->BuildText(&b, 2);
		static const uint16_t kEmptyWstr[] = { 0 };
		m_framework->SetPreedit(kEmptyWstr);
		m_mutex.Unlock();
	}

bool ImeJapaneseBackend::IsPredictionReady()
	{
		m_mutex.Lock();
		bool ready = m_isPredictionReady;
		m_mutex.Unlock();
		return ready;
	}

int ImeJapaneseBackend::SetDictionaryLanguage(int langCode)
	{
		m_mutex.Lock();
		int res = m_candStore.SetLimit(static_cast<uint32_t>(langCode));
		if (res == 0)
			m_maxCand = static_cast<uint32_t>(langCode);
		m_mutex.Unlock();
		return res;
	}

int ImeJapaneseBackend::SelectCandidate(const ImeCandidateEntry *entry)
	{
		m_mutex.Lock();
		if (m_dic == NULL) {
			m_mutex.Unlock();
			return IME_BACKEND_ERR_NOT_READY;
		}
		static const uint16_t kEmptyWstr[] = { 0 };
		m_framework->SetPreedit(kEmptyWstr);
		m_framework->CommitAndInsertString(entry->text.Data());

		void *wordResult = reinterpret_cast<void *>(entry->extra);
		if (wordResult != NULL) {
			m_dic->ConfirmCandidate(wordResult, m_hasConfirmed);
			m_hasConfirmed = true;
		} else {
			ImeString lookupStr(90);
			ImeString surfaceStr(entry->text);
			m_converter->BuildText(&lookupStr, 2);
			m_hasConfirmed = (m_dic->LearnWord(lookupStr, surfaceStr, m_hasConfirmed) >= 0);
		}

		m_converter->ApplyEditAction((m_directMode == 1) ? 4 : 2);
		ImeString rem(90);
		m_converter->BuildText(&rem, 0);
		m_converter->MoveCaretTo(rem.Length());
		int pos = m_converter->GetReadingLength();
		m_framework->SetPreeditCaret(rem.Data(), static_cast<unsigned int>(pos));
		m_isPredictionReady = true;
		m_mutex.Unlock();
		return 0;
	}

int ImeJapaneseBackend::StartPrediction()
	{
		m_mutex.Lock();
		if (m_dic == NULL) {
			m_mutex.Unlock();
			return IME_BACKEND_ERR_NOT_READY;
		}
		ImeString lookupStr(90);
		ImeString fullStr(90);
		m_isPredictionReady = false;
		m_candStore.ResetCursor();
		m_converter->BuildText(&lookupStr, (m_directMode == 1) ? 0 : 2);
		m_converter->BuildText(&fullStr, 0);
		bool atEnd = (m_converter->GetReadingLength() == static_cast<int>(fullStr.Length())) ||
			     (m_directMode != 0);

		int sType = (m_framework->QueryState(1) != 0 && atEnd) ? 768 : 24;
		if (!m_hasConfirmed)
			sType &= 0xFF;
		m_dic->SetSearchType(static_cast<uint16_t>(sType));

		if (m_directMode == 1) {
			m_dic->SetLimits(100, 100);
			m_dic->BeginLookup(lookupStr);
		} else if (!lookupStr.IsEmpty()) {
			if (atEnd)
				m_dic->SetLimits(8, 8);
			else
				m_dic->SetLimits(0, 0);
			m_dic->BeginLookup(lookupStr);
		} else {
			m_dic->SetLimits(50, 50);
			m_dic->BeginLookup(lookupStr);
		}

		if (m_directMode != 1 || atEnd) {
			if (!lookupStr.IsEmpty())
				m_candStage = 0;
			else if (!fullStr.IsEmpty())
				m_candStage = 1;
			else
				m_candStage = m_hasConfirmed ? 0 : 6;
		} else {
			m_candStage = 1;
		}

		m_candStageMask = m_converter->GetFormMask(true);
		if (m_directMode == 0 && lookupStr.Length() != 0u &&
		    IsPureKana(lookupStr.Data(), lookupStr.Length()) != 0) {
			static const uint32_t kStageBits[7] = { 0, 1, 2, 4, 8, 16, 0 };
			while (m_candStage < 6 && (m_candStageMask & kStageBits[m_candStage + 1]) == 0u)
				++m_candStage;
			if (m_candStage < 6)
				++m_candStage;
			else
				m_candStage = 6;
		}
		m_dictCandCount = 0;
		m_mutex.Unlock();
		return 0;
	}

int ImeJapaneseBackend::GetNextCandidate(ImeCandidateEntry *outEntry)
	{
		m_mutex.Lock();
		if (m_candStage == 6 || m_converter == NULL) {
			m_mutex.Unlock();
			return IME_BACKEND_ERR_NO_CAND;
		}

		static const uint32_t kStageBits[7] = { 0, 1, 2, 4, 8, 16, 0 };
		if (m_candStage == 0) {
			if (NextDictCandidate(outEntry) == 0) {
				if (++m_dictCandCount >= static_cast<int>(m_maxCand) -
								 m_converter->CountAvailableForms(true)) {
					m_candStage = 1;
				}
				m_mutex.Unlock();
				return 0;
			}
			m_candStage = 1;
		}

		ImeString formText(90);
		bool hasForm = false;
		if (m_directMode == 1) {
			static const int kDirectModes[6] = { -1, 0, 7, 11, 12, 14 };
			if (m_candStage >= 1 && m_candStage <= 5) {
				bool skipEmpty = (m_candStage == 1 &&
						  m_converter->CountAvailableForms(true) == 1 &&
						  m_dictCandCount == 0 &&
						  m_converter->GetTextLength(0) != 0);
				if (!skipEmpty) {
					m_converter->BuildText(&formText, kDirectModes[m_candStage]);
					hasForm = true;
				}
			}
		} else {
			static const int kPreeditModes[6] = { -1, 3, 6, 10, 13, 15 };
			if (m_candStage >= 1 && m_candStage <= 5) {
				bool skipEmpty = (m_candStage == 1 &&
						  m_converter->CountAvailableForms(true) == 1 &&
						  m_dictCandCount == 0 &&
						  m_converter->GetTextLength(0) != 0);
				if (!skipEmpty) {
					m_converter->BuildText(&formText, kPreeditModes[m_candStage]);
					hasForm = true;
				}
			}
		}

		if (hasForm && formText.Length() != 0u) {
			outEntry->extra = 0;
			outEntry->text.Assign(formText.Data());
			++m_dictCandCount;
			while (m_candStage < 6) {
				++m_candStage;
				if ((m_candStageMask & kStageBits[m_candStage]) != 0u)
					break;
			}
			m_mutex.Unlock();
			return 0;
		}

		m_candStage = 6;
		m_mutex.Unlock();
		return IME_BACKEND_ERR_NO_CAND;
	}

void ImeJapaneseBackend::OnDeadKeyCompose(const uint16_t *str)
	{
		m_mutex.Lock();
		m_framework->CommitCurrent();
		m_converter->ApplyEditAction(4);
		m_hasConfirmed = false;
		m_isPredictionReady = true;
		m_framework->SetPreeditCaret(str, 1);
		m_framework->CommitCurrent();
		m_mutex.Unlock();
	}

bool ImeJapaneseBackend::GetConversionText(int mode, paf::wstring *outText)
	{
		outText->clear();
		m_mutex.Lock();
		int buildMode;
		switch (mode) {
		case 0:  buildMode = 3;  break;
		case 1:  buildMode = 6;  break;
		case 2:  buildMode = 10; break;
		case 3:  buildMode = 14; break;
		case 4:  buildMode = 12; break;
		default:
			m_mutex.Unlock();
			return false;
		}
		ImeString text(90);
		m_converter->BuildText(&text, buildMode);
		if (text.IsEmpty()) {
			m_mutex.Unlock();
			return false;
		}
		outText->append(reinterpret_cast<const wchar_t *>(text.Data()), text.Length());
		m_mutex.Unlock();
		return true;
	}

bool ImeJapaneseBackend::AllowKanaPreedit(uint16_t ch) const
	{
		if (m_directMode == 1)
			return true;
		if (m_framework->IsKeyInputActive())
			return ch <= 8u || ch > 10u;

		/* Latin letters and the punctuation the kana table maps */
		switch (ch) {
		case '!': case '?': case 'A': case 'B': case 'C': case 'D': case 'E':
		case 'F': case 'G': case 'H': case 'I': case 'J': case 'K': case 'L':
		case 'M': case 'N': case 'O': case 'P': case 'Q': case 'R': case 'S':
		case 'T': case 'U': case 'V': case 'W': case 'X': case 'Y': case 'Z':
		case 'a': case 'b': case 'c': case 'd': case 'e': case 'f': case 'g':
		case 'h': case 'i': case 'j': case 'k': case 'l': case 'm': case 'n':
		case 'o': case 'p': case 'q': case 'r': case 's': case 't': case 'u':
		case 'v': case 'w': case 'x': case 'y': case 'z':
		case 0x3001u: case 0x3002u: case 0x30FCu: case 0xFF01u:
		case 0xFF1Fu: case 0xFF61u: case 0xFF64u:
			return true;
		/* hiragana and the voicing marks; not the small ka/ke or the unassigned 0x3097-0x3098 */
		case 0x3041u: case 0x3042u: case 0x3043u: case 0x3044u: case 0x3045u: case 0x3046u:
		case 0x3047u: case 0x3048u: case 0x3049u: case 0x304Au: case 0x304Bu: case 0x304Cu:
		case 0x304Du: case 0x304Eu: case 0x304Fu: case 0x3050u: case 0x3051u: case 0x3052u:
		case 0x3053u: case 0x3054u: case 0x3055u: case 0x3056u: case 0x3057u: case 0x3058u:
		case 0x3059u: case 0x305Au: case 0x305Bu: case 0x305Cu: case 0x305Du: case 0x305Eu:
		case 0x305Fu: case 0x3060u: case 0x3061u: case 0x3062u: case 0x3063u: case 0x3064u:
		case 0x3065u: case 0x3066u: case 0x3067u: case 0x3068u: case 0x3069u: case 0x306Au:
		case 0x306Bu: case 0x306Cu: case 0x306Du: case 0x306Eu: case 0x306Fu: case 0x3070u:
		case 0x3071u: case 0x3072u: case 0x3073u: case 0x3074u: case 0x3075u: case 0x3076u:
		case 0x3077u: case 0x3078u: case 0x3079u: case 0x307Au: case 0x307Bu: case 0x307Cu:
		case 0x307Du: case 0x307Eu: case 0x307Fu: case 0x3080u: case 0x3081u: case 0x3082u:
		case 0x3083u: case 0x3084u: case 0x3085u: case 0x3086u: case 0x3087u: case 0x3088u:
		case 0x3089u: case 0x308Au: case 0x308Bu: case 0x308Cu: case 0x308Du: case 0x308Eu:
		case 0x308Fu: case 0x3090u: case 0x3091u: case 0x3092u: case 0x3093u: case 0x3094u:
		case 0x3099u: case 0x309Au: case 0x309Bu: case 0x309Cu:
			return true;
		/* katakana vu */
		case 0x30F4u:
			return true;
		default:
			return false;
		}
	}

int ImeJapaneseBackend::NextDictCandidate(ImeCandidateEntry *outEntry)
	{
		if (m_dic == NULL)
			return IME_BACKEND_ERR_NOT_READY;
		ImeString candStr(41);
		IwnnWordResult *slot = m_candStore.NextSlot();
		while (slot != NULL && m_dic->NextCandidate(slot, &candStr, true) > 0) {
			if (!candStr.IsEmpty()) {
				outEntry->extra = reinterpret_cast<uint32_t>(slot);
				outEntry->text.Assign(candStr.Data());
				m_candStore.Advance();
				return 0;
			}
			m_candStore.Advance();
			slot = m_candStore.NextSlot();
		}
		return IME_BACKEND_ERR_NO_CAND;
	}
