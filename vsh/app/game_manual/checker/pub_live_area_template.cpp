#include <std/string.h>
#include "pub_live_area_template.h"
#include "pub_xml_reader.h"

static inline void DeleteTexts(paf::vector<char *> &texts)
{
	for (int i = 0; i < (int)texts.size(); i++) {
		delete[] texts[i];
		texts[i] = NULL;
	}
	texts.clear();
}

void LiveAreaTemplate::clear()
{
	m_formatVersion[0] = 0;
	m_style[0] = 0;
	DeleteTexts(m_images);
	DeleteTexts(m_targets);
	DeleteTexts(m_frames);
}

/* adds a copy of a text, without the spaces around it and unless it is known */
static int AddText(paf::vector<char *> *texts, const char *text, bool isTrimmed, bool isUnique)
{
	if (isTrimmed) {
		while (CXmlReader::IsSpace(*text))
			text++;
	}

	int length = sce_paf_strlen(text);
	if (isTrimmed) {
		while (length > 0 && CXmlReader::IsSpace(text[length - 1]))
			length--;
	}

	char *copy = new char[length + 1];
	sce_paf_strncpy(copy, text, length);
	copy[length] = 0;
	if (isUnique) {
		for (int i = 0; i < (int)texts->size(); i++) {
			if (sce_paf_strcmp((*texts)[i], copy) == 0) {
				delete[] copy;
				return 0;
			}
		}
	}
	return texts->push_back(copy);
}

/* the countries and languages that an element is for */
static inline bool ParseLocale(CXmlReader &reader)
{
	int token;

	if (sce_paf_strcmp(reader.getName(), "cntry") != 0 &&
	    sce_paf_strcmp(reader.getName(), "exclude-cntry") != 0 &&
	    sce_paf_strcmp(reader.getName(), "lang") != 0 &&
	    sce_paf_strcmp(reader.getName(), "exclude-lang") != 0)
		return false;
	if (reader.readNext(&token) != 0 || token != CXmlReader::TOKEN_TEXT)
		return false;
	return reader.readEnd();
}

/* the images of the background or the gate */
static inline bool ParseImages(CXmlReader &reader, const char *name, paf::vector<char *> *images)
{
	bool isFound = false;
	int token;

	for (;;) {
		if (reader.readNext(&token) != 0)
			return false;
		if (token == CXmlReader::TOKEN_END)
			return isFound;
		if (token != CXmlReader::TOKEN_START)
			return false;
		if (sce_paf_strcmp(reader.getName(), name) != 0)
			return false;
		isFound = true;

		bool hasText = false;
		bool isEnd = false;
		while (!isEnd) {
			if (reader.readNext(&token) != 0)
				return false;
			switch (token) {
			case CXmlReader::TOKEN_END:
				isEnd = true;
				break;
			case CXmlReader::TOKEN_TEXT:
				if (hasText)
					return false;
				hasText = true;
				AddText(images, reader.m_text, true, true);
				break;
			case CXmlReader::TOKEN_START:
				if (!ParseLocale(reader))
					return false;
				break;
			default:
				return false;
			}
		}
		if (!hasText)
			return false;
	}
}

/* an element with an image, which may be empty */
static inline bool ParseImage(CXmlReader &reader, paf::vector<char *> *images)
{
	int token;

	if (reader.readNext(&token) != 0)
		return false;
	if (token == CXmlReader::TOKEN_TEXT) {
		AddText(images, reader.m_text, true, true);
		return reader.readEnd();
	}
	return token == CXmlReader::TOKEN_END;
}

static inline bool ParseText(CXmlReader &reader)
{
	int token;

	for (;;) {
		if (reader.readNext(&token) != 0)
			return false;
		if (token == CXmlReader::TOKEN_END)
			return true;
		if (token != CXmlReader::TOKEN_START)
			return false;
		if (sce_paf_strcmp(reader.getName(), "str") != 0)
			return false;
		if (reader.readNext(&token) != 0)
			return false;
		if (token == CXmlReader::TOKEN_TEXT) {
			if (!reader.readEnd())
				return false;
		} else if (token != CXmlReader::TOKEN_END) {
			return false;
		}
	}
}

