#include "ime_backend_common.h"
#include <std/ctype.h>
#include "ime_jp_romaji_table.h"

namespace {

static const uint16_t kSmallTsuStr[2] = { 0x3063, 0 };
static const uint16_t kSokuonOrNStr[2] = { 0x3093, 0 };

} // namespace

struct ImeJpSegment {
	uint16_t romaji[6];
	uint16_t kana[3];
};

static inline uint16_t *ImeStrBuf(ImeString *s)
{
	uint16_t *p = &s->m_inline0;
	if (s->m_capacity > 2)
		p = s->m_ptr;
	return p;
}

static inline const uint16_t *ImeStrBuf(const ImeString *s)
{
	const uint16_t *p = &s->m_inline0;
	if (s->m_capacity > 2)
		p = s->m_ptr;
	return p;
}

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

	explicit ImeJpKanaConverter(ImeFrameworkInterface *fw)
		: cursorSeg(0),
		  segCount(0),
		  pendingCaret(0),
		  romajiEnabled(true),
		  framework(fw)
	{
		sce_paf_memset(segments, 0, sizeof(segments));
		pending.Reserve(31);
	}

	~ImeJpKanaConverter()
	{
		pending.Clear();
	}

	void ShiftRightForInsert(int pos)
	{
		for (int i = segCount; i > pos; --i)
			segments[i] = segments[i - 1];
	}

	void DeleteSegmentAt(int pos)
	{
		if (segCount <= pos || pos < 0)
			return;
		for (int i = pos; i < segCount - 1; ++i)
			segments[i] = segments[i + 1];
		--segCount;
	}

	void InsertSimpleSegment(int pos, uint16_t ch)
	{
		ShiftRightForInsert(pos);
		segments[pos].romaji[0] = ch;
		segments[pos].romaji[1] = 0;
		segments[pos].kana[0] = ch;
		segments[pos].kana[1] = 0;
		++segCount;
	}

	void DeleteSegmentRange(int pos, int count)
	{
		if (count <= 0 || pos < 0)
			return;
		int end = pos + count;
		if (end < static_cast<int>(segCount)) {
			for (int i = pos; i < static_cast<int>(segCount) - count; ++i)
				segments[i] = segments[i + count];
		}
		if (static_cast<int>(segCount) < end)
			segCount = static_cast<uint8_t>(pos);
		else
			segCount = static_cast<uint8_t>(segCount - count);
	}

	void FlushPendingSegments()
	{
		for (unsigned int i = 0; i < pending.Length(); ++i) {
			const uint16_t *p = pending.Data();
			InsertSimpleSegment(static_cast<int>(cursorSeg) + static_cast<int>(i), p[i]);
		}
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
		bool exactMatch = false;
		bool fullPrefixMatch = false;
		bool prefixMatch = false;
		bool sameFirstChar = false;
		bool doubleStartMatch = false;
		ImeString upper(31);
		bool fwOpen = framework->IsKeyInputActive();
		uint32_t srcLen = src->Length();
		upper.Assign(src->Data());
		for (int i = 0; src->Data()[i] != 0; ++i)
			upper.Data()[i] = static_cast<uint16_t>(sce_paf_toupper(ImeStrBuf(src)[i]));

		int ruleIdx = 0;

		for (; ruleIdx < 321; ++ruleIdx) {
			const char *ruleStr = kRomajiTable[ruleIdx].romaji;
			int rLen = 0;
			for (; rLen < 6; ++rLen) {
				if (ruleStr[rLen] == 0)
					break;
			}

			if (rLen == static_cast<int>(srcLen)) {
				int diff = 0;
				const uint16_t *up = upper.Data();
				for (int k = 0; k < static_cast<int>(srcLen); ++k) {
					if (ruleStr[k] == 0 && up[k] == 0)
						break;
					diff = static_cast<int>(static_cast<signed char>(ruleStr[k])) -
					       static_cast<int>(up[k]);
					if (diff != 0)
						break;
				}
				if (diff == 0) {
					exactMatch = true;
					break;
				}
				if (static_cast<int>(static_cast<signed char>(ruleStr[0])) ==
				    static_cast<int>(upper.Data()[0]))
					sameFirstChar = true;
			} else if (static_cast<unsigned int>(rLen) < srcLen) {
				int diff = 0;
				const uint16_t *up = upper.Data();
				for (int k = 0; k < rLen; ++k) {
					if (ruleStr[k] == 0 && up[k] == 0)
						break;
					diff = static_cast<int>(static_cast<signed char>(ruleStr[k])) -
					       static_cast<int>(up[k]);
					if (diff != 0)
						break;
				}
				if (diff == 0) {
					fullPrefixMatch = true;
					break;
				}
				if (upper.Data()[0] == upper.Data()[1] &&
				    static_cast<int>(static_cast<signed char>(ruleStr[0])) ==
					    static_cast<int>(upper.Data()[0])) {
					doubleStartMatch = true;
				}
			} else if (static_cast<unsigned int>(rLen) > srcLen) {
				int diff = 0;
				const uint16_t *up = upper.Data();
				for (int k = 0; k < static_cast<int>(srcLen); ++k) {
					if (ruleStr[k] == 0 && up[k] == 0)
						break;
					diff = static_cast<int>(static_cast<signed char>(ruleStr[k])) -
					       static_cast<int>(up[k]);
					if (diff != 0)
						break;
				}
				if (diff == 0)
					prefixMatch = true;
				else if (static_cast<int>(static_cast<signed char>(ruleStr[0])) ==
					 static_cast<int>(upper.Data()[0]))
					sameFirstChar = true;
			}
		}

		if (ruleIdx < 321 && kRomajiTable[ruleIdx].allowDirect == 1 && !fwOpen) {
			exactMatch = false;
			prefixMatch = false;
			sameFirstChar = false;
			fullPrefixMatch = false;
			doubleStartMatch = false;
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
			int rLen = 0;
			const char *ruleStr = kRomajiTable[ruleIdx].romaji;
			for (; rLen < 6; ++rLen) {
				if (ruleStr[rLen] == 0)
					break;
			}
			src->EraseRange(0, static_cast<unsigned int>(rLen));
		} else if (doubleStartMatch) {
			dst->Append(kSmallTsuStr);
			src->EraseRange(0, 1);
		} else {
			if (srcLen >= 2u) {
				if (upper.Data()[0] == upper.Data()[1] && sameFirstChar) {
					dst->Append(kSmallTsuStr);
					src->EraseRange(0, 1);
					fullPrefixMatch = true;
				} else if (upper.Data()[0] == 'N' && !prefixMatch) {
					dst->Append(kSokuonOrNStr);
					src->EraseRange(0, 1);
					fullPrefixMatch = true;
				}
			}
			if (!fullPrefixMatch && !prefixMatch) {
				dst->InsertChar(static_cast<int>(dst->Length()), ImeStrBuf(src)[0]);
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

	void NormalizeTrailingAscii()
	{
		if (!romajiEnabled)
			return;
		if (pending.Length() != 0u)
			FlushPendingSegments();
		if (segCount == 0u)
			return;

		if (sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(segments[cursorSeg].romaji), 2) == 1u ||
		    segCount <= cursorSeg) {
			size_t prevLen = sce_paf_wcsnlen(
				reinterpret_cast<const wchar_t *>(segments[cursorSeg - 1].romaji), 2);
			if (prevLen != 1u) {
				if (static_cast<int>(cursorSeg) > 0)
					return;
			} else if (static_cast<int>(cursorSeg) > 0) {
				if (sce_paf_wcsncmp(
					    reinterpret_cast<const wchar_t *>(segments[cursorSeg - 1].romaji),
					    reinterpret_cast<const wchar_t *>(segments[cursorSeg - 1].kana), 2) == 0 &&
				    segments[cursorSeg - 1].romaji[0] >= 'A' &&
				    segments[cursorSeg - 1].romaji[0] <= 'z') {
					pending.Assign(segments[cursorSeg - 1].romaji);
					pendingCaret = static_cast<uint8_t>(pending.Length());
					DeleteSegmentAt(cursorSeg - 1);
					--cursorSeg;
					return;
				}
			}
			if (segCount > cursorSeg &&
			    sce_paf_wcsncmp(reinterpret_cast<const wchar_t *>(segments[cursorSeg].romaji),
					    reinterpret_cast<const wchar_t *>(segments[cursorSeg].kana), 2) == 0 &&
			    segments[cursorSeg].romaji[0] >= 'A' && segments[cursorSeg].romaji[0] <= 'z') {
				pending.Assign(segments[cursorSeg].romaji);
				pendingCaret = 0;
				DeleteSegmentAt(cursorSeg);
			}
		}
	}

	__attribute__((noinline)) int InsertChar(uint16_t ch)
	{
		ImeString work(31);
		ImeString out(31);
		ImeString joined(6);

		if (!romajiEnabled) {
			if (pending.Length() != 0u) {
				const uint16_t *p = ImeStrBuf(&pending);
				for (unsigned int i = 0; i < pending.Length(); ++i)
					InsertSimpleSegment(static_cast<int>(cursorSeg) + static_cast<int>(i), p[i]);
				cursorSeg = static_cast<uint8_t>(cursorSeg + pendingCaret);
				pending.Truncate();
				pendingCaret = 0;
			}
			if (ProjectLength(ch, false) > 30)
				return 0;
			if (ch != 0) {
				InsertSimpleSegment(cursorSeg, ch);
				++cursorSeg;
			}
		} else {
			if (ProjectLength(ch, true) > 30)
				return 0;

			uint8_t cur = cursorSeg;
			if (cur != 0u) {
				if (pendingCaret == 1u) {
					int idx = cur - 1;
					out.Truncate();
					work.Assign(segments[idx].romaji);
					work.Append(pending.Data());
					work.InsertChar(static_cast<int>(work.Length()), ch);
					MatchRomajiStep(&work, &out);
					if (work.IsEmpty()) {
						joined.Assign(segments[idx].romaji);
						joined.Append(pending.Data());
						joined.InsertChar(static_cast<int>(joined.Length()), ch);
						joined.CopyTo(segments[idx].romaji, 5);
						out.CopyTo(segments[idx].kana, 2);
						pending.EraseRange(0, pendingCaret);
						pendingCaret = 0;
						return 1;
					}
				} else if (pendingCaret == 0u && cur > 1u &&
					   sce_paf_wcsncmp(
						   reinterpret_cast<const wchar_t *>(segments[cur - 1].romaji),
						   reinterpret_cast<const wchar_t *>(segments[cur - 1].kana), 3) == 0 &&
					   sce_paf_wcsncmp(
						   reinterpret_cast<const wchar_t *>(segments[cur - 2].romaji),
						   reinterpret_cast<const wchar_t *>(segments[cur - 2].kana), 3) == 0) {
					int cur2 = cursorSeg;
					ImeJpSegment *prev2 = &segments[cur2 - 2];
					ImeJpSegment *prev1 = &segments[cur2 - 1];
					out.Truncate();
					work.Assign(prev2->romaji);
					work.Append(prev1->romaji);
					work.InsertChar(static_cast<int>(work.Length()), ch);
					MatchRomajiStep(&work, &out);
					if (work.IsEmpty()) {
						joined.Assign(prev2->romaji);
						joined.Append(prev1->romaji);
						joined.InsertChar(static_cast<int>(joined.Length()), ch);
						joined.CopyTo(prev2->romaji, 5);
						out.CopyTo(prev2->kana, 2);
						DeleteSegmentAt(cur2 - 1);
						--cursorSeg;
						return 1;
					}
				}

				if (pendingCaret == 0u) {
					ImeJpSegment *prev = &segments[cursorSeg - 1];
					if (sce_paf_wcsncmp(reinterpret_cast<const wchar_t *>(prev->romaji),
							    reinterpret_cast<const wchar_t *>(prev->kana), 3) == 0) {
						out.Truncate();
						work.Assign(prev->romaji);
						work.Append(pending.Data());
						work.InsertChar(static_cast<int>(work.Length()), ch);
						MatchRomajiStep(&work, &out);
						if (work.IsEmpty()) {
							joined.Assign(prev->romaji);
							joined.InsertChar(static_cast<int>(joined.Length()), ch);
							joined.CopyTo(prev->romaji, 5);
							out.CopyTo(prev->kana, 2);
							pending.EraseRange(0, pendingCaret);
							pendingCaret = 0;
							return 1;
						}
						if (!out.IsEmpty() && work.Length() == 1u && ImeStrBuf(&work)[0] == ch)
							out.CopyTo(prev->kana, 2);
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
					ImeJpSegment newSeg;
					pending.CopyTo(newSeg.romaji, 5);
					newSeg.romaji[matchedLen] = 0;
					out.CopyTo(newSeg.kana, 2);
					ShiftRightForInsert(cursorSeg);
					segments[cursorSeg] = newSeg;
					++segCount;
					++cursorSeg;
				} else {
					for (int i = 0; i < matchedLen; ++i) {
						InsertSimpleSegment(cursorSeg, ImeStrBuf(&out)[i]);
						++cursorSeg;
					}
				}
			}
			pendingCaret = static_cast<uint8_t>(pendingCaret - matchedLen);
			pending.Assign(work.Data());
		}
		return 1;
	}

	int ApplyEditAction(int action)
	{
		switch (action) {
		case 0:
			if (!pending.IsEmpty()) {
				const uint16_t *p = pending.Data();
				for (unsigned int i = 0; i < pending.Length(); ++i)
					InsertSimpleSegment(static_cast<int>(cursorSeg) + static_cast<int>(i), p[i]);
				cursorSeg = static_cast<uint8_t>(cursorSeg + pendingCaret);
				pending.Truncate();
				pendingCaret = 0;
			}
			if (segCount != 0u && cursorSeg < segCount)
				DeleteSegmentAt(cursorSeg);
			break;
		case 1:
			if (!pending.IsEmpty() && pendingCaret != 0u) {
				if (static_cast<int>(pendingCaret) > 0) {
					pending.EraseRange(pendingCaret - 1u, 1u);
					--pendingCaret;
				}
			} else if (cursorSeg != 0u) {
				DeleteSegmentAt(cursorSeg - 1);
				--cursorSeg;
			}
			break;
		case 2:
			if (cursorSeg != 0u) {
				DeleteSegmentRange(0, cursorSeg);
				cursorSeg = 0;
			}
			if (!pending.IsEmpty() && static_cast<int>(pendingCaret) > 0) {
				pending.EraseRange(0, pendingCaret);
				pendingCaret = 0;
			}
			break;
		case 3:
			if (cursorSeg == 0u) {
				segCount = 0;
			} else {
				DeleteSegmentRange(cursorSeg, static_cast<int>(segCount) - static_cast<int>(cursorSeg));
			}
			if (!pending.IsEmpty() && static_cast<int>(pendingCaret) > 0)
				pending.EraseRange(pendingCaret, pending.Length() - pendingCaret);
			break;
		case 4:
			pendingCaret = 0;
			cursorSeg = 0;
			segCount = 0;
			pending.Truncate();
			break;
		default:
			return 0;
		}
		NormalizeTrailingAscii();
		return 0;
	}

	__attribute__((noinline)) int MoveCaretTo(unsigned int targetPos)
	{
		int oldCaret = 0;
		for (int i = 0; i < cursorSeg; ++i) {
			oldCaret += static_cast<int>(sce_paf_wcsnlen(
				reinterpret_cast<const wchar_t *>(segments[i].kana), 3));
		}
		oldCaret += pendingCaret;

		if (pending.Length() != 0u) {
			int cur = 0;
			for (int i = 0; i < segCount + 1; ++i) {
				if (i == cursorSeg)
					break;
				cur += static_cast<int>(sce_paf_wcsnlen(
					reinterpret_cast<const wchar_t *>(segments[i].kana), 3));
			}
			if (cur > static_cast<int>(targetPos) ||
			    static_cast<unsigned int>(cur) + pending.Length() < targetPos) {
				for (unsigned int i = 0; ImeStrBuf(&pending)[i] != 0; ++i) {
					InsertSimpleSegment(cursorSeg, ImeStrBuf(&pending)[i]);
					++cursorSeg;
				}
				pending.Truncate();
				pendingCaret = 0;
			}
		}

		int scanPos = 0;
		for (int i = 0; i < segCount + 1; ++i) {
			if (i == cursorSeg) {
				if (static_cast<unsigned int>(scanPos) +
				    sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(ImeStrBuf(&pending)), 31) >= targetPos) {
					pendingCaret = static_cast<uint8_t>(targetPos - scanPos);
					if (pending.Length() < pendingCaret)
						pendingCaret = static_cast<uint8_t>(pending.Length());
					break;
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
				else if (scanPos < oldCaret)
					pendingCaret = 0;
				else
					pendingCaret = static_cast<uint8_t>(pending.Length());
				cursorSeg = static_cast<uint8_t>(i + 1);
				break;
			}
			if (scanPos > static_cast<int>(targetPos)) {
				if (scanPos < oldCaret)
					cursorSeg = static_cast<uint8_t>(i);
				else
					cursorSeg = static_cast<uint8_t>(i + 1);
				break;
			}
		}
		NormalizeTrailingAscii();
		int len = 0;
		for (int i = 0; i < cursorSeg; ++i) {
			len += static_cast<int>(sce_paf_wcsnlen(
				reinterpret_cast<const wchar_t *>(segments[i].kana), 3));
		}
		return len + pendingCaret;
	}

	__attribute__((noinline)) int MoveCaretBy(int delta)
	{
		int cur = 0;
		for (int i = 0; i < cursorSeg; ++i) {
			cur += static_cast<int>(sce_paf_wcsnlen(
				reinterpret_cast<const wchar_t *>(segments[i].kana), 3));
		}
		int newPos = cur + pendingCaret + delta;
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

	__attribute__((noinline)) int HiraToHalfKana(uint16_t *dst, const uint16_t *src) const
	{
		int count = 1;
		switch (*src) {
		case 0x3041: dst[0] = 0xFF67; break;
		case 0x3042: dst[0] = 0xFF71; break;
		case 0x3043: dst[0] = 0xFF68; break;
		case 0x3044: dst[0] = 0xFF72; break;
		case 0x3045: dst[0] = 0xFF69; break;
		case 0x3046: dst[0] = 0xFF73; break;
		case 0x3047: dst[0] = 0xFF6A; break;
		case 0x3048: dst[0] = 0xFF74; break;
		case 0x3049: dst[0] = 0xFF6B; break;
		case 0x304A: dst[0] = 0xFF75; break;
		case 0x304B: dst[0] = 0xFF76; break;
		case 0x304C: dst[0] = 0xFF76; dst[1] = 0xFF9E; count = 2; break;
		case 0x304D: dst[0] = 0xFF77; break;
		case 0x304E: dst[0] = 0xFF77; dst[1] = 0xFF9E; count = 2; break;
		case 0x304F: dst[0] = 0xFF78; break;
		case 0x3050: dst[0] = 0xFF78; dst[1] = 0xFF9E; count = 2; break;
		case 0x3051: dst[0] = 0xFF79; break;
		case 0x3052: dst[0] = 0xFF79; dst[1] = 0xFF9E; count = 2; break;
		case 0x3053: dst[0] = 0xFF7A; break;
		case 0x3054: dst[0] = 0xFF7A; dst[1] = 0xFF9E; count = 2; break;
		case 0x3055: dst[0] = 0xFF7B; break;
		case 0x3056: dst[0] = 0xFF7B; dst[1] = 0xFF9E; count = 2; break;
		case 0x3057: dst[0] = 0xFF7C; break;
		case 0x3058: dst[0] = 0xFF7C; dst[1] = 0xFF9E; count = 2; break;
		case 0x3059: dst[0] = 0xFF7D; break;
		case 0x305A: dst[0] = 0xFF7D; dst[1] = 0xFF9E; count = 2; break;
		case 0x305B: dst[0] = 0xFF7E; break;
		case 0x305C: dst[0] = 0xFF7E; dst[1] = 0xFF9E; count = 2; break;
		case 0x305D: dst[0] = 0xFF7F; break;
		case 0x305E: dst[0] = 0xFF7F; dst[1] = 0xFF9E; count = 2; break;
		case 0x305F: dst[0] = 0xFF80; break;
		case 0x3060: dst[0] = 0xFF80; dst[1] = 0xFF9E; count = 2; break;
		case 0x3061: dst[0] = 0xFF81; break;
		case 0x3062: dst[0] = 0xFF81; dst[1] = 0xFF9E; count = 2; break;
		case 0x3063: dst[0] = 0xFF6F; break;
		case 0x3064: dst[0] = 0xFF82; break;
		case 0x3065: dst[0] = 0xFF82; dst[1] = 0xFF9E; count = 2; break;
		case 0x3066: dst[0] = 0xFF83; break;
		case 0x3067: dst[0] = 0xFF83; dst[1] = 0xFF9E; count = 2; break;
		case 0x3068: dst[0] = 0xFF84; break;
		case 0x3069: dst[0] = 0xFF84; dst[1] = 0xFF9E; count = 2; break;
		case 0x306A: dst[0] = 0xFF85; break;
		case 0x306B: dst[0] = 0xFF86; break;
		case 0x306C: dst[0] = 0xFF87; break;
		case 0x306D: dst[0] = 0xFF88; break;
		case 0x306E: dst[0] = 0xFF89; break;
		case 0x306F: dst[0] = 0xFF8A; break;
		case 0x3070: dst[0] = 0xFF8A; dst[1] = 0xFF9E; count = 2; break;
		case 0x3071: dst[0] = 0xFF8A; dst[1] = 0xFF9F; count = 2; break;
		case 0x3072: dst[0] = 0xFF8B; break;
		case 0x3073: dst[0] = 0xFF8B; dst[1] = 0xFF9E; count = 2; break;
		case 0x3074: dst[0] = 0xFF8B; dst[1] = 0xFF9F; count = 2; break;
		case 0x3075: dst[0] = 0xFF8C; break;
		case 0x3076: dst[0] = 0xFF8C; dst[1] = 0xFF9E; count = 2; break;
		case 0x3077: dst[0] = 0xFF8C; dst[1] = 0xFF9F; count = 2; break;
		case 0x3078: dst[0] = 0xFF8D; break;
		case 0x3079: dst[0] = 0xFF8D; dst[1] = 0xFF9E; count = 2; break;
		case 0x307A: dst[0] = 0xFF8D; dst[1] = 0xFF9F; count = 2; break;
		case 0x307B: dst[0] = 0xFF8E; break;
		case 0x307C: dst[0] = 0xFF8E; dst[1] = 0xFF9E; count = 2; break;
		case 0x307D: dst[0] = 0xFF8E; dst[1] = 0xFF9F; count = 2; break;
		case 0x307E: dst[0] = 0xFF8F; break;
		case 0x307F: dst[0] = 0xFF90; break;
		case 0x3080: dst[0] = 0xFF91; break;
		case 0x3081: dst[0] = 0xFF92; break;
		case 0x3082: dst[0] = 0xFF93; break;
		case 0x3083: dst[0] = 0xFF6C; break;
		case 0x3084: dst[0] = 0xFF94; break;
		case 0x3085: dst[0] = 0xFF6D; break;
		case 0x3086: dst[0] = 0xFF95; break;
		case 0x3087: dst[0] = 0xFF6E; break;
		case 0x3088: dst[0] = 0xFF96; break;
		case 0x3089: dst[0] = 0xFF97; break;
		case 0x308A: dst[0] = 0xFF98; break;
		case 0x308B: dst[0] = 0xFF99; break;
		case 0x308C: dst[0] = 0xFF9A; break;
		case 0x308D: dst[0] = 0xFF9B; break;
		case 0x308E: dst[0] = 0x308E; break;
		case 0x308F: dst[0] = 0xFF9C; break;
		case 0x3090: dst[0] = 0x3090; break;
		case 0x3091: dst[0] = 0x3091; break;
		case 0x3092: dst[0] = 0xFF66; break;
		case 0x3093: dst[0] = 0xFF9D; break;
		case 0x3094:
		case 0x30F4: dst[0] = 0xFF73; dst[1] = 0xFF9E; count = 2; break;
		case 0x309B: dst[0] = 0xFF9E; break;
		case 0x309C: dst[0] = 0xFF9F; break;
		case 0x30FC: dst[0] = 0xFF70; break;
		default:     dst[0] = *src; break;
		}
		return count;
	}

	int BuildText(ImeString *out, int mode) const
	{
		ImeString tmp(90);
		uint16_t *outBuf = ImeStrBuf(out);
		out->Truncate();

		uint16_t halfAsciiPun[34] = {
			'!', '"', '#', '$', '%', '&', '\'', '(', ')', '=', '~', '|', '^', '\\',
			'@', '`', '[', ']', '{', '}', ';', ':', '+', '*', '<', '>', 0xFF65, '?',
			'_', '-', ',', '.', '/', 0
		};
		uint16_t fullAsciiPun[34] = {
			0xFF01, 0x201D, 0xFF03, 0xFF04, 0xFF05, 0xFF06, 0x2019, 0xFF08, 0xFF09, 0xFF1D,
			0xFF5E, 0xFF5C, 0xFF3E, 0xFFE5, 0xFF20, 0xFF40, 0x300C, 0x300D, 0xFF5B, 0xFF5D,
			0xFF1B, 0xFF1A, 0xFF0B, 0xFF0A, 0xFF1C, 0xFF1E, 0x30FB, 0xFF1F, 0xFF3F, 0xFF0D,
			0xFF0C, 0xFF0E, 0xFF0F, 0
		};

		switch (mode) {
		case 0:
			for (int i = 0; i < segCount; ++i) {
				if (i == cursorSeg)
					out->Append(ImeStrBuf(&pending));
				out->Append(segments[i].kana);
			}
			if (cursorSeg == segCount)
				out->Append(ImeStrBuf(&pending));
			break;
		case 1:
			for (int i = 0; i < segCount; ++i)
				out->Append(segments[i].kana);
			break;
		case 2: {
			int i = 0;
			for (; i < segCount; ++i) {
				if (i == cursorSeg)
					break;
				out->Append(segments[i].kana);
			}
			if (i == cursorSeg && pendingCaret != 0u) {
				const uint16_t *p = ImeStrBuf(&pending);
				if ((p[0] == 'n' || p[0] == 'N') && p[1] == 0)
					out->Append(kSokuonOrNStr);
			}
			break;
		}
		case 3: {
			for (int i = 0; i < segCount; ++i) {
				if (i == cursorSeg) {
					if (pendingCaret != 0u)
						out->Append(ImeStrBuf(&pending));
					break;
				}
				out->Append(segments[i].kana);
			}
			if (segCount == cursorSeg && pendingCaret != 0u) {
				const uint16_t *p = ImeStrBuf(&pending);
				if ((p[0] == 'n' || p[0] == 'N') && p[1] == 0)
					out->Append(kSokuonOrNStr);
				else
					out->Append(ImeStrBuf(&pending));
			}
			break;
		}
		case 4: {
			int i = 0;
			for (; i < segCount; ++i)
				out->Append(segments[i].kana);
			if (i == cursorSeg && pendingCaret != 0u) {
				const uint16_t *p = ImeStrBuf(&pending);
				if ((p[0] == 'n' || p[0] == 'N') && p[1] == 0)
					out->Append(kSokuonOrNStr);
			}
			for (uint32_t k = 0; k < out->Length(); ++k) {
				if (outBuf[k] > 0x3040u && outBuf[k] < 0x3097u)
					outBuf[k] = static_cast<uint16_t>(outBuf[k] + 96u);
			}
			break;
		}
		case 5: {
			int i = 0;
			for (; i < segCount; ++i) {
				if (i == cursorSeg)
					break;
				out->Append(segments[i].kana);
			}
			if (i == cursorSeg && pendingCaret != 0u) {
				const uint16_t *p = ImeStrBuf(&pending);
				if ((p[0] == 'n' || p[0] == 'N') && p[1] == 0)
					out->Append(kSokuonOrNStr);
			}
			for (uint32_t k = 0; k < out->Length(); ++k) {
				if (outBuf[k] > 0x3040u && outBuf[k] < 0x3097u)
					outBuf[k] = static_cast<uint16_t>(outBuf[k] + 96u);
			}
			break;
		}
		case 6: {
			for (int i = 0; i < segCount; ++i) {
				if (i == cursorSeg) {
					if (pendingCaret != 0u) {
						const uint16_t *p = ImeStrBuf(&pending);
						if ((p[0] == 'n' || p[0] == 'N') && p[1] == 0)
							out->Append(kSokuonOrNStr);
						else
							out->Append(ImeStrBuf(&pending));
					}
					break;
				}
				out->Append(segments[i].kana);
			}
			if (segCount == cursorSeg && pendingCaret != 0u) {
				const uint16_t *p = ImeStrBuf(&pending);
				if ((p[0] == 'n' || p[0] == 'N') && p[1] == 0)
					out->Append(kSokuonOrNStr);
				else
					out->Append(ImeStrBuf(&pending));
			}
			for (uint32_t k = 0; k < out->Length(); ++k) {
				if (outBuf[k] > 0x3040u && outBuf[k] < 0x3097u)
					outBuf[k] = static_cast<uint16_t>(outBuf[k] + 96u);
			}
			break;
		}
		case 7:
			for (int i = 0; i < segCount; ++i) {
				if (i == cursorSeg)
					out->Append(ImeStrBuf(&pending));
				out->Append(segments[i].kana);
			}
			if (cursorSeg == segCount)
				out->Append(ImeStrBuf(&pending));
			for (uint32_t k = 0; k < out->Length(); ++k) {
				if (outBuf[k] > 0x3040u && outBuf[k] < 0x3097u)
					outBuf[k] = static_cast<uint16_t>(outBuf[k] + 96u);
			}
			break;
		case 8: {
			out->Truncate();
			tmp.ZeroBuffer();
			for (int i = 0; i < segCount; ++i)
				tmp.Append(segments[i].kana);
			int outPos = 0;
			for (uint32_t k = 0; k < tmp.Length(); ++k)
				outPos += HiraToHalfKana(&ImeStrBuf(out)[outPos], &ImeStrBuf(&tmp)[k]);
			break;
		}
		case 9: {
			out->Truncate();
			tmp.ZeroBuffer();
			int i = 0;
			for (; i < segCount; ++i) {
				if (i == cursorSeg)
					break;
				tmp.Append(segments[i].kana);
			}
			if (i == cursorSeg && pendingCaret != 0u) {
				const uint16_t *p = ImeStrBuf(&pending);
				if ((p[0] == 'n' || p[0] == 'N') && p[1] == 0)
					out->Append(kSokuonOrNStr);
			}
			int outPos = 0;
			for (uint32_t k = 0; k < tmp.Length(); ++k)
				outPos += HiraToHalfKana(&ImeStrBuf(out)[outPos], &ImeStrBuf(&tmp)[k]);
			break;
		}
		case 10: {
			out->Truncate();
			tmp.ZeroBuffer();
			for (int i = 0; i < segCount; ++i) {
				if (i == cursorSeg) {
					if (pendingCaret != 0u) {
						const uint16_t *p = ImeStrBuf(&pending);
						if ((p[0] == 'n' || p[0] == 'N') && p[1] == 0)
							tmp.Append(kSokuonOrNStr);
						else
							tmp.Append(ImeStrBuf(&pending));
					}
					break;
				}
				tmp.Append(segments[i].kana);
			}
			if (segCount == cursorSeg && pendingCaret != 0u) {
				const uint16_t *p = ImeStrBuf(&pending);
				if ((p[0] == 'n' || p[0] == 'N') && p[1] == 0)
					tmp.Append(kSokuonOrNStr);
				else
					tmp.Append(ImeStrBuf(&pending));
			}
			int outPos = 0;
			for (uint32_t k = 0; k < tmp.Length(); ++k)
				outPos += HiraToHalfKana(&ImeStrBuf(out)[outPos], &ImeStrBuf(&tmp)[k]);
			break;
		}
		case 11: {
			out->Truncate();
			tmp.ZeroBuffer();
			for (int i = 0; i < segCount; ++i) {
				if (i == cursorSeg)
					tmp.Append(ImeStrBuf(&pending));
				tmp.Append(segments[i].kana);
			}
			if (cursorSeg == segCount)
				tmp.Append(ImeStrBuf(&pending));
			int outPos = 0;
			for (uint32_t k = 0; k < tmp.Length(); ++k)
				outPos += HiraToHalfKana(&ImeStrBuf(out)[outPos], &ImeStrBuf(&tmp)[k]);
			break;
		}
		case 12:
			for (int i = 0; i < segCount; ++i) {
				if (i == cursorSeg)
					out->Append(ImeStrBuf(&pending));
				out->Append(segments[i].romaji);
			}
			if (cursorSeg == segCount)
				out->Append(ImeStrBuf(&pending));
			for (uint32_t k = 0; k < out->Length(); ++k) {
				if (outBuf[k] == 0x30FCu)
					outBuf[k] = '-';
			}
			break;
		case 13:
			for (int i = 0; i < segCount; ++i) {
				if (i == cursorSeg) {
					if (pendingCaret != 0u)
						out->Append(ImeStrBuf(&pending));
					break;
				}
				out->Append(segments[i].romaji);
			}
			if (segCount == cursorSeg && pendingCaret != 0u)
				out->Append(ImeStrBuf(&pending));
			for (uint32_t k = 0; k < out->Length(); ++k) {
				if (outBuf[k] == 0x30FCu)
					outBuf[k] = '-';
			}
			break;
		case 14:
			out->Truncate();
			for (int i = 0; i < segCount; ++i) {
				if (i == cursorSeg)
					out->Append(ImeStrBuf(&pending));
				out->Append(segments[i].romaji);
			}
			if (cursorSeg == segCount)
				out->Append(ImeStrBuf(&pending));
			for (uint32_t k = 0; k < out->Length(); ++k) {
				uint16_t c = outBuf[k];
				if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
					outBuf[k] = static_cast<uint16_t>(c + 0xFEE0u);
				} else if (c == '!') {
					outBuf[k] = 0xFF01u;
				} else if (c == '?') {
					outBuf[k] = 0xFF1Fu;
				} else if (c >= '0' && c <= '9') {
					outBuf[k] = static_cast<uint16_t>(c + 0xFEE0u);
				} else {
					for (int p = 0; halfAsciiPun[p] != 0; ++p) {
						if (halfAsciiPun[p] == c) {
							outBuf[k] = fullAsciiPun[p];
							break;
						}
					}
				}
			}
			break;
		case 15:
			for (int i = 0; i < segCount; ++i) {
				if (i == cursorSeg) {
					if (pendingCaret != 0u)
						out->Append(ImeStrBuf(&pending));
					break;
				}
				out->Append(segments[i].romaji);
			}
			if (segCount == cursorSeg && pendingCaret != 0u)
				out->Append(ImeStrBuf(&pending));
			for (uint32_t k = 0; k < out->Length(); ++k) {
				uint16_t c = outBuf[k];
				if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))
					outBuf[k] = static_cast<uint16_t>(c + 0xFEE0u);
				else if (c == '!')
					outBuf[k] = 0xFF01u;
				else if (c == '?')
					outBuf[k] = 0xFF1Fu;
			}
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

__attribute__((noinline)) int ImeJapaneseBackend::IsPureKana(const uint16_t *str, size_t maxLen)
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
	: m_dic(NULL),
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
	m_isPredictionReady = false;
	m_hasConfirmed = false;
	m_converter = new (ImeGetHeap()) ImeJpKanaConverter(m_framework);

	m_candStore.Allocate();
	int inputType = m_framework->GetInputType();
	if (inputType > 3 && inputType <= 5) {
		m_converter->romajiEnabled = false;
		m_directMode = 1;
	} else {
		m_converter->romajiEnabled = true;
		m_directMode = 0;
	}

	switch (static_cast<int>(m_framework->GetInputType())) {
	case 4:
		m_framework->LoadUnitDictionary(&m_dic, 14, 63, 29);
		break;
	case 5:
		m_framework->LoadUnitDictionary(&m_dic, 14, 63, 45);
		break;
	default:
		m_framework->LoadUnitDictionary(&m_dic, 14, 63, 15);
		break;
	}
	m_mutex.Unlock();
}

void ImeJapaneseBackend::CloseBackend()
{
	paf::thread::RMutexLock lock(&m_mutex);
	m_maxCand = 100;
	m_isPredictionReady = false;
	m_directMode = 0;
	delete m_converter;
	m_converter = NULL;
	m_candStore.Free();
	m_dic = NULL;
}

void ImeJapaneseBackend::OnKeyChar(uint16_t ch)
{
	paf::thread::RMutexLock lock(&m_mutex);
	if (m_dic == NULL) {
		m_framework->OnInsertChar(ch);
		return;
	}

	ImeString segText(90);
	ImeString fullText(90);
	if (m_directMode != 1 || m_framework->GetInputType() == 5 ||
	    m_framework->GetInputType() == 4) {
		if (ch == '.' && m_directMode == 1 &&
		    (m_framework->GetInputType() == 5 || m_framework->GetInputType() == 4)) {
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
				  (m_directMode == 0 && m_converter->GetTextLength(0) == 0))) {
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
			return;
		}

		m_converter->BuildText(&segText, 3);
		if (!m_framework->QueryState(1) && m_directMode == 1) {
			m_framework->OnInsertChar(ch);
		} else if (AllowKanaPreedit(ch)) {
			m_converter->InsertChar(ch);
		} else {
			m_converter->BuildText(&segText, 0);
			int curPos = m_converter->GetReadingLength();
			uint32_t segLen = segText.Length();
			m_framework->SetPreeditStr(segText);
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
		m_framework->UpdatePreedit(fullText, m_converter->GetReadingLength());
	} else {
		m_framework->OnInsertChar(ch);
	}
}

void ImeJapaneseBackend::OnEnterKey()
{
	paf::thread::RMutexLock lock(&m_mutex);
	if (m_dic == NULL) {
		m_framework->OnEnterKey();
		return;
	}
	ImeString emptyCheck(90);
	if (!m_framework->GetPreedit()->IsEmpty()) {
		m_framework->CommitCurrent();
		{
			ImeString lookupStr(30);
			m_converter->BuildText(&lookupStr, 0);
			if (m_directMode == 0) {
				if (IsPureKana(lookupStr.Data(), lookupStr.Length()) == 0) {
					if (m_dic->LearnWord(lookupStr, lookupStr, m_hasConfirmed) < 0)
						m_hasConfirmed = false;
					else
						m_hasConfirmed = true;
				}
			} else {
				if (m_dic->LearnWord(lookupStr, lookupStr, m_hasConfirmed) < 0)
					m_hasConfirmed = false;
				else
					m_hasConfirmed = true;
			}
			m_isPredictionReady = true;
			m_converter->ApplyEditAction(4);
		}
		return;
	}
	m_framework->OnEnterKey();
	m_hasConfirmed = false;
}

void ImeJapaneseBackend::SetDirectMode(int mode)
	{
		paf::thread::RMutexLock lock(&m_mutex);
		if (m_directMode != mode) {
			if (m_dic == NULL) {
				return;
			}
			if (mode == 0) {
				m_directMode = 0;
				m_converter->romajiEnabled = true;
				m_dic->SetMode(15);
			} else if (mode == 1) {
				m_directMode = 1;
				m_converter->romajiEnabled = false;
				int inputType = m_framework->GetInputType();
				int dicMode = (inputType > 4) ? ((inputType <= 5) ? 45 : 15)
							      : ((inputType > 3) ? 29 : 15);
				m_dic->SetMode(dicMode);
			} else {
				m_directMode = 0;
				m_dic->SetMode(15);
				return;
			}
		}
		if (!m_framework->GetPreedit()->IsEmpty())
			m_framework->CommitCurrent();
		m_converter->ApplyEditAction(4);
	}

void ImeJapaneseBackend::OnSubmit()
	{
		paf::thread::RMutexLock lock(&m_mutex);
		if (!m_framework->GetPreedit()->IsEmpty())
			m_framework->CommitCurrent();
		m_converter->ApplyEditAction(3);
		m_framework->OnSubmit();
	}

void ImeJapaneseBackend::OnAbort()
	{
		paf::thread::RMutexLock lock(&m_mutex);
		if (!m_framework->GetPreedit()->IsEmpty())
			m_framework->CommitCurrent();
		m_converter->ApplyEditAction(3);
		m_framework->Abort();
	}

void ImeJapaneseBackend::OnCaretMove(int dir)
	{
		paf::thread::RMutexLock lock(&m_mutex);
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
			m_framework->UpdatePreedit(preStr, m_converter->GetReadingLength());
		} else {
			if (m_hasConfirmed) {
				m_hasConfirmed = false;
				m_isPredictionReady = true;
			}
			ForwardCaretMove(dir);
		}
	}

void ImeJapaneseBackend::OnBackspace()
	{
		paf::thread::RMutexLock lock(&m_mutex);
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
			m_framework->UpdatePreedit(after, m_converter->GetReadingLength());
		} else {
			m_converter->BuildText(&after, 0);
			if (after.IsEmpty()) {
				m_framework->OnBackspace();
				if (m_hasConfirmed) {
					m_hasConfirmed = false;
					m_isPredictionReady = true;
				}
			}
		}
	}

