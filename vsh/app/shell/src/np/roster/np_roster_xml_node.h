/*
 * np_roster_xml_node.h: RosterXmlNodeBase declaration for NP roster XML parsers.
 */
#ifndef NP_ROSTER_XML_NODE_H
#define NP_ROSTER_XML_NODE_H

#include <scetypes.h>
#include <std/list>

class RosterAttrHandlerBase;
class RosterSaxBuf;

/* 0x8153CAB8 (size 0x30) */
class RosterXmlNodeBase {
public:
	RosterXmlNodeBase();
	__attribute__((noinline)) virtual ~RosterXmlNodeBase() {}

	virtual void Reset();
	virtual int Clear();
	virtual void OnText(const char *ch, SceSize len) { (void)ch; (void)len; }
	virtual void OnChildStart(const char *tag, const void *attrList) = 0;
	virtual void OnChildText(const char *ch, SceSize len) { (void)ch; (void)len; }
	virtual void OnChildEnd(const char *tag) = 0;

	void ProcessAttrs(const void *attrList);
	void StartElement(const char *tag, const void *attrList);
	void EndElement(const char *tag);
	void AddRequiredAttr(RosterAttrHandlerBase *h);
	void AddOptionalAttr(RosterAttrHandlerBase *h);

	SceUInt8 m_done;				/* +0x04 */
	int m_state;					/* +0x08 */
	int m_error;					/* +0x0C */
	const char *m_tagName;				/* +0x10 */
	RosterSaxBuf *m_outBuf;				/* +0x14 */
	paf::list<RosterAttrHandlerBase *> m_reqAttrs;	/* +0x18 */
	paf::list<RosterAttrHandlerBase *> m_optAttrs;	/* +0x24 */
};

#endif /* NP_ROSTER_XML_NODE_H */
