/*
 * SceStoreCheckoutPlugin: lightweight XML tokenizer and Activity IPC helper
 * (0x810312D4..0x81031E38).
 */
#define PAF_ALLOCATOR_NOINLINE_CTOR_DTOR
#define PAF_STRING_CTOR_PTR_LEN_ALLOC
#define PAF_STRING_NOINLINE_EQ_STR
#include "checkout_xml.h"

#include <std/stdlib.h>
#include <std/string.h>
#include <ipmi/client.h>

extern "C" {
int sce_paf_look_ctype_table(int c);
IPMI::Client *SceShellSvc_B31E7F1C(void);
}

static char s_emptyBuffer[4] = { 0 };
static const char s_emptyStr[] = "";
static const char *s_cdataStart = "<![CDATA[";
static const char *s_cdataEnd = "]]>";

CheckoutXmlReader::CheckoutXmlReader()
{
	m_inCdata = false;
	m_inTag = false;
	m_allowEofTag = false;
	m_heapContext = NULL;
	m_buffer = s_emptyBuffer;
	m_bufferLen = 0;
	m_bufferCap = 0;
	m_minBufferCap = 0;
	m_cursor = s_emptyStr;
	m_attrCursor = s_emptyStr;
	m_xmlStart = s_emptyStr;
	m_tokenType = CHECKOUT_XML_TOKEN_NONE;
	m_tagName = s_emptyStr;
	m_tagNameLen = 0;
	m_text = s_emptyStr;
	m_textLen = 0;
	m_attrArea = s_emptyStr;
	m_attrAreaLen = 0;
	m_attrName = s_emptyStr;
	m_attrNameLen = 0;
	m_attrValue = s_emptyStr;
	m_attrValueLen = 0;
	m_cdataLen = 0;
	m_cdata = s_emptyStr;
}

#ifdef CHECKOUT_XML_NOINLINE_RESET_BUFFER
__attribute__((noinline))
#endif
bool CheckoutXmlReader::ReserveBuffer(size_t size)
{
	size_t allocSize = size;
	if (size != 0 && size > m_bufferCap) {
		if (size < m_minBufferCap)
			allocSize = m_minBufferCap;
		char *newBuf = static_cast<char *>(Alloc(allocSize));
		if (newBuf == NULL)
			return false;
		sce_paf_memcpy(newBuf, m_buffer, m_bufferLen);
		ResetBuffer();
		m_buffer = newBuf;
		m_bufferCap = allocSize;
	}
	m_bufferLen = size;
	return true;
}

bool CheckoutXmlReader::SetXml(const char *xml, bool copy)
{
	const unsigned char *p = reinterpret_cast<const unsigned char *>(xml);
	if (copy && xml != m_buffer) {
		size_t len = sce_paf_strlen(xml);
		bool ok = ReserveBuffer(len);
		const char *target = s_emptyStr;
		bool copied = false;
		if (ok) {
			sce_paf_memcpy(m_buffer, p, len);
			target = m_buffer;
			copied = true;
		}
		SetXml(target, false);
		if (!copied)
			return false;
		p = reinterpret_cast<const unsigned char *>(m_buffer);
	}
	if (p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF)
		p += 3;
	const char *start = reinterpret_cast<const char *>(p);
	m_xmlStart = start;
	m_cursor = start;
	m_allowEofTag = false;
	m_attrCursor = s_emptyStr;
	m_inTag = false;
	m_inCdata = false;
	m_tokenType = CHECKOUT_XML_TOKEN_NONE;
	m_tagName = s_emptyStr;
	m_tagNameLen = 0;
	m_text = s_emptyStr;
	m_textLen = 0;
	m_attrArea = s_emptyStr;
	m_attrAreaLen = 0;
	m_attrName = s_emptyStr;
	m_attrNameLen = 0;
	m_attrValue = s_emptyStr;
	m_attrValueLen = 0;
	m_cdata = s_emptyStr;
	m_cdataLen = 0;
	return true;
}

#ifdef CHECKOUT_XML_NOINLINE_RESET_BUFFER
__attribute__((noinline))
#endif
void CheckoutXmlReader::ResetBuffer()
{
	if (m_bufferCap != 0)
		Free(m_buffer);
	m_buffer = s_emptyBuffer;
	m_bufferLen = 0;
	m_bufferCap = 0;
	SetXml(s_emptyStr, false);
}

void CheckoutXmlReader::Clear()
{
	if (m_bufferCap != 0)
		Free(m_buffer);
	m_buffer = s_emptyBuffer;
	m_bufferLen = 0;
	m_bufferCap = 0;
	SetXml(s_emptyStr, false);
}

