/*
 * Sony CalendarCore NSX recommended calendar XML parser (0x810b5450..0x810b5a12).
 */
#include <std/string.h>

#include "calendar_nsx_types.h"
#include "cal_core_const.h"

NsxCatalogXmlParser::NsxCatalogXmlParser()
	: m_parser(NULL)
{
}

NsxCatalogXmlParser::~NsxCatalogXmlParser()
{
	if (m_parser != NULL) {
		delete m_parser;
		m_parser = NULL;
	}
}

int NsxCatalogXmlParser::Parse(paf::File *file, paf::vector<NsxCatalogEntry> &outEntries)
{
	m_parser = new bXCe::Sax::Parser();
	if (m_parser != NULL && m_parser->initialize(NULL) == 0) {
		m_parser->setResolveEntity(true);
		m_parser->setResolveAttributeEntity(true);
	}

	paf::vector<const char *> paths;
	paths.push_back("/nsx/spc/mtrl/");
	paths.push_back("/nsx/spc/mtrl/name/");
	paths.push_back("/nsx/spc/mtrl/owner/");
	paths.push_back("/nsx/spc/mtrl/desc/");
	paths.push_back("/nsx/spc/mtrl/url/");
	paths.push_back("/nsx/spc/mtrl/target/");
	paths.push_back("/nsx/spc/mtrl/cntry/");
	paths.push_back("/nsx/spc/mtrl/lang/");

	NsxCatalogSaxHandler handler(paths);
	m_parser->setDocumentHandler(&handler);

	char buf[4097];
	bool isFinal = false;
	do {
		sce_paf_memset(buf, 0, sizeof(buf));
		int bytesRead = file->Read(buf, 4096);
		if (bytesRead < 0)
			break;
		isFinal = (bytesRead < 4096);
		m_parser->parse(buf, bytesRead, isFinal);
	} while (!isFinal);

	outEntries = handler.m_entries;
	return 0;
}
