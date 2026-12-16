#include <manx/FontData.h>
#include <ctype.h>
#include <strings.h>

namespace Manx {

int wcscasecmp(const wchar_t *lhs, const wchar_t *rhs, unsigned int count)
{
	for (unsigned int i = 0; i < count; ++i) {
		wchar_t chLeft = *lhs++;
		wchar_t chRight = *rhs++;
		int diff;
		if ((chLeft & ~0x7f) == 0 && (chRight & ~0x7f) == 0)
			diff = toupper(chLeft) - toupper(chRight);
		else
			diff = chLeft - chRight;
		if (diff != 0)
			return diff;
	}
	return *lhs;
}

template <typename T>
struct FamilyMapEntry {
	const wchar_t *key;
	T value;
};

template <typename T>
T findInFamilyMap(const wchar_t *family, unsigned int length, const FamilyMapEntry<T> *table, int count, T defaultValue)
{
	for (int i = 0; i < count; ++i) {
		if (wcscasecmp(table[i].key, family, length) == 0)
			return table[i].value;
	}
	return defaultValue;
}

static const FamilyMapEntry<const wchar_t *> s_genericFamilyTable[] = {
	{ L"-webkit-sans-serif",   L"sans-serif" },
	{ L"-webkit-serif",        L"serif" },
	{ L"-webkit-cursive",      L"cursive" },
	{ L"-webkit-monospace",    L"monospace" },
	{ L"-webkit-fantasy",      L"fantasy" },
	{ L"-webkit-pictograph",   L"pictograph" },
	{ L"Generic SansSerif",    L"sans-serif" },
	{ L"Generic Serif",        L"serif" },
	{ L"Generic Monospace",    L"monospace" },
	{ L"Courier",              L"monospace" },
	{ L"Helvetica",            L"sans-serif" },
	{ L"Times",                L"sans-serif" },
	{ L"Arial",                L"sans-serif" },
	{ L"Courier New",          L"monospace" },
	{ L"Microsoft Sans Serif", L"sans-serif" },
	{ L"Tahoma",               L"sans-serif" },
	{ L"Times New Roman",      L"serif" },
	{ L"Verdana",              L"sans-serif" },
	{ L"MS\x30b4\x30b7\x30c3\x30af",             L"sans-serif" },
	{ L"MS \x30b4\x30b7\x30c3\x30af",            L"sans-serif" },
	{ L"\xff2d\xff33 \x30b4\x30b7\x30c3\x30af",  L"sans-serif" },
	{ L"\xff2d\xff33\x30b4\x30b7\x30c3\x30af",   L"sans-serif" },
	{ L"MS P \x30b4\x30b7\x30c3\x30af",          L"sans-serif" },
	{ L"MS P\x30b4\x30b7\x30c3\x30af",           L"sans-serif" },
	{ L"\xff2d\xff33 \xff30 \x30b4\x30b7\x30c3\x30af", L"sans-serif" },
	{ L"\xff2d\xff33 \xff30\x30b4\x30b7\x30c3\x30af",  L"sans-serif" },
	{ L"MS P Gothic",          L"sans-serif" },
	{ L"MS UI Gothic",         L"sans-serif" },
	{ L"\xff2d\xff33 \x660e\x671d",              L"serif" },
	{ L"\xff2d\xff33\x660e\x671d",               L"serif" },
	{ L"MS \x660e\x671d",                        L"serif" },
	{ L"MS\x660e\x671d",                         L"serif" },
	{ L"\xff2d\xff33 \xff30 \x660e\x671d",       L"serif" },
	{ L"\xff2d\xff33 \xff30\x660e\x671d",        L"serif" },
	{ L"MS P \x660e\x671d",                      L"serif" },
	{ L"MS P\x660e\x671d",                       L"serif" },
	{ L"MS P Mincho",          L"serif" },
	{ L"\x65b0\x7d30\x660e\x9ad4",               L"serif" },
	{ L"mingliu",              L"serif" },
};

const wchar_t *getGenericFamily(const wchar_t *family, unsigned int length)
{
	return findInFamilyMap<const wchar_t *>(family, length, s_genericFamilyTable,
		static_cast<int>(sizeof(s_genericFamilyTable) / sizeof(s_genericFamilyTable[0])), L"");
}

int getGenericFamilyType(const wchar_t *family, unsigned int length)
{
	const FamilyMapEntry<int> table[6] = {
		{ L"sans-serif", 0 },
		{ L"serif",      1 },
		{ L"cursive",    2 },
		{ L"fantasy",    3 },
		{ L"monospace",  4 },
		{ L"pictograph", 5 },
	};
	return findInFamilyMap<int>(family, length, table, 6, 6);
}

int parseStyle(const char *style)
{
	if (style == 0)
		return 0;

	int flags = 0;
	const char *p = style;
	while (*p != '\0') {
		if (*p == ' ') {
			++p;
		} else if (strncasecmp(p, "Italic", 6) == 0) {
			flags |= 0x01;
			p += 6;
		} else if (strncasecmp(p, "Roman", 5) == 0) {
			flags |= 0x02;
			p += 5;
		} else if (strncasecmp(p, "Black", 5) == 0) {
			flags |= 0x04;
			p += 5;
		} else if (strncasecmp(p, "Light", 5) == 0) {
			flags |= 0x08;
			p += 5;
		} else if (strncasecmp(p, "Regular", 7) == 0) {
			flags |= 0x10;
			p += 7;
		} else if (strncasecmp(p, "Normal", 6) == 0) {
			flags |= 0x20;
			p += 6;
		} else if (strncasecmp(p, "Medium", 6) == 0) {
			flags |= 0x40;
			p += 6;
		} else if (strncasecmp(p, "Bold", 4) == 0) {
			flags |= 0x80;
			p += 4;
		} else {
			++p;
		}
	}
	return flags;
}

} // namespace Manx
