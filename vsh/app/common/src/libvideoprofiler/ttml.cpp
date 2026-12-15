/*
 * The SAX handler that builds cues out of TTML elements, and the timed-text reader.
 */
#include <std/string.h>
#include <allocator/heap_allocator.h>

#include "ttml.h"
#include "videoprofiler_byte_order.h"
#include "videoprofiler_ffl_callback.h"
#include "videoprofiler_path.h"
#include "videoprofiler_stream.h"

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

void SceVideoProfiler_4304709B(void)
{
}

/* opens the timed-text track of the .m4t file and works out its duration */
int TtmlReader::OpenTrack()
{
	error = 0;

	FflVuMp4Callbacks callbacks = {
		NULL,
		(FflVuMp4ReadFunction)VideoProfilerFileReadCacheRead,
		(FflVuMp4SyncFunction)VideoProfilerStreamSync,
		(FflVuMp4SeekFunction)VideoProfilerFileReadCacheSeek,
		(FflVuMp4TellFunction)VideoProfilerFileReadCacheTell,
		(FflVuMp4GetSizeFunction)VideoProfilerFileReadCacheGetSize,
		VideoProfilerFflMalloc,
		VideoProfilerFflFree,
		VideoProfilerFflStrncmp,
		VideoProfilerFflStrncpy,
		VideoProfilerFflMemcmp,
		VideoProfilerFflMemcpy,
		VideoProfilerFflMemmove,
		VideoProfilerFflMemset
	};
	if (library == NULL) {
		error = VideoProfilerConvertFflError(SceLibFflVuMp4_2DD28439(&callbacks, &library));
		if (error != 0)
			return error;
	}

	FflVuMp4ReaderParam param = { 0x20000, 0 };
	error = VideoProfilerConvertFflError(SceLibFflVuMp4_A10EBDA3(library, &param, &reader));
	if (error != 0)
		return error;

	SceInt64 size = 0;
	VideoProfilerFileReadCacheGetSize(file, &size);
	error = VideoProfilerConvertFflError(SceLibFflVuMp4_18AF7E91(reader, file, 0, size, &movie));
	if (error != 0)
		return error;

	FflVuMp4MovieInfo movieInfo;
	error = VideoProfilerConvertFflError(SceLibFflVuMp4_85737DF2(reader, movie, &movieInfo));
	if (error != 0)
		return error;

	error = VideoProfilerConvertFflError(
		SceLibFflVuMp4_C2067EA9(reader, file, 0, size, 1, &track));
	if (error != 0)
		return error;

	FflVuMp4TrackInfo trackInfo;
	error = VideoProfilerConvertFflError(SceLibFflVuMp4_8A7EE21B(reader, track, &trackInfo));
	if (error != 0)
		return error;

	FflVuMp4MediaInfo mediaInfo;
	error = VideoProfilerConvertFflError(SceLibFflVuMp4_BDE7E438(reader, track, 1, &mediaInfo));
	if (error != 0)
		return error;

	SceUInt32 scale = mediaInfo.timescale;
	timescale = scale;
	SceUInt64 total = 0;
	for (int entry = 1; entry <= mediaInfo.entryCount; entry++) {
		FflVuMp4TimeToSample timeToSample;

		error = VideoProfilerConvertFflError(
			SceLibFflVuMp4_8E4BE7AD(reader, track, 1, entry, &timeToSample));
		if (error != 0)
			break;
		total += timeToSample.duration;
	}
	duration = (SceUInt64)(90000.0 / (double)scale * (double)total);
	handler.document.duration = duration;
	return error;
}

