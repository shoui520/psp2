#include "StaticAudioHeader.h"
#include "GaikaiLog.h"
#include <string.h>

static GaikaiLog *s_cipherLog = GaikaiLog::getLogger(0xE);
static uint8_t s_staticAudioHeader[4] = { 0, 0, 0, 0 };

StaticAudioHeader::StaticAudioHeader()
	: m_data(0)
	, m_size(0)
{
}

StaticAudioHeader::~StaticAudioHeader()
{
}

bool StaticAudioHeader::init()
{
	m_data = s_staticAudioHeader;
	m_size = sizeof(s_staticAudioHeader);
	return true;
}

const uint8_t *StaticAudioHeader::getData() const
{
	return m_data;
}

size_t StaticAudioHeader::getSize() const
{
	return m_size;
}

bool StaticAudioHeader::encrypt(const void *inData, size_t size, void *outData)
{
	memcpy(outData, inData, size);
	return true;
}
