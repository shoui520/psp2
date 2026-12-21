/*
 * nptrophy_sfm_stripper.cpp: strips leading XML comments and extracts
 * <!--Sce-Np-Trophy-Signature: ...--> from TROPCONF.SFM / TROP_XX.SFM streams
 * (0x812EC5CC..0x812ECBBB).
 */
#include "nptrophy_sfm.h"

extern int npTrophyHexDigitValue(char ch);

TrophySfmSignatureStripper::TrophySfmSignatureStripper()
	: m_source(0),
	  m_state(STRIP_STATE_HEADER),
	  m_buffer(0),
	  m_bufferCapacity(0),
	  m_bufferLength(0),
	  m_signature(0)
{
}

TrophySfmSignatureStripper::~TrophySfmSignatureStripper()
{
	if (m_signature != 0) {
		npTrophyHeapFree(m_signature);
		m_signature = 0;
	}
	if (m_buffer != 0) {
		npTrophyHeapFree(m_buffer);
	}
}

int TrophySfmSignatureStripper::Init(TrophyInputStream *source)
{
	m_buffer = static_cast<char *>(npTrophyHeapAlloc(0x200u));
	if (m_buffer == 0)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;
	m_source = source;
	m_bufferCapacity = 0x200u;
	m_bufferLength = 0;
	m_headerSize = 0;
	m_state = STRIP_STATE_HEADER;
	return 0;
}

int TrophySfmSignatureStripper::Term()
{
	if (m_source == 0)
		return NP_TROPHY_ERR_STREAM_NOT_INIT;
	if (m_buffer != 0) {
		npTrophyHeapFree(m_buffer);
		m_buffer = 0;
	}
	m_bufferCapacity = 0;
	m_bufferLength = 0;
	m_source = 0;
	m_state = STRIP_STATE_HEADER;
	return 0;
}

int TrophySfmSignatureStripper::ParseSignatureHex(const char *hexText, SceSize availLen,
						  SceSize *outConsumed)
{
	if (m_signature != 0)
		return NP_TROPHY_ERR_BROKEN_CONF;
	if (availLen == 0)
		return NP_TROPHY_ERR_BROKEN_CONF;

	const char *p = hexText;
	SceSize len = 0;
	while (len < availLen) {
		char ch = *p;
		if (ch == ' ' || ch == '-')
			break;
		len++;
		p++;
	}
	if (len != 320u)
		return NP_TROPHY_ERR_BROKEN_CONF;

	TrophySfmSignature *sig = 0;
	if (npTrophyHexDigitValue(*hexText) >= 0) {
		sig = static_cast<TrophySfmSignature *>(npTrophyHeapAlloc(sizeof(TrophySfmSignature)));
		if (sig == 0)
			return NP_TROPHY_ERR_OUT_OF_MEMORY;

		sceClibMemset(sig, 0, sizeof(TrophySfmSignature));
		const char *src = hexText;
		for (int i = 0; i < 160; i++) {
			int hi = npTrophyHexDigitValue(src[0]);
			if (hi < 0) {
				npTrophyHeapFree(sig);
				return NP_TROPHY_ERR_BROKEN_CONF;
			}
			sig->bytes[i] = static_cast<uint8_t>(hi << 4);
			int lo = npTrophyHexDigitValue(src[1]);
			if (lo < 0) {
				npTrophyHeapFree(sig);
				return NP_TROPHY_ERR_BROKEN_CONF;
			}
			sig->bytes[i] |= static_cast<uint8_t>(lo);
			src += 2;
		}
		sig->length = 160u;
	}

	*outConsumed = len;
	m_signature = sig;
	return 0;
}

int TrophySfmSignatureStripper::ConsumeLeadingComment(const char *buf, SceSize availLen,
						      SceSize *outConsumed, int *outDone)
{
	*outDone = 0;
	if (availLen < 4u) {
		*outConsumed = 0;
		*outDone = 0;
		return 0;
	}
	if (sceClibStrncmp(buf, "<!--", 4u) != 0) {
		*outConsumed = 0;
		*outDone = 1;
		return 0;
	}

	const char *nl = buf;
	SceSize idx = 0;
	while (idx < availLen) {
		if (*nl == '\n')
			break;
		idx++;
		nl++;
	}
	if (idx >= availLen) {
		*outConsumed = 0;
		*outDone = 0;
		return 0;
	}

	SceSize consumed = 0;
	if (sceClibStrncmp(buf, "<!--Sce-Np-Trophy-Signature: ", 29u) == 0) {
		const char *hexStart = buf + 29;
		SceSize hexConsumed = 0;
		int ret = ParseSignatureHex(hexStart, availLen - 29u, &hexConsumed);
		if (ret < 0)
			return ret;
		if (sceClibStrncmp(hexStart + hexConsumed, "-->\n", 4u) != 0)
			return NP_TROPHY_ERR_BROKEN_CONF;
		consumed = hexConsumed + 33u;
	} else {
		const char *p = buf;
		while (consumed < availLen) {
			char ch = *++p;
			SceSize prev = consumed;
			consumed++;
			if (ch == '\n') {
				consumed = prev + 2u;
				break;
			}
		}
	}

	*outConsumed = consumed;
	return 0;
}

