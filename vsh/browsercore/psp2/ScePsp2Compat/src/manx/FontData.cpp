#include <manx/FontData.h>
#include <kernel.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "sup_font_data.h"

extern "C" {
int sceRegMgrUtilityGetInt(int id, int *val);
SceUID sceKernelOpenMemBlock(const char *name, int flags);
int sceKernelCloseMemBlock(SceUID uid);
}

namespace Manx {

static const wchar_t * const s_sansDefaultList[] = { L"ltn0", L"jpn0", L"kr0", L"cn0", L"sup", 0 };
static const wchar_t * const s_sansCnList[]      = { L"ltn0", L"cn0",  L"kr0", L"jpn0", L"sup", 0 };
static const wchar_t * const s_sansKrList[]      = { L"ltn0", L"kr0",  L"cn0", L"jpn0", L"sup", 0 };

static const wchar_t * const s_serifDefaultList[] = { L"ltn1", L"jpn1", L"kr0", L"cn1", L"sup", 0 };
static const wchar_t * const s_serifCnList[]      = { L"ltn1", L"cn1",  L"kr0", L"jpn1", L"sup", 0 };
static const wchar_t * const s_serifKrList[]      = { L"ltn1", L"kr0",  L"cn1", L"jpn1", L"sup", 0 };

struct PreloadedFontEntry {
	const char *path;
	const char *memBlockName;
	unsigned int size;
	SceUID memBlockId;
};

static PreloadedFontEntry s_preloadedFonts[2] = {
	{ "sa0:/data/font/pvf/ltn0.pvf", "SceSysDefaultLtnFont", 0x0000b000, -1 },
	{ "sa0:/data/font/pvf/jpn0.pvf", "SceSysDefaultJpnFont", 0x0025e000, -1 },
};

class PreloadedFontLoader {
public:
	PreloadedFontLoader()
	{
		for (int i = 0; i < 2; ++i) {
			SceUID uid = sceKernelOpenMemBlock(s_preloadedFonts[i].memBlockName, 0x10);
			if (uid < 0)
				abort();
			s_preloadedFonts[i].memBlockId = uid;
		}
	}

	~PreloadedFontLoader()
	{
		for (int i = 0; i < 2; ++i) {
			sceKernelCloseMemBlock(s_preloadedFonts[i].memBlockId);
			s_preloadedFonts[i].memBlockId = -1;
		}
	}
};

static PreloadedFontLoader s_preloadedFontLoader;

const wchar_t * const *getPlatformFamilyList(const wchar_t *genericFamily, unsigned int length)
{
	int lang = -1;
	sceRegMgrUtilityGetInt(0x00037502, &lang);
	if (getGenericFamilyType(genericFamily, length) == 1) {
		if (lang == 10 || lang == 11)
			return s_serifCnList;
		if (lang == 9)
			return s_serifKrList;
		return s_serifDefaultList;
	}
	if (lang == 10 || lang == 11)
		return s_sansCnList;
	if (lang == 9)
		return s_sansKrList;
	return s_sansDefaultList;
}

const wchar_t *getFontName(const wchar_t *family, unsigned int length, const char *style, FontSynthesisHint &hint)
{
	hint = (parseStyle(style) & 1)
		? static_cast<FontSynthesisHint>(FontSynthesisBold | FontSynthesisOblique)
		: FontSynthesisBold;

	if (wcslen(L"ltn0") == length && wcsncmp(L"ltn0", family, wcslen(L"ltn0")) == 0)
		return L"ltn0";
	if (wcslen(L"ltn1") == length && wcsncmp(L"ltn1", family, wcslen(L"ltn1")) == 0)
		return L"ltn1";
	if (wcslen(L"jpn0") == length && wcsncmp(L"jpn0", family, wcslen(L"jpn0")) == 0)
		return L"jpn0";
	if (wcslen(L"jpn1") == length && wcsncmp(L"jpn1", family, wcslen(L"jpn1")) == 0)
		return L"jpn1";
	if (wcslen(L"kr0") == length && wcsncmp(L"kr0", family, wcslen(L"kr0")) == 0)
		return L"kr0";
	if (wcslen(L"cn0") == length && wcsncmp(L"cn0", family, wcslen(L"cn0")) == 0)
		return L"cn0";
	if (wcslen(L"cn1") == length && wcsncmp(L"cn1", family, wcslen(L"cn1")) == 0)
		return L"cn1";
	if (wcslen(L"sup") == length && wcsncmp(L"sup", family, wcslen(L"sup")) == 0)
		return L"sup";
	return 0;
}

const char *getFontPath(const wchar_t *fontName, unsigned int length)
{
	if (wcslen(L"ltn0") == length && wcsncmp(L"ltn0", fontName, wcslen(L"ltn0")) == 0)
		return "sa0:/data/font/pvf/ltn0.pvf";
	if (wcslen(L"ltn1") == length && wcsncmp(L"ltn1", fontName, wcslen(L"ltn1")) == 0)
		return "sa0:/data/font/pvf/ltn1.pvf";
	if (wcslen(L"jpn0") == length && wcsncmp(L"jpn0", fontName, wcslen(L"jpn0")) == 0)
		return "sa0:/data/font/pvf/jpn0.pvf";
	if (wcslen(L"jpn1") == length && wcsncmp(L"jpn1", fontName, wcslen(L"jpn1")) == 0)
		return "sa0:/data/font/pvf/jpn1.pvf";
	if (wcslen(L"kr0") == length && wcsncmp(L"kr0", fontName, wcslen(L"kr0")) == 0)
		return "sa0:/data/font/pvf/kr0.pvf";
	if (wcslen(L"cn0") == length && wcsncmp(L"cn0", fontName, wcslen(L"cn0")) == 0)
		return "sa0:/data/font/pvf/cn0.pvf";
	if (wcslen(L"cn1") == length && wcsncmp(L"cn1", fontName, wcslen(L"cn1")) == 0)
		return "sa0:/data/font/pvf/cn1.pvf";
	if (wcslen(L"sup") == length && wcsncmp(L"sup", fontName, wcslen(L"sup")) == 0)
		return "sa0:/data/font/pvf/sup.pvf";
	return "";
}

const char *getDefaultFontPath()
{
	return "sa0:/data/font/pvf/jpn0.pvf";
}

int getFontData(const char *fontPath, void **addr, unsigned int *size)
{
	if (fontPath == 0 || addr == 0 || size == 0)
		return -1;

	for (int i = 0; i < 2; ++i) {
		if (strcmp(fontPath, s_preloadedFonts[i].path) == 0) {
			int ret = sceKernelGetMemBlockBase(s_preloadedFonts[i].memBlockId, addr);
			if (ret != 0)
				return ret;
			*size = s_preloadedFonts[i].size;
			return 0;
		}
	}

	if (strcmp(fontPath, "sa0:/data/font/pvf/sup.pvf") == 0) {
		*addr = const_cast<unsigned char *>(s_supFontData);
		*size = sizeof(s_supFontData);
		return 0;
	}

	return -1;
}

double getFontScale(const wchar_t *fontName, unsigned int length)
{
	(void)fontName;
	(void)length;
	return 1.0;
}

double getBaselineOffset(const wchar_t *fontName, unsigned int length)
{
	(void)fontName;
	(void)length;
	return 0.0;
}

} // namespace Manx
