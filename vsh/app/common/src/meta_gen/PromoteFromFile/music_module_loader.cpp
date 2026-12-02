/*
 * MusicModuleLoader: loads/unloads SensMe and sibling audio promoter modules on demand.
 */
#include "music_promoter_common.h"
#include <file/localfile.h>

namespace metagen {

MusicModuleLoader::MusicModuleLoader()
	: m_sensMe(NULL), m_mp3(NULL), m_riff(NULL), m_aac(NULL)
{
}

MusicModuleLoader::~MusicModuleLoader()
{
	if (m_riff != NULL) {
		delete m_riff;
		m_riff = NULL;
	}
	if (m_mp3 != NULL) {
		delete m_mp3;
		m_mp3 = NULL;
	}
	if (m_aac != NULL) {
		delete m_aac;
		m_aac = NULL;
	}
	if (m_sensMe != NULL) {
		delete m_sensMe;
		m_sensMe = NULL;
	}
}

int MusicModuleLoader::LoadForRiff(bool loadRiff)
{
	int ret = 0;

	if (m_sensMe == NULL) {
		if ((int)paf::LocalFile::Exists("vs0:/vsh/common/mms/SensMe.suprx") == 1) {
			m_sensMe = new paf::Module("vs0:/vsh/common/mms/SensMe.suprx",
						   NULL, 0, NULL);
			if (m_sensMe == NULL)
				ret = 4;
		} else {
			ret = 2;
		}
	}

	if (ret == 0 && (int)loadRiff == 1 && m_riff == NULL) {
		if ((int)paf::LocalFile::Exists("vs0:/vsh/common/mms/RiffPromoter.suprx") == 1) {
			m_riff = new paf::Module("vs0:/vsh/common/mms/RiffPromoter.suprx",
						 NULL, 0, NULL);
			if (m_riff == NULL)
				ret = 4;
		} else {
			ret = 2;
		}
	}

	return ret;
}

int MusicModuleLoader::LoadForAac(bool loadAac)
{
	int ret = 0;

	if (m_sensMe == NULL) {
		if ((int)paf::LocalFile::Exists("vs0:/vsh/common/mms/SensMe.suprx") == 1) {
			m_sensMe = new paf::Module("vs0:/vsh/common/mms/SensMe.suprx",
						   NULL, 0, NULL);
			if (m_sensMe == NULL)
				ret = 4;
		} else {
			ret = 2;
		}
	}

	if (ret == 0 && (int)loadAac == 1 && m_aac == NULL) {
		if ((int)paf::LocalFile::Exists("vs0:/vsh/common/mms/AACPromoter.suprx") == 1) {
			m_aac = new paf::Module("vs0:/vsh/common/mms/AACPromoter.suprx",
						NULL, 0, NULL);
			if (m_aac == NULL)
				ret = 4;
		} else {
			ret = 2;
		}
	}

	return ret;
}

int MusicModuleLoader::Load(uint32_t mode)
{
	int ret = 0;
	switch (mode) {
	case 1:
		if (m_sensMe == NULL) {
			if ((int)paf::LocalFile::Exists("vs0:/vsh/common/mms/SensMe.suprx") == 1) {
				m_sensMe = new paf::Module("vs0:/vsh/common/mms/SensMe.suprx",
							   NULL, 0, NULL);
				if (m_sensMe == NULL)
					ret = 4;
			} else {
				ret = 2;
			}
		}
		return ret;
	case 2:
		return LoadForAac(false);
	case 3:
		return LoadForRiff(false);
	default:
		return 1;
	}
}

int MusicModuleLoader::UnloadForRiff()
{
	if (m_riff != NULL) {
		delete m_riff;
		m_riff = NULL;
	}
	if (m_mp3 != NULL) {
		delete m_mp3;
		m_mp3 = NULL;
	}
	if (m_sensMe != NULL) {
		delete m_sensMe;
		m_sensMe = NULL;
	}
	return 0;
}

int MusicModuleLoader::UnloadForAac()
{
	if (m_aac != NULL) {
		delete m_aac;
		m_aac = NULL;
	}
	if (m_mp3 != NULL) {
		delete m_mp3;
		m_mp3 = NULL;
	}
	if (m_sensMe != NULL) {
		delete m_sensMe;
		m_sensMe = NULL;
	}
	return 0;
}

int MusicModuleLoader::Unload(uint32_t mode)
{
	switch (mode) {
	case 1:
		if (m_mp3 != NULL) {
			delete m_mp3;
			m_mp3 = NULL;
		}
		if (m_sensMe != NULL) {
			delete m_sensMe;
			m_sensMe = NULL;
		}
		return 0;
	case 2:
		return UnloadForAac();
	case 3:
		return UnloadForRiff();
	default:
		return 1;
	}
}

} /* namespace metagen */
