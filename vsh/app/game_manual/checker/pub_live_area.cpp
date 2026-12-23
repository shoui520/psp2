#include "pub_content_checker.h"
#include "pub_live_area_template.h"

#define LIVE_AREA_DIRECTORY_MAX	16

static const char *const s_contentFiles[] = { "template.xml", NULL };
static const char *const s_liveAreaFiles[] = { "contents", NULL };
static const char *const s_retailFiles[] = { "livearea", NULL };

static inline bool IsKnown(CFsEntry *entry, const char *const *names)
{
	for (; *names != NULL; names++) {
		if (PubStrcmp(entry->getName(), *names) == 0)
			return true;
	}
	return false;
}

uint32_t CContentChecker::checkLiveAreaContents(CDirectory *directory, int flags)
{
	bool isPatch = (flags & PUB_CONTENT_MASK) == PUB_CONTENT_LIVEAREA;
	paf::vector<char *> images;
	uint32_t ret = 0;
	int actualType;

	m_log->put(PUB_MSG_CHECK, "Checking livearea/contents directory.", 0, 0);

	LiveAreaTemplate unused;
	CFsEntry *file = directory->find("template.xml", false);
	uint32_t code = CheckFileRequired(m_log, true, file, "template.xml");
	if (code == 0) {
		code = CheckMustNotExist(m_log, false, file, "template.xml");
		if (code == 0 && file != NULL) {
			code = checkFile(file, flags,
					 isPatch ? FILE_LIVE_AREA_TEMPLATE_PATCH :
						   FILE_LIVE_AREA_TEMPLATE,
					 &actualType);
			if (!IsFailed(code)) {
				CParamLoader loader(static_cast<CFile *>(file), true);

				if (loader.m_param != NULL) {
					CLiveAreaTemplate area(loader.m_param, isPatch);

					if (area.m_isValid) {
						for (int i = 0; i < area.getImageNum(); i++) {
							int length = PubStrlen(area.getImage(i));
							char *name = new char[length + 1];

							PubStrncpy(name, area.getImage(i), length);
							name[length] = 0;
							images.push_back(name);
						}
					}
				}
			}
		}
	}
	delete file;
	KeepWorst(ret, code);

	/* the images, which may be in a directory */
	for (int i = 0; i < (int)images.size(); i++) {
		const char *name = images[i];
		char parent[LIVE_AREA_DIRECTORY_MAX + 4];

		parent[0] = 0;
		if (*name == '/' || *name == '\\')
			name++;

		const char *separator = PubStrchr(name, '/');
		if (separator == NULL)
			separator = PubStrchr(name, '\\');
		if (separator != NULL) {
			if (separator - name > LIVE_AREA_DIRECTORY_MAX) {
				KeepWorst(ret, m_log->put(PUB_ERROR_NAME_TOO_LONG, name, 0, 0));
				continue;
			}
			PubStrncpy(parent, name, separator - name);
			parent[separator - name] = 0;
			name = separator + 1;
		}
		if (parent[0] == 0) {
			CFsEntry *image = directory->find(name, true);

			code = CheckFileRequired(m_log, true, image, name);
			delete image;
		} else {
			CDirectory *images =
				static_cast<CDirectory *>(directory->find(parent, true));

			code = CheckDirectoryRequired(m_log, true, images, parent);
			if (code == 0 && images != NULL) {
				CFsEntry *image = images->find(name, true);

				code = CheckFileRequired(m_log, true, image, name);
				delete image;
			}
			delete images;
		}
		KeepWorst(ret, code);
	}

	for (CFsEntry *entry = directory->getFirst(); entry != NULL; entry = directory->getNext()) {
		if (!IsKnown(entry, s_contentFiles)) {
			if (entry->isFile()) {
				KeepWorst(ret, checkFile(entry, flags, FILE_LIVE_AREA_IMAGE,
							 &actualType));
			} else {
				CDirectory *images = static_cast<CDirectory *>(entry);

				if (PubStrlen(entry->getName()) > LIVE_AREA_DIRECTORY_MAX)
					KeepWorst(ret, m_log->put(PUB_ERROR_NAME_TOO_LONG,
								  entry->getName(), 0, 0));
				for (CFsEntry *image = images->getFirst(); image != NULL;
				     image = images->getNext()) {
					if (image->isFile())
						KeepWorst(ret, checkFile(image, flags,
									 FILE_LIVE_AREA_IMAGE,
									 &actualType));
					else
						KeepWorst(ret, m_log->put(PUB_ERROR_TOO_DEEP,
									  image->getName(), 0, 0));
					delete image;
				}
			}
		}
		delete entry;
	}
	return ret;
}

uint32_t CContentChecker::checkLiveArea(CDirectory *directory, int flags)
{
	uint32_t ret = 0;

	m_log->put(PUB_MSG_CHECK, "Checking livearea directory.", 0, 0);

	CDirectory *contents = static_cast<CDirectory *>(directory->find("contents", false));
	uint32_t code = CheckDirectoryRequired(m_log, true, contents, "contents");
	if (code == 0) {
		code = CheckMustNotExist(m_log, false, contents, "contents");
		if (code == 0 && contents != NULL)
			code = checkLiveAreaContents(contents, flags);
	}
	delete contents;
	KeepWorst(ret, code);

	for (CFsEntry *entry = directory->getFirst(); entry != NULL; entry = directory->getNext()) {
		if (!IsKnown(entry, s_liveAreaFiles))
			KeepWorst(ret, m_log->put(PUB_ERROR_MUST_NOT_EXIST, entry->getName(), 0,
						  0));
		delete entry;
	}
	return ret;
}

uint32_t CContentChecker::checkRetail(CDirectory *directory, int flags)
{
	uint32_t ret = 0;

	m_log->put(PUB_MSG_CHECK, "Checking retail directory.", 0, 0);

	CDirectory *area = static_cast<CDirectory *>(directory->find("livearea", false));
	uint32_t code = CheckDirectoryRequired(m_log, true, area, "livearea");
	if (code == 0) {
		code = CheckMustNotExist(m_log, false, area, "livearea");
		if (code == 0 && area != NULL)
			code = checkLiveArea(area, flags);
	}
	delete area;
	KeepWorst(ret, code);

	for (CFsEntry *entry = directory->getFirst(); entry != NULL; entry = directory->getNext()) {
		if (!IsKnown(entry, s_retailFiles))
			KeepWorst(ret, m_log->put(PUB_ERROR_MUST_NOT_EXIST, entry->getName(), 0,
						  0));
		delete entry;
	}
	return ret;
}
