/*
 * SceDbRecoveryPlugin: the revision of an application's live area template.
 */
#include <stddef.h>
#include <scetypes.h>
#include <bXCe/bxce_internal.h>
#include <file/localfile.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include "dbrecovery_recoverer.h"

#define DBR_TEMPLATE_READ_SIZE	256
#define BXCE_ERROR_PARSE_CONTINUE	0x00851001

/* takes the content-rev of the livearea element and stops the parse there */
class DbrTemplateVersionHandler : public bXCe::Sax::DocumentHandler {
public:
	DbrTemplateVersionHandler() : m_version(0) {}
	virtual ~DbrTemplateVersionHandler() {}

	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList)
	{
		(void)userData;
		if (length == 8 && sce_paf_memcmp(name, "livearea", 8) == 0) {
			const bXCe::Attr *attr =
				(const bXCe::Attr *)attrList->getAttribute("content-rev", 11);

			if (attr != NULL) {
				const char *value = attr->getValue();

				if (value != NULL)
					m_version = sce_paf_atoll(value);
			}
		}
		return -1;
	}

	SceInt64 m_version;
};

SceInt64 dbRecoveryGetTemplateVersion(const char *dir)
{
	int err = 0;
	bXCe::Sax::Parser parser;
	DbrTemplateVersionHandler handler;
	paf::string path = paf::string(dir) + "/template.xml";

	err = parser.initialize(NULL);

	paf::common::SharedPtr<paf::File> file;

	if (err == 0) {
		parser.setDocumentHandler(&handler);
		file = paf::LocalFile::Open(path.c_str(), 1, 0, &err);
		if (file.get() != NULL && file->IsOpened() && err == 0) {
			do {
				char buf[DBR_TEMPLATE_READ_SIZE];

				err = file->Read(buf, sizeof(buf));
				if (err < 0)
					break;
				err = parser.parse(buf, err, (SceUInt32)err < sizeof(buf));
			} while (err == BXCE_ERROR_PARSE_CONTINUE);
		}
	}
	return handler.m_version;
}
