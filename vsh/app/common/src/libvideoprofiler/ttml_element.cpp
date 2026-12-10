/*
 * TTML elements: each reads its attributes into the document being parsed.
 */
#include <std/stdlib.h>
#include <std/string.h>
#include <std/ctype.h>
#include <memory/heap_allocator.h>

#include "ttml.h"

/* ScePafStdc: an allocation from a heap (NULL without one) */
extern "C" void *ScePafStdc_3CF19248(size_t size, paf::memory::HeapAllocator *heap);

TtmlElement::TtmlElement(void *owner)
	: attrList(NULL), document(NULL), owner(owner), child(NULL)
{
}

TtmlElement::~TtmlElement()
{
	if (child != NULL) {
		delete child;
		child = NULL;
	}
}

int TtmlElement::GetAttributeId(const sce::Xml::String &name)
{
	const TtmlKeyword attributes[] = {
		{ TTML_ATTR_REGION, "region" },
		{ TTML_ATTR_STYLE, "style" },
		{ TTML_ATTR_BEGIN, "begin" },
		{ TTML_ATTR_DUR, "dur" },
		{ TTML_ATTR_END, "end" },
		{ TTML_ATTR_FRAME_RATE, "ttp:frameRate" },
		{ TTML_ATTR_FRAME_RATE, "frameRate" },
		{ TTML_ATTR_LANG, "xml:lang" },
		{ TTML_ATTR_ID, "xml:id" },
		{ TTML_ATTR_COLOR, "tts:color" },
		{ TTML_ATTR_BACKGROUND_COLOR, "tts:backgroundColor" },
		{ TTML_ATTR_EXTENT, "tts:extent" },
		{ TTML_ATTR_ORIGIN, "tts:origin" },
		{ TTML_ATTR_TEXT_ALIGN, "tts:textAlign" },
		{ TTML_ATTR_DISPLAY_ALIGN, "tts:displayAlign" },
		{ TTML_ATTR_FONT_FAMILY, "tts:fontFamily" },
		{ TTML_ATTR_FONT_STYLE, "tts:fontStyle" },
		{ TTML_ATTR_FONT_SIZE, "tts:fontSize" },
		{ TTML_ATTR_TEXT_DECORATION, "tts:textDecoration" },
		{ TTML_ATTR_SPACE, "xml:space" },
		{ 0, NULL }
	};

	for (int i = 0; attributes[i].id != 0; i++) {
		if (sce_paf_strncmp(name.buffer, attributes[i].name,
				    sce_paf_strlen(attributes[i].name) + 1) == 0 &&
		    sce_paf_strlen(attributes[i].name) == name.size)
			return attributes[i].id;
	}
	return -1;
}

void TtmlElement::Parse(void *userData, const sce::Xml::AttributeList *attrList,
			TtmlDocument *document)
{
	if (attrList == NULL || document == NULL)
		return;

	this->attrList = attrList;
	this->document = document;
	Begin();
	for (size_t i = 0; i < this->attrList->getLength(); i++) {
		sce::Xml::Attr attr = this->attrList->getAttribute(i);
		int id = GetAttributeId(attr.getName());

		value[0] = '\0';
		if (attr.getValue().size < sizeof(value)) {
			sce_paf_strncpy(value, attr.getValue().buffer, attr.getValue().size);
			value[attr.getValue().size] = '\0';
		}
		OnAttribute(id, &attr);
	}
	End();
}

/*
 * A clock time (hh:mm:ss.fraction or hh:mm:ss:frames) or an offset time (a number and a unit)
 * in units of rate per second.
 */