void ImeJapaneseBackend::OnDelete()
	{
		paf::thread::RMutexLock lock(&m_mutex);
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
				m_framework->UpdatePreedit(after, m_converter->GetReadingLength());
			}
		}
	}

void ImeJapaneseBackend::OnDeleteToStart()
	{
		paf::thread::RMutexLock lock(&m_mutex);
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
			m_framework->UpdatePreedit(after, m_converter->GetReadingLength());
		}
	}

void ImeJapaneseBackend::OnCaretChanged(uint32_t caret)
	{
		paf::thread::RMutexLock lock(&m_mutex);
		ImeString before(90);
		ImeString after(90);
		m_converter->BuildText(&before, 3);
		m_converter->MoveCaretTo(caret);
		m_converter->BuildText(&after, 3);
		if (!before.Equals(after.Data()) && m_directMode == 0)
			m_isPredictionReady = true;
		ImeString disp(90);
		m_converter->BuildText(&disp, 0);
		m_framework->UpdatePreedit(disp, m_converter->GetReadingLength());
		m_converter->GetReadingLength();
	}

void ImeJapaneseBackend::OnCaretMoved()
	{
		paf::thread::RMutexLock lock(&m_mutex);
		m_hasConfirmed = false;
	}

void ImeJapaneseBackend::OnClear()
	{
		paf::thread::RMutexLock lock(&m_mutex);
		ImeString a(90);
		ImeString b(90);
		m_converter->BuildText(&a, 2);
		m_converter->ApplyEditAction(4);
		m_converter->BuildText(&b, 2);
		static const uint16_t kEmptyWstr[] = { 0 };
		m_framework->SetPreedit(kEmptyWstr);
	}