CheckoutXmlReader::~CheckoutXmlReader()
{
	if (m_bufferCap != 0)
		Free(m_buffer);
	m_buffer = s_emptyBuffer;
	m_bufferLen = 0;
	m_bufferCap = 0;
	SetXml(s_emptyStr, false);
}

bool CheckoutXmlReader::Init(paf::memory::HeapAllocator *heapContext)
{
	Clear();
	m_heapContext = heapContext;
	m_minBufferCap = 0;
	return true;
}

bool CheckoutXmlReader::NextToken()
{
	if (*m_cursor == '\0')
		return false;

	const char *start = m_cursor;
	const char *tagEnd = NULL;
	char quote = '\0';

	for (;;) {
		char ch = *m_cursor++;
		if (m_inCdata) {
			if (sce_paf_strncmp(m_cursor - 1, s_cdataEnd, sce_paf_strlen(s_cdataEnd)) == 0) {
				m_tokenType = CHECKOUT_XML_TOKEN_CDATA;
				m_cdataLen = static_cast<int32_t>(m_cursor - m_cdata - 1);
				m_cursor += sce_paf_strlen(s_cdataEnd) - 1;
				m_inCdata = false;
				if (m_cdataLen > 0)
					return true;
			}
			continue;
		}
		if (m_inTag) {
			if (ch == '\0' && !m_allowEofTag) {
				--m_cursor;
				return false;
			}
			if (tagEnd == NULL && (sce_paf_look_ctype_table(ch) & 8) != 0)
				tagEnd = m_cursor;
			if (quote != '\0') {
				if (ch == quote)
					quote = '\0';
				continue;
			}
			if (ch == '"' || ch == '\'')
				quote = ch;
			if (ch != '\0' && ch != '>')
				continue;

			if (tagEnd == NULL)
				tagEnd = m_cursor;
			if (tagEnd[-2] == '/')
				--tagEnd;
			if (*start == '/') {
				m_tokenType = CHECKOUT_XML_TOKEN_END_TAG;
				m_tagName = start + 1;
				m_tagNameLen = static_cast<int32_t>(tagEnd - start - 2);
			} else {
				m_tokenType = CHECKOUT_XML_TOKEN_START_TAG;
				if (m_cursor[-2] == '/')
					m_tokenType = CHECKOUT_XML_TOKEN_EMPTY_TAG;
				m_tagName = start;
				m_tagNameLen = static_cast<int32_t>(tagEnd - start - 1);
				m_attrArea = tagEnd;
				m_attrAreaLen = static_cast<int32_t>(m_cursor - tagEnd - 1);
				if (m_cursor[-2] == '/')
					--m_attrAreaLen;
				if (m_attrAreaLen < 0)
					m_attrAreaLen = 0;
				m_attrCursor = m_attrArea;
			}
			m_inTag = false;
			if (m_tagNameLen > 0)
				return true;
			m_tagNameLen = 0;
			start = m_cursor;
			tagEnd = NULL;
			continue;
		}
		if (ch != '<' && ch != '\0')
			continue;

		m_tokenType = CHECKOUT_XML_TOKEN_TEXT;
		m_text = start;
		m_textLen = static_cast<int32_t>(m_cursor - start - 1);
		if (ch == '\0')
			--m_cursor;
		if (sce_paf_strncmp(m_cursor - 1, s_cdataStart, sce_paf_strlen(s_cdataStart)) == 0) {
			m_inTag = false;
			m_inCdata = true;
			m_cursor += sce_paf_strlen(s_cdataStart) - 1;
			m_cdata = m_cursor;
			if (m_textLen > 0)
				return true;
			m_textLen = 0;
			continue;
		}
		m_inTag = true;
		m_inCdata = false;
		if (m_textLen > 0)
			return true;
		m_textLen = 0;
		start = m_cursor;
		tagEnd = NULL;
	}
}

__attribute__((noinline)) void CheckoutXmlReader::ResetAttributeCursor()
{
	m_attrCursor = m_attrArea;
}

int CheckoutXmlReader::GetTokenType() const
{
	return m_tokenType;
}

paf::string CheckoutXmlReader::GetTagName() const
{
	return paf::string(m_tagName, static_cast<size_t>(m_tagNameLen));
}

paf::string CheckoutXmlReader::GetText() const
{
	return paf::string(m_text, static_cast<size_t>(m_textLen));
}

