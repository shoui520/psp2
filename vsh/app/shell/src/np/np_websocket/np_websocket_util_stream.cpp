/*
 * np_websocket_util_stream.cpp: WebSocket RFC 6455 frame parser & receive stream
 * (3.650.011-CEX: 0x813FD54E..0x813FE2A8, compiled at -O0).
 * Sony path: vsh/app/common/src/np/np_websocket/util/np_websocket_util_stream.cpp
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>

#include "np_websocket_internal.h"

#define NP_WS_ERROR_PROTOCOL_ERROR	(-2141871863)	/* 0x8055A109 */
#define NP_WS_STATUS_NEED_MORE_DATA	1

#define NP_WS_OPCODE_CONTINUATION	0
#define NP_WS_OPCODE_TEXT		1
#define NP_WS_OPCODE_BINARY		2
#define NP_WS_OPCODE_CLOSE		8
#define NP_WS_OPCODE_PING		9
#define NP_WS_OPCODE_PONG		10
#define NP_WS_OPCODE_INVALID		17

#define NP_WS_CTRL_BODY_MAX		125

#if defined(FW_TYPE_CEX)
#define NP_WS_BUILD_ID "J01509657"
#else
#define NP_WS_BUILD_ID "J01509658"
#endif

static const char kStreamSrcPath[] =
	"W:\\Build\\" NP_WS_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_websocket\\util\\np_websocket_util_stream.cpp";

int WsRecvStream::IsControlOpcode(int opcode)
{
	return opcode >= 8;
}

/* 0x813FD54E */
int WsRecvStream::Append(const void *src, SceSize len)
{
	int ret = 0;
	unsigned char *dst = NULL;

	if (len == 0)
		return NP_WS_ERROR_INVALID_STATE;
	if (m_writeIndex + len > m_bufSize)
		return NP_WS_ERROR_OUT_OF_MEMORY;

	dst = m_buf + m_writeIndex;
	sceClibMemcpy_safe(dst, src, len);
	m_writeIndex += len;
	if (len != 0)
		m_hasData = 1;
	return ret;
}

/* 0x813FD5C2 */
void WsRecvStream::CompactBuffer()
{
	if (m_readIndex > m_writeIndex) {
		int p = sceClibPrintf("Assertion in %s(%s:%d): %s(%s)\n",
				      "CompactBuffer", kStreamSrcPath, 223,
				      "ASSERT", "m_readIndex <= m_writeIndex");
		SceNpCommonPs4_F50BD96A(p);
	}
	SceSize remaining = m_writeIndex - m_readIndex;
	sceClibMemmove(m_buf, m_buf + m_readIndex, remaining);
	m_readIndex = 0;
	m_writeIndex = remaining;
}

/* 0x813FD8E0 */
int WsRecvStream::HasData() const
{
	return m_hasData;
}

/* 0x813FD8EE */
int WsRecvStream::UnmaskCopy(unsigned char *dst, const unsigned char *src, SceSize len,
			     unsigned int maskKey)
{
	int ret = 0;
	unsigned char keyBytes[4];
	sceClibMemcpy_safe(keyBytes, &maskKey, 4);
	for (SceSize i = 0; i < len; ++i)
		dst[i] = static_cast<unsigned char>(src[i] ^ keyBytes[static_cast<int>(i) % 4]);
	return ret;
}

/* 0x813FD982 */
void WsRecvStream::RemoveFrame(const WsParsedFrame *frame)
{
	if (frame->start > frame->end) {
		int p = sceClibPrintf("Assertion in %s(%s:%d): %s(%s)\n",
				      "removeFromBuffer", kStreamSrcPath, 237,
				      "ASSERT", "frame.start <= frame.end");
		SceNpCommonPs4_F50BD96A(p);
	}
	if (frame->end > m_buf + m_writeIndex) {
		int p = sceClibPrintf("Assertion in %s(%s:%d): %s(%s)\n",
				      "removeFromBuffer", kStreamSrcPath, 238,
				      "ASSERT", "frame.end <= m_pBuffer + m_writeIndex");
		SceNpCommonPs4_F50BD96A(p);
	}

	SceSize startOff = static_cast<SceSize>(frame->start - m_buf);
	SceSize endOff = static_cast<SceSize>(frame->end - m_buf);
	SceSize frameLen = endOff - startOff;
	SceSize tailLen = m_writeIndex - endOff;
	sceClibMemmove(const_cast<unsigned char *>(frame->start), frame->end, tailLen);

	if (m_readIndex >= startOff) {
		if (m_readIndex < endOff)
			m_readIndex = static_cast<SceSize>(frame->start - m_buf);
		else
			m_readIndex -= frameLen;
	}
	m_writeIndex -= frameLen;
}

