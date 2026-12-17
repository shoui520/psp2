#include "File.h"
#include "EngineEnvironment.h"
#include "../IbisMailEngine/PRXMain.h"

IbisFile::IbisFile(const char *path, bool allowExternal)
	: m_lastError(0)
{
	if (path) {
		m_path = new StringBase(path);
		if (m_path) {
			int len = static_cast<int>(email_strlen(path));
			for (int i = 0; i < len; ++i) {
				if (path[i] == '\\')
					const_cast<char *>(m_path->GetString())[i] = '/';
			}
			if (!allowExternal) {
				const char *p = m_path->GetString();
				const char *root = g_env.m_workDir->GetString();
				if (email_strncmp(p, root, g_env.m_workDir->GetLength() - 1) != 0 ||
					m_path->IndexOf("../", 0) != -1) {
					if (m_path) {
						delete m_path;
						m_path = NULL;
					}
				}
			}
		}
	}
	email_memset(&m_stat, 0, sizeof(m_stat));
}

IbisFile::~IbisFile()
{
	if (m_path) {
		delete m_path;
		m_path = NULL;
	}
}

__attribute__((noinline)) bool IbisFile::Exists()
{
	int res;
	if (m_path && m_path->GetLength() != 0) {
		res = sceIoGetstat(m_path->GetString(), &m_stat);
		if (res != 0) {
			m_statResult = res;
			m_lastError = res;
		} else {
			m_statResult = 0;
		}
	} else {
		res = static_cast<int>(0x80106A03u);
		m_statResult = res;
		m_lastError = res;
	}
	if (res == static_cast<int>(0x80010002u)) {
		m_lastError = 0;
		return false;
	}
	if (res != 0) {
		m_lastError = res;
		return false;
	}
	return true;
}

__attribute__((noinline)) StringBase *IbisFile::GetParent()
{
	if (m_path && m_path->GetLength() != 0) {
		int res = sceIoGetstat(m_path->GetString(), &m_stat);
		if (res != 0) {
			m_statResult = res;
			m_lastError = res;
		} else {
			m_statResult = 0;
		}
	} else {
		m_statResult = static_cast<int>(0x80106A03u);
		m_lastError = static_cast<int>(0x80106A03u);
	}
	if (!m_path)
		return NULL;
	int slash = m_path->LastIndexOf("/", -1);
	if (slash >= 0)
		return new StringBase(m_path->GetString(), slash);
	int colon = m_path->LastIndexOf(":", -1);
	if (colon < 0 || colon >= m_path->GetLength() - 1)
		return NULL;
	return new StringBase(m_path->GetString(), colon + 1);
}

IbisFile *IbisFile::GetParentFile()
{
	StringBase *parent = GetParent();
	if (!parent)
		return NULL;
	IbisFile *file = new IbisFile(parent->GetString(), false);
	delete parent;
	return file;
}

bool IbisFile::IsDirectory()
{
	return Exists() && SCE_STM_ISDIR(m_stat.st_mode);
}

SceOff IbisFile::Length()
{
	if (!Exists())
		return 0;
	return m_stat.st_size;
}

bool IbisFile::Delete()
{
	if (!Exists())
		return false;
	int res;
	if (Exists() && SCE_STM_ISDIR(m_stat.st_mode))
		res = sceIoRmdir(m_path->GetString());
	else if (Exists() && SCE_STM_ISREG(m_stat.st_mode))
		res = sceIoRemove(m_path->GetString());
	else
		return false;
	if (res == 0)
		return true;
	m_lastError = res;
	return false;
}

bool IbisFile::RenameTo(const char *newPath)
{
	if (!Exists())
		return false;
	int res = sceIoRename(m_path->GetString(), newPath);
	if (res == 0)
		return true;
	m_lastError = res;
	return false;
}

__attribute__((noinline)) IbisVector *IbisFile::List()
{
	if (!Exists() || !Exists() || !SCE_STM_ISDIR(m_stat.st_mode))
		return NULL;
	SceUID fd = sceIoDopen(m_path->GetString());
	if (fd < 0) {
		m_lastError = fd;
		return NULL;
	}
	IbisVector *vec = new IbisVector();
	SceIoDirent dir;
	int res;
	while (true) {
		email_memset(&dir, 0, sizeof(dir));
		res = sceIoDread(fd, &dir);
		if (res <= 0)
			break;
		StringBase *entry = new StringBase(m_path->GetString());
		entry->Append("/");
		entry->Append(dir.d_name);
		vec->Add(entry);
	}
	sceIoDclose(fd);
	if (res < 0) {
		m_lastError = res;
		if (vec)
			delete vec;
		return NULL;
	}
	return vec;
}

__attribute__((noinline)) IbisVector *IbisFile::ListFiles()
{
	IbisVector *files = new IbisVector();
	IbisVector *names = List();
	if (!names) {
		if (files)
			delete files;
		return NULL;
	}
	for (int i = 0; i < names->GetCount(); ++i) {
		StringBase *name = static_cast<StringBase *>(names->GetAt(i));
		files->Add(new IbisFile(name->GetString(), false));
	}
	delete names;
	return files;
}

bool IbisFile::Mkdirs()
{
	if (Exists() && Exists() && SCE_STM_ISDIR(m_stat.st_mode))
		return true;
	StringBase *parentPath = GetParent();
	if (!parentPath)
		return false;
	IbisFile *parent = new IbisFile(parentPath->GetString(), false);
	delete parentPath;
	if (!parent)
		return false;
	if (!parent->Mkdirs()) {
		delete parent;
		return false;
	}
	if (Exists() && Exists() && SCE_STM_ISDIR(m_stat.st_mode)) {
		delete parent;
		return false;
	}
	int res = sceIoMkdir(m_path->GetString(), 6);
	bool ok = false;
	if (res != 0)
		m_lastError = res;
	else
		ok = true;
	delete parent;
	return ok;
}

SceOff IbisFile::GetTotalSize()
{
	if (!Exists())
		return 0;
	if (Exists() && SCE_STM_ISREG(m_stat.st_mode))
		return m_stat.st_size;
	SceOff total = 0;
	IbisVector *files = ListFiles();
	for (int i = 0; i < files->GetCount(); ++i) {
		IbisFile *child = static_cast<IbisFile *>(files->GetAt(i));
		total += child->GetTotalSize();
	}
	if (files)
		delete files;
	return total;
}
