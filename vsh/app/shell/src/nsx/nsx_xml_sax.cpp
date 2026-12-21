/*
 * nsx_xml_sax.cpp
 * Shell bXCe SAX wrapper and XML escaping helper
 * (3.650.011-CEX: 0x81389D58..0x8138A028, 0x8138AA50..0x8138AA5B).
 */
#include "nsx_internal.h"
#include <bXCe/bxce_internal.h>

PAF_VECTOR_INLINE_DTOR(void *)

#define NSX_XML_PARSE_CONTINUE	0x851001

static paf::string s_emptyXmlString;
static NsxXmlNode s_emptyXmlNode;

const NsxXmlNode &shellXmlNodeFindChild(const NsxXmlNode *node, const char *name)
{
	NsxXmlNode *elem = const_cast<NsxXmlNode *>(node);
	for (paf::list<NsxXmlNode>::iterator it = elem->children.begin();
	     it != elem->children.end(); ++it) {
		if (it->name == name) {
			return *it;
		}
	}
	return s_emptyXmlNode;
}

/* Base handler for one level of the XML document (vtable 0x8153E0AC) */
class NsxXmlHandler {
public:
	NsxXmlHandler(NsxXmlHandler *parent) : m_parent(parent) {}
	virtual ~NsxXmlHandler() {}
	virtual int StartElement(const char *name, int length, const bXCe::AttributeList *attrs)
	{
		(void)name;
		(void)length;
		(void)attrs;
		return 0;
	}
	virtual int EndElement() { return 0; }
	virtual int Characters(const char *ch, int length)
	{
		(void)ch;
		(void)length;
		return 0;
	}
	virtual NsxXmlHandler *GetChild(int index)
	{
		(void)index;
		return NULL;
	}
	virtual NsxXmlHandler *GetParent() { return m_parent; }

	NsxXmlHandler *m_parent;
};

/* Element-stack handler (vtable 0x8153E108) */
class NsxXmlElementHandler : public NsxXmlHandler {
public:
	NsxXmlElementHandler(NsxXmlHandler *parent, NsxXmlNode *root);
	virtual ~NsxXmlElementHandler() {}
	virtual int StartElement(const char *name, int length, const bXCe::AttributeList *attrs);
	virtual int EndElement();
	virtual int Characters(const char *ch, int length);
	virtual NsxXmlHandler *GetChild(int index);

private:
	paf::vector<NsxXmlNode *> m_stack;
};

NsxXmlElementHandler::NsxXmlElementHandler(NsxXmlHandler *parent, NsxXmlNode *root)
	: NsxXmlHandler(parent)
{
	m_stack.push_back(root);
}

int NsxXmlElementHandler::StartElement(const char *name, int length,
				       const bXCe::AttributeList *attrs)
{
	if (m_stack.empty()) {
		return -1;
	}
	NsxXmlNode *element = m_stack.back();
	element->name.assign(name, static_cast<SceSize>(length));
	int count = attrs->getLength();
	for (int i = 0; i < count; ++i) {
		const bXCe::Attr *attr = (const bXCe::Attr *)attrs->getAttribute(i);
		if (attr != NULL) {
			paf::string key(attr->getName(),
					static_cast<SceSize>(attr->getNameLength()));
			paf::string value(attr->getValue(),
					  static_cast<SceSize>(attr->getValueLength()));
			element->attrs[key] = value;
		}
	}
	return 0;
}

int NsxXmlElementHandler::EndElement()
{
	if (!m_stack.empty()) {
		m_stack.pop_back();
	}
	return 0;
}

int NsxXmlElementHandler::Characters(const char *ch, int length)
{
	if (m_stack.empty()) {
		return -1;
	}
	m_stack.back()->text.append(ch, static_cast<SceSize>(length));
	return 0;
}

NsxXmlHandler *NsxXmlElementHandler::GetChild(int index)
{
	if (index != 0) {
		return NULL;
	}
	NsxXmlNode *parent = m_stack.back();
	parent->children.push_back(NsxXmlNode());
	m_stack.push_back(&parent->children.back());
	return this;
}