/* 0x813FDD86 */
int WsRecvStream::ParseFin(const unsigned char *buf, SceSize totalLen,
			   SceSize offset, int *outFin)
{
	const unsigned char *p = buf + offset;
	if (offset + 1 > totalLen)
		return NP_WS_STATUS_NEED_MORE_DATA;
	int fin = 0;
	if ((*p & 0x80) != 0)
		fin = 1;
	*outFin = fin;
	return 0;
}

/* 0x813FDDD8 */
int WsRecvStream::ParseRsv(const unsigned char *buf, SceSize totalLen,
			   SceSize offset, unsigned char *outRsv1,
			   unsigned char *outRsv2, unsigned char *outRsv3)
{
	const unsigned char *p = buf + offset;
	if (offset + 1 > totalLen)
		return NP_WS_STATUS_NEED_MORE_DATA;
	*outRsv1 = ((*p & 0x40) != 0) ? 1 : 0;
	*outRsv2 = ((*p & 0x20) != 0) ? 1 : 0;
	*outRsv3 = ((*p & 0x10) != 0) ? 1 : 0;
	return 0;
}

/* 0x813FDE6E */
int WsRecvStream::ParseOpcode(const unsigned char *buf, SceSize totalLen,
			      SceSize offset, int *outOpcode)
{
	const unsigned char *p = buf + offset;
	if (offset + 1 > totalLen)
		return NP_WS_STATUS_NEED_MORE_DATA;
	*outOpcode = *p & 0x0F;
	return 0;
}

/* 0x813FDEB0 */
int WsRecvStream::ParseMaskFlag(const unsigned char *buf, SceSize totalLen,
				SceSize offset, int *outMasked)
{
	const unsigned char *p = buf + offset;
	if (offset + 2 > totalLen)
		return NP_WS_STATUS_NEED_MORE_DATA;
	int masked = 0;
	if ((p[1] & 0x80) != 0)
		masked = 1;
	*outMasked = masked;
	return 0;
}

/* 0x813FDF02 */
int WsRecvStream::ParsePayloadLen(const unsigned char *buf, SceSize totalLen,
				  SceSize offset, unsigned long long *outPayloadLen,
				  int *outLenCode)
{
	const unsigned char *p = buf + offset;
	SceSize fieldOffset = 1;
	SceSize fieldSize = 1;

	if (offset + fieldOffset + fieldSize > totalLen)
		return NP_WS_STATUS_NEED_MORE_DATA;

	int lenCode = p[fieldOffset] & 0x7F;
	if (outLenCode != NULL)
		*outLenCode = lenCode;

	if (lenCode < 125) {
		*outPayloadLen = static_cast<unsigned long long>(lenCode);
	} else if (lenCode == 126) {
		fieldOffset += 1;
		fieldSize = 2;
		if (offset + fieldOffset + fieldSize > totalLen)
			return NP_WS_STATUS_NEED_MORE_DATA;
		unsigned short len16 = 0;
		sceClibMemcpy_safe(&len16, p + fieldOffset, fieldSize);
		typedef unsigned short (*NtohsFn)(WsNet *, unsigned short);
		void **vtbl = *reinterpret_cast<void ***>(m_net);
		len16 = reinterpret_cast<NtohsFn>(vtbl[0x6C / 4])(m_net, len16);
		*outPayloadLen = static_cast<unsigned long long>(len16);
	} else if (lenCode == 127) {
		fieldOffset += 1;
		fieldSize = 8;
		if (offset + fieldOffset + fieldSize > totalLen)
			return NP_WS_STATUS_NEED_MORE_DATA;
		unsigned long long len64 = 0;
		sceClibMemcpy_safe(&len64, p + fieldOffset, fieldSize);
		typedef unsigned long long (*NtohllFn)(WsNet *, unsigned long long);
		void **vtbl = *reinterpret_cast<void ***>(m_net);
		len64 = reinterpret_cast<NtohllFn>(vtbl[0x64 / 4])(m_net, len64);
		*outPayloadLen = len64;
	}
	return 0;
}

/* 0x813FE08A */
int WsRecvStream::ParseMaskKey(const unsigned char *buf, SceSize totalLen,
			       SceSize offset, unsigned long long payloadLen,
			       int lenCode, unsigned int *outMaskKey)
{
	(void)payloadLen;
	const unsigned char *p = buf + offset;
	SceSize hdrOffset = 2;

	if (lenCode == 126)
		hdrOffset += 2;
	else if (lenCode == 127)
		hdrOffset += 8;

	if (offset + hdrOffset + 4 > totalLen)
		return NP_WS_STATUS_NEED_MORE_DATA;
	sceClibMemcpy_safe(outMaskKey, p + hdrOffset, 4);
	return 0;
}

