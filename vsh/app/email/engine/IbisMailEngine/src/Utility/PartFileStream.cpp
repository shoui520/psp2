#include "PartFileStream.h"
#include "CharsetCodecBase.h"
#include "StringBase.h"
#include "UTF8Encoder.h"
#include "../IbisMailEngine/PRXMain.h"
#include <kernel/threadmgr.h>

extern "C" int sceFiosKernelOverlayResolveSync(SceUID pid, int resolveFlag, const char *inPath,
					       char *outPath, SceSize maxPath);

#define READ_BUFFER_SIZE 0x8000
#define READ_BUFFER_ALIGN 64
#define TEXT_BUFFER_SIZE 769
#define ENTITY_COUNT 9
#define ENTITY_MAX_LENGTH 16

#define SEARCH_MISMATCH 0
#define SEARCH_PARTIAL 1
#define SEARCH_MATCH 2
#define SEARCH_ERROR -1

struct HtmlEntity {
	char character[16];
	char name[16];
};

static const HtmlEntity s_htmlEntities[ENTITY_COUNT] = {
	{ "&", "&amp;" },
	{ "&", "&#38;" },
	{ "<", "&lt;" },
	{ "<", "&#60;" },
	{ ">", "&gt;" },
	{ ">", "&#62;" },
	{ "\"", "&quot;" },
	{ "\"", "&#34;" },
	{ "'", "&#39;" },
};

static inline const HtmlEntity *GetHtmlEntity(unsigned int index)
{
	if (index < ENTITY_COUNT)
		return &s_htmlEntities[index];
	return NULL;
}

PartFileStream::PartFileStream()
	: m_readBuffer(NULL)
	, m_textBuffer(NULL)
	, m_charsetId(0)
	, m_codec(NULL)
	, m_fd(-1)
	, m_fileSize(0)
	, m_position(0)
	, m_totalRead(0)
	, m_bufferPos(0)
	, m_bufferEnd(0)
	, m_unreadLength(0)
{
	email_memset(m_unreadBuffer, 0, sizeof(m_unreadBuffer));
	email_memset(m_keyword, 0, sizeof(m_keyword));
	email_memset(m_entity, 0, sizeof(m_entity));
	m_inTag = false;
	m_inEntity = false;
	m_entityLength = 0;
}

void PartFileStream::Close()
{
	if (m_readBuffer) {
		delete m_readBuffer;
		m_readBuffer = NULL;
	}
	if (m_textBuffer) {
		delete m_textBuffer;
		m_textBuffer = NULL;
	}
	if (m_codec) {
		delete m_codec;
		m_codec = NULL;
	}
}

PartFileStream::~PartFileStream()
{
	Close();
}

int PartFileStream::Reset()
{
	if (m_readBuffer)
		email_memset(m_readBuffer, 0, READ_BUFFER_SIZE);
	if (m_textBuffer)
		email_memset(m_textBuffer, 0, TEXT_BUFFER_SIZE);
	m_position = 0;
	m_totalRead = 0;
	m_bufferPos = 0;
	m_bufferEnd = 0;
	m_unreadLength = 0;
	email_memset(m_unreadBuffer, 0, sizeof(m_unreadBuffer));
	email_memset(m_entity, 0, sizeof(m_entity));
	m_inTag = false;
	m_inEntity = false;
	m_entityLength = 0;
	return 0;
}

int PartFileStream::Initialize()
{
	if (m_readBuffer) {
		delete m_readBuffer;
		m_readBuffer = NULL;
	}
	if (m_textBuffer) {
		delete m_textBuffer;
		m_textBuffer = NULL;
	}
	if (m_codec) {
		delete m_codec;
		m_codec = NULL;
	}
	m_readBuffer = static_cast<char *>(emailMemalign(READ_BUFFER_ALIGN, READ_BUFFER_SIZE));
	if (m_readBuffer == NULL)
		return 0x80106A04;
	m_textBuffer = static_cast<char *>(emailMalloc(TEXT_BUFFER_SIZE));
	if (m_textBuffer == NULL)
		return 0x80106A04;
	m_codec = new UTF8Encoder();
	if (m_codec == NULL)
		return 0x80106A04;
	return Reset();
}