int TrophySfmSignatureStripper::ReadAndStripHeader(TrophyHandle *handle)
{
	int done = 0;
	for (;;) {
		SceSize freeSpace = m_bufferCapacity - m_bufferLength;
		if (freeSpace == 0)
			return NP_TROPHY_ERR_BROKEN_CONF;

		SceSize bytesRead = 0;
		int ret = m_source->Read(handle, m_buffer + m_bufferLength, freeSpace, &bytesRead);
		if (ret < 0)
			return ret;

		m_bufferLength += bytesRead;
		SceSize offset = 0;
		for (;;) {
			SceSize consumed = 0;
			ret = ConsumeLeadingComment(m_buffer + offset, m_bufferLength - offset,
						    &consumed, &done);
			if (ret < 0)
				return ret;
			offset += consumed;
			if (consumed == 0 || done != 0)
				break;
		}

		if (m_bufferLength > offset) {
			SceSize rem = m_bufferLength - offset;
			sceClibMemmove(m_buffer, m_buffer + offset, rem);
			m_bufferLength = rem;
			sceClibMemset(m_buffer + rem, 0, m_bufferCapacity - rem);
		} else {
			sceClibMemset(m_buffer, 0, m_bufferLength);
			m_bufferLength = 0;
		}
		m_headerSize += offset;
		if (done != 0)
			return 0;
	}
}

int TrophySfmSignatureStripper::ReadBodyChunk(TrophyHandle *handle, void *outBuf, SceSize size,
					      SceSize *outRead)
{
	SceSize got = 0;
	if (m_bufferLength != 0) {
		got = (size > m_bufferLength) ? m_bufferLength : size;
		sceClibMemcpy_safe(outBuf, m_buffer, got);
		if (m_bufferLength > got) {
			SceSize rem = m_bufferLength - got;
			sceClibMemmove(m_buffer, m_buffer + got, rem);
			m_bufferLength = rem;
			sceClibMemset(m_buffer + rem, 0, m_bufferCapacity - rem);
		} else {
			sceClibMemset(m_buffer, 0, m_bufferLength);
			m_bufferLength = 0;
		}
	} else {
		int ret = m_source->Read(handle, outBuf, size, &got);
		if (ret < 0)
			return ret;
	}
	*outRead = got;
	return 0;
}

int TrophySfmSignatureStripper::StripHeader(TrophyHandle *handle)
{
	if (m_source == 0)
		return NP_TROPHY_ERR_GENERIC;

	for (;;) {
		int ret;
		switch (m_state) {
		case STRIP_STATE_HEADER:
			ret = ReadAndStripHeader(handle);
			if (ret < 0) {
				m_state = STRIP_STATE_ERROR;
				return ret;
			}
			m_state = STRIP_STATE_BODY;
			break;
		case STRIP_STATE_BODY:
		case STRIP_STATE_EOF:
			return 0;
		default:
			m_state = STRIP_STATE_ERROR;
			return NP_TROPHY_ERR_GENERIC;
		}
	}
}

int TrophySfmSignatureStripper::Read(TrophyHandle *handle, void *outBuf, SceSize size,
				     SceSize *outRead)
{
	if (m_source == 0)
		return NP_TROPHY_ERR_GENERIC;

	for (;;) {
		int ret;
		switch (m_state) {
		case STRIP_STATE_HEADER:
			ret = ReadAndStripHeader(handle);
			if (ret < 0) {
				m_state = STRIP_STATE_ERROR;
				return ret;
			}
			m_state = STRIP_STATE_BODY;
			break;
		case STRIP_STATE_BODY:
			ret = ReadBodyChunk(handle, outBuf, size, outRead);
			if (ret < 0) {
				m_state = STRIP_STATE_ERROR;
				return ret;
			}
			if (*outRead == 0)
				m_state = STRIP_STATE_EOF;
			return 0;
		case STRIP_STATE_EOF:
			*outRead = 0;
			return 0;
		default:
			m_state = STRIP_STATE_ERROR;
			return NP_TROPHY_ERR_GENERIC;
		}
	}
}

int TrophySfmSignatureStripper::GetSignature(TrophySfmSignature *outSig, bool *outHasSig) const
{
	if (m_source == 0)
		return NP_TROPHY_ERR_GENERIC;
	if (m_state != STRIP_STATE_BODY && m_state != STRIP_STATE_EOF)
		return NP_TROPHY_ERR_GENERIC;

	if (m_signature != 0) {
		sceClibMemcpy_safe(outSig, m_signature, sizeof(TrophySfmSignature));
		*outHasSig = true;
	} else {
		sceClibMemset(outSig, 0, sizeof(TrophySfmSignature));
		*outHasSig = false;
	}
	return 0;
}

int TrophySfmSignatureStripper::GetStrippedHeaderSize(SceSize *outSize) const
{
	if (m_source == 0)
		return NP_TROPHY_ERR_GENERIC;
	if (m_state != STRIP_STATE_BODY && m_state != STRIP_STATE_EOF)
		return NP_TROPHY_ERR_GENERIC;

	*outSize = m_headerSize;
	return 0;
}
