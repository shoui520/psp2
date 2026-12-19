#pragma once

#include "InputStream.h"
#include <kernel/iofilemgr.h>

class CharsetCodecBase;

class PartFileStream : public IbisPushbackInputStream {
public:
	PartFileStream();
	virtual ~PartFileStream();

	virtual int Read(char *buffer, int offset, int length);
	virtual int Read();
	virtual void Close();
	virtual int GetPosition() { return m_position; }
	virtual int ReadFiltered(char *buffer, int offset, int length) { return -1; }
	virtual void Unread(int count);

	int Initialize();
	int Reset();
	void SetCharset(int charsetId);
	int Open(const char *path);
	int CloseFile();
	int SetKeyword(const char *keyword, int length);
	int Search(int isHtml, int *result);

private:
	int DecodeEntities(char *text, int length, int *pending);
	int Fill();

	char *m_readBuffer;
	char *m_textBuffer;
	int m_charsetId;
	CharsetCodecBase *m_codec;
	char m_unreadBuffer[16];
	char m_keyword[769];
	char m_entity[17];
	SceUID m_fd;
	int m_fileSize;
	int m_position;
	int m_totalRead;
	int m_bufferPos;
	int m_bufferEnd;
	int m_unreadLength;
	bool m_inTag;
	bool m_inEntity;
	int m_entityLength;
};