int TtmlElement::ParseTime(char *str, SceUInt32 rate, SceUInt64 *time)
{
	const TtmlKeyword units[] = {
		{ TTML_TIME_HOURS, "h" },
		{ TTML_TIME_MINUTES, "m" },
		{ TTML_TIME_SECONDS, "s" },
		{ TTML_TIME_MILLISECONDS, "ms" },
		{ TTML_TIME_FRAMES, "f" },
		{ TTML_TIME_TICKS, "t" },
		{ 0, NULL }
	};

	if (rate == 0 || str == NULL)
		return -1;

	char *end = NULL;
	if (sce_paf_strchr(str, ':') != NULL) {
		char *separator = sce_paf_strchr(str, ':');
		if (separator == NULL)
			return -1;
		*separator = '\0';
		double clock = 0.0;
		clock += sce_paf_strtol(str, &end, 10) * 3600 * rate;
		if (*end != '\0')
			return -1;

		char *minutes = separator + 1;
		separator = sce_paf_strchr(minutes, ':');
		if (separator == NULL)
			return -1;
		*separator = '\0';
		clock += sce_paf_strtol(minutes, &end, 10) * 60 * rate;
		if (*end != '\0')
			return -1;

		char *seconds = separator + 1;
		separator = sce_paf_strchr(seconds, ':');
		bool hasFrames = true;
		if (separator == NULL) {
			separator = sce_paf_strchr(seconds, '.');
			hasFrames = false;
		}
		clock += sce_paf_strtod(seconds, &end) * rate;
		if (*end != '\0')
			return -1;

		if (hasFrames) {
			char *frames = separator + 1;
			char *fraction = sce_paf_strchr(frames, '.');
			if (fraction != NULL)
				*fraction = '\0';
			int count = sce_paf_strtol(frames, &end, 10);
			if (*end != '\0')
				return -1;
			float frameRate = document->cue.frameRate;
			if (frameRate != 0.0f && frameRate > clock)
				clock += (float)count / frameRate;
		}
		*time = (SceUInt64)clock;
		return 0;
	}

	double offset = sce_paf_strtod(str, &end);
	if (*end != '\0')
		return -1;

	double scale;
	char *suffix = NULL;
	SceUInt32 i;
	for (i = 0; i < sce_paf_strlen(str); i++) {
		if ((sce_paf_look_ctype_table(str[i]) & 4) == 0 && str[i] != '.') {
			suffix = &str[i];
			break;
		}
	}
	if (suffix != NULL) {
		int unit = 0;
		for (int j = 0; units[j].id > 0; j++) {
			if (sce_paf_strncmp(units[j].name, suffix, sce_paf_strlen(units[j].name) + 1) == 0) {
				unit = units[j].id;
				break;
			}
		}
		str[i] = '\0';
		switch (unit) {
		case TTML_TIME_HOURS:
			scale = rate * 3600;
			break;
		case TTML_TIME_MINUTES:
			scale = rate * 60;
			break;
		case TTML_TIME_SECONDS:
			scale = rate;
			break;
		case TTML_TIME_MILLISECONDS:
			scale = rate / 1000;
			break;
		default:
			scale = 0.0;
			break;
		}
	} else {
		scale = 0.0;
	}
	*time = (SceUInt64)(offset * scale);
	return 0;
}

int TtmlElement::ParseOptionalTime(char *str, SceUInt32 rate, SceUInt64 *time)
{
	if (sce_paf_strlen(str) != 0 && ParseTime(str, rate, time) < 0)
		return -1;
	return 0;
}

int TtmlElement::GetLanguage(const char *str)
{
	const TtmlKeyword languages[] = {
		{ TTML_LANG_EN, "en" },
		{ TTML_LANG_ES, "es" },
		{ TTML_LANG_FR, "fr" },
		{ TTML_LANG_DE, "de" },
		{ TTML_LANG_IT, "it" },
		{ 0, NULL }
	};
	int language = TTML_LANG_OTHER;

	if (str != NULL) {
		for (int i = 0; languages[i].id > 0; i++) {
			if (sce_paf_strncmp(languages[i].name, str, sce_paf_strlen(languages[i].name)) == 0) {
				language = languages[i].id;
				break;
			}
		}
	}
	return language;
}

