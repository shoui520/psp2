/*
 * nsx_xml_parser.cpp
 * NSX XML base parser, WhatsNew material parser, and XML file loader
 * (3.650.011-CEX: 0x8122CF10..0x8122D2A7, 0x81230BAC..0x81232021, 0x81232766..0x812327A7).
 */
#include "nsx_internal.h"
#include <std/stdlib.h>
#include <std/string.h>
#include <common/string_util.h>
#include <file/localfile.h>
#include <buffer/buffer.h>
#include <plugin.h>
#include <system/system.h>
#include <libkernel/libkernel.h>
#include <kernel/module_info.h>

extern "C" {
extern int SceLsdb_1673AD48(void);
extern int SceLsdb_60B535FD(int a, int b);
extern int SceLsdb_88FDC55C(paf::string *outCountry, int mode);
extern double sce_paf_atof(const char *str);
extern int sceKernelGetSystemSwVersion(SceKernelSystemSwVersion *info);
}

static __attribute__((noinline)) const paf::string &getXmlNodeAttr(const NsxXmlNode *node,
								   const paf::string &name)
{
	paf::map<paf::string, paf::string> &attrs =
		const_cast<paf::map<paf::string, paf::string> &>(node->attrs);
	paf::map<paf::string, paf::string>::iterator it = attrs.find(name);
	if (it != attrs.end()) {
		return it->second;
	}
	static const paf::string kEmpty;
	return kEmpty;
}

int nsxGetAnnotationInt(const paf::map<paf::string, paf::string> &annotations,
			const paf::string &key, int defaultValue)
{
	paf::map<paf::string, paf::string> &mapRef =
		const_cast<paf::map<paf::string, paf::string> &>(annotations);
	paf::map<paf::string, paf::string>::iterator it = mapRef.find(key);
	if (it != mapRef.end()) {
		return sce_paf_atoi(it->second.c_str());
	}
	return defaultValue;
}

static __attribute__((noinline)) void parseAnnotations(const paf::string &annoStr,
			     paf::map<paf::string, paf::string> *outMap)
{
	paf::list<paf::string> tokens;
	paf::common::string_util::tokenize(tokens, annoStr, 0, '&');
	for (paf::list<paf::string>::iterator it = tokens.begin(); it != tokens.end(); ++it) {
		paf::list<paf::string> kv;
		paf::common::string_util::tokenize(kv, *it, 0, '=');
		if (kv.size() == 2) {
			paf::list<paf::string>::iterator keyIt = kv.begin();
			paf::list<paf::string>::iterator valIt = keyIt;
			++valIt;
			(*outMap)[*keyIt] = *valIt;
		}
	}
}

NsxXmlParserBase::NsxXmlParserBase(const paf::rtc::Tick *referenceTick)
	: m_awaitingRoot(true),
	  m_referenceTick(*referenceTick),
	  m_userLanguage(SceLsdb_60B535FD(1, -1))
{
	SceLsdb_88FDC55C(&m_userCountry, 1);
	shellXmlSaxCreate(&m_saxParser, &m_rootNode, true, true);
}

NsxXmlParserBase::~NsxXmlParserBase()
{
	shellXmlSaxDestroy(&m_saxParser);
}

bool NsxXmlParserBase::ValidateRootNode(const NsxXmlNode *rootNode)
{
	(void)rootNode;
	return true;
}

__attribute__((noinline)) bool NsxXmlParserBase::ValidateMaterial(const NsxMaterialItem *material)
{
	if (material->materialId == 0 || material->iconUrl.size() == 0) {
		return false;
	}
	if (material->validFromTick == 0 || material->validUntilTick == 0 ||
	    material->lastModifiedTick == 0) {
		return false;
	}
	if (material->targetType != NSX_TARGET_NONE && material->targetUri.size() == 0) {
		return false;
	}
	return true;
}

__attribute__((noinline)) bool NsxXmlParserBase::ValidateWindow(const NsxMaterialItem *material)
{
	if (material->validFromTick <= m_referenceTick) {
		return m_referenceTick < material->validUntilTick;
	}
	return false;
}

