#include "pub_param.h"

/* the number of the files that were opened under a name of their own */
static int s_streamNum;

CStream *PubOpenStream(CFile *file, bool relative)
{
	if (file == NULL)
		return NULL;

	CStream *stream = new CStream(CStream::TYPE_FILE, NULL);
	PubTime time = file->getTime();
	char *path = new char[PUB_PATH_MAX];

	if (stream != NULL && path != NULL) {
		int ret = file->getRelativePath(path, PUB_PATH_MAX);

		if (ret != 0 && !relative) {
			PubSnprintf(path, PUB_PATH_MAX, "%03d/%s", s_streamNum, file->getName());
			s_streamNum++;
			ret = 0;
		}
		if (ret == 0) {
			stream->create(file->isFile(), path, file->m_fs->getSize(file), time, file);
			delete[] path;
			return stream;
		}
	}
	delete[] path;
	delete stream;
	return NULL;
}

CParamLoader::CParamLoader(CFile *file, bool relative) : m_param(NULL)
{
	m_param = PubOpenStream(file, relative);
}

CParamLoader::~CParamLoader()
{
	delete m_param;
}