/* a named color, #RRGGBB[AA] or r,g,b[,a]; 0xRRGGBBAA, or ~0 */
SceUInt32 TtmlElement::ParseColor(const char *str)
{
	const TtmlKeyword colors[] = {
		{ 0x00000000, "transparent" },
		{ 0x000000FF, "black" },
		{ (int)0xC0C0C0FF, "silver" },
		{ (int)0x808080FF, "gray" },
		{ (int)0xFFFFFFFF, "white" },
		{ (int)0x800000FF, "maroon" },
		{ (int)0xFF0000FF, "red" },
		{ (int)0x800080FF, "purple" },
		{ (int)0xFF00FFFF, "fuchsia" },
		{ (int)0xFF00FFFF, "magenta" },
		{ 0x008000FF, "green" },
		{ 0x00FF00FF, "lime" },
		{ (int)0x808000FF, "olive" },
		{ (int)0xFFFF00FF, "yellow" },
		{ 0x000080FF, "navy" },
		{ 0x0000FFFF, "blue" },
		{ 0x008080FF, "teal" },
		{ 0x00FFFFFF, "aqua" },
		{ 0x00FFFFFF, "cyan" },
		{ 0, NULL }
	};
	const TtmlKeyword digits[] = {
		{ 0x0, "0" }, { 0x1, "1" }, { 0x2, "2" }, { 0x3, "3" }, { 0x4, "4" },
		{ 0x5, "5" }, { 0x6, "6" }, { 0x7, "7" }, { 0x8, "8" }, { 0x9, "9" },
		{ 0xA, "a" }, { 0xB, "b" }, { 0xC, "c" }, { 0xD, "d" }, { 0xE, "e" },
		{ 0xF, "f" }, { 0xA, "A" }, { 0xB, "B" }, { 0xC, "C" }, { 0xD, "D" },
		{ 0xE, "E" }, { 0xF, "F" }, { 0, NULL }
	};
	SceUInt32 color = 0xFFFFFFFF;

	if (str == NULL)
		return color;

	for (int i = 0; sce_paf_strlen(colors[i].name) != 0; i++) {
		if (sce_paf_strncmp(colors[i].name, str, sce_paf_strlen(colors[i].name) + 1) == 0)
			return colors[i].id;
	}

	if (str[0] == '#') {
		const char *digit = str;
		int length = sce_paf_strlen(digit) - 1;
		digit++;
		if (length != 6 && length != 8)
			return color;
		int shift = length * 4 - 4;
		for (int i = 0; i < length; i++, digit++, shift -= 4) {
			for (int j = 0; sce_paf_strlen(digits[j].name) != 0; j++) {
				if (sce_paf_strncmp(digits[j].name, digit, 1) == 0)
					color |= digits[j].id << shift;
			}
		}
		return color;
	}

	char *end = NULL;
	char *parts[4] = { (char *)str, NULL, NULL, NULL };
	int count = 1;
	for (int i = 1; i < 4; i++) {
		parts[i] = sce_paf_strchr(parts[i - 1], ',');
		if (parts[i] == NULL)
			break;
		*parts[i] = '\0';
		parts[i]++;
		count++;
	}
	if (count < 3)
		return color;

	color = (sce_paf_strtol(parts[0], &end, 10) << 24) | 0xFF;
	if (*end != '\0')
		return 0xFFFFFFFF;
	color |= sce_paf_strtol(parts[1], &end, 10) << 16;
	if (*end != '\0')
		return 0xFFFFFFFF;
	color |= sce_paf_strtol(parts[2], &end, 10) << 8;
	if (*end != '\0')
		return 0xFFFFFFFF;
	if (count == 4) {
		color += sce_paf_strtol(parts[3], &end, 10);
		if (*end != '\0')
			return 0xFFFFFFFF;
	}
	return color;
}