void PartFileStream::SetCharset(int charsetId)
{
	m_charsetId = charsetId;
	if (m_codec)
		m_codec->SetSourceCharset(charsetId);
}

int PartFileStream::Open(const char *path)
{
	if (path == NULL)
		return 0x80106A03;
	SceIoStat stat;
	const char *allowedPrefixes[1] = { "ux0:/email/message/" };
	char resolved[256];
	email_memset(resolved, 0, sizeof(resolved));
	int ret;
	int pid = sceKernelGetProcessId();
	if (pid >= 0) {
		int res = sceFiosKernelOverlayResolveSync(pid, 0, path, resolved, sizeof(resolved) - 1);
		if (res >= 0) {
			StringBase *resolvedPath = new StringBase(resolved);
			bool allowed = false;
			for (unsigned int i = 0; i < 1; ++i) {
				if (resolvedPath->StartsWith(allowedPrefixes[i], 0)) {
					allowed = true;
					break;
				}
			}
			int check = allowed ? 0 : 0x80106A41;
			if (resolvedPath)
				delete resolvedPath;
			ret = check;
		} else {
			ret = res;
		}
	} else {
		ret = pid;
	}
	if (ret < 0)
		return ret;
	m_fd = sceIoOpen(path, SCE_O_RDONLY, 0);
	if (m_fd < 0)
		return m_fd;
	ret = sceIoGetstatByFd(m_fd, &stat);
	if (ret < 0)
		return ret;
	m_fileSize = static_cast<int>(stat.st_size);
	Reset();
	return ret;
}

int PartFileStream::CloseFile()
{
	if (m_fd != -1) {
		sceIoClose(m_fd);
		m_fd = -1;
	}
	return 0;
}

int PartFileStream::SetKeyword(const char *keyword, int length)
{
	email_memset(m_keyword, 0, sizeof(m_keyword));
	email_strncpy(m_keyword, keyword, length);
	return 0;
}

int PartFileStream::DecodeEntities(char *text, int length, int *pending)
{
	int result = length;
	*pending = 0;
	if (length == 0)
		return result;
	for (int i = 0; i < length; ++i) {
		char *next;
		if (m_inEntity) {
			if (*text == ';') {
				m_inEntity = false;
				m_entity[m_entityLength++] = *text;
				int index = 0;
				for (;;) {
					if (email_memcmp(m_entity, s_htmlEntities[index].name, m_entityLength) == 0) {
						char *start = text - (m_entityLength - 1);
						*start = GetHtmlEntity(index)->character[0];
						start[1] = '\0';
						next = start + 2;
						result = result - m_entityLength + 1;
						break;
					}
					if (++index >= ENTITY_COUNT) {
						next = text - m_entityLength + 2;
						email_memmove(text - (m_entityLength - 1), next, length - i - 1);
						result -= m_entityLength;
						break;
					}
				}
			} else {
				m_entity[m_entityLength++] = *text;
				next = text + 1;
				*pending = 1;
			}
		} else {
			next = text + 1;
			if (*text == '&') {
				m_inEntity = true;
				email_memset(m_entity, 0, sizeof(m_entity));
				m_entityLength = 0;
				m_entity[m_entityLength++] = *text;
				*pending = 1;
			}
		}
		text = next;
		if (m_entityLength > ENTITY_MAX_LENGTH) {
			m_inEntity = false;
			break;
		}
	}
	return result;
}

static inline int CompareKeyword(const char *keyword, const char *text, int length)
{
	if (length <= 0)
		return SEARCH_MISMATCH;
	int keywordLength = email_strlen(keyword);
	if (email_strncmp(keyword, text, length) != 0)
		return SEARCH_MISMATCH;
	if (keywordLength == length)
		return SEARCH_MATCH;
	return SEARCH_PARTIAL;
}