/* 0x813FE196 */
int WsRecvStream::SkipOneFrame(SceSize offset, SceSize *outNextOffset,
			       const unsigned char *buf, SceSize totalLen)
{
	unsigned long long payloadLen = 0;
	int lenCode = 0;
	int masked = 0;
	SceSize headerSize = 0;

	int ret = ParsePayloadLen(buf, totalLen, offset, &payloadLen, &lenCode);
	if (ret < 0 || ret == NP_WS_STATUS_NEED_MORE_DATA)
		return ret;

	ret = ParseMaskFlag(buf, totalLen, offset, &masked);
	if (ret < 0 || ret == NP_WS_STATUS_NEED_MORE_DATA)
		return ret;

	headerSize += 2;
	if (lenCode == 126)
		headerSize += 2;
	else if (lenCode == 127)
		headerSize += 8;
	if (masked != 0)
		headerSize += 4;

	unsigned long long totalFrameSize =
		static_cast<unsigned long long>(headerSize) + payloadLen;
	*outNextOffset = offset + static_cast<SceSize>(totalFrameSize);
	return ret;
}

/* 0x813FE114 */
int WsRecvStream::SeekFrameIndex(int frameIndex, const unsigned char *buf,
				 SceSize totalLen, SceSize *outOffset)
{
	int ret = 0;
	if (frameIndex == 0) {
		*outOffset = 0;
		return 0;
	}
	for (int i = 0; i < frameIndex; ++i) {
		SceSize curOffset = *outOffset;
		ret = SkipOneFrame(curOffset, outOffset, buf, totalLen);
		if (ret < 0 || ret == NP_WS_STATUS_NEED_MORE_DATA)
			break;
	}
	return ret;
}

/* 0x813FDAA8 */
int WsRecvStream::ParseFrame(int frameIndex, const unsigned char *buf,
			     SceSize totalLen, WsParsedFrame *outFrame)
{
	SceSize frameOffset = 0;
	int fin = 0;
	int opcode = NP_WS_OPCODE_INVALID;
	unsigned char rsv1 = 0;
	unsigned char rsv2 = 0;
	unsigned char rsv3 = 0;
	int masked = 0;
	unsigned long long payloadLen = 0;
	int lenCode = 0;
	unsigned int maskKey = 0;
	SceSize headerSize = 0;

	int ret = SeekFrameIndex(frameIndex, buf, totalLen, &frameOffset);
	if (ret < 0)
		return ret;
	if (ret == NP_WS_STATUS_NEED_MORE_DATA)
		return NP_WS_STATUS_NEED_MORE_DATA;

	ret = ParseFin(buf, totalLen, frameOffset, &fin);
	if (ret < 0)
		return ret;
	if (ret == NP_WS_STATUS_NEED_MORE_DATA)
		return NP_WS_STATUS_NEED_MORE_DATA;

	ret = ParseRsv(buf, totalLen, frameOffset, &rsv1, &rsv2, &rsv3);
	if (ret < 0)
		return ret;
	if (ret == NP_WS_STATUS_NEED_MORE_DATA)
		return NP_WS_STATUS_NEED_MORE_DATA;

	ret = ParseOpcode(buf, totalLen, frameOffset, &opcode);
	if (ret < 0)
		return ret;
	if (ret == NP_WS_STATUS_NEED_MORE_DATA)
		return NP_WS_STATUS_NEED_MORE_DATA;

	if (IsControlOpcode(opcode) && fin == 0)
		return NP_WS_ERROR_PROTOCOL_ERROR;

	ret = ParseMaskFlag(buf, totalLen, frameOffset, &masked);
	if (ret < 0)
		return ret;
	if (ret == NP_WS_STATUS_NEED_MORE_DATA)
		return NP_WS_STATUS_NEED_MORE_DATA;

	ret = ParsePayloadLen(buf, totalLen, frameOffset, &payloadLen, &lenCode);
	if (ret < 0)
		return ret;
	if (ret == NP_WS_STATUS_NEED_MORE_DATA)
		return NP_WS_STATUS_NEED_MORE_DATA;

	if (IsControlOpcode(opcode) && lenCode > NP_WS_CTRL_BODY_MAX)
		return NP_WS_ERROR_PROTOCOL_ERROR;

	headerSize = 2;
	if (lenCode == 126)
		headerSize += 2;
	else if (lenCode == 127)
		headerSize += 8;
	if (masked != 0)
		headerSize += 4;

	if (static_cast<unsigned long long>(frameOffset + headerSize) + payloadLen >
	    static_cast<unsigned long long>(totalLen)) {
		return NP_WS_STATUS_NEED_MORE_DATA;
	}

	if (masked != 0) {
		ret = ParseMaskKey(buf, totalLen, frameOffset, payloadLen,
				   lenCode, &maskKey);
		if (ret < 0)
			return ret;
		if (ret == NP_WS_STATUS_NEED_MORE_DATA)
			return NP_WS_STATUS_NEED_MORE_DATA;
	}

	outFrame->opcode = opcode;
	outFrame->fin = fin;
	outFrame->masked = masked;
	outFrame->maskKey = maskKey;
	outFrame->payloadLen = static_cast<SceSize>(payloadLen);
	outFrame->start = buf + frameOffset;
	outFrame->payload = buf + frameOffset + headerSize;
	outFrame->end = buf + frameOffset + headerSize + static_cast<SceSize>(payloadLen);
	return 0;
}