/* the index'th (1 or 2) of the lengths in str; screen is the screen's size along it */
int TtmlElement::ParseLength(char *str, int index, int screen, float *length)
{
	const TtmlKeyword units[] = {
		{ TTML_LENGTH_PIXELS, "px" },
		{ TTML_LENGTH_EM, "em" },
		{ TTML_LENGTH_CELLS, "c" },
		{ TTML_LENGTH_PERCENT, "%" },
		{ 0, NULL }
	};
	char *end = NULL;

	if (index > 2 || index <= 0)
		return 0;

	int unit = 0;
	int n = 0;
	char *number = NULL;
	do {
		char *suffix;
		SceUInt32 i;

		n++;
		suffix = NULL;
		for (i = 0; i < sce_paf_strlen(str); i++) {
			if ((sce_paf_look_ctype_table(str[i]) & 4) == 0 && str[i] != '.' &&
			    str[i] != ' ') {
				suffix = &str[i];
				if (i != 0 && n == index) {
					number = (char *)ScePafStdc_3CF19248(i + 1,
									     VideoProfilerGetHeap());
					if (number == NULL)
						return 0;
					sce_paf_strncpy(number, str, i);
					number[i] = '\0';
				}
				break;
			}
		}

		for (int i = 0; units[i].id > 0; i++) {
			if (sce_paf_strncmp(units[i].name, suffix, sce_paf_strlen(units[i].name)) == 0) {
				unit = units[i].id;
				break;
			}
		}
		if (n == index)
			break;
		if (unit == TTML_LENGTH_PERCENT || unit == TTML_LENGTH_CELLS)
			str = suffix + 1;
		else if (unit == TTML_LENGTH_PIXELS || unit == TTML_LENGTH_EM)
			str = suffix + 2;
		else
			break;
	} while (index > n);

	if (number == NULL)
		return 0;
	double value = sce_paf_strtod(number, &end);
	if (*end != '\0') {
		delete[] number;
		return 0;
	}
	*length = value;
	delete[] number;
	return 0;
}

int TtmlElement::FindStyle(const char *id)
{
	if (document != NULL && id != NULL) {
		for (int i = 0; i < document->styles.count; i++) {
			TtmlStyle **style = document->styles.At(i);
			if (style != NULL && *style != NULL &&
			    sce_paf_strncmp(id, (*style)->id, sce_paf_strlen((*style)->id) + 1) == 0)
				return i;
		}
	}
	return -1;
}

int TtmlElement::FindRegion(const char *id)
{
	if (document == NULL || id == NULL)
		return -1;

	for (int i = 0; i < document->regions.count; i++) {
		TtmlRegion **region = document->regions.At(i);
		if (region != NULL && *region != NULL &&
		    sce_paf_strncmp(id, (*region)->id, sce_paf_strlen((*region)->id) + 1) == 0)
			return i;
	}
	return -1;
}

int TtmlElement::GetAlign(const char *str)
{
	int align = 0;
	const TtmlKeyword aligns[] = {
		{ TTML_ALIGN_BEFORE, "before" },
		{ TTML_ALIGN_AFTER, "after" },
		{ TTML_ALIGN_LEFT, "left" },
		{ TTML_ALIGN_CENTER, "center" },
		{ TTML_ALIGN_RIGHT, "right" },
		{ TTML_ALIGN_START, "start" },
		{ TTML_ALIGN_END, "end" },
		{ 0, NULL }
	};

	if (str != NULL) {
		for (int i = 0; aligns[i].id > 0; i++) {
			if (sce_paf_strncmp(aligns[i].name, str, sce_paf_strlen(aligns[i].name) + 1) == 0) {
				align = aligns[i].id;
				break;
			}
		}
	}
	return align;
}

int TtmlElement::GetFontFamily(const char *str)
{
	int family = 0;
	const TtmlKeyword families[] = {
		{ 12, "monospaceSansSerif" },
		{ 13, "monospaceSerif" },
		{ 14, "proportionalSansSerif" },
		{ 15, "proportionalSerif" },
		{ 8, "default" },
		{ 9, "monospace" },
		{ 10, "sansSerif" },
		{ 11, "serif" },
		{ 0, NULL }
	};

	if (str != NULL) {
		for (int i = 0; families[i].id > 0; i++) {
			if (sce_paf_strncmp(families[i].name, str, sce_paf_strlen(families[i].name) + 1) == 0) {
				family = families[i].id;
				break;
			}
		}
	}
	return family;
}

int TtmlElement::GetFontStyle(const char *str)
{
	int style = 0;

	if (str != NULL) {
		const TtmlKeyword styles[] = {
			{ TTML_FONT_ITALIC, "italic" },
			{ TTML_FONT_OBLIQUE, "oblique" },
			{ 0, NULL }
		};
		for (int i = 0; styles[i].id > 0; i++) {
			if (sce_paf_strncmp(styles[i].name, str, sce_paf_strlen(styles[i].name) + 1) == 0) {
				style = styles[i].id;
				break;
			}
		}
	}
	return style;
}

