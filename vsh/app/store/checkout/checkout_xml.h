/*
 * SceStoreCheckoutPlugin: lightweight XML tokenizer
 * (0x810312D4..0x81031C7C, vtable 0x810A86AC).
 */
#ifndef STORE_CHECKOUT_XML_H
#define STORE_CHECKOUT_XML_H

#include <stddef.h>
#include <stdint.h>
#include <std/string>
#include <allocator/heap_allocator.h>

enum CheckoutXmlTokenType {
	CHECKOUT_XML_TOKEN_NONE = 0,
	CHECKOUT_XML_TOKEN_START_TAG = 1,
	CHECKOUT_XML_TOKEN_END_TAG = 2,
	CHECKOUT_XML_TOKEN_EMPTY_TAG = 3,
	CHECKOUT_XML_TOKEN_TEXT = 4,
	CHECKOUT_XML_TOKEN_CDATA = 5
};

class CheckoutXmlReader {
public:
	CheckoutXmlReader();
	virtual ~CheckoutXmlReader();
	virtual bool Init(paf::memory::HeapAllocator *heapContext);
	virtual void Clear();
	virtual void *Alloc(size_t size);
	virtual void Free(void *ptr);

	bool ReserveBuffer(size_t size);
	bool SetXml(const char *xml, bool copy);
	void ResetBuffer();

	bool NextToken();
	void ResetAttributeCursor();
	int GetTokenType() const;
	paf::string GetTagName() const;
	paf::string GetText() const;
	bool NextAttribute();
	paf::string GetAttributeName() const;
	paf::string GetAttributeValue() const;
	paf::string FindAttribute(const paf::string &name);

	paf::memory::HeapAllocator *m_heapContext;
	char *m_buffer;
	size_t m_bufferLen;
	size_t m_bufferCap;
	size_t m_minBufferCap;
	const char *m_xmlStart;
	const char *m_cursor;
	const char *m_attrCursor;
	bool m_allowEofTag;
	bool m_inTag;
	bool m_inCdata;
	int32_t m_tokenType;
	const char *m_tagName;
	int32_t m_tagNameLen;
	const char *m_text;
	int32_t m_textLen;
	const char *m_attrArea;
	int32_t m_attrAreaLen;
	const char *m_attrName;
	int32_t m_attrNameLen;
	const char *m_attrValue;
	int32_t m_attrValueLen;
	const char *m_cdata;
	int32_t m_cdataLen;
};

typedef char CheckoutXmlReaderSizeCheck[sizeof(CheckoutXmlReader) == 0x5C ? 1 : -1];

int CheckoutPostStorePurchaseActivity(const char *titleId, int32_t itemType,
	const char *contentId, const char *titleName, const char *iconPath,
	const char *extraText, int32_t price, int32_t quantity, int32_t flags);

#endif
