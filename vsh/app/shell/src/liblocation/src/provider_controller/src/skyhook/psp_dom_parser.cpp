#include "wps_spi.h"

#include <cstdlib>
#include <bXCe/bxce_internal.h>

namespace WPS {
namespace SPI {

class PspDOMDocument;

/* vtable 0x810835fc */
class PspDOMNodeList : public DOMNodeList {
public:
	/* 0x81056d4c */
	PspDOMNodeList(BxceNodeId firstChild, PspDOMDocument *doc);
	/* 0x810568dc, 0x81056e54 */
	__attribute__((noinline)) virtual ~PspDOMNodeList() {}

	/* 0x81056e18 */
	virtual DOMNode *item(unsigned int index);
	/* 0x81056e48 */
	virtual unsigned int size();

private:
	std::vector<unsigned long> _nodes;
	PspDOMDocument *_doc;
};

/* vtable 0x810835c0 */
class PspDOMNode : public DOMNode {
public:
	/* 0x81056b00 */
	PspDOMNode(BxceNodeId node, PspDOMDocument *doc)
		: _node(node)
		, _doc(doc)
	{
	}

	/* 0x810568cc, 0x81056e00 */
	virtual ~PspDOMNode() {}

	/* 0x81056b58 */
	virtual std::string getName() const;
	/* 0x81056bbc */
	virtual std::string getValue() const;
	/* 0x81056c9c */
	virtual std::string getNamespace() const;
	/* 0x81056d2c */
	virtual std::string getPrefix() const { return std::string(); }
	/* 0x81056d40 */
	virtual std::string getLocalName() const { return getName(); }
	/* 0x81056dd0 */
	virtual DOMNodeList *getChildren() const;
	/* 0x81056c38 */
	virtual std::string getAttribute(const std::string &ns, const std::string &name) const;
	/* 0x81056dfc */
	virtual DOMNodeList *getAttributes() const { return NULL; }

private:
	/* 0x81056b30 */
	inline bool isElement() const;
	/* 0x81056b14 */
	static std::string toString(const char *str)
	{
		return str != NULL ? std::string(str) : std::string();
	}

	BxceNodeId _node;
	PspDOMDocument *_doc;
};

/* vtable 0x81083580 */
class PspDOMDocument : public DOMDocument {
public:
	/* 0x81056ef8 */
	static PspDOMDocument *parse(const char *xml, size_t len)
	{
		bXCe::Dom::DocumentBuilder *builder = new bXCe::Dom::DocumentBuilder();
		if (builder->initialize() != 0) {
			builder->terminate();
			builder->~DocumentBuilder();
			free(builder);
			return NULL;
		}
		if (builder->parse(xml, (int)len, true) != 0) {
			builder->terminate();
			builder->~DocumentBuilder();
			free(builder);
			return NULL;
		}
		bXCe::Dom::DocumentImpl *docImpl = builder->getDocument();
		if (docImpl == NULL) {
			builder->terminate();
			builder->~DocumentBuilder();
			free(builder);
			return NULL;
		}
		return new PspDOMDocument(docImpl, builder);
	}

	/* 0x81056e68, 0x81056eac */
	virtual ~PspDOMDocument()
	{
		_builder->terminate();
		_builder->~DocumentBuilder();
		free(_builder);
	}

	/* 0x81056fc4 */
	virtual DOMNode *getRoot()
	{
		BxceNodeId root = _doc.getRoot();
		if (root == 0)
			return NULL;
		return new PspDOMNode(root, this);
	}

	const bXCe::Dom::Document &document() const { return _doc; }

private:
	__attribute__((always_inline)) PspDOMDocument(bXCe::Dom::DocumentImpl *docImpl, bXCe::Dom::DocumentBuilder *builder)
		: _logger("WPS.SPI.PspDOMDocument")
		, _doc(docImpl)
		, _builder(builder)
	{
	}

	Logger _logger;
	bXCe::Dom::Document _doc;
	bXCe::Dom::DocumentBuilder *_builder;
};

inline bool PspDOMNode::isElement() const
{
	const bXCe::Dom::Document &doc = _doc->document();
	BxceNodeId node = _node;
	return doc.getNodeType(node) == 4 || doc.getNodeType(node) == 5;
}

std::string PspDOMNode::getName() const
{
	if (isElement())
		return toString(_doc->document().getNodeName(_node));
	return toString(_doc->document().getAttrName(_node));
}

std::string PspDOMNode::getValue() const
{
	if (isElement())
		return toString(_doc->document().getText(_doc->document().getFirstChild(_node)));
	return toString(_doc->document().getAttrValue(_node));
}

std::string PspDOMNode::getNamespace() const
{
	BxceNodeId root = _doc->document().getRoot();
	if (root != 0) {
		PspDOMNode rootNode(root, _doc);
		return rootNode.getAttribute("", "xmlns");
	}
	return std::string();
}

DOMNodeList *PspDOMNode::getChildren() const
{
	return new PspDOMNodeList(_doc->document().getFirstChild(_node), _doc);
}

std::string PspDOMNode::getAttribute(const std::string &ns, const std::string &name) const
{
	(void)ns;
	if (isElement())
		return toString(_doc->document().getAttribute(_node, name.c_str()));
	return std::string();
}

PspDOMNodeList::PspDOMNodeList(BxceNodeId firstChild, PspDOMDocument *doc)
	: _nodes()
	, _doc(doc)
{
	BxceNodeId cur = firstChild;
	while (cur != 0) {
		const bXCe::Dom::Document &domDoc = doc->document();
		if (domDoc.getNodeType(cur) == 4 || domDoc.getNodeType(cur) == 5) {
			_nodes.push_back(cur);
		}
		cur = _doc->document().getSibling(cur);
		doc = _doc;
	}
}

DOMNode *PspDOMNodeList::item(unsigned int index)
{
	return new PspDOMNode(_nodes[index], _doc);
}

unsigned int PspDOMNodeList::size()
{
	return (unsigned int)_nodes.size();
}

/* vtable 0x810835ac */
class PspDOMParser : public DOMParser {
public:
	/* 0x8105690c, 0x81057008 */
	virtual ~PspDOMParser() {}

	/* 0x81056ffc */
	virtual DOMDocument *parse(const char *xml, size_t len)
	{
		return PspDOMDocument::parse(xml, len);
	}
};

/* 0x810240e8 */
DOMParser *DOMParser::newInstance()
{
	return new PspDOMParser();
}

} /* namespace SPI */
} /* namespace WPS */