int TtmlElement::GetTextDecoration(const char *str)
{
	int decoration = 0;

	if (str != NULL) {
		const TtmlKeyword decorations[] = {
			{ TTML_FONT_UNDERLINE, "underline" },
			{ TTML_FONT_LINE_THROUGH, "lineThrough" },
			{ TTML_FONT_OVERLINE, "overline" },
			{ 0, NULL }
		};
		for (int i = 0; decorations[i].id > 0; i++) {
			if (sce_paf_strncmp(decorations[i].name, str, sce_paf_strlen(decorations[i].name) + 1) == 0) {
				decoration = decorations[i].id;
				break;
			}
		}
	}
	return decoration;
}

TtmlElement *TtmlElement::Create(int id, void *owner)
{
	TtmlElement *element = NULL;

	switch (id) {
	case TTML_ELEMENT_P:
		element = new (VideoProfilerGetHeap()) TtmlParagraph;
		break;
	case TTML_ELEMENT_TT:
		element = new (VideoProfilerGetHeap()) TtmlRoot;
		break;
	case TTML_ELEMENT_BODY:
		element = new (VideoProfilerGetHeap()) TtmlBody;
		break;
	case TTML_ELEMENT_SPAN:
		element = new (VideoProfilerGetHeap()) TtmlSpan;
		break;
	case TTML_ELEMENT_REGION:
		element = new (VideoProfilerGetHeap()) TtmlRegionElement;
		break;
	case TTML_ELEMENT_STYLE:
		element = new (VideoProfilerGetHeap()) TtmlStyleElement;
		break;
	default:
		break;
	}
	return element;
}

int TtmlElement::GetElementId(const sce::Xml::String *name)
{
	const TtmlKeyword elements[] = {
		{ TTML_ELEMENT_P, "p" },
		{ TTML_ELEMENT_SPAN, "span" },
		{ TTML_ELEMENT_REGION, "region" },
		{ TTML_ELEMENT_STYLE, "style" },
		{ TTML_ELEMENT_TT, "tt" },
		{ TTML_ELEMENT_BODY, "body" },
		{ TTML_ELEMENT_BR, "br" },
		{ 0, NULL }
	};

	if (name == NULL)
		return -1;
	for (int i = 0; elements[i].id != 0; i++) {
		if (sce_paf_strncmp(name->buffer, elements[i].name,
				    sce_paf_strlen(elements[i].name) + 1) == 0 &&
		    sce_paf_strlen(elements[i].name) == name->size)
			return elements[i].id;
	}
	return -1;
}

void TtmlParagraph::Begin()
{
	if (document == NULL)
		return;

	TtmlCue *cue = &document->cue;
	cue->timescale = 90000;
	cue->runCount = 1;
	for (int i = 0; i < 2; i++) {
		cue->fontFlags[i] = 0;
		cue->backgroundColor[i] = 0x000000FF;
		cue->color[i] = 0xFFFFFFFF;
		cue->textOffset[i] = 0;
		cue->textLength[i] = 0;
	}
	cue->text[0] = '\0';
	cue->begin = 0;
	cue->duration = 0;
	cue->end = 0;
	cue->fontSize = 0.0f;
	cue->slot = 0;
	cue->regionCount = 0;
	cue->width = 0.0f;
	cue->height = 0.0f;
	cue->x = 0.0f;
	cue->y = 0.0f;
	cue->regionColor = 0xFFFFFFFF;
	cue->regionBackgroundColor = 0x000000FF;
	cue->writingMode = 0;
	cue->displayAlign = TTML_ALIGN_BEFORE;
	cue->textAlign = TTML_ALIGN_START;
	document->cuePending = false;
}