/* opens path's .m4t timed-text file and starts parsing its track */
int TtmlReader::Initialize(const char *path)
{
	int ret = 0;
	VideoProfilerPath *videoPath = new (VideoProfilerGetHeap()) VideoProfilerPath(path);
	char *trackPath = NULL;

	if (videoPath != NULL) {
		int err = videoPath->MakePath(NULL, "m4t", &trackPath);

		if (err == 0) {
			if (buffer == NULL)
				buffer = (char *)_ZnajPN3paf6memory13HeapAllocatorE(0x8000, VideoProfilerGetHeap());
			if (buffer != NULL) {
				if (file == NULL)
					err = VideoProfilerCreateFileReadCache(trackPath, &file, 0x10000);
				if (err != 0)
					return VIDEO_PROFILER_ERROR_INTERNAL;

				initParam.userData = NULL;
				initParam.allocator = &allocator;
				initializer.initialize(&initParam);
				parser = new (VideoProfilerGetHeap()) sce::Xml::Sax::Parser;
				if (parser != NULL && parser->initialize(&initializer) == 0) {
					parser->setUserData(this);
					parser->setResolveEntity(true);
					parser->setSkipIgnorableWhiteSpace(false);
					parser->setDocumentHandler(&handler);
					ret = OpenTrack();
					if (ret == 0) {
						delete videoPath;
						if (trackPath != NULL)
							delete[] trackPath;
						return ret;
					}
				}
			}
		}
		delete videoPath;
	}
	if (trackPath != NULL) {
		delete[] trackPath;
		trackPath = NULL;
	}
	if (buffer != NULL) {
		delete[] buffer;
		buffer = NULL;
	}
	if (parser != NULL) {
		delete parser;
		parser = NULL;
	}
	return ret;
}

int TtmlReader::CloseTrack()
{
	if (track != NULL)
		SceLibFflVuMp4_C1C622EC(reader, track);
	if (movie != NULL)
		SceLibFflVuMp4_29BD5D63(reader, movie);
	if (reader != NULL) {
		SceLibFflVuMp4_3F40ABF3(reader);
		reader = NULL;
	}
	if (library != NULL) {
		SceLibFflVuMp4_81BE7CA2(library);
		library = NULL;
	}
	return 0;
}

int TtmlReader::Terminate()
{
	CloseTrack();
	VideoProfilerDestroyFileReadCache(file);
	file = NULL;
	if (parser != NULL) {
		delete parser;
		parser = NULL;
	}
	if (buffer != NULL) {
		delete[] buffer;
		buffer = NULL;
	}
	return 0;
}

/* the next sample read is the one at time (in 90 kHz) */
int TtmlReader::Seek(SceUInt64 time)
{
	offset = 0x8001;
	VideoProfilerConvertTimeScale(time, 90000, timescale, (SceInt64 *)&this->time);
	return 0;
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

/* reads the sample at time into buffer, flushing the parser first */
int TtmlReader::ReadSample()
{
	SceUInt64 sampleTime = time;
	SceUInt64 decodeTime = 0;
	SceInt64 readSize = 0;

	if (lastTime != 0 && lastTime <= sampleTime)
		return VIDEO_PROFILER_ERROR_INTERNAL;

	sce::Xml::String str;
	if (parser == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	str.buffer = " ";
	str.size = 1;
	parser->parse(&str, true);

	FflVuMp4Sample sample;
	int ret = VideoProfilerConvertFflError(SceLibFflVuMp4_BB5BDFF8(
		reader, track, sampleTime, 1, 1, &decodeTime, &sample));
	if (ret != 0) {
		lastTime = time;
		return ret;
	}
	time = decodeTime + sample.duration;
	if (sample.size >= 0x8000)
		return VIDEO_PROFILER_ERROR_TOO_LARGE;
	ret = VideoProfilerFileReadCacheSeek(file, sample.offset, VIDEO_PROFILER_SEEK_SET);
	if (ret != 0)
		return ret;
	if (VideoProfilerFileReadCacheRead(file, buffer, sample.size, &readSize) != 0)
		return VIDEO_PROFILER_ERROR_INTERNAL;
	offset = 0;
	sampleSize = readSize;
	return 0;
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

int TtmlReader::GetCue(TtmlCue *cue)
{
	if (file == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (error != 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (cue == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	cueReady = false;
	for (;;) {
		const char *chunk;
		SceSize size;

		while (ReadChunk(&chunk, &size) != 0) {
			int ret = ReadSample();
			if (ret != 0)
				return ret;
		}
		int ret = Parse(chunk, size, false);
		if (ret != 0)
			return ret;
		if (cueReady) {
			*cue = this->cue;
			return 0;
		}
	}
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