bool ImeJapaneseBackend::IsPredictionReady()
	{
		paf::thread::RMutexLock lock(&m_mutex);
		bool ready = m_isPredictionReady;
		return ready;
	}

int ImeJapaneseBackend::SetDictionaryLanguage(int langCode)
	{
		paf::thread::RMutexLock lock(&m_mutex);
		int res = m_candStore.SetLimit(static_cast<uint32_t>(langCode));
		if (res == 0)
			m_maxCand = static_cast<uint32_t>(langCode);
		return res;
	}

int ImeJapaneseBackend::SelectCandidate(const ImeCandidateEntry *entry)
	{
		paf::thread::RMutexLock lock(&m_mutex);
		if (m_dic == NULL) {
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
			if (m_dic->LearnWord(lookupStr, surfaceStr, m_hasConfirmed) < 0)
				m_hasConfirmed = false;
			else
				m_hasConfirmed = true;
		}

		m_converter->ApplyEditAction((m_directMode == 1) ? 4 : 2);
		ImeString rem(90);
		m_converter->BuildText(&rem, 0);
		m_converter->MoveCaretTo(rem.Length());
		m_framework->UpdatePreedit(rem, m_converter->GetReadingLength());
		m_isPredictionReady = true;
		return 0;
	}

int ImeJapaneseBackend::StartPrediction()
{
	m_mutex.Lock();
	if (m_dic == NULL) {
		m_mutex.Unlock();
		return IME_BACKEND_ERR_NOT_READY;
	}
	{
		ImeString lookupStr(90);
		ImeString fullStr(90);
		m_isPredictionReady = false;
		m_candStore.ResetCursor();
		if (m_directMode == 1)
			m_converter->BuildText(&lookupStr, 0);
		else
			m_converter->BuildText(&lookupStr, 2);
		m_converter->BuildText(&fullStr, 0);
		bool atEnd = true;
		if (m_converter->GetReadingLength() != static_cast<int>(fullStr.Length()))
			atEnd = (m_directMode != 0);

		int sType = 24;
		if (m_framework->QueryState(1) && atEnd)
			sType = 768;
		if (!m_hasConfirmed) {
			sType &= ~0x200;
			sType &= ~0x100;
		}
		m_dic->SetSearchType(static_cast<uint16_t>(sType));

		if (m_directMode == 1) {
			m_dic->SetLimits(100, 100);
		} else if (lookupStr.IsEmpty()) {
			m_dic->SetLimits(50, 50);
		} else if (atEnd) {
			m_dic->SetLimits(8, 8);
		} else {
			m_dic->SetLimits(0, 0);
		}
		m_dic->BeginLookup(lookupStr);

		if (m_directMode != 1 || atEnd) {
			if (lookupStr.IsEmpty()) {
				if (fullStr.IsEmpty()) {
					if (m_hasConfirmed)
						m_candStage = 0;
					else
						m_candStage = 6;
				} else {
					m_candStage = 1;
				}
			} else {
				m_candStage = 0;
			}
		} else {
			m_candStage = 1;
		}

		m_candStageMask = m_converter->GetFormMask(true);
		if (m_directMode == 0 && lookupStr.Length() != 0u &&
		    IsPureKana(lookupStr.Data(), lookupStr.Length()) != 0) {
			uint32_t stageBits[7] = { 0, 1, 2, 4, 8, 16, 0 };
			uint32_t bit;
			do {
				bit = stageBits[++m_candStage];
			} while ((m_candStageMask & bit) == 0u && bit != 0u);
			if (bit == 0u)
				m_candStage = 6;
		}
		m_dictCandCount = 0;
	}
	m_mutex.Unlock();
	return 0;
}