int PartFileStream::Search(int isHtml, int *result)
{
	*result = SEARCH_MISMATCH;
	char *text = m_textBuffer;
	int matched = 0;
	int space = TEXT_BUFFER_SIZE;
	int fileSize = m_fileSize;
	while (GetPosition() < fileSize) {
		if (space <= 0)
			return 0x80106A04;
		int length = m_codec->DecodeChunk(this, text, space);
		if (length < 0)
			return length;
		if (length == 0)
			return length;
		if (isHtml) {
			int remaining = length;
			if (length != 0) {
				char *p = text;
				for (int i = 0; i < length; ++i, ++p) {
					if (m_inTag) {
						if (*p == '>')
							m_inTag = false;
						email_memmove(p, p + 1, length - i - 1);
						--remaining;
					} else if (*p == '<') {
						m_inTag = true;
						email_memmove(p, p + 1, length - i - 1);
						--remaining;
					}
				}
			}
			int pending = 0;
			length = DecodeEntities(text, remaining, &pending);
			matched += length;
			if (pending == 1) {
				text += length;
				space -= length;
				continue;
			}
		} else {
			if (length != 0) {
				int remaining = length;
				char *p = text;
				for (int i = 0; i < length; ++i, ++p) {
					if (*p == '\r' || *p == '\n') {
						email_memmove(p, p + 1, length - i - 1);
						--remaining;
					}
				}
				length = remaining;
			}
			matched += length;
		}
		int state = CompareKeyword(m_keyword, m_textBuffer, matched);
		*result = state;
		if (state == SEARCH_ERROR)
			return 0x80106A01;
		if (state == SEARCH_MISMATCH) {
			text = m_textBuffer;
			space = TEXT_BUFFER_SIZE;
			email_memset(text, 0, TEXT_BUFFER_SIZE);
			matched = 0;
		} else if (state == SEARCH_PARTIAL) {
			text += length;
			space -= length;
		} else if (state == SEARCH_MATCH) {
			break;
		}
	}
	return 0;
}

int PartFileStream::Fill()
{
	if (m_bufferPos != m_bufferEnd)
		return 0;
	m_bufferPos = 0;
	m_bufferEnd = 0;
	email_memset(m_readBuffer, 0, READ_BUFFER_SIZE);
	char *dst = m_readBuffer;
	int size = READ_BUFFER_SIZE;
	if (m_unreadLength) {
		email_memcpy(dst, m_unreadBuffer, m_unreadLength);
		m_bufferEnd += m_unreadLength;
		dst += m_unreadLength;
		size -= m_unreadLength;
		m_unreadLength = 0;
		email_memset(m_unreadBuffer, 0, sizeof(m_unreadBuffer));
	}
	int ret = sceIoRead(m_fd, dst, size);
	if (ret < 0)
		return ret;
	m_bufferEnd += ret;
	m_totalRead += ret;
	return 0;
}

int PartFileStream::Read(char *buffer, int offset, int length)
{
	if (buffer == NULL)
		return 0;
	int remaining = length - offset;
	int total = 0;
	char *dst = buffer + offset;
	while (remaining > 0) {
		if (m_bufferPos == m_bufferEnd) {
			int ret = Fill();
			if (ret != 0)
				return ret;
			if (m_bufferPos == m_bufferEnd)
				break;
		}
		if (m_bufferPos > m_bufferEnd)
			return 0x80106A01;
		int count = remaining;
		int available = m_bufferEnd - m_bufferPos;
		if (available <= count)
			count = available;
		email_memcpy(dst + total, m_readBuffer + m_bufferPos, count);
		m_bufferPos += count;
		remaining -= count;
		total += count;
	}
	m_position += total;
	return total;
}

int PartFileStream::Read()
{
	return -1;
}

void PartFileStream::Unread(int count)
{
	int pos = m_bufferPos - count;
	if (m_bufferPos == m_bufferEnd) {
		m_unreadLength = count;
		if (pos < 0)
			pos = 0;
		email_memset(m_unreadBuffer, 0, sizeof(m_unreadBuffer));
		email_memcpy(m_unreadBuffer, m_readBuffer + pos, count);
	} else {
		m_bufferPos = pos;
		if (m_bufferPos < 0)
			m_bufferPos = 0;
	}
	m_position -= count;
}