/* bXCe SAX document handler forwarding events to the active NsxXmlHandler (vtable 0x8153E0D0) */
class NsxXmlSaxDocHandler : public bXCe::Sax::DocumentHandler {
public:
	NsxXmlSaxDocHandler(NsxXmlHandler *handler)
		: m_default(NULL),
		  m_current(handler != NULL ? handler : &m_default)
	{
	}
	virtual ~NsxXmlSaxDocHandler() {}
	virtual int startDocument(void *userData)
	{
		(void)userData;
		return 0;
	}
	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList);
	virtual int characters(void *userData, const char *ch, int length);
	virtual int endElement(void *userData, const char *name, int length);
	virtual int endDocument(void *userData)
	{
		(void)userData;
		return 0;
	}
	virtual int skippedText(void *userData, int tokenType, const char *text, int length)
	{
		(void)userData;
		(void)tokenType;
		(void)text;
		(void)length;
		return 0;
	}
	virtual int entityData(void *userData, int entityType, const char *name, int length);
	virtual void fatalError(void *userData, int errCode)
	{
		(void)userData;
		(void)errCode;
	}

	NsxXmlHandler m_default;
	NsxXmlHandler *m_current;
};

int NsxXmlSaxDocHandler::startElement(void *userData, const char *name, int length,
				      const bXCe::AttributeList *attrList)
{
	(void)userData;
	int index = 0;
	for (;;) {
		NsxXmlHandler *child = m_current->GetChild(index);
		if (child == NULL) {
			return -1;
		}
		if (child->StartElement(name, length, attrList) == 0) {
			m_current = child;
			return 0;
		}
		++index;
	}
}

int NsxXmlSaxDocHandler::characters(void *userData, const char *ch, int length)
{
	(void)userData;
	return m_current->Characters(ch, length);
}

int NsxXmlSaxDocHandler::endElement(void *userData, const char *name, int length)
{
	(void)userData;
	(void)name;
	(void)length;
	int result = m_current->EndElement();
	if (result >= 0) {
		NsxXmlHandler *parent = m_current->GetParent();
		m_current = (parent != NULL) ? parent : &m_default;
		return 0;
	}
	return result;
}

int NsxXmlSaxDocHandler::entityData(void *userData, int entityType,
				    const char *name, int length)
{
	(void)userData;
	(void)entityType;
	m_current->Characters("&", 1);
	m_current->Characters(name, length);
	m_current->Characters(";", 1);
	return 0;
}

/* Root handler sub-object (0x20 bytes, vtable 0x8153E12C) */
class NsxXmlRootHandler : public NsxXmlHandler {
public:
	NsxXmlRootHandler(NsxXmlNode *root)
		: NsxXmlHandler(NULL),
		  m_element(this, root)
	{
	}
	virtual ~NsxXmlRootHandler() {}
	virtual NsxXmlHandler *GetChild(int index)
	{
		return (index == 0) ? &m_element : NULL;
	}

	NsxXmlElementHandler m_element;		/* +0x08 */
};

/* Complete SAX parser wrapper (0x38 bytes, non-virtual dtor 0x81389D74) */
class NsxXmlSaxBuilder {
public:
	__attribute__((noinline)) NsxXmlSaxBuilder(NsxXmlNode *root)
		: m_root(root),
		  m_resolveEntity(false),
		  m_sax(&m_root),
		  m_parser(NULL)
	{
	}
	~NsxXmlSaxBuilder();

	int Init(bool resolveEntity, bool resolveAttrEntity)
	{
		m_parser = new bXCe::Sax::Parser();
		if (m_parser == NULL) {
			return -1;
		}
		int ret = m_parser->initialize(NULL);
		if (ret < 0) {
			return ret;
		}
		m_parser->setResolveEntity(resolveEntity);
		m_parser->setResolveAttributeEntity(resolveAttrEntity);
		m_parser->setDocumentHandler(&m_sax);
		ret = m_parser->reset();
		if (ret < 0) {
			return ret;
		}
		m_resolveEntity = resolveEntity;
		return 0;
	}

