/*
 * MusicFileInfoUtil: fills fallback title, directory/filename split, and file size.
 */
#include "music_promoter_common.h"
#include <std/string.h>

namespace metagen {

MusicFileInfoUtil::MusicFileInfoUtil()
{
}

MusicFileInfoUtil::~MusicFileInfoUtil()
{
}

int MusicFileInfoUtil::Populate(const char *path, MusicMetadata *meta)
{
	int ret = 0;

	if (path == NULL) {
		ret = 1;
	} else {
		paf::string srcPath(path);
		paf::string copyPath;
		TextEncodingConverter conv;
		copyPath = srcPath;

		paf::string fullPath;
		fullPath = copyPath;
		paf::string dirPart;
		paf::string namePart;

		size_t slashPos = fullPath.rfind("/", fullPath.size(), sce_paf_strlen("/"));
		if (slashPos != paf::string::npos) {
			dirPart = fullPath.substr(0, slashPos);
			namePart = fullPath.substr(slashPos + 1, fullPath.size() - slashPos);
		} else {
			namePart = fullPath;
		}

		if (meta->title.empty()) {
			paf::string baseName;
			size_t dotPos = namePart.rfind(".", fullPath.size(), sce_paf_strlen("."));
			if (dotPos != paf::string::npos)
				baseName = namePart.substr(0, dotPos);
			else
				baseName = namePart;
			meta->title = baseName;
			meta->titleFromFilename = true;
		}

		if (!fullPath.empty()) {
			static const char kPathSeparator[] = "/";
			size_t pos = fullPath.rfind(kPathSeparator, fullPath.size(),
						    sce_paf_strlen(kPathSeparator));
			if (pos != paf::string::npos) {
				meta->dirPath = fullPath.substr(0, pos);
				meta->fileName = fullPath.substr(pos + 1, fullPath.size() - pos);
			} else {
				meta->fileName = fullPath;
			}
		}

		BufferedFileReader reader;
		int64_t fileSize = 0;
		if (reader.GetFileSizeByPath(path, &fileSize) == 0) {
			meta->fileSize = fileSize;
			if (meta->fileSize < 0)
				meta->fileSize = 0;
			if (meta->fileSize >= 0x80000000LL)
				meta->status = 7;
		}
	}

	return ret;
}

} /* namespace metagen */
