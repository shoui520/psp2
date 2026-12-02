/*
 * Welcome Park UI menu, localization, and text rendering subsystem
 * (wp/prog/app/menu/src/menu.cpp).
 */
#include "menu.h"
#include "snd_sys.h"

#include <cstdlib>
#include <cstring>

namespace wp {

static MenuSys sMenuSys;

static void *pvfAlloc(void *userData, uint32_t size) { (void)userData; return std::malloc(size); }
static void *pvfRealloc(void *userData, void *ptr, uint32_t size) { (void)userData; return std::realloc(ptr, size); }
static void pvfFree(void *userData, void *ptr) { (void)userData; std::free(ptr); }

/* Minimal 5x7 uppercase/digit/punctuation bitmap glyph lookup for guaranteed HUD legibility */
static void getGlyph5x7(char ch, uint8_t rows[7])
{
	if (ch >= 'a' && ch <= 'z')
		ch = (char)(ch - 'a' + 'A');
	std::memset(rows, 0, 7U);
	switch (ch) {
	case '0': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x13; rows[3]=0x15; rows[4]=0x19; rows[5]=0x11; rows[6]=0x0E; break;
	case '1': rows[0]=0x04; rows[1]=0x0C; rows[2]=0x04; rows[3]=0x04; rows[4]=0x04; rows[5]=0x04; rows[6]=0x0E; break;
	case '2': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x01; rows[3]=0x06; rows[4]=0x08; rows[5]=0x10; rows[6]=0x1F; break;
	case '3': rows[0]=0x1E; rows[1]=0x01; rows[2]=0x01; rows[3]=0x0E; rows[4]=0x01; rows[5]=0x01; rows[6]=0x1E; break;
	case '4': rows[0]=0x02; rows[1]=0x06; rows[2]=0x0A; rows[3]=0x12; rows[4]=0x1F; rows[5]=0x02; rows[6]=0x02; break;
	case '5': rows[0]=0x1F; rows[1]=0x10; rows[2]=0x1E; rows[3]=0x01; rows[4]=0x01; rows[5]=0x11; rows[6]=0x0E; break;
	case '6': rows[0]=0x0E; rows[1]=0x10; rows[2]=0x1E; rows[3]=0x11; rows[4]=0x11; rows[5]=0x11; rows[6]=0x0E; break;
	case '7': rows[0]=0x1F; rows[1]=0x01; rows[2]=0x02; rows[3]=0x04; rows[4]=0x08; rows[5]=0x08; rows[6]=0x08; break;
	case '8': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x0E; rows[4]=0x11; rows[5]=0x11; rows[6]=0x0E; break;
	case '9': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x0F; rows[4]=0x01; rows[5]=0x02; rows[6]=0x1C; break;
	case 'A': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x1F; rows[4]=0x11; rows[5]=0x11; rows[6]=0x11; break;
	case 'B': rows[0]=0x1E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x1E; rows[4]=0x11; rows[5]=0x11; rows[6]=0x1E; break;
	case 'C': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x10; rows[3]=0x10; rows[4]=0x10; rows[5]=0x11; rows[6]=0x0E; break;
	case 'D': rows[0]=0x1E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x11; rows[4]=0x11; rows[5]=0x11; rows[6]=0x1E; break;
	case 'E': rows[0]=0x1F; rows[1]=0x10; rows[2]=0x10; rows[3]=0x1E; rows[4]=0x10; rows[5]=0x10; rows[6]=0x1F; break;
	case 'F': rows[0]=0x1F; rows[1]=0x10; rows[2]=0x10; rows[3]=0x1E; rows[4]=0x10; rows[5]=0x10; rows[6]=0x10; break;
	case 'G': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x10; rows[3]=0x17; rows[4]=0x11; rows[5]=0x11; rows[6]=0x0F; break;
	case 'H': rows[0]=0x11; rows[1]=0x11; rows[2]=0x11; rows[3]=0x1F; rows[4]=0x11; rows[5]=0x11; rows[6]=0x11; break;
	case 'I': rows[0]=0x0E; rows[1]=0x04; rows[2]=0x04; rows[3]=0x04; rows[4]=0x04; rows[5]=0x04; rows[6]=0x0E; break;
	case 'J': rows[0]=0x07; rows[1]=0x02; rows[2]=0x02; rows[3]=0x02; rows[4]=0x12; rows[5]=0x12; rows[6]=0x0C; break;
	case 'K': rows[0]=0x11; rows[1]=0x12; rows[2]=0x14; rows[3]=0x18; rows[4]=0x14; rows[5]=0x12; rows[6]=0x11; break;
	case 'L': rows[0]=0x10; rows[1]=0x10; rows[2]=0x10; rows[3]=0x10; rows[4]=0x10; rows[5]=0x10; rows[6]=0x1F; break;
	case 'M': rows[0]=0x11; rows[1]=0x1B; rows[2]=0x15; rows[3]=0x15; rows[4]=0x11; rows[5]=0x11; rows[6]=0x11; break;
	case 'N': rows[0]=0x11; rows[1]=0x19; rows[2]=0x15; rows[3]=0x13; rows[4]=0x11; rows[5]=0x11; rows[6]=0x11; break;
	case 'O': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x11; rows[4]=0x11; rows[5]=0x11; rows[6]=0x0E; break;
	case 'P': rows[0]=0x1E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x1E; rows[4]=0x10; rows[5]=0x10; rows[6]=0x10; break;
	case 'Q': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x11; rows[4]=0x15; rows[5]=0x12; rows[6]=0x0D; break;
	case 'R': rows[0]=0x1E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x1E; rows[4]=0x14; rows[5]=0x12; rows[6]=0x11; break;
	case 'S': rows[0]=0x0F; rows[1]=0x10; rows[2]=0x10; rows[3]=0x0E; rows[4]=0x01; rows[5]=0x01; rows[6]=0x1E; break;
	case 'T': rows[0]=0x1F; rows[1]=0x04; rows[2]=0x04; rows[3]=0x04; rows[4]=0x04; rows[5]=0x04; rows[6]=0x04; break;
	case 'U': rows[0]=0x11; rows[1]=0x11; rows[2]=0x11; rows[3]=0x11; rows[4]=0x11; rows[5]=0x11; rows[6]=0x0E; break;
	case 'V': rows[0]=0x11; rows[1]=0x11; rows[2]=0x11; rows[3]=0x11; rows[4]=0x11; rows[5]=0x0A; rows[6]=0x04; break;
	case 'W': rows[0]=0x11; rows[1]=0x11; rows[2]=0x11; rows[3]=0x15; rows[4]=0x15; rows[5]=0x1B; rows[6]=0x11; break;
	case 'X': rows[0]=0x11; rows[1]=0x11; rows[2]=0x0A; rows[3]=0x04; rows[4]=0x0A; rows[5]=0x11; rows[6]=0x11; break;
	case 'Y': rows[0]=0x11; rows[1]=0x11; rows[2]=0x0A; rows[3]=0x04; rows[4]=0x04; rows[5]=0x04; rows[6]=0x04; break;
	case 'Z': rows[0]=0x1F; rows[1]=0x01; rows[2]=0x02; rows[3]=0x04; rows[4]=0x08; rows[5]=0x10; rows[6]=0x1F; break;
	case ':': rows[2]=0x04; rows[5]=0x04; break;
	case '.': rows[6]=0x04; break;
	case '-': rows[3]=0x0E; break;
	case '+': rows[2]=0x04; rows[3]=0x0E; rows[4]=0x04; break;
	case '!': rows[0]=0x04; rows[1]=0x04; rows[2]=0x04; rows[3]=0x04; rows[4]=0x04; rows[6]=0x04; break;
	case '/': rows[1]=0x01; rows[2]=0x02; rows[3]=0x04; rows[4]=0x08; rows[5]=0x10; break;
	default: break;
	}
}

MenuSys::MenuSys()
	: mLanguage(1), mPvfLib(NULL), mPvfFont(NULL), mInitialized(false)
{
}

MenuSys::~MenuSys()
{
	finalize();
}

bool MenuSys::initialize()
{
	if (mInitialized)
		return true;

	int lang = 1;
	if (sceAppUtilSystemParamGetInt(1U, &lang) >= 0)
		mLanguage = lang;

	WpPvfInitRec rec;
	std::memset(&rec, 0, sizeof(rec));
	rec.maxNumFonts = 4U;
	rec.allocFunc = pvfAlloc;
	rec.reallocFunc = pvfRealloc;
	rec.freeFunc = pvfFree;
	int32_t err = 0;
	mPvfLib = scePvfNewLib(&rec, &err);
	if (mPvfLib) {
		scePvfSetResolution(mPvfLib, 128.0f, 128.0f);
		mPvfFont = scePvfOpen(mPvfLib, 0, 0U, &err);
		if (mPvfFont)
			scePvfSetCharSize(mPvfFont, 12.0f, 12.0f);
	}

	mInitialized = true;
	return true;
}

void MenuSys::finalize()
{
	if (!mInitialized)
		return;
	if (mPvfFont) {
		scePvfClose(mPvfFont);
		mPvfFont = NULL;
	}
	if (mPvfLib) {
		scePvfDoneLib(mPvfLib);
		mPvfLib = NULL;
	}
	mInitialized = false;
}

const char *MenuSys::localeCode() const
{
	switch (mLanguage) {
	case 0: return "ja";
	case 1: return "en";
	case 2: return "fr";
	case 3: return "es";
	case 4: return "de";
	case 5: return "it";
	case 6: return "nl";
	case 7: return "pt";
	case 8: return "ru";
	case 9: return "ko";
	case 10: return "zh_t";
	case 11: return "zh_s";
	case 12: return "fi";
	case 13: return "sv";
	case 14: return "da";
	case 15: return "no";
	case 16: return "pl";
	default: return "en";
	}
}

void MenuSys::drawText(RenderSystem &render, float x, float y, float scale, uint32_t abgr, const char *text) const
{
	if (!text)
		return;
	float cx = x;
	while (*text) {
		uint8_t rows[7];
		getGlyph5x7(*text++, rows);
		for (int r = 0; r < 7; ++r) {
			for (int c = 0; c < 5; ++c) {
				if (rows[r] & (1U << (4 - c)))
					render.drawRect2D(cx + (float)c * scale, y + (float)r * scale, scale, scale, abgr);
			}
		}
		cx += 6.0f * scale;
	}
}

void MenuSys::drawButton(RenderSystem &render, float x, float y, float w, float h, uint32_t bgAbgr, const char *label) const
{
	render.drawRect2D(x, y, w, h, bgAbgr);
	render.drawRect2D(x + 2.0f, y + 2.0f, w - 4.0f, 2.0f, 0xCCFFFFFFU);
	if (label) {
		float scale = 2.5f;
		float textW = (float)std::strlen(label) * 6.0f * scale;
		float tx = x + (w - textW) * 0.5f;
		float ty = y + (h - 7.0f * scale) * 0.5f;
		drawText(render, tx, ty, scale, 0xFFFFFFFFU, label);
	}
}

bool MenuSys::hitButton(float tapX, float tapY, float x, float y, float w, float h) const
{
	return tapX >= x && tapX <= (x + w) && tapY >= y && tapY <= (y + h);
}

void MenuSys::drawHeaderBar(RenderSystem &render, const char *title, const char *rightInfo) const
{
	render.drawRect2D(0.0f, 0.0f, 960.0f, 48.0f, 0xD0202838U);
	drawButton(render, 12.0f, 6.0f, 110.0f, 36.0f, 0xFF405070U, "BACK");
	if (title)
		drawText(render, 144.0f, 14.0f, 3.0f, 0xFFFFFFFFU, title);
	if (rightInfo)
		drawText(render, 620.0f, 14.0f, 2.5f, 0xFF80F0FFU, rightInfo);
}

void MenuSys::drawResultCard(RenderSystem &render, const char *title, const char *metricLabel,
	const char *metricValue, bool isNewRecord) const
{
	render.drawRect2D(180.0f, 110.0f, 600.0f, 320.0f, 0xE81C2638U);
	render.drawRect2D(184.0f, 114.0f, 592.0f, 4.0f, 0xFF60E0FFU);
	drawText(render, 240.0f, 140.0f, 4.0f, 0xFFFFFFFFU, title ? title : "CLEAR!");
	if (metricLabel)
		drawText(render, 240.0f, 210.0f, 3.0f, 0xFFCCCCCCU, metricLabel);
	if (metricValue)
		drawText(render, 240.0f, 255.0f, 4.0f, 0xFF40FFD0U, metricValue);
	if (isNewRecord)
		drawText(render, 240.0f, 310.0f, 3.0f, 0xFF40C0FFU, "NEW RECORD!");
	drawButton(render, 240.0f, 355.0f, 200.0f, 50.0f, 0xFF28A050U, "RETRY");
	drawButton(render, 500.0f, 355.0f, 200.0f, 50.0f, 0xFF4060A0U, "TOP MENU");
}

MenuSys &getMenuSys()
{
	return sMenuSys;
}

} /* namespace wp */
