#ifndef PODL_TEMP_FILE_H
#define PODL_TEMP_FILE_H

class PodlTempFile {
public:
	explicit PodlTempFile(const char *path) : m_path(path) {}
	~PodlTempFile();

	const char *GetPath(void) { return m_path; }

private:
	const char *m_path;
};

#endif