bool NsxXmlParserBase::ParseMaterialChildren(const NsxXmlNode *materialNode,
					     NsxMaterialItem *outMaterial)
{
	bool countryMatched = false;
	bool langMatched = false;

	paf::list<NsxXmlNode> &children = const_cast<paf::list<NsxXmlNode> &>(materialNode->children);
	for (paf::list<NsxXmlNode>::iterator it = children.begin();
	     it != children.end(); ++it) {
		const NsxXmlNode &child = *it;
		if (child.name == kNsxTagDesc && outMaterial->description.size() == 0) {
			outMaterial->description = child.text;
		} else if (child.name == kNsxTagUrl && outMaterial->iconUrl.size() == 0) {
			outMaterial->iconUrl = child.text;
		} else if (child.name == kNsxTagTarget &&
			   outMaterial->targetType == NSX_TARGET_NONE) {
			const paf::string &typeStr = getXmlNodeAttr(&child, kNsxAttrTargetType);
			int targetType = NSX_TARGET_NONE;
			if (typeStr == "p") {
				targetType = NSX_TARGET_PRODUCT;
			} else if (typeStr == "c") {
				targetType = NSX_TARGET_CATEGORY;
			} else if (typeStr == "u") {
				targetType = NSX_TARGET_URI;
			}
			outMaterial->targetType = targetType;
			outMaterial->targetUri = child.text;
		} else if (child.name == kNsxTagCountry && !countryMatched) {
			bool isThisCountry = (child.text == m_userCountry);
			bool isAll = (child.text == "all");
			countryMatched = isThisCountry;
			if (isAll || isThisCountry) {
				const paf::string &minAgeStr =
					getXmlNodeAttr(&child, kNsxAttrMinAge);
				const paf::string &maxAgeStr =
					getXmlNodeAttr(&child, kNsxAttrMaxAge);
				outMaterial->minAge = (minAgeStr.size() != 0)
					? static_cast<SceInt16>(sce_paf_atoi(minAgeStr.c_str()))
					: 0;
				outMaterial->maxAge = (maxAgeStr.size() != 0)
					? static_cast<SceInt16>(sce_paf_atoi(maxAgeStr.c_str()))
					: 255;
				countryMatched = true;
			}
		} else if (child.name == kNsxTagLang && !langMatched) {
			if (child.text == "all" ||
			    m_userLanguage == sce_paf_atoi(child.text.c_str())) {
				langMatched = true;
			}
		}
	}
	return countryMatched && langMatched;
}

bool NsxXmlParserBase::ParseMaterialNode(const NsxXmlNode *materialNode,
					 paf::vector<NsxMaterialItem *> *outMaterials)
{
	NsxMaterialItem *item = new NsxMaterialItem();
	if (item == NULL) {
		return false;
	}
	item->materialId = sce_paf_atoi(getXmlNodeAttr(materialNode, kNsxAttrMaterialId).c_str());
	paf::rtc::ParseRFC3339(&item->validFromTick,
			       getXmlNodeAttr(materialNode, kNsxAttrValidFrom).c_str());
	paf::rtc::ParseRFC3339(&item->validUntilTick,
			       getXmlNodeAttr(materialNode, kNsxAttrValidUntil).c_str());
	paf::rtc::ParseRFC3339(&item->lastModifiedTick,
			       getXmlNodeAttr(materialNode, kNsxAttrLastModified).c_str());
	parseAnnotations(getXmlNodeAttr(materialNode, kNsxAttrAnnotation), &item->annotations);

	if (!ParseMaterialChildren(materialNode, item) ||
	    !ValidateMaterial(item) ||
	    !ValidateWindow(item)) {
		delete item;
		return false;
	}
	outMaterials->push_back(item);
	return true;
}

bool NsxXmlParserBase::ParseSpaceMaterials(const NsxXmlNode *rootNode, bool isFinal,
					   paf::vector<NsxMaterialItem *> *outMaterials)
{
	NsxXmlNode *spaceNode = NULL;
	for (paf::list<NsxXmlNode>::iterator it =
		     const_cast<NsxXmlNode *>(rootNode)->children.begin();
	     it != const_cast<NsxXmlNode *>(rootNode)->children.end(); ++it) {
		spaceNode = &(*it);
		if (it->name == kNsxTagSpace) {
			break;
		}
	}
	if (spaceNode == NULL) {
		return true;
	}
	paf::list<NsxXmlNode>::iterator it = spaceNode->children.begin();
	while (it != spaceNode->children.end()) {
		if (!isFinal && spaceNode->children.size() == 1) {
			break;
		}
		if (it->name == kNsxTagMaterial) {
			ParseMaterialNode(&(*it), outMaterials);
		}
		it = spaceNode->children.erase(it);
	}
	return true;
}

int NsxXmlParserBase::ParseChunk(const char *buffer, SceSize size, bool isFinal,
				 paf::vector<NsxMaterialItem *> *outMaterials)
{
	int ret = shellXmlSaxParse(&m_saxParser, buffer, size, isFinal);
	if (ret != 0) {
		return kNsxErrorParseFailed;
	}
	if (m_awaitingRoot) {
		m_awaitingRoot = false;
		if (!ValidateRootNode(&m_rootNode)) {
			return kNsxErrorParseFailed;
		}
	}
	if (!ParseSpaceMaterials(&m_rootNode, isFinal, outMaterials)) {
		return kNsxErrorParseFailed;
	}
	return ret;
}

