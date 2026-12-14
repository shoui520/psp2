/*
 * ScePsmManual copyright loader: opens Application/app.info under the mounted PSM app data
 * directory, extracts the CXML copyright "text" file attribute, skips any UTF-8 BOM, converts
 * the content to UTF-16, and stores it for the scroll view.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <ces/libces_ucs.h>
#include <plugin.h>
#include <resource/cxml/cxml.h>
#include <file/localfile.h>
#include <allocator/heap_allocator.h>
#include <common/char_encoding.h>
#include <std/string>
#include <std/string.h>
#include "psm_manual.h"

extern "C" {
int sceCesUtf8ToUtf32(const uint8_t *utf8buf, uint32_t utf8max, uint32_t *convSize, uint32_t *utf32);
}

using namespace paf;

enum {
	PSM_COPYRIGHT_BUF_ALIGN = 0x40,
	PSM_COPYRIGHT_BUF_SIZE = 0x10001,
	PSM_UTF8_BOM_LEN = 3,
	PSM_UNICODE_BOM = 0xFEFF
};

void PsmCopyrightList::LoadFromAppInfo(Plugin *plugin, string path)
{
	cxml::Document doc;
	int32_t err;

	common::SharedPtr<File> file = LocalFile::Open(path.c_str(), 1, 0, &err);
	if (file.get() == NULL)
		return;

	err = doc.CreateFromFile(file, false);
	if (err != 0) {
		file->Close();
		return;
	}

	cxml::Element root = doc.GetDocumentElement();
	cxml::Element copyrightElem = cxml::util::FindChildElement(root, "copyright");
	cxml::File textFile;
	err = scePafResourceGetAttributeData(&copyrightElem, "text", &textFile);
	if (err != 0) {
		doc.Clear();
		file->Close();
		return;
	}

	char *buf = static_cast<char *>(
		plugin->m_private_heap->sce_paf_memalign(PSM_COPYRIGHT_BUF_ALIGN,
							 PSM_COPYRIGHT_BUF_SIZE));
	if (buf == NULL) {
		doc.Clear();
		file->Close();
		return;
	}

	sce_paf_memset(buf, 0, PSM_COPYRIGHT_BUF_SIZE);
	err = textFile.Load(file, buf, textFile.size);
	if (err != 0) {
		doc.Clear();
		file->Close();
		return;
	}

	buf[textFile.size + 1] = '\0';
	doc.Clear();
	file->Close();

	uint32_t offset = 0;
	uint32_t convSize;
	uint32_t utf32;
	sceCesUtf8ToUtf32(reinterpret_cast<const uint8_t *>(buf), textFile.size, &convSize, &utf32);
	if (convSize == PSM_UTF8_BOM_LEN && utf32 == PSM_UNICODE_BOM)
		offset = convSize;

	wstring body;
	common::Utf8ToUtf16(&buf[offset], &body);

	PsmCopyrightEntry *entry = new PsmCopyrightEntry();
	entry->id.clear();
	entry->title.clear();
	entry->body.clear();
	entry->id = "psm_license_info";
	entry->body.append(body);
	m_entries.push_back(entry);
}

void PsmCopyrightList::Load(Plugin *plugin, const string &mountPoint)
{
	if (mountPoint.empty())
		return;

	string infoPath = mountPoint + "/" + "Application/" + "app.info";
	LoadFromAppInfo(plugin, infoPath);
}

void PsmCopyrightList::Clear()
{
	if (m_entries.empty())
		return;

	for (vector<PsmCopyrightEntry *>::iterator it = m_entries.begin(); it != m_entries.end();
	     ++it) {
		if (*it != NULL) {
			delete *it;
			*it = NULL;
		}
	}
	m_entries.clear();
}

wstring PsmCopyrightList::GetText(uint32_t index)
{
	wstring result;
	result.clear();
	if (!m_entries.empty() && index < m_entries.size()) {
		PsmCopyrightEntry *entry = m_entries[index];
		result.append(entry->title);
		result.append(entry->body);
	}
	return result;
}