/* 0x813FD644 */
int WsRecvStream::GetMessage(SceSize outBufCap, unsigned char *outBuf,
			     int *outOpcode, SceSize *outLen, int *outIsCtrl,
			     WsCtrlFrame *outCtrlFrame)
{
	int ret = 0;
	SceSize remaining = outBufCap;
	unsigned char *dst = outBuf;
	int frameIndex = 0;
	WsParsedFrame frame;

	if (m_readIndex != 0) {
		int p = sceClibPrintf("Assertion in %s(%s:%d): %s(%s)\n",
				      "GetMessage", kStreamSrcPath, 271,
				      "ASSERT", "m_readIndex == 0");
		SceNpCommonPs4_F50BD96A(p);
	}

	*outLen = 0;
	*outOpcode = 0;
	*outIsCtrl = 0;

	for (;;) {
		ret = ParseFrame(frameIndex, m_buf, m_writeIndex, &frame);
		if (ret < 0)
			return ret;
		if (ret == NP_WS_STATUS_NEED_MORE_DATA) {
			m_hasData = 0;
			return NP_WS_STATUS_NEED_MORE_DATA;
		}

		switch (frame.opcode) {
		case NP_WS_OPCODE_CONTINUATION:
		case NP_WS_OPCODE_TEXT:
		case NP_WS_OPCODE_BINARY:
			if (remaining < frame.payloadLen)
				return NP_WS_ERROR_OUT_OF_MEMORY;
			if (frame.masked != 0)
				UnmaskCopy(dst, frame.payload, frame.payloadLen, frame.maskKey);
			else
				sceClibMemcpy_safe(dst, frame.payload, frame.payloadLen);
			dst += frame.payloadLen;
			remaining -= frame.payloadLen;
			if (frame.opcode == NP_WS_OPCODE_TEXT)
				*outOpcode = NP_WS_OPCODE_TEXT;
			else if (frame.opcode == NP_WS_OPCODE_BINARY)
				*outOpcode = NP_WS_OPCODE_BINARY;
			if (frame.fin == 0) {
				++frameIndex;
				continue;
			}
			*outLen = outBufCap - remaining;
			if (*outOpcode == NP_WS_OPCODE_TEXT && remaining != 0)
				outBuf[*outLen] = '\0';
			m_readIndex = static_cast<SceSize>(frame.end - m_buf);
			CompactBuffer();
			if (m_writeIndex == 0)
				m_hasData = 0;
			return 0;

		case NP_WS_OPCODE_CLOSE:
		case NP_WS_OPCODE_PING:
		case NP_WS_OPCODE_PONG:
			if (frame.payloadLen > NP_WS_CTRL_BODY_MAX) {
				int p = sceClibPrintf("Assertion in %s(%s:%d): %s(%s)\n",
						      "GetMessage", kStreamSrcPath, 329,
						      "ASSERT",
						      "sizeof(pCtrlFrame->body) >= frame.payloadLen");
				SceNpCommonPs4_F50BD96A(p);
			}
			*outIsCtrl = 1;
			outCtrlFrame->opcode = frame.opcode;
			outCtrlFrame->len = (frame.payloadLen <= NP_WS_CTRL_BODY_MAX)
						? frame.payloadLen
						: NP_WS_CTRL_BODY_MAX;
			sceClibMemcpy_safe(outCtrlFrame->body, frame.payload, outCtrlFrame->len);
			*outLen = 0;
			RemoveFrame(&frame);
			return 0;

		default:
			return NP_WS_ERROR_PROTOCOL_ERROR;
		}
	}
}