static inline bool ParseItem(CXmlReader &reader, LiveAreaTemplate *data)
{
	bool hasText = false;
	bool hasImage = false;
	bool hasBackground = false;
	bool hasTarget = false;
	int token;

	for (;;) {
		if (reader.readNext(&token) != 0)
			return false;
		if (token == CXmlReader::TOKEN_END)
			return true;
		if (token != CXmlReader::TOKEN_START)
			return false;
		if (sce_paf_strcmp(reader.getName(), "target") == 0) {
			if (hasTarget)
				return false;
			hasTarget = true;
			if (reader.readNext(&token) != 0)
				return false;
			if (token != CXmlReader::TOKEN_TEXT)
				return false;
			AddText(&data->m_targets, reader.m_text, true, true);
			if (!reader.readEnd())
				return false;
		} else if (sce_paf_strcmp(reader.getName(), "background") == 0) {
			if (hasBackground)
				return false;
			hasBackground = true;
			if (!ParseImage(reader, &data->m_images))
				return false;
		} else if (sce_paf_strcmp(reader.getName(), "image") == 0) {
			if (hasImage)
				return false;
			hasImage = true;
			if (!ParseImage(reader, &data->m_images))
				return false;
		} else if (sce_paf_strcmp(reader.getName(), "text") == 0) {
			if (hasText)
				return false;
			hasText = true;
			if (!ParseText(reader))
				return false;
		} else if (!ParseLocale(reader)) {
			return false;
		}
	}
}

static inline bool ParseFrame(CXmlReader &reader, LiveAreaTemplate *data)
{
	int token;

	for (;;) {
		if (reader.readNext(&token) != 0)
			return false;
		if (token == CXmlReader::TOKEN_END)
			return true;
		if (token != CXmlReader::TOKEN_START)
			return false;
		if (sce_paf_strcmp(reader.getName(), "liveitem") != 0)
			return false;
		if (!ParseItem(reader, data))
			return false;
	}
}

/* 0 or -1 */
static int ParseTemplate(CStream *stream, LiveAreaTemplate *data, bool isLax)
{
	CXmlReader reader(stream, true);
	int token;

	data->clear();
	for (;;) {
		if (reader.readNext(&token) != 0)
			return -1;
		if (token == CXmlReader::TOKEN_START)
			break;
		if (token == CXmlReader::TOKEN_INSTRUCTION || token == CXmlReader::TOKEN_COMMENT)
			continue;
		/* a byte order mark is not a text */
		if (token != CXmlReader::TOKEN_TEXT ||
		    sce_paf_strcmp(reader.m_text, "\xef\xbb\xbf") != 0)
			return -1;
	}
	if (sce_paf_strcmp(reader.getName(), "livearea") != 0)
		return -1;
	if (reader.getAttribute("style") == NULL)
		return -1;
	sce_paf_strncpy(data->m_style, reader.getAttribute("style"), sizeof(data->m_style));
	data->m_style[sizeof(data->m_style) - 1] = 0;
	if (reader.getAttribute("format-ver") == NULL)
		return -1;
	sce_paf_strncpy(data->m_formatVersion, reader.getAttribute("format-ver"),
			sizeof(data->m_formatVersion));
	data->m_formatVersion[sizeof(data->m_formatVersion) - 1] = 0;

	bool hasBackground = false;
	bool hasGate = false;
	for (;;) {
		if (reader.readNext(&token) != 0)
			return -1;
		if (token == CXmlReader::TOKEN_END)
			break;
		if (token != CXmlReader::TOKEN_START)
			return -1;
		if (sce_paf_strcmp(reader.getName(), "livearea-background") == 0) {
			if (hasBackground)
				return -1;
			hasBackground = true;
			if (!ParseImages(reader, "image", &data->m_images))
				return -1;
		} else if (sce_paf_strcmp(reader.getName(), "gate") == 0) {
			if (hasGate)
				return -1;
			hasGate = true;
			if (!ParseImages(reader, "startup-image", &data->m_images))
				return -1;
		} else if (sce_paf_strcmp(reader.getName(), "frame") == 0) {
			if (reader.getAttribute("id") == NULL)
				return -1;
			AddText(&data->m_frames, reader.getAttribute("id"), false, false);
			if (!ParseFrame(reader, data))
				return -1;
		} else {
			return -1;
		}
	}
	if (!isLax && (!hasBackground || !hasGate))
		return -1;
	return 0;
}

CLiveAreaTemplate::CLiveAreaTemplate(CStream *stream, bool isLax) : m_isValid(false)
{
	if (stream->open() != 0)
		return;
	m_isValid = ParseTemplate(stream, &m_template, isLax) == 0;
	stream->close();
}

int CLiveAreaTemplate::getImageNum() const
{
	return m_template.m_images.size();
}

const char *CLiveAreaTemplate::getImage(int index) const
{
	if (index >= 0 && index < (int)m_template.m_images.size())
		return m_template.m_images[index];
	return NULL;
}

int CLiveAreaTemplate::getTargetNum() const
{
	return m_template.m_targets.size();
}

const char *CLiveAreaTemplate::getTarget(int index) const
{
	if (index >= 0 && index < (int)m_template.m_targets.size())
		return m_template.m_targets[index];
	return NULL;
}

int CLiveAreaTemplate::getFrameNum() const
{
	return m_template.m_frames.size();
}

const char *CLiveAreaTemplate::getFrame(int index) const
{
	if (index >= 0 && index < (int)m_template.m_frames.size())
		return m_template.m_frames[index];
	return NULL;
}