	NsxXmlRootHandler m_root;		/* +0x00 */
	bool m_resolveEntity;			/* +0x20 */
	NsxXmlSaxDocHandler m_sax;		/* +0x24 */
	bXCe::Sax::Parser *m_parser;		/* +0x34 */
};

__attribute__((noinline)) NsxXmlSaxBuilder::~NsxXmlSaxBuilder()
{
	if (m_parser != NULL) {
		m_parser->terminate();
		delete m_parser;
	}
}

__attribute__((noinline)) NsxXmlSaxParser *shellXmlSaxCreate(NsxXmlSaxParser *parser, NsxXmlNode *rootNode,
				   bool resolveEntity, bool resolveAttrEntity)
{
	parser->impl = NULL;
	NsxXmlSaxBuilder *builder = new NsxXmlSaxBuilder(rootNode);
	if (builder == NULL) {
		return parser;
	}
	if (builder->Init(resolveEntity, resolveAttrEntity) != 0) {
		delete builder;
	}
	parser->impl = builder;
	return parser;
}

NsxXmlSaxParser *shellXmlSaxDestroy(NsxXmlSaxParser *parser)
{
	NsxXmlSaxBuilder *builder = static_cast<NsxXmlSaxBuilder *>(parser->impl);
	if (builder != NULL) {
		delete builder;
	}
	return parser;
}

int shellXmlSaxParse(NsxXmlSaxParser *parser, const char *chunk, SceSize size, bool isFinal)
{
	NsxXmlSaxBuilder *builder = static_cast<NsxXmlSaxBuilder *>(parser->impl);
	if (builder == NULL) {
		return -2;
	}
	int ret = builder->m_parser->parse(chunk, static_cast<int>(size), isFinal);
	if (ret == NSX_XML_PARSE_CONTINUE) {
		return 0;
	}
	return ret;
}

void shellXmlAppendEscaped(paf::string *out, const char *text)
{
	for (int c = *text; c != '\0'; c = *++text) {
		const char *entity;
		switch (c) {
		case '"':
			entity = "&quot;";
			break;
		case '&':
			entity = "&amp;";
			break;
		case '\'':
			entity = "&apos;";
			break;
		case '<':
			entity = "&lt;";
			break;
		case '>':
			entity = "&gt;";
			break;
		default:
			entity = NULL;
			break;
		}
		if (entity != NULL) {
			*out += entity;
		} else {
			out->append(1, static_cast<char>(c));
		}
	}
}

int shellXmlNodeSerialize(paf::string *outXml, const NsxXmlNode *node, SceUInt32 indent)
{
	NsxXmlNode *elem = const_cast<NsxXmlNode *>(node);
	outXml->append(indent, ' ');
	outXml->append(1, '<');
	outXml->append(elem->name);
	outXml->append(1, ' ');
	for (paf::map<paf::string, paf::string>::iterator it = elem->attrs.begin();
	     it != elem->attrs.end(); ++it) {
		outXml->append(it->first);
		*outXml += "=\"";
		shellXmlAppendEscaped(outXml, it->second.c_str());
		*outXml += "\" ";
	}
	if (elem->text.size() != 0) {
		outXml->append(1, '>');
		shellXmlAppendEscaped(outXml, elem->text.c_str());
		*outXml += "</";
		outXml->append(elem->name);
		*outXml += ">\n";
		return 0;
	}
	if (elem->children.size() == 0) {
		*outXml += "/>\n";
		return 0;
	}
	*outXml += ">\n";
	for (paf::list<NsxXmlNode>::iterator child = elem->children.begin();
	     child != elem->children.end(); ++child) {
		int result = shellXmlNodeSerialize(outXml, &(*child), indent + 1);
		if (result < 0) {
			return result;
		}
	}
	outXml->append(indent, ' ');
	*outXml += "</";
	outXml->append(elem->name);
	*outXml += ">\n";
	return 0;
}