int ImeJapaneseBackend::GetNextCandidate(ImeCandidateEntry *outEntry)
{
	paf::thread::RMutexLock lock(&m_mutex);
	if (m_candStage == 6 || m_converter == NULL)
		return IME_BACKEND_ERR_NO_CAND;

	if (m_candStage == 0) {
		if (NextDictCandidate(outEntry) == 0) {
			if (++m_dictCandCount >= static_cast<int>(m_maxCand) -
							 m_converter->CountAvailableForms(true)) {
				m_candStage = 1;
			}
			return 0;
		}
		m_candStage = 1;
	}

	ImeString formText(90);
	if (m_directMode == 1) {
		switch (m_candStage) {
		case 1:
			if (m_converter->CountAvailableForms(true) == 1 &&
			    m_dictCandCount == 0 &&
			    m_converter->GetTextLength(0) != 0) {
				m_candStage = 6;
				return IME_BACKEND_ERR_NO_CAND;
			}
			m_converter->BuildText(&formText, 0);
			break;
		case 2:
			m_converter->BuildText(&formText, 7);
			break;
		case 3:
			m_converter->BuildText(&formText, 11);
			break;
		case 4:
			m_converter->BuildText(&formText, 12);
			break;
		case 5:
			m_converter->BuildText(&formText, 14);
			break;
		default:
			return IME_BACKEND_ERR_NO_CAND;
		}
	} else {
		switch (m_candStage) {
		case 1:
			if (m_converter->CountAvailableForms(true) == 1 &&
			    m_dictCandCount == 0 &&
			    m_converter->GetTextLength(0) != 0) {
				m_candStage = 6;
				return IME_BACKEND_ERR_NO_CAND;
			}
			m_converter->BuildText(&formText, 3);
			break;
		case 2:
			m_converter->BuildText(&formText, 6);
			break;
		case 3:
			m_converter->BuildText(&formText, 10);
			break;
		case 4:
			m_converter->BuildText(&formText, 13);
			break;
		case 5:
			m_converter->BuildText(&formText, 15);
			break;
		default:
			return IME_BACKEND_ERR_NO_CAND;
		}
	}

	if (formText.Length() != 0u) {
		const uint32_t stageBits[7] = { 0, 1, 2, 4, 8, 16, 0 };
		outEntry->extra = 0;
		outEntry->text.Assign(formText.Data());
		++m_dictCandCount;
		uint32_t bit;
		do {
			++m_candStage;
			bit = stageBits[m_candStage];
		} while ((m_candStageMask & bit) == 0u && bit != 0u);
		if (bit == 0u)
			m_candStage = 6;
		return 0;
	}

	m_candStage = 6;
	return IME_BACKEND_ERR_NO_CAND;
}