bool CheckoutXmlReader::NextAttribute()
{
	if (*m_attrCursor == '\0')
		return false;

	const char *end = m_attrArea + m_attrAreaLen;
	while (true) {
		if (m_attrCursor >= end)
			return false;
		if ((sce_paf_look_ctype_table(*m_attrCursor) & 8) == 0)
			break;
		++m_attrCursor;
	}

	m_attrName = m_attrCursor;
	m_attrNameLen = 0;
	m_attrValue = s_emptyStr;
	m_attrValueLen = 0;

	while (true) {
		if (m_attrCursor >= end)
			return true;
		if (*m_attrCursor == '=' || (sce_paf_look_ctype_table(*m_attrCursor) & 8) != 0)
			break;
		++m_attrNameLen;
		++m_attrCursor;
	}

	bool hasEquals = false;
	while (true) {
		if (m_attrCursor >= end)
			return true;
		if (*m_attrCursor == '=') {
			hasEquals = true;
		} else if ((sce_paf_look_ctype_table(*m_attrCursor) & 8) == 0) {
			break;
		}
		++m_attrCursor;
	}

	if (!hasEquals)
		return true;

	char quote = *m_attrCursor;
	if (quote != '"' && quote != '\'')
		quote = '\0';
	if (quote != '\0')
		++m_attrCursor;
	m_attrValue = m_attrCursor;

	while (true) {
		if (m_attrCursor >= end)
			return true;
		if (quote == '\0') {
			if ((sce_paf_look_ctype_table(*m_attrCursor) & 8) != 0)
				return true;
		} else if (*m_attrCursor == quote) {
			++m_attrCursor;
			return true;
		}
		++m_attrValueLen;
		++m_attrCursor;
	}
}

paf::string CheckoutXmlReader::GetAttributeName() const
{
	return paf::string(m_attrName, static_cast<size_t>(m_attrNameLen));
}

paf::string CheckoutXmlReader::GetAttributeValue() const
{
	return paf::string(m_attrValue, static_cast<size_t>(m_attrValueLen));
}

paf::string CheckoutXmlReader::FindAttribute(const paf::string &name)
{
	ResetAttributeCursor();
	while (NextAttribute()) {
		if (GetAttributeName() == name)
			return GetAttributeValue();
	}
	return paf::string(s_emptyStr);
}

void *CheckoutXmlReader::Alloc(size_t size)
{
	if (size == 0)
		return NULL;
	if (m_heapContext != NULL)
		return m_heapContext->sce_paf_malloc(size);
	return sce_paf_malloc(size);
}

void CheckoutXmlReader::Free(void *ptr)
{
	if (ptr == NULL)
		return;
	if (m_heapContext != NULL)
		m_heapContext->sce_paf_free(ptr);
	else
		sce_paf_free(ptr);
}

struct ActivityPostStorePurchaseReq {
	int32_t itemType;
	int32_t price;
	int32_t quantity;
	int32_t flags;
};

static __attribute__((noinline)) int ActivityIpcPostStorePurchase(IPMI::Client *client, const char *titleId,
	int32_t itemType, const char *contentId, const char *titleName,
	const char *iconPath, const char *extraText,
	int32_t price, int32_t quantity, int32_t flags)
{
	int32_t methodResult = 0;
	ActivityPostStorePurchaseReq req;
	IPMI::DataInfo inBufs[6];

	req.itemType = itemType;
	req.price = price;
	req.quantity = quantity;
	req.flags = flags;

	inBufs[0].pData = &req;
	inBufs[0].dataSize = sizeof(req);

	inBufs[1].pData = titleId;
	uint32_t len = 0;
	for (const char *p = titleId; *p != '\0'; ++p)
		++len;
	inBufs[1].dataSize = len + 1;

	inBufs[2].pData = contentId;
	len = 0;
	for (const char *p = contentId; *p != '\0'; ++p)
		++len;
	inBufs[2].dataSize = len + 1;

	inBufs[3].pData = titleName;
	len = 0;
	for (const char *p = titleName; *p != '\0'; ++p)
		++len;
	inBufs[3].dataSize = len + 1;

	inBufs[4].pData = iconPath;
	len = 0;
	for (const char *p = iconPath; *p != '\0'; ++p)
		++len;
	inBufs[4].dataSize = len + 1;

	inBufs[5].pData = extraText;
	len = 0;
	for (const char *p = extraText; *p != '\0'; ++p)
		++len;
	inBufs[5].dataSize = len + 1;

	int ret = client->invokeSyncMethod(0x80004, inBufs, 6, &methodResult, NULL, 0);
	if (ret < 0)
		return ret;
	return methodResult;
}

int CheckoutPostStorePurchaseActivity(const char *titleId, int32_t itemType,
	const char *contentId, const char *titleName, const char *iconPath,
	const char *extraText, int32_t price, int32_t quantity, int32_t flags)
{
	if (titleId == NULL || contentId == NULL)
		return (int)0x80101001;
	IPMI::Client *client = SceShellSvc_B31E7F1C();
	if (titleName == NULL)
		titleName = "";
	if (iconPath == NULL)
		iconPath = "";
	if (extraText == NULL)
		extraText = "";
	return ActivityIpcPostStorePurchase(client, titleId, itemType, contentId,
		titleName, iconPath, extraText, price, quantity, flags);
}