void TtmlParagraph::OnAttribute(int id, const sce::Xml::Attr *attr)
{
	if (document == NULL)
		return;

	switch (id) {
	case TTML_ATTR_STYLE: {
		int index = FindStyle(value);
		if (index >= 0) {
			TtmlStyle **entry = document->styles.At(index);
			if (entry != NULL && *entry != NULL) {
				TtmlStyle *style = *entry;
				if (!hasColor && style->hasColor)
					document->cue.color[0] = style->color;
				if (!hasBackgroundColor && style->hasBackgroundColor)
					document->cue.backgroundColor[0] = style->backgroundColor;
				document->cue.fontFlags[0] = style->fontFlags;
				document->cue.fontFamily = style->fontFamily;
				document->cue.fontSize = style->fontSize;
			}
		}
		break;
	}
	case TTML_ATTR_REGION: {
		int index = FindRegion(value);
		if (index >= 0) {
			TtmlRegion **entry = document->regions.At(index);
			if (entry != NULL && *entry != NULL) {
				TtmlRegion *region = *entry;
				TtmlCue *cue = &document->cue;
				cue->slot = index;
				cue->regionCount = document->regions.count;
				if (region->width != 0)
					cue->width = region->width;
				if (region->height != 0)
					cue->height = region->height;
				if (region->x != 0)
					cue->x = region->x;
				if (region->y != 0)
					cue->y = region->y;
				if (region->hasColor)
					cue->regionColor = region->color;
				if (region->hasBackgroundColor)
					cue->regionBackgroundColor = region->backgroundColor;
				if (region->writingMode != 0)
					cue->writingMode = region->writingMode;
				if (region->displayAlign != 0)
					cue->displayAlign = region->displayAlign;
				if (region->textAlign != 0)
					cue->textAlign = region->textAlign;
				if (!hasColor && region->hasColor)
					cue->color[0] = region->color;
				if (!hasBackgroundColor && region->hasBackgroundColor)
					cue->backgroundColor[0] = region->backgroundColor;
			}
		}
		break;
	}
	case TTML_ATTR_BEGIN:
	case TTML_ATTR_DUR:
	case TTML_ATTR_END: {
		SceUInt64 time = 0;
		if (ParseOptionalTime(value, 90000, &time) >= 0) {
			TtmlCue *cue = &document->cue;
			if (id == TTML_ATTR_BEGIN)
				cue->begin = time;
			if (id == TTML_ATTR_DUR)
				cue->duration = time;
			if (id == TTML_ATTR_END)
				cue->end = time;
			if (cue->duration == 0 && cue->begin != 0 && cue->end != 0)
				cue->duration = cue->end - cue->begin;
			if (cue->end == 0 && cue->begin != 0 && cue->duration != 0)
				cue->end = cue->begin + cue->duration;
			document->paragraphBegin = cue->begin;
			document->paragraphDuration = cue->duration;
			document->paragraphEnd = cue->end;
		}
		break;
	}
	case TTML_ATTR_COLOR:
		document->cue.color[0] = ParseColor(value);
		hasColor = true;
		break;
	case TTML_ATTR_BACKGROUND_COLOR:
		document->cue.backgroundColor[0] = ParseColor(value);
		hasBackgroundColor = true;
		break;
	case TTML_ATTR_EXTENT: {
		float length = 0.0f;
		ParseLength(value, 1, 960, &length);
		document->cue.width = length;
		length = 0.0f;
		ParseLength(value, 2, 544, &length);
		document->cue.height = length;
		break;
	}
	case TTML_ATTR_ORIGIN: {
		float length = 0.0f;
		ParseLength(value, 1, 960, &length);
		document->cue.x = length;
		length = 0.0f;
		ParseLength(value, 2, 544, &length);
		document->cue.y = length;
		break;
	}
	default:
		break;
	}
}

/* the attributes are read: a <p> with a begin but no end lasts to the document's end */
void TtmlParagraph::End()
{
	if (document == NULL)
		return;

	TtmlCue *cue = &document->cue;
	if (cue->begin != 0 && cue->end == 0) {
		cue->end = cue->defaultEnd;
		cue->duration = cue->end - cue->begin;
	}
	document->cuePending = true;
}