bool NsxXmlParserBase::CheckMinSystemVersion(const NsxXmlNode *rootNode)
{
	const paf::string &minVerStr = getXmlNodeAttr(rootNode, kNsxAttrMinSysVer);
	if (minVerStr.size() == 0) {
		return true;
	}
	SceKernelSystemSwVersion info;
	sce_paf_memset(&info, 0, sizeof(info));
	info.size = sizeof(info);
	if (sceKernelGetSystemSwVersion(&info) != 0) {
		return false;
	}
	double required = sce_paf_atof(minVerStr.c_str());
	double current = sce_paf_atof(info.versionString);
	return required <= current;
}

class NsxWhatsNewXmlParser : public NsxXmlParserBase {
public:
	__attribute__((noinline)) NsxWhatsNewXmlParser(const paf::rtc::Tick *referenceTick, int operatorId)
		: NsxXmlParserBase(referenceTick),
		  m_nextRefreshTick(0),
		  m_operatorId(operatorId)
	{
		paf::rtc::TickAddDays(&m_maxWindowTick, referenceTick, 1);
	}
	virtual ~NsxWhatsNewXmlParser() {}

	virtual bool ValidateRootNode(const NsxXmlNode *rootNode)
	{
		return rootNode->name == kNsxTagRoot;
	}

	static __attribute__((noinline)) int GetMaterialOperator(const NsxMaterialItem *material)
	{
		return nsxGetAnnotationInt(material->annotations, kNsxAnnoOperator, 0);
	}

	virtual bool ValidateMaterial(const NsxMaterialItem *material)
	{
		if (!NsxXmlParserBase::ValidateMaterial(material)) {
			return false;
		}
		int matOp = GetMaterialOperator(material);
		return (matOp == 0 || matOp == m_operatorId);
	}

	virtual bool ValidateWindow(const NsxMaterialItem *material)
	{
		if (NsxXmlParserBase::ValidateWindow(material)) {
			if (m_nextRefreshTick == 0 ||
			    material->validUntilTick < m_nextRefreshTick) {
				m_nextRefreshTick = material->validUntilTick;
			}
			return true;
		}
		if (m_referenceTick < material->validFromTick &&
		    material->validFromTick < m_maxWindowTick) {
			if (m_nextRefreshTick == 0 ||
			    material->validFromTick < m_nextRefreshTick) {
				m_nextRefreshTick = material->validFromTick;
			}
		}
		return false;
	}

	paf::rtc::Tick GetNextRefreshTick() const { return m_nextRefreshTick; }

private:
	paf::rtc::Tick m_nextRefreshTick;	/* +0x58 */
	paf::rtc::Tick m_maxWindowTick;		/* +0x60 */
	int m_operatorId;			/* +0x68 */
};

int nsxLoadMaterialsFromXml(const paf::string &xmlPath, paf::rtc::Tick *tick,
			    paf::rtc::Tick *outNextRefreshTick,
			    paf::vector<NsxMaterialItem *> *outMaterials)
{
	paf::common::SharedPtr<paf::MallocBuffer> buf = paf::MallocBuffer::Allocate(0x2000);
	if (buf.get() == NULL) {
		return kNsxErrorNoMemory;
	}
	int err = 0;
	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open(xmlPath.c_str(), 0x10001, 0, &err);
	if (file.get() == NULL || err != 0) {
		return kNsxErrorFileOpen;
	}

	int operatorId = 0;
	paf::Plugin *telPlugin = paf::Plugin::Find("telephony_plugin");
	if (telPlugin != NULL) {
		void *iface = telPlugin->GetInterface(1);
		if (iface != NULL) {
			typedef void *(*GetSubFn)(void);
			void **vt = reinterpret_cast<void **>(iface);
			void *sub = reinterpret_cast<GetSubFn>(vt[2])();
			if (sub != NULL) {
				typedef void (*GetOpFn)(void *, int *);
				void **subVt = *reinterpret_cast<void ***>(sub);
				reinterpret_cast<GetOpFn>(subVt[16])(sub, &operatorId);
			}
		}
	}

	NsxWhatsNewXmlParser parser(tick, operatorId);
	void *rawBuf = buf->GetAddr();
	bool isFinal = false;
	do {
		int readBytes = file->Read(rawBuf, 0x2000);
		if (readBytes < 0) {
			return kNsxErrorParseFailed;
		}
		isFinal = (readBytes < 0x2000);
		err = parser.ParseChunk(static_cast<const char *>(rawBuf),
					static_cast<SceSize>(readBytes), isFinal, outMaterials);
		if (err != 0) {
			return kNsxErrorParseFailed;
		}
	} while (!isFinal);

	if (outNextRefreshTick != NULL) {
		*outNextRefreshTick = parser.GetNextRefreshTick();
	}
	return 0;
}
