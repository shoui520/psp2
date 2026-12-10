/*
 * The SAX handler that builds cues out of TTML elements, and the timed-text reader.
 */
#include <std/string.h>
#include <memory/heap_allocator.h>

#include "ttml.h"

int TtmlHandler::startDocument(void *userData)
{
	document.cue.defaultEnd = document.duration;
	return 0;
}

int TtmlHandler::startElement(void *userData, const sce::Xml::String *name,
			      const sce::Xml::AttributeList *attrList)
{
	TtmlReader *reader = (TtmlReader *)userData;

	if (userData == NULL || name == NULL || attrList == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	int id = TtmlElement::GetElementId(name);
	TtmlElement *element = TtmlElement::Create(id, NULL);
	if (element != NULL) {
		element->Parse(userData, attrList, &document);
		delete element;
	}

	if (id == TTML_ELEMENT_BR) {
		char newline = '\n';
		sce_paf_strncat(document.cue.text, &newline, 1);
		document.cue.textLength[0]++;
	} else if (id == TTML_ELEMENT_SPAN) {
		document.inSpan = true;
		document.spanIndex++;
	} else if (id == TTML_ELEMENT_P) {
		document.inParagraph = true;
		document.spanIndex = 0;
	}

	if (document.preserveSpace != document.keepWhiteSpace) {
		if (reader->parser != NULL)
			reader->parser->setSkipIgnorableWhiteSpace(!document.preserveSpace);
		document.keepWhiteSpace = document.preserveSpace;
	}
	return 0;
}

int TtmlHandler::characters(void *userData, const sce::Xml::String *ch)
{
	if (userData == NULL || ch == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	const char *text = ch->buffer;
	size_t size = ch->size;
	SceUInt32 length = document.cue.textLength[0];
	if (size + length < sizeof(document.cue.text) && document.inParagraph) {
		document.cue.textLength[0] = size + length;
		SceUInt32 span = document.spanIndex;
		if (span != 0 && document.inSpan && span < 2) {
			if (document.cue.textLength[span] == 0)
				document.cue.textOffset[span] = length;
			document.cue.textLength[span] += size;
		}
		sce_paf_strncat(document.cue.text, text, size);
	}
	return 0;
}

/* a cue is ready: the reader hands it out next, numbered 0..3 in turn */
void TtmlReader::SetCue(const TtmlCue *cue)
{
	cueReady = true;
	if (cue != NULL) {
		this->cue = *cue;
		int slot = cueCount;
		if (slot >= 4)
			slot = 0;
		this->cue.slot = slot;
		cueCount = slot + 1;
	}
}

int TtmlHandler::endElement(void *userData, const sce::Xml::String *name)
{
	TtmlReader *reader = (TtmlReader *)userData;

	if (userData == NULL || name == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	switch (TtmlElement::GetElementId(name)) {
	case TTML_ELEMENT_SPAN:
		if (document.cuePending)
			reader->SetCue(&document.cue);
		else
			document.cuePending = true;
		document.inSpan = false;
		break;
	case TTML_ELEMENT_P:
		if (document.cuePending)
			reader->SetCue(&document.cue);
		document.inParagraph = false;
		document.inSpan = false;
		document.spanIndex = 0;
		break;
	case TTML_ELEMENT_TT:
		document.regions.DeleteAll();
		document.styles.DeleteAll();
		break;
	default:
		break;
	}
	return 0;
}

int TtmlHandler::endDocument(void *userData)
{
	return 0;
}

int TtmlHandler::skippedText(void *userData, sce::Xml::TokenType tokenType,
			     const sce::Xml::String *text)
{
	return 0;
}

int TtmlHandler::entityData(void *userData, sce::Xml::EntityType entityType,
			    const sce::Xml::String *name)
{
	return 0;
}

void TtmlHandler::fatalError(void *userData, int errCode)
{
}

int TtmlReader::Parse(const char *text, SceSize size, bool isFinal)
{
	if (text == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (parser == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	sce::Xml::String str;
	str.buffer = text;
	str.size = size;
	int ret = parser->parse(&str, isFinal);
	if (ret >= 0)
		ret = 0;
	return ret;
}

/* the next piece of the sample, four bytes at most */
int TtmlReader::ReadChunk(const char **chunk, SceSize *size)
{
	if (chunk == NULL || size == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (buffer == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (offset >= sampleSize)
		return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;

	const char *next = buffer + offset;
	*size = sampleSize - offset;
	if (*size > 4)
		*size = 4;
	*chunk = next;
	offset += *size;
	return 0;
}

int TtmlReader::Reset()
{
	if (parser != NULL) {
		initParam.userData = NULL;
		initParam.allocator = &allocator;
		initializer.initialize(&initParam);
		if (parser->initialize(&initializer) != 0)
			return VIDEO_PROFILER_ERROR_FAILED;
		parser->setUserData(this);
		parser->setResolveEntity(true);
		parser->setSkipIgnorableWhiteSpace(false);
		parser->setDocumentHandler(&handler);
	}
	return 0;
}