void TtmlRoot::Begin()
{
	if (document == NULL)
		return;
	document->cue.language = TTML_LANG_OTHER;
	document->cue.frameRate = 0.0f;
}

void TtmlRoot::OnAttribute(int id, const sce::Xml::Attr *attr)
{
	if (document == NULL)
		return;

	char *end = NULL;
	if (sce_paf_strlen(value) == 0)
		return;
	switch (id) {
	case TTML_ATTR_LANG:
		document->cue.language = GetLanguage(value);
		break;
	case TTML_ATTR_FRAME_RATE: {
		double frameRate = sce_paf_strtod(value, &end);
		if (*end == '\0')
			document->cue.frameRate = frameRate;
		break;
	}
	default:
		break;
	}
}

void TtmlBody::Begin()
{
	if (document == NULL)
		return;
	document->preserveSpace = false;
}

void TtmlBody::OnAttribute(int id, const sce::Xml::Attr *attr)
{
	if (document == NULL || sce_paf_strlen(value) == 0 || id != TTML_ATTR_SPACE)
		return;

	char preserve[] = "preserve";
	if (sce_paf_strncmp(preserve, value, sce_paf_strlen(preserve) + 1) == 0)
		document->preserveSpace = true;
}

void TtmlRegionElement::Begin()
{
	if (document == NULL)
		return;
	region = new (VideoProfilerGetHeap()) TtmlRegion;
	if (region != NULL)
		sce_paf_memset(region, 0, sizeof(*region));
}

void TtmlRegionElement::OnAttribute(int id, const sce::Xml::Attr *attr)
{
	if (document == NULL || region == NULL || sce_paf_strlen(value) == 0)
		return;

	switch (id) {
	case TTML_ATTR_STYLE: {
		int style = FindStyle(value);
		if (style >= 0)
			region->style = style;
		break;
	}
	case TTML_ATTR_ID:
		if (sce_paf_strlen(value) < sizeof(region->id))
			sce_paf_strncpy(region->id, value, sce_paf_strlen(value));
		if (FindRegion(value) >= 0)
			duplicate = true;
		break;
	case TTML_ATTR_COLOR:
		region->hasColor = true;
		region->color = ParseColor(value);
		break;
	case TTML_ATTR_BACKGROUND_COLOR:
		region->hasBackgroundColor = true;
		region->backgroundColor = ParseColor(value);
		break;
	case TTML_ATTR_EXTENT: {
		float length = 0.0f;
		ParseLength(value, 1, 960, &length);
		region->width = length;
		length = 0.0f;
		ParseLength(value, 2, 544, &length);
		region->height = length;
		break;
	}
	case TTML_ATTR_ORIGIN: {
		float length = 0.0f;
		ParseLength(value, 1, 960, &length);
		region->x = length;
		length = 0.0f;
		ParseLength(value, 2, 544, &length);
		region->y = length;
		break;
	}
	case TTML_ATTR_TEXT_ALIGN:
		region->textAlign = GetAlign(value);
		break;
	case TTML_ATTR_DISPLAY_ALIGN:
		region->displayAlign = GetAlign(value);
		break;
	default:
		break;
	}
}

/* a region with an id already known is dropped */
void TtmlRegionElement::End()
{
	if (document == NULL)
		return;

	if (duplicate) {
		if (region != NULL) {
			delete region;
			region = NULL;
		}
	} else {
		document->regions.Append(region);
	}
}

void TtmlStyleElement::Begin()
{
	if (document == NULL)
		return;
	style = new (VideoProfilerGetHeap()) TtmlStyle;
	if (style != NULL) {
		sce_paf_memset(style, 0, sizeof(*style));
		style->fontSize = 0;
	}
}