void ImeJapaneseBackend::OnDeadKeyCompose(const uint16_t *str)
	{
		paf::thread::RMutexLock lock(&m_mutex);
		m_framework->CommitCurrent();
		m_converter->ApplyEditAction(4);
		m_hasConfirmed = false;
		m_isPredictionReady = true;
		m_framework->SetPreeditCaret(str, 1);
		m_framework->CommitCurrent();
	}

bool ImeJapaneseBackend::GetConversionText(int mode, paf::wstring *outText)
	{
		outText->clear();
		paf::thread::RMutexLock lock(&m_mutex);
		int buildMode;
		switch (mode) {
		case 0:  buildMode = 3;  break;
		case 1:  buildMode = 6;  break;
		case 2:  buildMode = 10; break;
		case 3:  buildMode = 14; break;
		case 4:  buildMode = 12; break;
		default:
			return false;
		}
		ImeString text(90);
		m_converter->BuildText(&text, buildMode);
		if (text.IsEmpty()) {
			return false;
		}
		outText->append(reinterpret_cast<const wchar_t *>(text.Data()), text.Length());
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
	if (slot != NULL) {
		for (int ret = m_dic->NextCandidate(slot, &candStr, true);
		     ret > 0;
		     ret = m_dic->NextCandidate(slot, &candStr, true)) {
			if (!candStr.IsEmpty()) {
				outEntry->extra = reinterpret_cast<uint32_t>(slot);
				outEntry->text.Assign(candStr.Data());
				m_candStore.Advance();
				return 0;
			}
			m_candStore.Advance();
			slot = m_candStore.NextSlot();
		}
	}
	return IME_BACKEND_ERR_NO_CAND;
}