void TtmlStyleElement::OnAttribute(int id, const sce::Xml::Attr *attr)
{
	if (document == NULL || style == NULL || sce_paf_strlen(value) == 0)
		return;

	switch (id) {
	case TTML_ATTR_ID:
		if (sce_paf_strlen(value) < sizeof(style->id))
			sce_paf_strncpy(style->id, value, sce_paf_strlen(value));
		if (FindStyle(value) >= 0)
			duplicate = true;
		break;
	case TTML_ATTR_COLOR:
		style->color = ParseColor(value);
		style->hasColor = true;
		break;
	case TTML_ATTR_BACKGROUND_COLOR:
		style->backgroundColor = ParseColor(value);
		style->hasBackgroundColor = true;
		break;
	case TTML_ATTR_FONT_FAMILY:
		style->fontFamily = GetFontFamily(value);
		break;
	case TTML_ATTR_FONT_STYLE: {
		SceUInt32 flags = style->fontFlags;
		style->fontFlags = flags | GetFontStyle(value);
		break;
	}
	case TTML_ATTR_FONT_SIZE: {
		float size = 0.0f;
		ParseLength(value, 1, 0, &size);
		style->fontSize = size;
		break;
	}
	case TTML_ATTR_TEXT_DECORATION: {
		SceUInt32 flags = style->fontFlags;
		style->fontFlags = flags | GetTextDecoration(value);
		break;
	}
	default:
		break;
	}
}

void TtmlStyleElement::End()
{
	if (document == NULL)
		return;

	if (duplicate) {
		if (style != NULL) {
			delete style;
			style = NULL;
		}
	} else {
		document->styles.Append(style);
	}
}

/* a <span> opens the cue's second run, colored like the <p> until its attributes say */
void TtmlSpan::Begin()
{
	if (document == NULL)
		return;

	if (document->cue.runCount < 2) {
		active = true;
		document->cue.runCount++;
		if (document->cue.runCount > 1) {
			document->cue.color[document->cue.runCount - 1] = document->cue.color[0];
			document->cue.backgroundColor[document->cue.runCount - 1] =
				document->cue.backgroundColor[0];
		}
	}
	document->cuePending = false;
	document->cue.begin = document->paragraphBegin;
	begin = 0;
	end = 0;
}

void TtmlSpan::OnAttribute(int id, const sce::Xml::Attr *attr)
{
	if (document == NULL || sce_paf_strlen(value) == 0 || !active)
		return;

	switch (id) {
	case TTML_ATTR_STYLE: {
		int index = FindStyle(value);
		if (index >= 0) {
			TtmlStyle **entry = document->styles.At(index);
			if (entry != NULL && *entry != NULL) {
				TtmlStyle *style = *entry;
				bool hasBackgroundColor = style->hasBackgroundColor;
				if (style->hasColor)
					document->cue.color[document->cue.runCount - 1] = style->color;
				if (hasBackgroundColor)
					document->cue.backgroundColor[document->cue.runCount - 1] = style->backgroundColor;
				document->cue.fontFlags[document->cue.runCount - 1] = style->fontFlags;
			}
		}
		break;
	}
	case TTML_ATTR_REGION: {
		int index = FindRegion(value);
		if (index >= 0) {
			TtmlRegion **entry = document->regions.At(index);
			if (entry != NULL && *entry != NULL) {
				TtmlRegion *region = *entry;
				bool hasBackgroundColor = region->hasBackgroundColor;
				if (region->hasColor)
					document->cue.color[document->cue.runCount - 1] = region->color;
				if (hasBackgroundColor)
					document->cue.backgroundColor[document->cue.runCount - 1] = region->backgroundColor;
			}
		}
		break;
	}
	case TTML_ATTR_COLOR:
		document->cue.color[document->cue.runCount - 1] = ParseColor(value);
		break;
	case TTML_ATTR_BACKGROUND_COLOR:
		document->cue.backgroundColor[document->cue.runCount - 1] = ParseColor(value);
		break;
	case TTML_ATTR_FONT_STYLE: {
		SceUInt32 flags = document->cue.fontFlags[document->cue.runCount - 1];
		document->cue.fontFlags[document->cue.runCount - 1] = flags | GetFontStyle(value);
		break;
	}
	case TTML_ATTR_TEXT_DECORATION: {
		SceUInt32 flags = document->cue.fontFlags[document->cue.runCount - 1];
		document->cue.fontFlags[document->cue.runCount - 1] =
			flags | GetTextDecoration(value);
		break;
	}
	default:
		break;
	}
}

void TtmlSpan::End()
{
}
